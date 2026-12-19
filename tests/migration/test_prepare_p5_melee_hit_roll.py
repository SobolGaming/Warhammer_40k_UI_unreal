"""Synthetic controls for declining the first hit re-roll. The first two dice can have the same face."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_melee_hit_roll.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_melee_declaration.py")))
A, B, GAME, SESSION = prior.A, prior.B, prior.GAME, prior.SESSION
DECLINE = "decline_stratagem_window"


def second_offer(value):
    if isinstance(value, dict):
        return {k: second_offer(v) for k, v in value.items()}
    if isinstance(value, list):
        return [second_offer(v) for v in value]
    aliases = {"event-8": "event-9", "die-1": "die-2", "window": "second-window"}
    return aliases.get(value, value)


def history(*, critical=False):
    earlier, _, first = prior.history()
    face = 6 if critical else 1
    if critical:
        first.update(prior.offer(dict(earlier[8]["payload"], total=face, values=[face])))
    issued = check.roll.decision_fields(first)
    decline, = (o for o in issued["options"] if o["option_id"] == DECLINE)
    result = dict(request_id="reroll", actor_id=B, decision_type="use_stratagem", result_id="passed",
                  selected_option_id=DECLINE, payload=deepcopy(decline["payload"]))
    record = dict(record_id="record", request=issued, result=result)
    declined = dict(prior.TURN, active_player_id=B, player_id=B, trigger_kind="after_dice_roll", timing_window_id="window",
                    request_id="reroll", result_id="passed", decision_type="use_stratagem")
    state = issued["payload"]["stratagem_context"]["trigger_payload"]["dice_roll_state"]
    detail = dict(roll_state=deepcopy(state), weapon_profile_id="profile:strike", is_psychic_attack=False,
                  selected_weapon_ability_ids=[], unmodified_roll=face, skipped=False, successful=critical, critical=critical)
    hit = dict(step="hit", attack_context_id="seq:pool-001:attack-001", attack_index=0, sequence_id="seq",
               pool_index=0, payload=detail)
    second = earlier[9]
    asked = second_offer(prior.offer(second["payload"]))
    asked["request_id"] = "next"
    rows = [("decision_recorded", record), ("stratagem_window_declined", declined), ("attack_sequence_step", hit)]
    if critical:
        rows.append(("attack_sequence_step", dict(deepcopy(hit), step="critical_hit")))
    rows.append(("decision_requested", asked))
    events = [dict(event_id=f"after-{i}", event_type=kind, sequence_number=i, payload=value)
              for i, (kind, value) in enumerate(rows, 46)]
    original = dict(request="reroll", revision=45, decision=check.digest(issued), face=face, cost=1,
                    strike=check.digest(["seq", "profile:strike"]),
                    second=check.digest([second["event_id"], second["payload"]]))
    return events, original, dict(deepcopy(asked), interaction=first["interaction"], is_parameterized=False)


class MeleeHitTests(unittest.TestCase):
    def setUp(self):
        self.events, self.original, self.request = history()
        self.record, self.declined, self.hit, self.asked = (e["payload"] for e in self.events)

    def reject(self, *changes, pending=False):
        for obj, key, value in changes:
            with self.subTest(field=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                request = {**self.request, **self.asked} if pending else self.request
                check.check_events(self.events, GAME, self.original, request)

    def test_equal_faces_with_distinct_events_and_rolls(self):
        self.assertEqual(check.check_events(self.events, GAME, self.original, self.request), 1)

    def test_critical_step_requires_matching_first_hit(self):
        events, original, request = history(critical=True)
        self.assertEqual(check.check_events(events, GAME, original, request), 1)
        for row, field, value in ((events[3]["payload"], "step", "wound"),
                                  (events[3]["payload"], "attack_index", 1),
                                  (events[2]["payload"]["payload"], "critical", False)):
            with self.subTest(field=field), patch.dict(row, {field: value}), self.assertRaises(SystemExit):
                check.check_events(events, GAME, original, request)

    def test_complete_history_only(self):
        self.reject((self.original, "request", "stale"), (self.original, "decision", "stale"),
                    (self.original, "revision", 44), (self.events[0], "event_id", "after-47"),
                    (self.events[1], "event_type", "command_points_spent"), (self.events[2], "sequence_number", True))
        for events in (self.events[:-1], self.events + [dict(self.events[0], event_id="extra", sequence_number=50)]):
            with self.assertRaises(SystemExit):
                check.check_events(events, GAME, self.original, self.request)

    def test_decline_is_bound_to_issued_opportunity(self):
        result = self.record["result"]
        submission = result["payload"]["opportunity_submission"]
        self.reject((result, "actor_id", A), (result, "selected_option_id", prior.REROLL), (result, "request_id", "stale"),
                    (result["payload"], "submission_kind", "use_stratagem"), (submission, "revision", True),
                    (submission["action"]["payload"], "pass", 1), (self.declined, "player_id", A),
                    (self.declined, "timing_window_id", "second-window"), (self.declined, "result_id", "wrong"))

    def test_strike_and_original_roll_identity(self):
        detail = self.hit["payload"]
        self.reject((self.original, "strike", "wrong"), (self.hit, "attack_index", False), (self.hit, "pool_index", 1),
                    (self.hit, "step", "wound"), (self.hit, "attack_context_id", "seq:pool-001:attack-002"),
                    (detail, "unmodified_roll", True), (detail, "weapon_profile_id", "profile:sweep"),
                    (detail["roll_state"]["original_result"], "roll_id", "die-2"), (detail, "successful", 0),
                    (detail, "critical", True), (detail, "skipped", True))

    def test_second_offer_must_use_the_original_second_roll(self):
        ctx = self.asked["payload"]["stratagem_context"]
        timing = self.asked["payload"]["opportunity_window"]["timing_window"]
        trigger = ctx["trigger_payload"]
        constraints = self.request["interaction"]["constraints"]
        self.reject((self.original, "second", "other"), (self.request, "is_parameterized", 0),
                    (self.request, "request_id", "stale"), (constraints, "candidate_option_ids", []))
        self.reject((self.asked, "actor_id", A), (self.asked, "request_id", "reroll"),
                    (ctx, "timing_window_id", "window"), (timing, "trigger_event_id", "event-8"),
                    (trigger, "roll_id", "die-1"), (trigger["dice_roll_state"], "current_values", [True]),
                    (trigger["dice_roll_state"]["original_result"], "roll_id", "die-3"), pending=True)

    def test_second_offer_cost_and_action(self):
        use = self.asked["options"][0]["payload"]
        self.reject((use["target_binding"], "target_player_id", A),
                    (use["catalog_record"]["definition"], "command_point_cost", True),
                    (use["opportunity_submission"]["action"], "controller_id", A),
                    (self.asked["options"][1]["payload"], "submission_kind", "use_stratagem"), pending=True)

    def test_all_copies_agree_but_the_next_die_is_different(self):
        # Alter the die everywhere in the new offer, including the action and its submission.
        earlier, _, _ = prior.history()
        wrong = dict(earlier[9]["payload"], values=[5], total=5)
        offered = second_offer(prior.offer(wrong))
        offered["request_id"] = "next"
        self.events[-1]["payload"] = offered
        request = {**self.request, **offered}
        with self.assertRaises(SystemExit):
            check.check_events(self.events, GAME, self.original, request)

    def setup_offer(self, events, original):
        record = events[0]["payload"]
        request = dict(record["request"], is_parameterized=True, schema_version="decision-request-view-v6-viewer-identities")
        ledgers = {p: dict(player_id=p, command_points=2, transactions=[]) for p in (A, B)}
        view = dict(game_id=GAME, viewer_player_id=B, active_player_id=B, battle_round=1, stage="battle",
                    current_battle_phase="fight", current_setup_step=None, pending_decision=request,
                    pending_proposal=deepcopy(request["payload"]["proposal_request"]),
                    battlefield_view=dict(authoritative=dict(models_by_id=prior.models)),
                    public_command_point_ledgers=list(ledgers.values()))
        board = dict(rows=check.digest(prior.models), ledgers=check.digest(ledgers))
        before = {p: dict(original, **board, summary={"viewer": p}) for p in (A, B)}
        return dict(session_id=SESSION, baseline=before), board, view

    def test_prepare_submits_strike_once_and_retains_each_summary_and_second_die(self):
        events, original, offer = prior.history()
        saved, board, view = self.setup_offer(events, original)
        before, record = saved["baseline"], events[0]["payload"]
        reads = [(dict(board, cursor=p, revision=45), dict(game_id=GAME), offer) for p in (A, B)]
        with patch.object(check.melee, "prepare", return_value=saved), \
                patch.object(check.melee, "verify", return_value=B) as verify, \
                patch.object(check.core, "projection", return_value=(29, view)), \
                patch.object(check.core, "command") as command, \
                patch.object(check.melee, "snapshot", side_effect=reads), \
                patch.object(check.pile.multi, "viewer_events", return_value=events):
            for obj, key, value in ((view, "viewer_player_id", A), (view["pending_proposal"], "request_id", "stale"),
                                    (before[B], "revision", 28), (before[B], "expected", "wrong")):
                with self.subTest(field=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                    check.prepare()
            command.assert_not_called()
            capture = {}
            result = check.prepare(capture=capture)
            verify.assert_called_once_with(saved)
            command.assert_called_once_with(SESSION, B, 29, dict(submission_kind="parameterized_payload",
                                            payload=record["result"]["payload"]), original["request"])
            for viewer in (A, B):
                row = result["baseline"][viewer]
                self.assertEqual(capture[viewer], (offer, events[8:15]))
                self.assertEqual(row["summary"], before[viewer]["summary"])
                self.assertIs(row["defender_offered"], False)
                self.assertEqual(row["cursor"], viewer)
                self.assertEqual((row["face"], row["cost"]), (1, 1))
                self.assertEqual(row["second"], check.digest([events[9]["event_id"], events[9]["payload"]]))

    def test_defender_decline_uses_player_a_revision_before_the_first_hit(self):
        initial, original, defend = prior.defender_history()
        events, _, offer = prior.history()
        saved, board, view = self.setup_offer(initial, original)
        saved["baseline"][A]["revision"] = 70
        issued = check.roll.decision_fields(defend)
        result = dict(request_id="defend", result_id="declined", actor_id=A, decision_type="use_stratagem",
                      selected_option_id=DECLINE, payload=dict(submission_kind=DECLINE))
        events[0]["payload"] = dict(record_id="defensive", request=issued, result=result)
        events[1].update(event_type="stratagem_window_declined", payload=dict(
            prior.TURN, active_player_id=B, player_id=A, trigger_kind="after_unit_selected_as_target",
            timing_window_id="react", request_id="defend", result_id="declined", decision_type="use_stratagem"))
        reads = [(dict(board, cursor=p, revision=rev, request="defend", decision=check.digest(issued)),
                  dict(game_id=GAME), defend) for p, rev in ((A, 74), (B, 33))]

        def history_from(session, viewer, before, row, projection):
            source = events if before["request"] == "defend" else initial
            return [dict(e, sequence_number=i) for i, e in enumerate(source, before["revision"] + 1)]

        with patch.object(check.melee, "prepare", return_value=saved), \
                patch.object(check.melee, "verify", return_value=A), \
                patch.object(check.core, "projection", return_value=(29, view)), \
                patch.object(check.core, "command") as command, \
                patch.object(check.melee, "snapshot", side_effect=reads), \
                patch.object(check.pile, "snapshot", side_effect=[(dict(board), dict(game_id=GAME), offer) for _ in reads]), \
                patch.object(check.pile.multi, "viewer_events", side_effect=history_from):
            prepared = check.prepare()
        self.assertIs(prepared["baseline"][B]["defender_offered"], True)
        self.assertEqual(command.call_count, 2)
        choice = dict(submission_kind="finite_option", option_id=DECLINE)
        self.assertEqual(command.call_args, call(SESSION, A, 74, choice, "defend"))
        self.assertEqual(prepared["baseline"][B]["second"], self.original["second"])

    def test_both_viewer_cursors_and_no_board_or_cp_change(self):
        row = dict(rows="a" * 64, ledgers="b" * 64)
        before = {p: dict(self.original, **row, cursor=p, revision=rev) for p, rev in ((A, 90), (B, 45))}
        saved = dict(session_id=SESSION, baseline=before)
        view = dict(game_id=GAME)

        def events(session, viewer, original, snapshot, projection):
            return [dict(e, sequence_number=i) for i, e in enumerate(self.events, original["revision"] + 1)]

        with patch.object(check.pile, "snapshot", return_value=(row, view, self.request)), \
                patch.object(check.pile.multi, "viewer_events", side_effect=events) as read, \
                patch.object(check.core, "command") as command:
            self.assertEqual(check.verify(saved), 1)
            self.assertEqual(read.call_args_list, [call(SESSION, p, before[p], row, view) for p in (A, B)])
            for p in (A, B):
                for k, value in (("rows", "f" * 64), ("ledgers", "f" * 64), ("face", True), ("cost", True)):
                    with self.subTest(viewer=p, field=k), patch.dict(before[p], {k: value}), self.assertRaises(SystemExit):
                        check.verify(saved)
            command.assert_not_called()


if __name__ == "__main__":
    unittest.main()
