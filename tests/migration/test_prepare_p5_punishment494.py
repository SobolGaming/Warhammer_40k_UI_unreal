"""Synthetic Punishment offers and separate player histories. No Core install or host required."""

import importlib.util
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

spec = importlib.util.spec_from_file_location("punishment494", Path(__file__).with_name("prepare_p5_punishment494.py"))
p = importlib.util.module_from_spec(spec)
spec.loader.exec_module(p)
A, B = p.PLAYERS
GAME = "p5punishment494-" + "a" * 32
SESSION = "session-" + GAME
ENEMY = "court-b:fulgrim"
FRIEND = "court-a:fulgrim"
OPTION = "primary-mission-choice:" + "f" * 64
SCOPE = dict(game_id=GAME, battle_round=1, phase="command", active_player_id=A)


def window(viewer, phase):
    source = dict(phase=phase, source_step=phase or "player_turn", source_rule_id="core-rules-lifecycle-timing",
                  trigger_kind="start_phase" if phase else "start_turn")
    return dict(timing_window=dict(SCOPE, phase=phase, window_id=f"window-{viewer}-{phase}", descriptor=source),
                resolution_order=[])


def offer(viewer):
    evidence = ["objective-control:round-01:player-a:command:turn_start",
                f"primary-rules-unit-turn-start:{GAME}:round-01:player-a", f"primary-turn-start:{GAME}:round-01:player-a"]
    context = dict(game_id=GAME, battle_round=1, phase="command", player_id=A, primary_mission_id="primary-punishment",
                   choice_kind="punishment_condemnation", used_fallback_candidates=True, legal_target_ids=[ENEMY],
                   selected_target_ids=[], source_descriptor_id="punishment-condemn-enemy-units", source_rule_id=p.RULE,
                   subject_id=None, source_action_id=None, evidence_ids=evidence)
    option = dict(option_id=OPTION, label="Select court-b:fulgrim",
                  payload=dict(deepcopy(context), selected_target_ids=[ENEMY]))
    return dict(request_id="mission-" + viewer, actor_id=A, decision_type="select_primary_mission_choice",
                options=[option], payload=context)


def ability(viewer):
    source = dict(SCOPE, player_id=B, source_rule_id=p.SOURCE + "5", source_rule_ir_hash="a" * 64,
                  hook_id="catalog-ir:command-phase-ability-mode", submission_kind="catalog_command_phase_ability_mode",
                  source_rules_unit_instance_id=ENEMY, source_unit_instance_id=ENEMY,
                  source_model_instance_id="court-b:fulgrim:000004077:fulgrim-epic-hero:001",
                  catalog_record_id="data-package:core-v2:court-of-slaughter-anvanth:2026-08:catalog-ability:"
                                    "000004077:000004077:daemon-primarch-of-slaanesh",
                  clause_id="phase17k:emperors-children:fulgrim:datasheet:000004077:5:clause:001")
    modes = [("Beguiling Form", "defensive_hit_roll_modifier"), ("Daemonic Speed", "fights_first"),
             ("Enthralling Hypnosis (Aura)", "fall_back_leadership_denial_aura")]
    options = []
    for number, (label, semantic) in enumerate(modes, 7):
        payload = dict(source, selected_mode_name=label, selected_mode_source_rule_id=p.SOURCE + str(number),
                       selected_mode_semantic=semantic)
        options.append(dict(option_id=f"choice-{viewer}-{number}", label=label, payload=payload))
    context = dict(source, actor_may_be_non_active=True, available_mode_source_rule_ids=[p.SOURCE + n for n in "789"])
    return dict(request_id="ability-" + viewer, actor_id=B, decision_type="select_faction_rule_command_phase_start_option",
                options=options, payload=context)


def frame(viewer, revision, decision, selections):
    kind, label, decline = (("opportunity_window", "Resolve Opportunity", "Decline") if selections else
                            ("finite_option_list", "Confirm Option", None))
    limits = dict(candidate_option_ids=[o["option_id"] for o in decision["options"]], entity_kinds=[],
                  exact_model_count=None, maximum_distance_in=None, minimum_enemy_distance_in=None,
                  minimum_selections=1, maximum_selections=1,
                  may_enter_engagement_range=None, must_preserve_coherency=None, placement_kinds=[],
                  proposal_schema_ref=None, submission_schema_ref="finite-submission.schema.json")
    variant = dict(variant_id="finite_option", display_label=label, interaction_kind=kind,
                   proposal_schema_ref=None, required_inputs=["selected_option"])
    ui = dict(schema_version="interaction-descriptor-v2-variants", submission_kind="finite", interaction_kind=kind,
              selected_entity_ids=[], required_inputs=["selected_option"], constraints=limits,
              display_hints=dict(confirm_label=label, decline_label=decline),
              proposal_kind=None, submission_variants=[variant])
    req = dict(deepcopy(decision), schema_version="decision-request-view-v6-viewer-identities", is_parameterized=False,
               interaction=ui)
    status = dict(stage="battle", actor_id=req["actor_id"], status_kind="waiting_for_decision",
                  pending_request_id=req["request_id"], decision_type=req["decision_type"])
    assignments = [dict(player_id=A, force_disposition_id="purge-the-foe", primary_mission_id="primary-punishment"),
                   dict(player_id=B, force_disposition_id="disruption", primary_mission_id="primary-delaying-action")]
    setup = dict(mission_pool_entry_id="mission-" + p.pledge.LAYOUT, primary_mission_assignments=assignments)
    ledgers = [dict(player_id=v, command_points=1, transactions=[dict(transaction_id=v, amount=1)]) for v in (A, B)]
    progress = dict(markers=[], consecration_designations=[], condemned_selections=deepcopy(selections))
    view = dict(game_id=GAME, stage="battle", battle_round=1, current_setup_step=None, current_battle_phase="command",
                active_player_id=A, pending_decision=req, pending_proposal=None, nested_interaction_requests=[],
                mission_setup=setup, public_command_point_ledgers=ledgers, primary_mission_progress_state=progress,
                primary_rules_unit_turn_start_snapshots=[], unit_display_by_id={}, public_secondary_mission_card_states=[],
                board="e" * 64)
    meta = dict(event_cursor=f"cursor-{viewer}-{revision}", lifecycle_status=status)
    return SimpleNamespace(session=SESSION, viewer=viewer, view=view, meta=meta, request=req, revision=revision)


def scenario(viewer, revision):
    issued, asked = offer(viewer), ability(viewer)
    result = dict(actor_id=A, request_id=issued["request_id"], decision_type=issued["decision_type"],
                  result_id="result-" + viewer, selected_option_id=OPTION,
                  payload=deepcopy(issued["options"][0]["payload"]))
    record = dict(record_id="record-" + viewer, request=issued, result=result)
    selected = dict(game_id=GAME, active_player_id=A, owner_player_id=A, battle_round=1, used_fallback_candidates=True,
                    mission_id="primary-punishment", source_descriptor_id="punishment-condemn-enemy-units",
                    source_rule_id=p.RULE, candidate_policy_id="enemy_battlefield_unit",
                    candidate_evidence_ids=deepcopy(issued["payload"]["evidence_ids"]),
                    candidate_rules_unit_instance_ids=[ENEMY],
                    selected_rules_unit_instance_ids=[ENEMY], minimum_selection_count=1, maximum_selection_count=1,
                    selection_id="primary-condemned-selection:" + "c" * 64, selection_request_id=issued["request_id"],
                    selection_result_id=result["result_id"], source_event_id=f"event-{viewer}-1")
    resolved = dict(automatic=False, request_id=issued["request_id"], result_id=result["result_id"],
                    choice=deepcopy(result["payload"]), selected_option_id=OPTION, condemned_selection=selected,
                    created_markers=[], removed_marker=None, updated_designation=None)
    notice = dict(SCOPE, request_id=asked["request_id"], decision_type=asked["decision_type"], provider_hook_id=p.HOOK,
                  provider_source_id=p.HOOK, provider_registry_fingerprint="f" * 64, request_payload_hash="1" * 64)
    kinds = ["decision_recorded", "primary_mission_choice_resolved", "timing_window_resolved", "timing_window_opened",
             "decision_requested", "command_phase_start_faction_rule_requested"]
    entries = [record, resolved, window(viewer, None), window(viewer, "command"), asked, notice]
    events = [dict(event_type=k, event_id=f"event-{viewer}-{i}", sequence_number=revision + i + 1, payload=entry)
              for i, (k, entry) in enumerate(zip(kinds, entries, strict=True))]
    return SimpleNamespace(start=frame(viewer, revision, issued, []),
                           end=frame(viewer, revision + len(events), asked, [selected]), events=events)


class PunishmentTests(unittest.TestCase):
    def setUp(self):
        self.games = {A: scenario(A, 42), B: scenario(B, 39)}
        self.enterContext(patch.object(p, "os", SimpleNamespace(environ={p.ENV: SESSION})))
        self.enterContext(patch.object(p.pledge, "check_board", side_effect=lambda view: view["board"]))
        self.command = self.enterContext(patch.object(p.ow, "command", side_effect=AssertionError("write")))
        self.events = self.enterContext(patch.object(p.ow.multi, "viewer_events",
                                                     side_effect=lambda s, v, *args: self.games[v].events))
        self.read = self.enterContext(patch.object(p.co, "read", side_effect=lambda s, v: self.games[v].start))
        self.saved = dict(session_id=SESSION, version="49.4.0", build=p.ow.BUILD, baseline={})
        for viewer in (A, B):
            row = p.snapshot(SESSION, viewer, p.CHOICE).row
            self.saved["baseline"][viewer] = dict(row, window=p.digest(window(viewer, None)))
        self.read.reset_mock()
        self.read.side_effect = lambda s, v: self.games[v].end

    def test_check_both_histories_without_submitting_the_next_choice(self):
        p.verify(self.saved)
        self.assertEqual(self.read.call_args_list, [call(SESSION, v) for v in (A, B)])
        self.assertEqual(self.events.call_args_list, [
            call(SESSION, v, self.saved["baseline"][v], g.end.row, g.end.view) for v, g in self.games.items()])
        self.command.assert_not_called()

    def test_only_the_pledge_is_sent_after_setup(self):
        before = {v: dict(request="pledge-" + v, revision=i) for v, i in ((A, 34), (B, 31))}
        saved = dict(self.saved, baseline=before)
        self.read.side_effect = lambda s, v: self.games[v].start
        self.command.side_effect = None

        def prior_events(original, current, kinds):
            req = current.issued
            notice = dict(game_id=GAME, phase="command", battle_round=1, decision_type=p.CHOICE,
                          actor_id=A, request_id=req["request_id"])
            closed = dict(timing_window=dict(descriptor=dict(trigger_kind="start_battle_round")))
            return {}, {}, {}, {}, closed, window(current.viewer, None), deepcopy(req), notice

        with (
            patch.object(p.pledge, "prepare", return_value=saved),
            patch.object(p.pledge, "delta", side_effect=prior_events),
            patch.object(p.pledge, "check_pledge") as pledges,
            patch.object(p.pledge, "check_cp") as gains,
        ):
            self.assertEqual(p.prepare(), self.saved)
        self.assertEqual((pledges.call_count, gains.call_count), (2, 2))
        answer = dict(submission_kind="submit_faction_rule_battle_round_quantity", quantity=1)
        self.command.assert_called_once_with(SESSION, A, 34, dict(submission_kind="parameterized_payload", payload=answer),
                                             "pledge-" + A, prefix="p5punishment494-")

    def test_do_not_pledge_in_another_session_family(self):
        saved = dict(self.saved, session_id="session-p5pledge494-" + "a" * 32)
        with patch.object(p.pledge, "prepare", return_value=saved), self.assertRaises(SystemExit):
            p.prepare()
        self.command.assert_not_called()
        self.read.assert_not_called()

    def test_mission_must_offer_only_the_fallback_enemy(self):
        self.read.side_effect = lambda s, v: self.games[v].start
        start = self.games[B].start
        req = start.request
        for obj, key, bad in (
            (req["payload"], "used_fallback_candidates", False), (req["payload"], "subject_id", FRIEND),
            (req["payload"], "source_action_id", "extra"), (req["payload"], "source_rule_id", "other"),
            (req["payload"], "legal_target_ids", [FRIEND]), (req["payload"], "selected_target_ids", [ENEMY]),
            (req["payload"], "battle_round", True), (req["payload"], "evidence_ids", []),
            (req["options"][0]["payload"], "selected_target_ids", [FRIEND]), (req["options"][0], "label", "Select A"),
            (req["interaction"]["constraints"], "candidate_option_ids", ["other"]),
            (req["interaction"]["constraints"], "maximum_selections", True),
            (start.view["primary_mission_progress_state"], "condemned_selections", [{}]),
            (start.view["mission_setup"]["primary_mission_assignments"][0], "player_id", B),
        ):
            with self.subTest(field=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                p.snapshot(SESSION, B, p.CHOICE)

    def test_reject_wrong_receipt_before_request(self):
        before = self.saved["baseline"]
        for obj, key, bad in (
            (self.saved, "version", "49.3.0"), (self.saved, "session_id", SESSION + "x"), (p.os.environ, p.ENV, "other"),
            (before[A], "revision", True), (before[B], "viewer", A), (before[B], "request", before[A]["request"]),
            (before[B], "option", "primary-mission-choice:" + "b" * 64), (before[A], "cursor", ""),
        ):
            with self.subTest(field=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                p.verify(self.saved)
        self.read.assert_not_called()
        self.events.assert_not_called()

    def test_reject_changed_choice_progress_or_continuation_for_either_viewer(self):
        for viewer, game in self.games.items():
            record, resolved, closed, opened, asked, notice = [e["payload"] for e in game.events]
            result, selection = record["result"], resolved["condemned_selection"]
            view, req = game.end.view, game.end.request
            progress = view["primary_mission_progress_state"]
            for obj, key, bad in (
                (record["request"], "request_id", "old"), (result, "selected_option_id", "other"),
                (result["payload"], "selected_target_ids", [FRIEND]), (resolved, "automatic", True),
                (resolved, "result_id", "wrong"), (resolved["choice"], "evidence_ids", []),
                (selection, "candidate_rules_unit_instance_ids", [FRIEND]), (selection, "minimum_selection_count", True),
                (selection, "selected_rules_unit_instance_ids", [FRIEND]), (selection, "source_event_id", "wrong"),
                (selection, "selection_request_id", "wrong"), (selection, "used_fallback_candidates", False),
                (progress, "markers", [{}]), (progress, "condemned_selections", [selection, selection]),
                (progress["condemned_selections"][0], "owner_player_id", B), (view, "board", "b" * 64),
                (view["public_command_point_ledgers"][0], "command_points", 2),
                (view["public_command_point_ledgers"][1]["transactions"][0], "amount", 2),
                (closed["timing_window"], "window_id", "other"), (opened["timing_window"], "active_player_id", B),
                (asked["payload"], "source_model_instance_id", "other"), (notice, "request_id", "stale"),
                (req["interaction"]["constraints"], "candidate_option_ids", []), (req, "actor_id", A),
                (game.events[-1], "sequence_number", 1), (game.events[-1], "event_type", "decision_recorded"),
            ):
                with self.subTest(viewer=viewer, field=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                    p.verify(self.saved)
            for key, bad in (("actor_may_be_non_active", False), ("source_unit_instance_id", FRIEND)):
                with self.subTest(viewer=viewer, field=key), patch.dict(asked["payload"], {key: bad}), \
                        patch.dict(req["payload"], {key: bad}), self.assertRaises(SystemExit):
                    p.verify(self.saved)
            with self.subTest(viewer=viewer, field="selected_mode_semantic"), \
                    patch.dict(asked["options"][1]["payload"], selected_mode_semantic="other"), \
                    patch.dict(req["options"][1]["payload"], selected_mode_semantic="other"), self.assertRaises(SystemExit):
                p.verify(self.saved)
        self.command.assert_not_called()


if __name__ == "__main__":
    unittest.main()
