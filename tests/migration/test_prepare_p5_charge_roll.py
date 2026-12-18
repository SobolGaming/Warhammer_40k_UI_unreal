"""Offline controls for one ordinary Charge Command Re-roll."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_charge_roll.py")))
fixture = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_charge.py")))
base, A, B, GAME = fixture.base, fixture.A, fixture.B, fixture.GAME


def history(viewer, faces=(4, 2)):
    view = base.opportunity(viewer)
    before = fixture.history(viewer)[2]
    view["pending_decision"] = before
    original = dict(revision=base.REVISIONS[viewer], request=before["request_id"], faces=[3, 6],
                    decision=check.digest(base.decision(before)), ledgers=check.digest(check.roll.ledger_map(view)))
    after, events = base.spend(view)
    events = events[:3]
    used = events[2]["payload"]
    used["phase"] = "charge"
    context = before["payload"]["stratagem_context"]
    initial = context["trigger_payload"]["dice_roll_state"]
    replacement = deepcopy(initial["original_result"])
    replacement.update(roll_id="replacement-" + viewer, values=list(faces), total=sum(faces))
    replacement["spec"]["roll_type"] = "charge_roll.reroll"
    entry = {"selected_indices": [0, 1], "replacement_result": deepcopy(replacement),
             "decision_id": "result-" + viewer, "request_id": "request-" + viewer}
    updated = {**deepcopy(initial), "current_values": list(faces), "current_total": sum(faces), "rerolls": [entry]}
    command = {**fixture.CONTEXT, "player_id": A, "stratagem_use": deepcopy(used),
               "updated_roll_state": deepcopy(updated)}
    selection = {"selected_indices": [0, 1]}
    identity = {"actor_id": A, "decision_type": "select_dice_reroll", "request_id": entry["request_id"]}
    command.update(reroll_request={**identity, "options": [{"option_id": "pair", "payload": deepcopy(selection)}],
                                  "payload": {"current_values": [3, 6], "roll_type": check.ROLL,
                                              "roll_id": initial["original_result"]["roll_id"], "allowed_selections": [[0, 1]]}},
                   reroll_result={**identity, "selected_option_id": "pair", "result_id": entry["decision_id"],
                                  "payload": deepcopy(selection)})
    available = sum(faces) >= 11
    next_kind = "charge_move_required" if available else "charge_no_move_possible"
    source = {"unit_instance_id": fixture.UNITS[A], "player_id": A, "game_id": GAME,
              "battle_round": 1, "spec": deepcopy(initial["original_result"]["spec"])}
    settled = {"request": source, "roll_state": deepcopy(updated), "value": sum(faces), "move_available": available}
    resolved = {"phase": "charge", "unit_instance_id": fixture.UNITS[A], "charge_roll_modifiers": [],
                "charge_move_available": available, "maximum_distance_inches": float(sum(faces)), "roll_result": settled}
    tail = [("dice_rolled", replacement), ("dice_reroll_resolved", updated), ("command_reroll_resolved", command),
            ("charge_roll_resolved", resolved), (next_kind, deepcopy(resolved))]
    ledgers = check.roll.ledger_map(after)
    if not available:
        for player in (A, B):
            tx = {"player_id": player, "amount": 1, "source_kind": "command_phase_start", "transaction_id": "gain-" + player}
            ledgers[player]["command_points"] += 1
            ledgers[player]["transactions"].append(deepcopy(tx))
            tail.append(("command_points_gained", {"transaction": tx}))
    request = {"request_id": "next-" + viewer, "decision_type": "select_charge_targets" if available else "select_movement_unit",
               "actor_id": A if available else B, "payload": {}, "options": []}
    tail.append(("decision_requested", deepcopy(request)))
    for kind, payload in tail:
        events.append({"event_type": kind, "event_id": f"{viewer}-{len(events) + 1}",
                       "sequence_number": original["revision"] + len(events) + 1, "payload": payload})
    return events, original, request, ledgers


class ChargeRollChecks(unittest.TestCase):
    def setUp(self):
        self.events, self.original, self.request, self.ledgers = history(A)
        self.record, self.spend, self.use, self.dice, self.state, self.command, self.resolved = (
            e["payload"] for e in self.events[:7])

    def verify(self, events=None):
        check.check_events(events or self.events, GAME, self.original, self.request, self.ledgers)

    def reject(self, *mutations):
        for row, key, value in mutations:
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                self.verify()

    def test_both_viewers_and_all_new_faces_including_ties_and_no_change(self):
        for viewer in (A, B):
            for faces in ((1, 1), (3, 6), (6, 5), (6, 6)):
                events, original, request, ledgers = history(viewer, faces)
                check.check_events(events, GAME, original, request, ledgers)

    def test_recorded_choice_and_use_must_match(self):
        self.reject((self.original, "decision", "old"), (self.original, "request", "old"),
                    (self.record["result"], "selected_option_id", check.decl.DECLINE),
                    (self.use, "player_id", B), (self.use, "phase", "shooting"),
                    (self.use, "command_point_cost", 0), (self.use, "result_id", "wrong"),
                    (self.record["result"], "actor_id", B))

    def test_charge_dice_cannot_be_selected_individually(self):
        self.reject((self.state["rerolls"][0], "selected_indices", [1]),
                    (self.state["rerolls"][0], "selected_indices", [0, 0]),
                    (self.state, "rerolls", self.state["rerolls"] * 2), (self.state, "result_override", 6))

    def test_roll_spec_and_faces_must_match_across_copies(self):
        self.reject((self.original, "faces", [2, 5]), (self.state, "current_values", [2, 4]),
                    (self.dice, "roll_id", "stale"), (self.command["updated_roll_state"], "current_total", 12),
                    (self.dice, "total", 7), (self.dice, "values", [6]))

    def test_malformed_replacement_even_if_consistent(self):
        for faces in ((True, 5), (3.0, 2), (1,), (0, 1), (2, 7), (1, 2, 3)):
            events, original, request, ledgers = history(A, faces)
            with self.subTest(faces=faces), self.assertRaises(SystemExit):
                check.check_events(events, GAME, original, request, ledgers)

    def test_corrupt_history_or_extra_choice(self):
        self.reject((self.events[1], "event_id", self.events[0]["event_id"]),
                    (self.events[2], "sequence_number", -1), (self.request, "request_id", "old"))
        for events in (self.events[:-1], self.events[1:], [self.events[0], *self.events]):
            with self.assertRaises(SystemExit):
                self.verify(events)

    def test_wrong_next_decision_or_resolution(self):
        self.reject((self.events[7], "event_type", "charge_move_required"),
                    (self.resolved["roll_result"], "value", 4), (self.command["stratagem_use"], "use_id", "other"),
                    (self.command["reroll_result"]["payload"], "selected_indices", [1]))
        self.events[-1]["payload"] = self.request
        self.reject((self.request, "actor_id", A), (self.request, "decision_type", "select_charge_targets"))

    def test_one_cp_and_the_same_transaction(self):
        self.reject((self.spend["transaction"], "amount", -2), (self.spend, "applied_amount", True),
                    (self.use, "command_point_transaction_id", "missing"), (self.ledgers[A], "transactions", []),
                    (self.ledgers[A], "command_points", 2), (self.ledgers[B], "command_points", 9))


if __name__ == "__main__":
    unittest.main()
