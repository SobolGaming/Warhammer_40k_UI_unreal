"""Synthetic, offline controls for the attack-count Command Re-roll verifier."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).parent
game = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_reroll.py")))
base = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_declaration.py")))
A, B, UNITS, GAME, SESSION = base.A, base.B, base.UNITS, base.GAME, base.SESSION
REVISIONS = {A: 67, B: 51}
KIND = "number_of_attacks_roll"
REROLL = "use-stratagem:command-reroll:target:" + UNITS[A]


def opportunity(viewer):
    view = base.window(viewer, True)
    request = view["pending_decision"]
    payload = request["payload"]
    context = payload["stratagem_context"]
    context["timing_window_id"] = window = "window-" + viewer
    spec = {"actor_id": A, "roll_type": KIND, "expression": {"quantity": 2, "sides": 6, "modifier": 0},
            "reroll_forbidden_rule_ids": []}
    dice = {"roll_id": "roll-" + viewer, "spec": spec, "values": [3, 6], "total": 9, "source": "rng"}
    roll = {"original_result": dice, "current_values": [3, 6], "current_total": 9, "rerolls": [], "result_override": None}
    context["trigger_payload"].update(source_phase="shooting", roll_id=dice["roll_id"], roll_type=KIND,
                                      ranged_attack_count_scope_id="scope-" + viewer, dice_roll_state=roll)
    reroll, decline = request["options"]
    use = {"action_kind": "reroll", "action_id": REROLL, "controller_id": A, "target_ids": [UNITS[A]],
           "source_id": "core:command-reroll", "cost": [{"resource": "cp", "amount": 1}],
           "payload": {"stratagem_id": "command-reroll", "option_id": REROLL, "roll_state": deepcopy(roll)}}
    skip = {"action_kind": "pass", "action_id": base.DECLINE, "cost": []}
    envelope = {"window_id": window, "state_hash": "8" * 64, "revision": 1, "sequence_number": 2}
    payload.update(opportunity_window_id=window, legal_action_fingerprint="7" * 64, opportunity_window={
        **envelope, "timing_window": {**base.CONTEXT, "window_id": window}, "eligible_player_ids": [A],
        "acting_player_id": A, "default_action_id": base.DECLINE, "legal_actions": [skip, use]})
    reroll["payload"].update(context=deepcopy(context), target_binding={
        "target_kind": "friendly_unit", "target_player_id": A, "target_unit_instance_id": UNITS[A]})
    for option, action in ((reroll, use), (decline, skip)):
        option["payload"]["opportunity_submission"] = {
            **envelope, "submission_kind": "opportunity_action", "legal_action_fingerprint": "7" * 64,
            "action": deepcopy(action)}
    view["public_command_point_ledgers"] = [
        {"player_id": who, "command_points": 1, "transactions": []} for who in (A, B)]
    return view


def decision(request):
    return deepcopy({k: request[k] for k in ("request_id", "actor_id", "decision_type", "payload", "options")})


def spend(view):
    viewer = view["viewer_player_id"]
    request = view["pending_decision"]
    context = request["payload"]["stratagem_context"]
    use_id = "use-" + viewer
    result = {"request_id": request["request_id"], "result_id": "result-" + viewer, "actor_id": A,
              "selected_option_id": REROLL, "decision_type": "use_stratagem", "payload": request["options"][0]["payload"]}
    transaction = {"player_id": A, "amount": -1, "source_kind": "stratagem_spend", "source_id": use_id,
                   "battle_round": 1, "transaction_id": "tx-" + viewer, "cap_exempt": False}
    spent = {"player_id": A, "requested_amount": 1, "applied_amount": 1, "status": "applied", "battle_round": 1,
             "source_kind": "stratagem_spend", "source_id": use_id, "transaction": transaction, "insufficient_reason": None}
    used = {"player_id": A, "request_id": request["request_id"], "result_id": result["result_id"],
            "active_player_id": A, "phase": "shooting", "battle_round": 1, "selected_option_id": REROLL,
            "command_point_cost": 1, "command_point_transaction_id": transaction["transaction_id"], "use_id": use_id,
            "timing_window_id": context["timing_window_id"], "stratagem_id": "command-reroll",
            "source_id": "source-" + viewer, "affected_unit_instance_ids": [UNITS[A]], "effects_resolved": True}
    records = [("decision_recorded", {"request": decision(request), "result": deepcopy(result)}),
               ("command_points_spent", spent), ("stratagem_used", used)]
    after = deepcopy(view)
    after["projection_state_hash"] = ("5" if viewer == A else "6") * 64
    after["public_command_point_ledgers"][0].update(command_points=0, transactions=[deepcopy(transaction)])
    pending = after["pending_decision"]
    if viewer == B:
        pending.update(request_id="hidden-request", actor_id=None, decision_type="hidden_decision", interaction=None,
                       payload={"hidden": True, "secret": True}, options=[])
    else:
        trigger = context["trigger_payload"]
        payload = {"roll_id": trigger["roll_id"], "roll_type": KIND, "current_values": [3, 6],
                   "allowed_selections": [[0], [1]], "permission": {
                       "timing_window": context["timing_window_id"], "eligible_roll_type": KIND, "owning_player_id": A,
                       "source_id": used["source_id"], "allowed_component_selections": [[0], [1]],
                       "component_selection_policy": "component_selection"},
                   "command_reroll_context": {"stratagem_use": deepcopy(used), "stratagem_context": deepcopy(context),
                                              "roll_state": deepcopy(trigger["dice_roll_state"])}}
        options = [{"option_id": f"reroll:{i}", "payload": {"selected_indices": [i]}} for i in range(2)]
        pending.update(request_id="choose-A", decision_type="select_dice_reroll", payload=payload, options=options)
        records.extend([("decision_requested", decision(pending)), ("command_reroll_selection_requested", {
            "game_id": GAME, "battle_round": 1, "phase": "shooting", "player_id": A,
            "reroll_request": decision(pending), "stratagem_use": deepcopy(used)})])
    events = [{"event_type": kind, "event_id": f"{viewer}-{i}", "sequence_number": REVISIONS[viewer] + i, "payload": body}
              for i, (kind, body) in enumerate(records, 1)]
    return after, events


class AttackCountChecks(unittest.TestCase):
    def setUp(self):
        self.start = {v: opportunity(v) for v in (A, B)}
        self.end, self.events = {}, {}
        for viewer, view in self.start.items():
            self.end[viewer], self.events[viewer] = spend(view)
        self.command = self.enterContext(patch.object(game.core, "command"))
        self.read = self.enterContext(patch.object(game.core, "projection"))
        self.get = self.enterContext(patch.object(game.core, "request"))
        self.declare = self.enterContext(patch.object(game.decl, "prepare"))
        self.check = self.enterContext(patch.object(game.decl, "verify"))
        self.open = self.enterContext(patch.object(game.decl, "read"))
        view = base.pending(A)
        request = view["pending_decision"]
        self.payload = game.decl.declaration(view, request)
        self.declare.return_value = {"session_id": SESSION, "baseline": {
            A: {"revision": 53, "request": request["request_id"], "expected": game.digest(self.payload)}}}
        self.open.return_value = 53, view, request

    def prepare(self):
        self.read.side_effect = [(REVISIONS[v], self.start[v]) for v in (A, B)]
        self.get.side_effect = [base.metadata(self.start[v], REVISIONS[v]) for v in (A, B)]
        return game.prepare()

    def validate(self, saved, viewer, events=None):
        view = self.end[viewer]
        game.check_events(viewer, self.events[viewer] if events is None else events, saved["baseline"][viewer],
                          view["pending_decision"], game.ledger_map(view), GAME)

    def test_prepares_the_declaration_only_and_checks_both_players(self):
        saved = self.prepare()
        self.declare.assert_called_once_with()
        self.open.assert_called_once_with(SESSION, A, "submit_shooting_declaration")
        self.command.assert_called_once_with(
            SESSION, A, 53, {"submission_kind": "parameterized_payload", "payload": self.payload}, "declare-" + A)
        self.check.assert_called_once_with(self.declare.return_value)
        self.assertEqual(saved["session_id"], SESSION)
        self.assertEqual(self.read.call_args_list, [call(SESSION, v) for v in (A, B)])
        self.assertEqual(self.get.call_args_list, [call(v, f"/sessions/{SESSION}") for v in (A, B)])
        for viewer in (A, B):
            self.assertEqual(saved["baseline"][viewer]["cursor"], "cursor-" + viewer)
            self.assertEqual(saved["baseline"][viewer]["revision"], REVISIONS[viewer])
            self.validate(saved, viewer)

    def test_changed_declaration_stops_before_any_command(self):
        original = self.declare.return_value
        for item, key, value in ((original, "session_id", "other"), (original["baseline"][A], "revision", 54),
                                 (original["baseline"][A], "expected", "0" * 64),
                                 (original["baseline"][A], "request", "declare-" + B)):
            with self.subTest(key=key), patch.dict(item, {key: value}), self.assertRaises(SystemExit):
                self.prepare()
        self.command.assert_not_called()
        self.check.assert_not_called()
        self.read.assert_not_called()

    def test_bad_roll_amount_or_cost_in_either_view_rejects_preparation(self):
        for viewer, view in self.start.items():
            request = view["pending_decision"]
            source = request["payload"]["stratagem_context"]["trigger_payload"]
            action = request["options"][0]["payload"]["opportunity_submission"]["action"]
            for item, key, value in (
                (source, "roll_type", "damage"), (source, "affected_unit_instance_id", UNITS[B]),
                (source["dice_roll_state"], "current_total", 8), (source["dice_roll_state"], "current_values", [9]),
                (action, "controller_id", B), (action, "cost", [{"amount": 2, "resource": "cp"}]),
                (action, "cost", [{"amount": True, "resource": "cp"}]),
                (view["public_command_point_ledgers"][0], "command_points", True),
            ):
                with self.subTest(viewer=viewer, key=key), patch.dict(item, {key: value}), self.assertRaises(SystemExit):
                    self.prepare()

    def test_rejects_inconsistent_spend_or_unrelated_action_in_either_stream(self):
        saved = self.prepare()
        for viewer, view in self.end.items():
            record, spend_row, used = (e["payload"] for e in self.events[viewer][:3])
            ledger = game.ledger_map(view)
            for item, key, value in (
                (record["result"], "selected_option_id", base.DECLINE), (record["result"], "actor_id", B),
                (record["result"], "payload", {}), (record["request"], "request_id", "other"),
                (spend_row, "applied_amount", True), (used, "command_point_cost", True),
                (spend_row, "applied_amount", 2), (spend_row, "status", "declined"),
                (spend_row["transaction"], "source_id", "different"), (used, "affected_unit_instance_ids", [UNITS[B]]),
                (used, "command_point_cost", 0), (used, "timing_window_id", "old-window"),
                (used, "command_point_transaction_id", "other"),
                (ledger[A], "command_points", 1), (ledger[A], "transactions", ledger[A]["transactions"] * 2),
                (ledger[B], "command_points", 0),
            ):
                with self.subTest(viewer=viewer, key=key), patch.dict(item, {key: value}), self.assertRaises(SystemExit):
                    self.validate(saved, viewer)

    def test_rejects_gaps_duplicates_cross_viewer_events_and_early_resolution(self):
        saved = self.prepare()
        for viewer, events in self.events.items():
            for bad in (events[1:], events + [events[-1]], self.events[B if viewer == A else A],
                        events + [{"event_type": "command_reroll_resolved"}]):
                with self.subTest(viewer=viewer, count=len(bad)), self.assertRaises(SystemExit):
                    self.validate(saved, viewer, bad)
            for key, value in (("event_id", events[0]["event_id"]), ("sequence_number", events[0]["sequence_number"]),
                               ("sequence_number", REVISIONS[viewer] + 3)):
                with self.subTest(viewer=viewer, key=key), patch.dict(events[1], {key: value}), self.assertRaises(SystemExit):
                    self.validate(saved, viewer)

    def test_rejects_private_decision_details_in_opponent_view(self):
        saved = self.prepare()
        hidden = self.end[B]["pending_decision"]
        for key, value in (("actor_id", A), ("decision_type", "select_dice_reroll"), ("interaction", {}),
                           ("request_id", "private-id"), ("payload", {**hidden["payload"], "current_values": [3, 6]}),
                           ("options", self.end[A]["pending_decision"]["options"])):
            with self.subTest(key=key), patch.dict(hidden, {key: value}), self.assertRaises(SystemExit):
                self.validate(saved, B)
        with self.assertRaises(SystemExit):
            self.validate(saved, B, self.events[B] + self.events[A][3:])

    def test_rejects_wrong_die_or_roll_even_when_both_selection_events_match(self):
        saved = self.prepare()
        request = self.end[A]["pending_decision"]
        fields = request["payload"]
        linked = fields["command_reroll_context"]
        for item, key, value in (
            (request, "actor_id", B), (request["options"][0], "payload", {"selected_indices": [1]}),
            (request["options"][0], "payload", {"selected_indices": [False]}),
            (fields, "allowed_selections", [[False], [True]]),
            (request["options"][1], "option_id", "decline"), (fields, "allowed_selections", [[0, 1]]),
            (fields, "current_values", [5, 4]), (fields, "roll_id", "other"),
            (fields["permission"], "timing_window", "other"), (fields["permission"], "owning_player_id", B),
            (linked["stratagem_use"], "use_id", "other"), (linked["roll_state"], "rerolls", [{}]),
        ):
            with self.subTest(key=key), patch.dict(item, {key: value}), self.assertRaises(SystemExit):
                events = deepcopy(self.events[A])
                events[3]["payload"] = decision(request)
                events[4]["payload"]["reroll_request"] = decision(request)
                self.validate(saved, A, events)

    def test_verify_is_read_only_and_requires_each_players_complete_stream(self):
        saved = self.prepare()
        self.command.reset_mock()
        reads, results, deltas = [], [], {}
        for viewer, view in self.end.items():
            revision = REVISIONS[viewer] + len(self.events[viewer])
            reads.append((revision, view))
            deltas[viewer] = {"schema_version": "event-delta-v6-viewer-identities", "visibility_role": "player",
                              "session_id": SESSION, "game_id": GAME, "supplied_cursor": "cursor-" + viewer,
                              "from_revision": REVISIONS[viewer], "to_revision": revision,
                              "projection_state_hash": view["projection_state_hash"], "events": self.events[viewer],
                              "has_more": False, "resync_required": False}
            results.extend([base.metadata(view, revision), deltas[viewer]])

        def verify():
            self.get.reset_mock()
            self.get.side_effect = results
            self.read.side_effect = reads
            game.verify(saved)

        verify()
        self.assertEqual(self.get.call_args_list, [
            call(viewer, url) for viewer in (A, B)
            for url in (f"/sessions/{SESSION}", f"/sessions/{SESSION}/events?cursor=cursor-{viewer}&limit=500")])
        for viewer, delta in deltas.items():
            for key, value in (("resync_required", True), ("has_more", True), ("supplied_cursor", "other"),
                               ("to_revision", 90), ("projection_state_hash", "9" * 64)):
                with self.subTest(viewer=viewer, key=key), patch.dict(delta, {key: value}), self.assertRaises(SystemExit):
                    verify()
        self.command.assert_not_called()


if __name__ == "__main__":
    unittest.main()
