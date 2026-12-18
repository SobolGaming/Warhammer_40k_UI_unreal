"""Offline controls for the private attack die choice and both public outcomes."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).parent
game = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_die.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_reroll.py")))
A, B, GAME, SESSION = prior.A, prior.B, prior.GAME, prior.SESSION
REVISIONS = {A: prior.REVISIONS[A] + 5, B: prior.REVISIONS[B] + 3}


def resolution(viewer, face=2):
    opportunity = prior.opportunity(viewer)
    before, spend = prior.spend(opportunity)
    roll = opportunity["pending_decision"]["payload"]["stratagem_context"]["trigger_payload"]["dice_roll_state"]
    original = roll["original_result"]
    replacement = {"roll_id": "replacement-" + viewer, "values": [face], "total": face, "source": "rng"}
    replacement["spec"] = {"actor_id": A, "roll_type": "number_of_attacks_roll.reroll",
                           "expression": {"quantity": 1, "sides": 6, "modifier": 0},
                           "reason": "Reroll selected dice", "reroll_forbidden_rule_ids": []}
    entry = {"selected_indices": [1], "replacement_result": deepcopy(replacement),
             "request_id": before["pending_decision"]["request_id"] if viewer == A else "public-alias-B",
             "decision_id": "selected-" + viewer}
    roll.update(current_values=[3, face], current_total=3 + face, rerolls=[entry])
    command = {"game_id": GAME, "player_id": A, "phase": "shooting", "battle_round": 1,
               "stratagem_use": spend[2]["payload"], "updated_roll_state": deepcopy(roll)}
    counts = {"sequence_id": "attack-" + viewer, "group_id": "group-" + viewer,
              "counts": [{"pool_index": 0, "roll_id": original["roll_id"], "attacks": 3 + face + 3}]}
    rows = []
    if viewer == A:
        request = prior.decision(before["pending_decision"])
        result = {"actor_id": A, "decision_type": "select_dice_reroll", "request_id": request["request_id"],
                  "result_id": entry["decision_id"], "selected_option_id": "reroll:1", "payload": {"selected_indices": [1]}}
        rows.append(("decision_recorded", {"request": request, "result": result}))
        command.update(reroll_request=deepcopy(request), reroll_result=deepcopy(result))
    after = deepcopy(before)
    after["projection_state_hash"] = ("7" if viewer == A else "8") * 64
    after["pending_decision"] = prior.base.window(viewer, True)["pending_decision"]
    after["pending_decision"]["request_id"] = "next-" + viewer
    rows.extend([("dice_rolled", replacement), ("dice_reroll_resolved", roll), ("command_reroll_resolved", command),
                 ("ranged_attack_counts_gathered", counts), ("decision_requested", prior.decision(after["pending_decision"]))])
    return before, after, rows


def events(viewer, rows):
    return [{"event_type": kind, "payload": body, "sequence_number": REVISIONS[viewer] + i, "event_id": f"{viewer}-{i}"}
            for i, (kind, body) in enumerate(rows, 1)]


class AttackDieChecks(unittest.TestCase):
    def setUp(self):
        self.start, self.end, self.rows = {}, {}, {}
        for viewer in (A, B):
            self.start[viewer], self.end[viewer], self.rows[viewer] = resolution(viewer)
        self.command = self.enterContext(patch.object(game.core, "command"))
        self.read = self.enterContext(patch.object(game.core, "projection"))
        self.get = self.enterContext(patch.object(game.core, "request"))
        self.prepare_offer = self.enterContext(patch.object(game.offer, "prepare"))
        self.verify_offer = self.enterContext(patch.object(game.offer, "verify"))
        self.prepare_offer.return_value = {"session_id": SESSION, "baseline": {
            v: {"revision": prior.REVISIONS[v], "request": "after-" + v} for v in (A, B)}}
        self.read.side_effect = [(REVISIONS[v], self.start[v]) for v in (A, B)]
        self.get.side_effect = [prior.base.metadata(self.start[v], REVISIONS[v]) for v in (A, B)]
        self.saved = game.prepare()

    def validate(self, viewer, rows=None):
        view = self.end[viewer]
        return game.check_events(viewer, events(viewer, self.rows[viewer] if rows is None else rows),
                                 self.saved["baseline"], view["pending_decision"], game.ledger_map(view), GAME)

    def verify(self, **change_b):
        reads, responses = [], []
        for viewer in (A, B):
            view, stream = self.end[viewer], events(viewer, self.rows[viewer])
            revision = REVISIONS[viewer] + len(stream)
            delta = {"schema_version": "event-delta-v6-viewer-identities", "visibility_role": "player",
                     "session_id": SESSION, "game_id": GAME, "supplied_cursor": "cursor-" + viewer,
                     "from_revision": REVISIONS[viewer], "to_revision": revision, "events": stream,
                     "projection_state_hash": view["projection_state_hash"], "has_more": False, "resync_required": False}
            if viewer == B:
                delta.update(change_b)
            reads.append((revision, view))
            responses.extend([prior.base.metadata(view, revision), delta])
        self.read.side_effect, self.get.side_effect = reads, responses
        return game.verify(self.saved)

    def test_preparation_spends_once_and_stops_before_private_selection(self):
        self.prepare_offer.assert_called_once_with()
        self.command.assert_called_once_with(SESSION, A, prior.REVISIONS[A],
                                             {"submission_kind": "finite_option", "option_id": prior.REROLL}, "after-" + A)
        self.verify_offer.assert_called_once_with(self.prepare_offer.return_value)
        baseline = self.saved["baseline"]
        self.assertEqual(baseline[A]["values"], [3, 6])
        self.assertEqual(baseline[A]["request"], "choose-A")
        self.assertEqual(set(baseline[B]), {"revision", "cursor", "ledgers"})
        self.assertEqual({v: baseline[v]["revision"] for v in (A, B)}, REVISIONS)

    def test_verification_reads_independent_streams_and_allows_same_face(self):
        self.command.reset_mock()
        for face in (2, 6):
            for viewer in (A, B):
                _, self.end[viewer], self.rows[viewer] = resolution(viewer, face)
            self.get.reset_mock()
            self.assertEqual(self.verify(), [6, face, 3 + face, 6 + face])
            self.assertEqual(self.get.call_args_list, [
                call(v, path) for v in (A, B)
                for path in (f"/sessions/{SESSION}", f"/sessions/{SESSION}/events?cursor=cursor-{v}&limit=500")])
        self.command.assert_not_called()

    def test_b_must_not_receive_the_private_request_result_or_record(self):
        command = dict(self.rows[B])["command_reroll_resolved"]
        for key in ("reroll_request", "reroll_result"):
            with self.subTest(key=key), patch.dict(command, {key: dict(self.rows[A])["command_reroll_resolved"][key]}):
                with self.assertRaises(SystemExit):
                    self.validate(B)
        with self.assertRaises(SystemExit):
            self.validate(B, [self.rows[A][0], *self.rows[B]])

    def test_changed_selection_fails_even_when_the_two_result_copies_agree(self):
        data = dict(self.rows[A])
        result = data["decision_recorded"]["result"]
        command = data["command_reroll_resolved"]
        for key, value in (("actor_id", B), ("selected_option_id", "reroll:0"), ("payload", {"selected_indices": [0]}),
                           ("payload", {"selected_indices": [True]}), ("result_id", "other"), ("request_id", "old")):
            with self.subTest(key=key, value=value), patch.dict(result, {key: value}):
                with patch.dict(command, reroll_result=deepcopy(result)), self.assertRaises(SystemExit):
                    self.validate(A)

    def test_wrong_replacement_spec_fails_even_when_every_echo_agrees(self):
        for viewer in (A, B):
            for patch_spec in (None, {"actor_id": B}, {"roll_type": "hit_roll.reroll"},
                               {"expression": {"quantity": 1, "sides": 6, "modifier": 1}}):
                with self.subTest(viewer=viewer, patch_spec=patch_spec), self.assertRaises(SystemExit):
                    rows = deepcopy(self.rows[viewer])
                    replacement, roll, command = (row[1] for row in rows[-5:-2])
                    if patch_spec is None:
                        del replacement["spec"]
                    else:
                        replacement["spec"].update(patch_spec)
                    roll["rerolls"][0]["replacement_result"] = deepcopy(replacement)
                    command["updated_roll_state"] = deepcopy(roll)
                    self.validate(viewer, rows)

    def test_replacement_must_match_its_record_and_only_change_the_second_die(self):
        for viewer in (A, B):
            data = dict(self.rows[viewer])
            roll, new = data["dice_reroll_resolved"], data["dice_rolled"]
            entry = roll["rerolls"][0]
            for item, key, value in (
                (new, "roll_id", "other"), (new, "values", [5]), (entry, "selected_indices", [0]),
                (entry, "selected_indices", [True]), (roll, "current_values", [2, 3]), (roll, "current_total", 6),
                (roll, "rerolls", [entry, entry]), (roll, "result_override", {}), (roll["original_result"], "total", 10),
            ):
                with self.subTest(viewer=viewer, key=key), patch.dict(item, {key: value}):
                    with patch.dict(data["command_reroll_resolved"], updated_roll_state=deepcopy(roll)), self.assertRaises(SystemExit):
                        self.validate(viewer)

    def test_command_resolution_must_match_the_use_and_the_updated_roll(self):
        for viewer in (A, B):
            command = dict(self.rows[viewer])["command_reroll_resolved"]
            use = command["stratagem_use"]
            for item, key, value in ((command, "player_id", B), (command, "game_id", "other"),
                                     (command["updated_roll_state"], "current_total", 6),
                                     (use, "affected_unit_instance_ids", [prior.UNITS[B]]),
                                     (use, "stratagem_id", "other")):
                with self.subTest(viewer=viewer, key=key), patch.dict(item, {key: value}), self.assertRaises(SystemExit):
                    self.validate(viewer)
        use = dict(self.rows[A])["command_reroll_resolved"]["stratagem_use"]
        with patch.dict(use, use_id="other"), self.assertRaises(SystemExit):
            self.validate(A)

    def test_gathered_attacks_include_rapid_fire_once_on_the_original_pool(self):
        for viewer in (A, B):
            count = dict(self.rows[viewer])["ranged_attack_counts_gathered"]["counts"][0]
            for key, value in (("attacks", 5), ("attacks", 11), ("pool_index", 1), ("roll_id", "replacement-" + viewer)):
                with self.subTest(viewer=viewer, key=key, value=value), patch.dict(count, {key: value}), self.assertRaises(SystemExit):
                    self.validate(viewer)

    def test_only_recorded_gains_can_extend_the_existing_cp_history(self):
        for viewer in (A, B):
            ledger = game.ledger_map(self.end[viewer])[B]
            tx = {"player_id": B, "amount": 1, "transaction_id": "gain-" + viewer}
            rows = self.rows[viewer].copy()
            rows.insert(-1, ("command_points_gained", {"transaction": deepcopy(tx)}))
            ledger.update(command_points=2, transactions=[tx])
            self.validate(viewer, rows)
            with self.assertRaises(SystemExit):
                self.validate(viewer)
            for item, key, value in ((tx, "amount", True), (ledger, "command_points", 1),
                                     (game.ledger_map(self.end[viewer])[A], "transactions", [])):
                with self.subTest(viewer=viewer, key=key), patch.dict(item, {key: value}), self.assertRaises(SystemExit):
                    self.validate(viewer, rows)

    def test_extra_submissions_spends_and_resolutions_fail_even_with_contiguous_numbers(self):
        for viewer in (A, B):
            for kind in ("decision_recorded", "command_points_spent", "stratagem_used", "decision_requested",
                         "dice_reroll_resolved", "command_reroll_resolved", "ranged_attack_counts_gathered"):
                rows = self.rows[viewer].copy()
                rows.insert(-1, (kind, dict(self.rows[A]).get(kind, {})))
                with self.subTest(viewer=viewer, kind=kind), self.assertRaises(SystemExit):
                    self.validate(viewer, rows)

    def test_mismatched_next_decision_or_incomplete_stream_fails(self):
        for change in ({"supplied_cursor": "cursor-" + A}, {"has_more": True}, {"resync_required": True},
                       {"projection_state_hash": "0" * 64}, {"events": events(B, self.rows[B][:-1])}):
            with self.subTest(key=next(iter(change))), self.assertRaises(SystemExit):
                self.verify(**change)
        self.end[B]["pending_decision"]["request_id"] = "stale"
        with self.assertRaises(SystemExit):
            self.verify()

    def test_individually_valid_but_different_public_results_fail(self):
        _, self.end[B], self.rows[B] = resolution(B, face=5)
        self.assertNotEqual(self.validate(A), self.validate(B))
        with self.assertRaises(SystemExit):
            self.verify()


if __name__ == "__main__":
    unittest.main()
