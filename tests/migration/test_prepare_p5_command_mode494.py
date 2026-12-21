"""Synthetic Fulgrim choices and two viewer histories. No Core install or host required."""

import importlib.util
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch


def load(name):
    spec = importlib.util.spec_from_file_location(name, Path(__file__).with_name(name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


mode = load("prepare_p5_command_mode494")
prior = load("test_prepare_p5_punishment494")
A, B = mode.PLAYERS
GAME = prior.GAME = "p5commandmode494-" + "a" * 32
SESSION = prior.SESSION = "session-" + GAME
SCOPE = prior.SCOPE = dict(game_id=GAME, battle_round=1, phase="command", active_player_id=A)
HOOK = "catalog-ir:command-phase-ability-mode"
EVENTS = ["decision_recorded", "catalog_command_phase_ability_mode_selected",
          "command_phase_start_finite_provider_result_applied", "timing_window_resolved",
          "command_phase_start_synchronous_hooks_completed", "command_phase_start_effect_pass_completed",
          "command_phase_start_boundary_completed", "command_points_gained", "command_points_gained",
          "command_step_started", "command_phase_scoring_hooks_resolved", "decision_requested",
          "command_phase_stratagem_requested"]


def endpoint(viewer):
    context = dict(SCOPE, player_id=A, timing_window_id="stratagem-window-" + viewer, trigger_kind="during_phase")
    profile = "phase17s:stratagem:emperors-children:coterie-of-the-conceited:000010015003"
    participant = (f"stratagem:command-stratagems:{GAME}:1:player-a:player-a:gw-11e-phase17s-faction-stratagem-"
                   f"activation-2026-27:{profile}:phase:command")
    payload = dict(stratagem_context=context, timing_participant_id=participant)
    rule = dict(name="UNSHAKEABLE OPPONENTS", stratagem_id="000010015003", command_point_cost=1,
                handler_id="generic:rule-ir", effect_payload=dict(activation_profile_id=profile),
                timing=dict(trigger_kind="during_phase", phase="command", timing_window_id=None),
                target_spec=dict(target_kind="friendly_unit", enumerable=True))
    record = dict(availability_kind="detachment", detachment_id="coterie-of-the-conceited", disabled=False,
                  record_id="rule-" + viewer, definition=rule)
    target = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id="court-a:fulgrim")
    use = dict(submission_kind="use_stratagem", context=deepcopy(context), catalog_record=record,
               target_binding=target, effect_selection=None)
    options = [dict(option_id="decline_stratagem_window", label="Decline Stratagem Window",
                    payload=dict(submission_kind="decline_stratagem_window")),
               dict(option_id="use-stratagem:000010015003:target:court-a:fulgrim", label=rule["name"], payload=use)]
    asked = dict(request_id="stratagem-" + viewer, actor_id=A, decision_type="use_stratagem", options=options,
                 payload=dict(payload, finite=True))
    notice = dict(SCOPE, **deepcopy(payload), player_id=A, request_id=asked["request_id"])
    return asked, notice


def gain(player):
    source = dict(player_id=player, battle_round=1, source_kind="command_phase_start",
                  source_id="gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-a")
    tx = dict(source, transaction_id="gain-" + player, amount=1, cap_exempt=True)
    return dict(source, transaction=tx, requested_amount=1, applied_amount=1, status="applied", capped_reason=None)


def scenario(viewer, revision):
    earlier = prior.scenario(viewer, revision)
    issued, notice = [deepcopy(e["payload"]) for e in earlier.events[-2:]]
    option = issued["options"][1]
    choice = deepcopy(option["payload"])
    result = dict(actor_id=B, request_id=issued["request_id"], decision_type=issued["decision_type"],
                  result_id="result-mode-" + viewer, selected_option_id=option["option_id"], payload=choice)
    record = dict(record_id="record-mode-" + viewer, request=issued, result=result)
    source = {k: choice[k] for k in ("catalog_record_id", "source_rule_id", "source_unit_instance_id",
                                     "source_model_instance_id", "source_rules_unit_instance_id",
                                     "selected_mode_source_rule_id", "selected_mode_name")}
    grant = dict(source, source_rule_ir_hash=choice["source_rule_ir_hash"], effect_kind="fights_first",
                 mode_semantic="fights_first", hit_roll_delta=None, aura_range_inches=None,
                 selected_mode_clause_id="phase17k:emperors-children:fulgrim:datasheet:000004077:8:clause:001")
    effect = dict(effect_id="opaque-effect", effect_payload=grant, owner_player_id=B,
                  source_rule_id=choice["selected_mode_source_rule_id"], target_unit_instance_ids=["court-b:fulgrim"],
                  started_battle_round=1, started_phase="command",
                  expiration=dict(expiration_kind="start_phase", player_id=A, battle_round=2, phase="command"))
    selected = dict(SCOPE, **source, hook_id=HOOK, player_id=B, request_id=issued["request_id"],
                    result_id=result["result_id"], selected_option_id=option["option_id"],
                    selected_mode_semantic="fights_first", persisting_effect=effect)
    event = "mode-event-" + viewer + "-"
    disposition = dict(provider_hook_id=HOOK, provider_source_id=HOOK, state_changed=True,
                       emitted_event_ids=[event + "1"], emitted_events_hash="2" * 64)
    applied = dict(notice, result_id=result["result_id"], result_payload_hash="3" * 64,
                   provider_dispositions=[disposition])
    common = dict(SCOPE, provider_registry_fingerprint=notice["provider_registry_fingerprint"],
                  provider_dispositions=[])
    inventory = [dict(hook_id=HOOK, source_id=HOOK, has_result_handler=True),
                 dict(hook_id="catalog-ir:poisoned-command-mortal-wounds")]
    sync = dict(common, provider_binding_inventory=inventory)
    gains = [gain(A), gain(B)]
    step = dict(SCOPE, command_point_gains=deepcopy(gains))
    scoring = dict(SCOPE, timing="command_step_after_cp_before_battle_shock")
    asked, next_notice = endpoint(viewer)
    entries = [record, selected, applied, prior.window(viewer, "command"), sync, dict(common, effect_pass_index=1),
               deepcopy(sync), *gains, step, scoring, asked, next_notice]
    events = [dict(event_type=k, event_id=event + str(i), sequence_number=earlier.end.revision + i + 1, payload=entry)
              for i, (k, entry) in enumerate(zip(EVENTS, entries, strict=True))]
    selections = earlier.end.view["primary_mission_progress_state"]["condemned_selections"]
    end = prior.frame(viewer, earlier.end.revision + len(events), asked, selections)
    for ledger, added in zip(end.view["public_command_point_ledgers"], gains, strict=True):
        ledger["command_points"] = 2
        ledger["transactions"].append(deepcopy(added["transaction"]))
    return SimpleNamespace(earlier=earlier, events=events, end=end)


class CommandModeTests(unittest.TestCase):
    def setUp(self):
        self.games = {A: scenario(A, 42), B: scenario(B, 39)}
        self.env = {mode.ENV: SESSION}
        for module in (mode, mode.punishment):
            self.enterContext(patch.object(module, "os", SimpleNamespace(environ=self.env)))
        self.enterContext(patch.object(mode.pledge, "check_board", side_effect=lambda view: view["board"]))
        self.read = self.enterContext(patch.object(mode.co, "read"))
        self.read.side_effect = lambda s, v: self.games[v].earlier.start
        self.events = self.enterContext(patch.object(mode.ow.multi, "viewer_events"))
        self.command = self.enterContext(patch.object(mode.ow, "command"))
        self.original = dict(session_id=SESSION, version="49.4.0", build=mode.ow.BUILD, baseline={})
        for v in (A, B):
            row = mode.punishment.snapshot(SESSION, v, mode.punishment.CHOICE).row
            self.original["baseline"][v] = dict(row, window=mode.digest(prior.window(v, None)))
        self.prepare = self.enterContext(patch.object(mode.punishment, "prepare", return_value=deepcopy(self.original)))
        self.read.reset_mock()
        self.read.side_effect = lambda s, v: self.games[v].earlier.end
        self.events.side_effect = lambda s, v, *args: self.games[v].earlier.events

    def prepared(self):
        saved = mode.prepare()
        self.read.reset_mock()
        self.events.reset_mock()
        self.command.reset_mock()
        self.command.side_effect = AssertionError("unexpected submission")
        self.read.side_effect = lambda s, v: self.games[v].end
        self.events.side_effect = lambda s, v, *args: self.games[v].events
        return saved

    def test_only_a_selects_the_issued_punishment_option(self):
        saved = mode.prepare()
        answer = dict(submission_kind="finite_option", option_id=prior.OPTION)
        self.command.assert_called_once_with(SESSION, A, 42, answer, "mission-" + A, prefix="p5commandmode494-")
        self.assertEqual(self.read.call_args_list, [call(SESSION, v) for v in (A, B)])
        for viewer, game in self.games.items():
            row = saved["baseline"][viewer]
            self.assertEqual(row["request"], "ability-" + viewer)
            self.assertEqual(row["option"], game.earlier.end.request["options"][1]["option_id"])

    def test_verify_both_histories_without_answering_a(self):
        saved = self.prepared()
        mode.verify(saved)
        self.assertEqual(self.read.call_args_list, [call(SESSION, v) for v in (A, B)])
        self.assertEqual(self.events.call_args_list, [
            call(SESSION, v, saved["baseline"][v], g.end.row, g.end.view) for v, g in self.games.items()])
        self.command.assert_not_called()

    def test_wrong_session_or_punishment_receipt_never_writes(self):
        for key, bad in (("session_id", "session-p5punishment494-" + "a" * 32), ("version", "49.3.0")):
            with self.subTest(key=key), patch.dict(self.prepare.return_value, {key: bad}):
                self.assertRaises(SystemExit, mode.prepare)
        with patch.dict(self.prepare.return_value["baseline"][A], option="wrong"), self.assertRaises(SystemExit):
            mode.prepare()
        self.command.assert_not_called()
        self.read.assert_not_called()

    def test_reject_changed_prior_history_or_misbound_ability(self):
        game = self.games[B].earlier
        _, resolved, _, opened, asked, notice = [e["payload"] for e in game.events]
        req = game.end.request
        for obj, key, bad in (
            (resolved, "selected_option_id", "wrong"), (resolved["condemned_selection"], "owner_player_id", B),
            (opened["timing_window"], "phase", "fight"), (game.end.view, "board", "f" * 64),
            (notice, "provider_source_id", "other"), (req["interaction"]["constraints"], "candidate_option_ids", []),
        ):
            self.prepare.return_value = deepcopy(self.original)
            with self.subTest(field=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                mode.prepare()
        for path, key, bad in (
            (("payload",), "actor_may_be_non_active", False), (("payload",), "source_unit_instance_id", prior.FRIEND),
            (("options", 1), "label", "Other"), (("options", 1, "payload"), "selected_mode_semantic", "other"),
            (("options", 2, "payload"), "selected_mode_source_rule_id", mode.SPEED_RULE),
        ):
            self.prepare.return_value = deepcopy(self.original)
            left, right = req, asked
            for part in path:
                left, right = left[part], right[part]
            with self.subTest(field=key), patch.dict(left, {key: bad}), patch.dict(right, {key: bad}), \
                    self.assertRaises(SystemExit):
                mode.prepare()

    def test_validate_receipt_before_reads(self):
        saved = self.prepared()
        a, b = saved["baseline"].values()
        for obj, key, bad in (
            (saved, "session_id", SESSION + "x"), (saved, "version", "49.3.0"), (saved, "build", "old"),
            (self.env, mode.ENV, "other"), (a, "revision", True), (b, "viewer", A), (a, "cursor", ""),
            (b, "request", ""), (a, "option", mode.ow.SUBMIT), (b, "notice", "broken"), (a, "window", "old"),
        ):
            with self.subTest(field=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                mode.verify(saved)
        self.read.assert_not_called()
        self.events.assert_not_called()
        self.command.assert_not_called()

    def test_reject_wrong_result_effect_provider_or_command_state_for_either_viewer(self):
        saved = self.prepared()
        for viewer, game in self.games.items():
            record, selected, applied, closed, sync, effects, completed, ga, gb, step, scoring, asked, notice = [
                e["payload"] for e in game.events]
            result, effect = record["result"], selected["persisting_effect"]
            grant = effect["effect_payload"]
            provider = applied["provider_dispositions"][0]
            view, req = game.end.view, game.end.request
            left, right = view["public_command_point_ledgers"]
            before = saved["baseline"][viewer]
            for obj, key, bad in (
                (before, "option", "other"), (before, "request", "stale"), (before, "revision", game.end.revision),
                (record["request"], "actor_id", A), (result, "selected_option_id", "wrong"),
                (result["payload"], "source_rules_unit_instance_id", prior.FRIEND), (result, "actor_id", A),
                (selected, "result_id", "other"), (selected, "request_id", "stale"),
                (selected, "selected_mode_semantic", "other"), (effect, "effect_id", ""),
                (effect, "target_unit_instance_ids", [prior.FRIEND]), (effect, "owner_player_id", A),
                (effect, "started_battle_round", True), (effect["expiration"], "player_id", B),
                (effect["expiration"], "battle_round", 1), (effect["expiration"], "phase", "fight"),
                (grant, "effect_kind", "other"), (grant, "mode_semantic", "other"), (grant, "hit_roll_delta", -1),
                (grant, "source_rule_ir_hash", "b" * 64), (grant, "selected_mode_clause_id", "other"),
                (grant, "source_model_instance_id", "wrong"), (grant, "aura_range_inches", 0),
                (provider, "emitted_event_ids", ["wrong"]), (provider, "state_changed", False),
                (applied, "request_payload_hash", "2" * 64), (applied, "result_id", "stale"),
                (closed["timing_window"], "window_id", "other"), (sync, "provider_dispositions", [{}]),
                (effects, "effect_pass_index", True), (completed, "provider_registry_fingerprint", "0" * 64),
                (ga, "applied_amount", True), (gb["transaction"], "cap_exempt", False),
                (step, "command_point_gains", []),
                (scoring, "timing", "other"), (left, "command_points", 1), (right["transactions"][0], "amount", 2),
                (right["transactions"][1], "amount", 0), (view, "board", "a" * 64), (view, "active_player_id", B),
                (view["primary_mission_progress_state"], "condemned_selections", []),
                (req, "actor_id", B), (req["interaction"]["constraints"], "maximum_selections", True),
                (req["interaction"]["constraints"], "placement_kinds", ["reinforcements"]),
                (req["interaction"], "submission_variants", []),
                (asked, "request_id", "stale"), (notice, "timing_participant_id", "wrong"),
                (game.events[-1], "event_type", "decision_recorded"), (game.events[-1], "sequence_number", 1),
            ):
                with self.subTest(viewer=viewer, field=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                    mode.verify(saved)
        self.command.assert_not_called()

    def test_even_matching_history_and_projection_must_offer_a_the_right_stratagem(self):
        saved = self.prepared()
        game = self.games[B]
        asked, shown = game.events[-2]["payload"], game.end.request
        for path, key, bad in (
            (("payload",), "finite", 1), (("options", 0), "option_id", "decline-other"),
            (("options", 1), "label", "other"), (("options", 1, "payload"), "effect_selection", {}),
            (("options", 1, "payload", "target_binding"), "target_unit_instance_id", prior.ENEMY),
            (("options", 1, "payload", "catalog_record"), "disabled", True),
            (("options", 1, "payload", "catalog_record", "definition"), "command_point_cost", True),
            (("options", 1, "payload", "catalog_record", "definition"), "stratagem_id", "other"),
        ):
            left, right = asked, shown
            for part in path:
                left, right = left[part], right[part]
            with self.subTest(field=key), patch.dict(left, {key: bad}), patch.dict(right, {key: bad}), \
                    self.assertRaises(SystemExit):
                mode.verify(saved)
        self.command.assert_not_called()


if __name__ == "__main__":
    unittest.main()
