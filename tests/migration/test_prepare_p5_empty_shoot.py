"""Synthetic Order 95 controls. No host, commands or private receipts."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_empty_shoot.py"))))
multi = SimpleNamespace(**runpy.run_path(str(check.helpers / "test_prepare_p5_multi.py")))
prior, A, B, GAME, UNITS, MODELS = multi.prior, multi.A, multi.B, multi.GAME, multi.UNITS, multi.MODELS
SESSION = prior.SESSION


def fixture(player):
    before = multi.pending(player)
    before["model_display_by_id"] = {
        model: dict(model_instance_id=model, unit_instance_id=UNITS[owner], visible_status="visible",
                    starting_wounds=24, wounds_remaining=24) for owner, model in MODELS.items()}
    view = prior.shooting(player)
    view.update(current_battle_phase="movement", active_player_id=B, player_ids=[A, B],
                model_display_by_id=deepcopy(before["model_display_by_id"]), projection_state_hash="3" * 64)
    request = view["pending_decision"]
    unit = dict(unit_instance_id=UNITS[B], model_instance_ids=[MODELS[B]], unit_location="battlefield",
                component_unit_instance_ids=[UNITS[B]])
    request.update(request_id="move-" + player, decision_type="select_movement_unit", actor_id=B,
                   payload=dict(game_id=GAME, battle_round=1, phase="movement", active_player_id=B,
                                source_rule_id="gw-11e-core-rules:movement-phase:move-units-step"),
                   options=[dict(option_id=UNITS[B], payload=unit)])
    previous, _, _ = multi.history(player)
    record, accepted = [e["payload"] for e in previous[:2]]
    record["record_id"] = "record-" + player
    record["result"]["payload"]["declarations"] = []
    accepted.update(attack_pools=[], weapons_without_attacks=[], ranged_attack_history_record=None,
                    one_shot_weapon_use_records=[], ineligible_unit_instance_ids=[])
    sequence = dict(sequence_id="sequence-" + player, attacking_unit_instance_id=UNITS[A])
    attacked = dict(prior.CONTEXT, **sequence, attack_phase="shooting", model_instance_ids=[])
    completed = dict(sequence, attacker_player_id=A)
    done = dict(prior.CONTEXT, phase_body_status="shooting_phase_complete", skipped_unit_ids=[])
    records = [("decision_recorded", record), ("shooting_declaration_accepted", accepted),
               ("attack_sequence_models_attacked", attacked), ("attack_sequence_completed", completed),
               ("shooting_phase_completed", done)]
    for phase, following, actor in (("shooting", "charge", A), ("charge", "fight", A),
                                    ("fight", "command", B), ("command", "movement", B)):
        if phase == "command":
            records.extend((kind, {}) for kind in ("command_phase_start_synchronous_hooks_completed",
                           "command_phase_start_effect_pass_completed", "command_phase_start_boundary_completed",
                           "command_points_gained", "command_points_gained",
                           "command_step_started", "command_phase_scoring_hooks_resolved",
                           "battle_shock_step_snapshot_created", "battle_shock_step_completed"))
        records.append(("battle_phase_completed", dict(game_id=GAME, completed_phase=phase, next_phase=following,
                        battle_round=1, active_player_id=actor, phase_body_status=phase + "_phase_complete")))
    records.append(("movement_phase_entered", dict(game_id=GAME, battle_round=1, phase="movement", active_player_id=B)))
    records.append(("decision_requested", multi.decision(request)))
    original = prior.REVISIONS[player]
    events = [dict(event_id=f"{player}-{i}", sequence_number=i, event_type=kind, payload=row)
              for i, (kind, row) in enumerate(records, original + 1)]
    revision = original + len(events)
    status = dict(stage="battle", status_kind="waiting_for_decision", actor_id=B,
                  pending_request_id=request["request_id"], decision_type=request["decision_type"])
    meta = prior.metadata(view, revision)
    meta["visibility"].update(may_mutate_lifecycle=False, may_submit_decision=True, omniscient=False, delay_revisions=0)
    meta.update(lifecycle_status=status, terminal_reason=None, last_activity_at=None, event_cursor="end-" + player)
    delta = dict(schema_version="event-delta-v6-viewer-identities", visibility_role="player", session_id=SESSION,
                 game_id=GAME, supplied_cursor="cursor-" + player, from_revision=original, to_revision=revision,
                 projection_state_hash=view["projection_state_hash"], has_more=False, resync_required=False, events=events)
    return SimpleNamespace(before=before, view=view, meta=meta, events=events, delta=delta, request=request,
                           record=record, accepted=accepted, attacked=attacked, completed=completed, done=done)


class EmptyShootingChecks(unittest.TestCase):
    def setUp(self):
        self.a, self.b = fixture(A), fixture(B)
        self.command = self.enterContext(patch.object(check.core, "command"))
        self.read = self.enterContext(patch.object(check.core, "projection"))
        self.get = self.enterContext(patch.object(check.core, "request"))
        self.setup = self.enterContext(patch.object(check.rect, "prepare", return_value=SESSION))
        views = [(prior.REVISIONS[A], self.a.before), (prior.REVISIONS[B], self.b.before)]
        self.read.side_effect = [(44, prior.shooting(A)), (47, prior.window(A, False)), (50, prior.normal()), *views]
        self.get.side_effect = [prior.metadata(view, rev) for rev, view in views]
        self.saved = json.loads(json.dumps(check.prepare()))
        self.setup.assert_called_once_with(prefix="p5decl-", equipment=check.multi.add_ichor)
        self.assertEqual(self.command.call_args_list, [
            call(SESSION, A, rev, dict(submission_kind="finite_option", option_id=option), key)
            for rev, option, key in ((44, UNITS[A], "shooter-" + A), (47, prior.DECLINE, "before-" + A),
                                     (50, "normal", "normal"))])
        for mock in (self.command, self.get, self.read, self.setup):
            mock.reset_mock()

    def verify(self):
        self.read.side_effect = [(f.meta["session_revision"], f.view) for f in (self.a, self.b)]
        self.get.side_effect = [self.a.meta, self.a.delta, self.b.meta, self.b.delta]
        try:
            check.verify(self.saved)
        finally:
            self.command.assert_not_called()
            self.setup.assert_not_called()

    def reject(self, *cases):
        for row, field, value in cases:
            with self.subTest(field=field), patch.dict(row, {field: value}), self.assertRaises(SystemExit):
                self.verify()

    def test_two_eligible_copies_and_no_declaration_post_then_only_scoped_reads(self):
        self.verify()
        self.assertEqual(self.read.call_args_list, [call(SESSION, p) for p in (A, B)])
        self.assertEqual(self.get.call_args_list, [call(p, path) for p in (A, B) for path in (
            f"/sessions/{SESSION}", f"/sessions/{SESSION}/events?cursor=cursor-{p}&limit=500")])
        for f in (self.a, self.b):
            answer = check.declaration(f.before, f.before["pending_decision"])
            self.assertEqual(answer, f.record["result"]["payload"])
            self.assertEqual(answer["declarations"], [])

    def test_missing_copy_wrong_target_or_already_damaged_vehicle_rejected(self):
        view = self.b.before
        p, request = view["pending_proposal"], view["pending_decision"]
        for row, key, bad in ((p, "available_weapons", p["available_weapons"][:1]),
                              (p, "selected_shooting_type", "snap"), (p, "actor_id", B),
                              (p["target_candidates"][0], "is_legal", False),
                              (p["target_candidates"][1], "target_unit_instance_id", UNITS[A]),
                              (view["model_display_by_id"][MODELS[A]], "wounds_remaining", 23)):
            with self.subTest(key=key), patch.dict(row, {key: bad}), \
                    patch.dict(request["payload"], proposal_request=deepcopy(p)), self.assertRaises(SystemExit):
                check.declaration(view, request)

    def test_original_request_and_exact_empty_submission(self):
        f = self.a
        result = f.record["result"]
        answer = result["payload"]
        self.reject((f.record["request"], "actor_id", B), (result, "actor_id", B), (result, "request_id", "old"),
                    (result, "selected_option_id", "other"), (answer, "source_decision_result_id", "stale"),
                    (answer, "visibility_cache_key", "other"), (answer, "declarations", None),
                    (answer, "declarations", [dict(target_unit_instance_id=None)]), (answer, "firing_deck_selection", {}))

    def test_no_expenditure_targetless_selection_pool_participant_or_skip(self):
        f = self.b
        self.reject((f.accepted, "result_id", "old"), (f.accepted, "unit_instance_id", UNITS[B]),
                    (f.accepted, "weapons_without_attacks", None), (f.accepted, "weapons_without_attacks", [{}]),
                    (f.accepted, "attack_pools", [dict(attacks=0)]), (f.accepted, "one_shot_weapon_use_records", [{}]),
                    (f.accepted, "ranged_attack_history_record", {}), (f.attacked, "model_instance_ids", [MODELS[A]]),
                    (f.completed, "sequence_id", "other"), (f.completed, "attacker_player_id", B),
                    (f.done, "skipped_unit_ids", [UNITS[A]]))
        with patch.dict(f.accepted), self.assertRaises(SystemExit):
            del f.accepted["weapons_without_attacks"]
            self.verify()

    def test_no_roll_attack_extra_decision_or_automatic_no_target_completion(self):
        for player, f in ((A, self.a), (B, self.b)):
            for kind in ("dice_rolled", "attack_sequence_step", "attack_sequence_auto_selection_recorded",
                         "shooting_without_attacks_completed", "decision_recorded", "decision_requested",
                         "attack_sequence_model_completion_state_recorded", "model_destroyed"):
                extra = dict(event_id="extra", event_type=kind, payload={})
                with self.subTest(kind=kind), self.assertRaises(SystemExit):
                    check.check_events([*f.events[:-2], extra, *f.events[-2:]], self.saved["baseline"][player], f.view)

    def test_viewer_histories_cannot_be_swapped_truncated_or_reordered(self):
        f = self.b
        self.reject((self.saved["baseline"], B, self.saved["baseline"][A]), (f.delta, "supplied_cursor", "cursor-" + A),
                    (f.meta["visibility"], "player_id", A), (f.delta, "has_more", True),
                    (f.delta, "events", f.events[:-1]), (f.events[1], "sequence_number", 0),
                    (f.events[2], "event_id", f.events[0]["event_id"]), (f.events[5]["payload"], "next_phase", "fight"),
                    (f.events[-2]["payload"], "active_player_id", A), (f.events[-1]["payload"], "request_id", "other"))

    def test_unchanged_vehicles_and_only_bs_first_movement_choice(self):
        for f in (self.a, self.b):
            for model in MODELS.values():
                display = f.view["model_display_by_id"][model]
                row = f.view["battlefield_view"]["authoritative"]["models_by_id"][model]
                self.reject((display, "wounds_remaining", 23), (display, "starting_wounds", 24.0),
                            (row["pose"]["position"], "x_inches", 3), (row, "state", "destroyed"))
            self.reject((f.view, "active_player_id", A), (f.view, "current_battle_phase", "shooting"),
                        (f.meta["lifecycle_status"], "pending_request_id", "other"), (f.request, "is_parameterized", True))
            with patch.dict(f.request["options"][0], option_id=UNITS[A]), \
                    patch.dict(f.events[-1], payload=multi.decision(f.request)), self.assertRaises(SystemExit):
                self.verify()

    def test_invalid_receipt_stops_before_any_read(self):
        self.reject((self.saved, "session_id", "other"), (self.saved["baseline"][A], "revision", True),
                    (self.saved["baseline"][B], "cursor", ""), (self.saved["baseline"][A], "expected", "not-a-hash"))
        self.read.assert_not_called()
        self.get.assert_not_called()


if __name__ == "__main__":
    unittest.main()
