"""Synthetic completed-game controls. No host, real game or private receipt."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_complete.py"))))
A, B = check.PLAYERS
GAME = "p3rect-" + "a" * 32
SESSION = "session-" + GAME
PASS = "complete_shooting_phase"


def fixture(player, *, draw=False):
    # Deliberately separate viewer identities, history lengths and raw/capped scores.
    rev = 50 if player == A else 68
    option = dict(option_id=PASS, label="Complete shooting", payload={"skipped_unit_ids": [check.rect.UNITS[B]]})
    request = dict(actor_id=B, decision_type="select_shooting_unit", request_id="issued-" + player,
                   payload=dict(game_id=GAME, battle_round=5, phase="shooting"), options=[option])
    answer = dict(actor_id=B, decision_type=request["decision_type"], request_id=request["request_id"],
                  result_id="answer-" + player, selected_option_id=PASS, payload=deepcopy(option["payload"]))
    record = dict(record_id="record-" + player, request=deepcopy(request), result=answer)
    request.update(schema_version="decision-request-view-v6-viewer-identities", is_parameterized=False)
    before = dict(revision=rev, request=request, cursor="before-" + player)
    phase = dict(game_id=GAME, battle_round=5, completed_phase="fight", next_phase=None,
                 active_player_id=None, phase_body_status="fight_phase_complete")
    final = [dict(player_id=A, victory_points=12), dict(player_id=B, victory_points=12 if draw else 15)]
    audit = [dict(final[0], raw_victory_points=18), dict(final[1], raw_victory_points=15)]
    result = dict(game_id=GAME, result_id="scoring-" + player, battle_round=5, game_length_battle_rounds=5,
                  final_scores=final, scoring_audit=dict(player_scores=audit),
                  winner_player_ids=[A, B] if draw else [B], is_draw=draw)
    rows = [("decision_recorded", record), ("battle_phase_completed", phase), ("game_completed", deepcopy(result))]
    events = [dict(event_id=f"{player}-{i}", sequence_number=i, event_type=kind, payload=row)
              for i, (kind, row) in enumerate(rows, rev + 1)]
    message = "Game ended after configured battle rounds."
    status = dict(status_kind="terminal", stage="complete", message=message, payload=result,
                  pending_request_id=None, decision_type=None, actor_id=None)
    scope = dict(role="player", player_id=player, delay_revisions=0, may_mutate_lifecycle=False,
                 may_submit_decision=True, omniscient=False)
    meta = dict(schema_version="session-metadata-v47-contract", server_contract_version="49.3.0",
                engine_build_id=check.core.BUILD, session_id=SESSION, game_id=GAME, visibility=scope,
                last_activity_at=None, session_revision=rev + len(events), session_state="terminal",
                terminal_reason=dict(code="game_complete", message=message), lifecycle_status=status,
                projection_state_hash=("a" if player == A else "b") * 64, event_cursor="final-" + player)
    view = dict(game_id=GAME, viewer_player_id=player, player_ids=[A, B], stage="complete", battle_round=5,
                active_player_id=None, current_setup_step=None, current_battle_phase=None, pending_decision=None,
                pending_proposal=None, nested_interaction_requests=[], projection_state_hash=meta["projection_state_hash"],
                public_victory_point_ledgers=[dict(player_id=A, victory_points=18), dict(player_id=B, victory_points=15)])
    delta = dict(schema_version="event-delta-v6-viewer-identities", session_id=SESSION, game_id=GAME,
                 visibility_role="player", supplied_cursor=before["cursor"], from_revision=rev,
                 to_revision=meta["session_revision"], projection_state_hash=view["projection_state_hash"],
                 has_more=False, resync_required=False, events=events)
    return SimpleNamespace(before=before, view=view, meta=meta, result=result, delta=delta, events=events)


def snapshot(row):
    return row.meta["session_revision"], row.view


class CompletedGameTests(unittest.TestCase):
    def setUp(self):
        self.rows = {p: fixture(p) for p in (A, B)}
        self.a = self.rows[A]

    def read(self, player, path):
        if path == f"/sessions/{SESSION}":
            return self.rows[player].meta
        self.assertEqual(path, f"/sessions/{SESSION}/events?cursor=before-{player}&limit=500")
        return self.rows[player].delta

    def finish(self):
        with patch.object(check.core, "request", side_effect=self.read) as reads:
            result = check.completed(SESSION, {p: snapshot(r) for p, r in self.rows.items()},
                                     {p: r.before for p, r in self.rows.items()})
            self.assertEqual(reads.call_count, 4)
            return result

    def verify(self, saved):
        with patch.object(check.core, "request", side_effect=self.read) as reads, \
                patch.object(check.core, "projection", side_effect=[snapshot(r) for r in self.rows.values()]) as views, \
                patch.object(check.core, "command") as sent, patch.object(check.rect, "prepare") as created:
            try:
                result = check.verify(saved)
                self.assertEqual(views.call_args_list, [call(SESSION, p) for p in (A, B)])
                self.assertEqual(reads.call_args_list, [call(p, f"/sessions/{SESSION}") for p in (A, B)])
                return result
            finally:
                created.assert_not_called()
                sent.assert_not_called()

    def test_complete_game_uses_both_final_cursors_then_verifies_read_only(self):
        projections, metadata = [], []
        for number in range(1, 6):
            for player, row in self.rows.items():
                request = deepcopy(row.before["request"])
                if number < 5:
                    request["request_id"] += str(number)
                revision = row.before["revision"] - 5 + number
                projections.append((revision, dict(row.view, stage="battle", battle_round=number,
                                                   pending_decision=request, active_player_id=B,
                                                   current_battle_phase="shooting")))
                if number == 5:
                    metadata.append(dict(row.meta, session_state="active", terminal_reason=None,
                                         event_cursor=row.before["cursor"], session_revision=revision))
        projections.extend(snapshot(row) for row in self.rows.values())
        with patch.object(check.rect, "prepare", return_value=SESSION) as setup, \
                patch.object(check.rect, "check_models"), patch.object(check.core, "command") as sent, \
                patch.object(check.core, "projection", side_effect=projections), \
                patch.object(check.core, "request", side_effect=[*metadata, self.a.meta, self.a.delta,
                                                               self.rows[B].meta, self.rows[B].delta]):
            saved, summary = check.prepare()
        setup.assert_called_once_with()
        self.assertEqual(sent.call_count, 5)
        sent.assert_called_with(SESSION, B, 68, dict(submission_kind="finite_option", option_id=PASS), "issued-" + B)
        self.assertEqual(summary, (12, 15, "B wins"))
        self.assertEqual(set(saved), {"session_id", "baseline"})
        for row in saved["baseline"].values():
            self.assertEqual(set(row), {"revision", "metadata", "projection"})
        self.assertEqual(self.verify(json.loads(json.dumps(saved))), summary)

    def test_draw_uses_scoring_result_despite_unequal_raw_vp(self):
        self.rows = {p: fixture(p, draw=True) for p in (A, B)}
        saved, summary = self.finish()
        self.assertEqual(summary, (12, 12, "Draw"))
        self.assertEqual(self.verify(saved), summary)

    def test_wrong_terminal_or_player_scope(self):
        for row, field, value in (
            (self.a.meta, "session_state", "closed"), (self.a.meta, "session_revision", 54),
            (self.a.meta["terminal_reason"], "code", "session_closed"),
            (self.a.meta["visibility"], "player_id", B), (self.a.meta["visibility"], "omniscient", True),
            (self.a.meta["lifecycle_status"], "actor_id", B), (self.a.meta["lifecycle_status"], "stage", "battle"),
            (self.a.view, "viewer_player_id", B), (self.a.view, "pending_decision", self.a.before["request"]),
            (self.a.view, "pending_proposal", {}), (self.a.view, "battle_round", 5.0),
            (self.a.view, "current_battle_phase", "fight"), (self.a.view, "nested_interaction_requests", [{}]),
        ):
            with self.subTest(field=field), patch.dict(row, {field: value}), self.assertRaises(SystemExit):
                self.finish()

    def test_capping_cannot_increase_vp(self):
        self.a.result["scoring_audit"]["player_scores"][1]["raw_victory_points"] = 14
        self.a.view["public_victory_point_ledgers"][1]["victory_points"] = 14
        with self.assertRaisesRegex(SystemExit, "inconsistent score audit"):
            check.terminal(self.a.meta, self.a.view)

    def test_wrong_audit_score_or_winner(self):
        result = self.a.result
        for row, field, value in (
            (result, "winner_player_ids", [A]), (result, "is_draw", True), (result, "game_id", "other"),
            (result, "is_draw", 0), (result, "game_length_battle_rounds", 6),
            (result["final_scores"][0], "victory_points", True), (result["final_scores"][1], "player_id", A),
            (result["scoring_audit"]["player_scores"][0], "raw_victory_points", 12),
            (result["scoring_audit"]["player_scores"][0], "victory_points", 18),
        ):
            with self.subTest(field=field), patch.dict(row, {field: value}), self.assertRaises(SystemExit):
                check.terminal(self.a.meta, self.a.view)
        self.rows[B] = fixture(B, draw=True)
        with self.assertRaisesRegex(SystemExit, "disagree"):
            self.finish()

    def test_incomplete_wrong_viewer_or_reordered_event_stream(self):
        delta, events = self.a.delta, self.a.events
        for row, field, value in (
            (delta, "has_more", True), (delta, "resync_required", True), (delta, "supplied_cursor", "before-" + B),
            (delta, "from_revision", 51), (delta, "events", events[:-1]), (events[0], "sequence_number", 52),
            (events[1], "event_id", events[0]["event_id"]), (events[1], "event_type", "game_completed"),
            (events[1]["payload"], "next_phase", "command"), (events[-1]["payload"], "result_id", "scoring-" + B),
            (events[-1]["payload"], "is_draw", True), (events[-1]["payload"], "battle_round", 5.0),
            (events[0]["payload"]["result"], "selected_option_id", "other"),
            (events[0]["payload"]["request"], "request_id", "issued-" + B),
            (events[0]["payload"]["result"], "payload", {"skipped_unit_ids": []}),
        ):
            with self.subTest(field=field), patch.dict(row, {field: value}), self.assertRaises(SystemExit):
                self.finish()

    def test_verify_rejects_drift_even_with_stable_revision_and_projection_hash(self):
        saved, _ = self.finish()
        for row in (self.rows[B].meta, self.a.view):
            with patch.dict(row, {"other_field": 1}), self.assertRaisesRegex(SystemExit, "snapshot changed"):
                self.verify(saved)

    def test_malformed_receipt_rejected_before_reads(self):
        saved, _ = self.finish()
        with patch.object(check.core, "projection") as read:
            for row, field, value in ((saved, "session_id", "session-p3rect-../bad"),
                                      (saved["baseline"][A], "metadata", "bad"),
                                      (saved["baseline"][B], "revision", True)):
                with patch.dict(row, {field: value}), self.assertRaises(SystemExit):
                    check.verify(saved)
            read.assert_not_called()
