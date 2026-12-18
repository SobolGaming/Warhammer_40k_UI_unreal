"""Offline controls for one charging unit and its pending Command Re-roll."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).parent
charge = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_charge.py")))
base = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_reroll.py")))
A, B, UNITS = base.A, base.B, base.UNITS
GAME = "p5charge-" + "a" * 32
CONTEXT = {"game_id": GAME, "battle_round": 1, "phase": "charge", "active_player_id": A}
SELECT, COMPLETE = "select_charging_unit", "complete_charge_phase"


def opportunity(viewer, state):
    request = base.opportunity(viewer)["pending_decision"]
    ctx = request["payload"]["stratagem_context"]
    target = {"roll_type": "charge_roll", "affected_unit_instance_id": UNITS[A],
              "roll_id": state["original_result"]["roll_id"]}
    ctx.update(CONTEXT, trigger_payload={**target, "source_phase": "charge", "dice_roll_state": deepcopy(state),
                                         "charge_action_id": "action-" + viewer})
    window = request["payload"]["opportunity_window"]
    window["timing_window"].update(CONTEXT)
    use, decline = request["options"]
    use["label"], decline["label"] = "Command Re-roll", "Decline Command Re-roll"
    use["payload"]["context"] = deepcopy(ctx)
    action = use["payload"]["opportunity_submission"]["action"]
    action.update(label=use["label"], target_spec=target)
    action["payload"]["roll_state"] = deepcopy(state)
    window["legal_actions"][1] = deepcopy(action)
    return request


def history(viewer, faces=(3, 6)):
    identity = {"request_id": "select-" + viewer, "decision_type": SELECT, "actor_id": A}
    target = {"target_unit_instance_id": UNITS[B], "closest_distance_inches": 11.0,
              "is_legal": True, "violation_code": None}
    eligibility = {"unit_instance_id": UNITS[A], "battle_round": 1, "player_id": A,
                   "target_candidates": [target], "ineligible_reason": None}
    choice = {**CONTEXT, "submission_kind": SELECT, "unit_instance_id": UNITS[A], "eligibility_context": eligibility,
              "take_to_the_skies": False, "flying_model_instance_ids": [], "flight_penalty_inches": 0.0}
    end = {**CONTEXT, "submission_kind": COMPLETE, "phase_body_status": "charge_phase_complete",
           "skipped_unit_ids": [UNITS[A]]}
    issued = {**identity, "payload": CONTEXT.copy(), "options": [
        {"option_id": UNITS[A], "label": "Khorne Lord of Skulls", "payload": choice},
        {"option_id": COMPLETE, "label": "Complete Charge Phase", "payload": end}]}
    original = {"revision": base.REVISIONS[viewer], "request": issued["request_id"], "decision": charge.digest(issued)}
    result = {**identity, "selected_option_id": UNITS[A], "result_id": "result-" + viewer, "payload": deepcopy(choice)}
    source = {"unit_instance_id": UNITS[A], "source_decision_request_id": issued["request_id"],
              "source_decision_result_id": result["result_id"]}
    spec = {"actor_id": A, "roll_type": "charge_roll", "reason": "Charge distance for " + UNITS[A],
            "expression": {"quantity": 2, "sides": 6, "modifier": 0}, "reroll_forbidden_rule_ids": []}
    dice = {"roll_id": "dice-" + viewer, "spec": spec, "values": list(faces), "total": sum(faces), "source": "rng"}
    roll = {"original_result": deepcopy(dice), "current_values": list(faces), "current_total": sum(faces),
            "rerolls": [], "result_override": None}
    roll_request = {**source, "request_id": "roll-request-" + viewer, "battle_round": 1, "game_id": GAME,
                    "player_id": A, "spec": deepcopy(spec), "take_to_the_skies": False, "roll_modifiers": []}
    request = opportunity(viewer, roll)
    records = [("decision_recorded", {"request": issued, "result": result}),
               ("charging_unit_selected", {**CONTEXT, **source}), ("dice_rolled", dice),
               ("charge_roll_started", {"charge_roll_request": roll_request, "charge_roll_state": roll}),
               ("decision_requested", base.decision(request))]
    events = [{"event_type": kind, "event_id": f"{viewer}-{i}", "sequence_number": original["revision"] + i,
               "payload": body} for i, (kind, body) in enumerate(records, 1)]
    return events, original, request


class ChargingUnitChecks(unittest.TestCase):
    def setUp(self):
        self.events, self.original, self.request = history(A)
        self.record, self.selected, self.dice, started, self.offered = (e["payload"] for e in self.events)
        self.result = self.record["result"]
        self.source, self.state = started["charge_roll_request"], started["charge_roll_state"]
        self.context = self.offered["payload"]["stratagem_context"]
        self.trigger = self.context["trigger_payload"]

    def reject(self, changes, *, sync_request=False):
        for item, key, value in changes:
            with self.subTest(key=key, value=value), patch.dict(item, {key: value}):
                request = {**self.request, **deepcopy(self.offered)} if sync_request else self.request
                with self.assertRaises(SystemExit):
                    charge.check_events(self.events, GAME, self.original, request)

    def test_each_viewer_can_verify_distinct_aliases_and_any_initial_faces(self):
        for viewer in (A, B):
            for faces in ((1, 1), (6, 6), (6, 3)):
                events, original, request = history(viewer, faces)
                with self.subTest(viewer=viewer, faces=faces):
                    charge.check_events(events, GAME, original, request)
        with self.assertRaises(SystemExit):
            charge.check_events(events, GAME, self.original, request)

    def test_complete_contiguous_unrepeated_history(self):
        self.reject(((self.events[2], "event_id", self.events[0]["event_id"]), (self.events[3], "event_id", ""),
                     (self.events[2], "sequence_number", self.events[1]["sequence_number"]),
                     (self.original, "revision", self.original["revision"] + 1)))
        for events in (self.events[:-1], self.events[1:], [self.events[i] for i in (0, 1, 3, 2, 4)]):
            with self.subTest(count=len(events)), self.assertRaises(SystemExit):
                charge.check_events(events, GAME, self.original, self.request)

    def test_no_extra_command_spend_or_charge_move(self):
        for kind in ("decision_recorded", "command_points_spent", "stratagem_used", "charge_move_completed"):
            extra = {"event_id": "extra", "event_type": kind, "payload": {},
                     "sequence_number": self.events[-1]["sequence_number"] + 1}
            with self.subTest(kind=kind), self.assertRaises(SystemExit):
                charge.check_events(self.events + [extra], GAME, self.original, self.request)

    def test_prepared_request_and_result_must_match(self):
        self.reject(((self.original, "decision", "wrong"), (self.original, "request", "stale"),
                     (self.record["request"]["payload"], "battle_round", 2), (self.result, "actor_id", B),
                     (self.result, "request_id", "old"), (self.result, "result_id", ""),
                     (self.result, "decision_type", "select_shooting_unit")))

    def test_exact_unit_option_required_even_when_completion_is_legal(self):
        payload = self.result["payload"]
        self.reject(((self.result, "selected_option_id", COMPLETE), (payload, "unit_instance_id", UNITS[B]),
                     (payload, "take_to_the_skies", True), (payload["eligibility_context"], "target_candidates", [])))
        with patch.dict(self.result, selected_option_id=COMPLETE, payload=self.record["request"]["options"][1]["payload"]):
            with self.assertRaises(SystemExit):
                charge.check_events(self.events, GAME, self.original, self.request)

    def test_selection_and_charge_request_link_to_the_same_result(self):
        for row in (self.selected, self.source):
            self.reject(((row, "game_id", "other"), (row, "battle_round", 2), (row, "unit_instance_id", UNITS[B]),
                         (row, "source_decision_request_id", "old"), (row, "source_decision_result_id", "old")))
        self.reject(((self.selected, "active_player_id", B), (self.selected, "phase", "shooting"),
                     (self.source, "player_id", B), (self.source, "request_id", " "),
                     (self.source, "roll_modifiers", [{}]), (self.source, "take_to_the_skies", True)))

    def test_unmodified_initial_roll_and_spec_match_all_copies(self):
        self.reject(((self.source["spec"], "roll_type", "hit_roll"), (self.dice["spec"], "actor_id", B),
                     (self.dice, "roll_id", "other"), (self.dice, "values", [6, 3]), (self.dice, "total", 10),
                     (self.state["original_result"], "roll_id", "other"), (self.state, "current_values", [4, 5]),
                     (self.state, "current_total", 10), (self.state, "rerolls", [{}]), (self.state, "result_override", 9)))

    def test_bad_faces_rejected_even_when_every_copy_matches(self):
        for faces in ((6,), (1, 2, 3), (0, 4), (7, 2), (True, 4), (2.0, 5)):
            events, original, request = history(A, faces)
            with self.subTest(faces=faces), self.assertRaises(SystemExit):
                charge.check_events(events, GAME, original, request)

    def test_projected_window_must_match_the_event_and_charge_roll(self):
        self.reject(((self.request, "request_id", "different"), (self.request, "options", [])))
        self.reject(((self.offered, "decision_type", "other"), (self.offered, "request_id", self.original["request"]),
                     (self.offered, "actor_id", B), (self.context, "phase", "shooting"), (self.context, "player_id", B),
                     (self.context, "trigger_kind", "other"), (self.trigger, "charge_action_id", " "),
                     (self.trigger, "roll_type", "hit_roll"), (self.trigger, "roll_id", "stale"),
                     (self.trigger, "source_phase", "shooting"), (self.trigger, "affected_unit_instance_id", UNITS[B]),
                     (self.trigger["dice_roll_state"], "current_values", [6, 3])), sync_request=True)

    def test_action_must_match_window_and_current_charge_even_if_repeated(self):
        action = self.offered["options"][0]["payload"]["opportunity_submission"]["action"]
        window = self.offered["payload"]["opportunity_window"]["legal_actions"]
        self.reject(((window[1], "controller_id", B),), sync_request=True)
        window[1] = action
        self.reject(((action["target_spec"], "roll_id", "previous"), (action["target_spec"], "roll_type", "hit_roll"),
                     (action["target_spec"], "affected_unit_instance_id", UNITS[B]), (action, "target_ids", [UNITS[B]]),
                     (action["payload"]["roll_state"], "current_total", 8)), sync_request=True)

    def test_command_reroll_action_and_cost(self):
        action = self.offered["options"][0]["payload"]["opportunity_submission"]["action"]
        self.reject(((action, "action_id", "other"), (action, "controller_id", B),
                     (action, "cost", [{"resource": "cp", "amount": 2}])), sync_request=True)


if __name__ == "__main__":
    unittest.main()
