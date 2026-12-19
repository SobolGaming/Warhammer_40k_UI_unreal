"""Offline controls for the sole surviving vehicle's Consolidate Stay and round handoff."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p4_fight_consolidate.py")))
A, B, models, units = check.A, check.B, check.models, check.units
GAME = "p3rect-" + "a" * 32
SESSION = "session-" + GAME
TURN = dict(game_id=GAME, battle_round=1, phase="fight", active_player_id=B)
MOVE, SUBMIT, STAY = "submit_movement_proposal", "submit_parameterized_payload", "consolidate"
digest, fields = check.digest, check.roll.decision_fields
SCHEMA = "decision-request-view-v6-viewer-identities"


def opening():
    markers, objectives = [], {}
    for i in range(5):
        key = f"marker-{i}"
        point = dict(x_inches=5.0 + i, y_inches=30.0, z_inches=0.0)
        markers.append(dict(point, objective_marker_id=key, source_id=f"source-{i}", name=f"Marker {i}",
                            marker_diameter_mm=40.0, control_horizontal_inches=3.0, control_vertical_inches=5.0,
                            blocks_placement=False, blocks_movement=False, is_flat=True, measurement_anchor="center"))
        objectives[key] = dict(entity_kind="objective", objective_id=key, source_id=f"source-{i}", position=point,
                               marker_diameter_inches=40 / 25.4, measurement_anchor="center")
    context = dict(eligible_unit_ids=[units[B]], fight_movement_step=STAY, legal_consolidation_modes=["objective"],
                   maximum_distance_inches=3.0, movement_mode=STAY, objective_markers=markers)
    base = dict(game_id=GAME, battle_round=1, phase="fight", request_id="stay", proposal_kind=STAY,
                unit_instance_id=units[B])
    proposal = dict(base, actor_id=B, decision_type=MOVE, placement_kinds=[], movement_phase_action=STAY,
                    spatial_context_hash="b" * 64, source_decision_request_id="source",
                    source_decision_result_id="origin",
                    context=dict(context, active_player_id=B))
    opened = dict(base, context=deepcopy(context), player_id=B, phase_body_status="fight_consolidate_required")
    option = dict(option_id=SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    limits = dict(candidate_option_ids=[SUBMIT], entity_kinds=["unit", "model"],
                  proposal_schema_ref="proposal-payload.schema.json#/$defs/fight_movement",
                  submission_schema_ref="parameterized-submission.schema.json")
    ui = dict(interaction_kind="path_editor", submission_kind="parameterized", proposal_kind=STAY,
              selected_entity_ids=[units[B]], constraints=limits)
    request = dict(request_id="stay", decision_type=MOVE, actor_id=B, payload=dict(proposal_request=proposal),
                   options=[option], interaction=ui, is_parameterized=True, schema_version=SCHEMA)
    events = [dict(event_type="decision_requested", payload=deepcopy(fields(request))),
              dict(event_type="fight_movement_requested", payload=opened)]
    pose = dict(position=dict(x_inches=29.25, y_inches=57.46, z_inches=0), facing_degrees=180)
    rows = {models[p]: dict(model_instance_id=models[p], entity_kind="model", unit_instance_id=units[p],
                            rules_unit_instance_id=units[p], owner_player_id=p, pose=pose if p == B else None,
                            state_context=dict(reserve_kind=None, transport_unit_instance_id=None),
                            state="placed" if p == B else "destroyed") for p in (A, B)}
    displays = {models[p]: dict(model_instance_id=models[p], unit_instance_id=units[p], visible_status="visible",
                                starting_wounds=8, wounds_remaining=0 if p == A else 6) for p in (A, B)}
    board = dict(models_by_id=rows, objectives_by_id=objectives)
    ledgers = [dict(player_id=p, command_points=1, transactions=[]) for p in (A, B)]
    view = dict(game_id=GAME, active_player_id=B, battle_round=1, current_battle_phase="fight", stage="battle",
                current_setup_step=None, pending_decision=request, pending_proposal=proposal,
                model_display_by_id=displays,
                battlefield_view=dict(authoritative=board), public_command_point_ledgers=ledgers,
                projection_state_hash="c" * 64)
    return events, request, view


def step(done):
    movement = dict(step=STAY, completed_player_ids=[A, B], completed_unit_ids=[units[B]], next_player_id=B)
    steps = [dict(step=k, status="complete") for k in ("start", "pile_in", "fight", STAY)]
    steps.append(dict(step="end", status="complete" if done else "active"))
    state = dict(current_step="end", phase_complete=done, active_player_id=B, battle_round=1, active_activation=None,
                 attack_sequence=None, step_states=steps, consolidate_state=movement)
    return dict(TURN, fight_phase_state=state,
                phase_body_status="fight_phase_complete" if done else "consolidate_step_completed")


def window(trigger, actor, battle_round=1, phase=None):
    timing = dict(active_player_id=actor, battle_round=battle_round, phase=phase, game_id=GAME, window_id=trigger,
                  descriptor=dict(trigger_kind=trigger, phase=phase))
    return dict(timing_window=timing, resolution_order=["one", "two"] if battle_round == 1 else [])


def next_decision():
    values = [2, 3, 4, 5, 1, 2, 2, 4, 3]
    spec = dict(actor_id=B, roll_type=check.BLESSINGS, reason="Blessings of Khorne roll", reroll_forbidden_rule_ids=[],
                expression=dict(quantity=9, sides=6, modifier=0))
    die = dict(roll_id="fresh", spec=spec, total=sum(values), values=values, source="rng")
    state = dict(original_result=die, current_total=sum(values), current_values=values,
                 rerolls=[], result_override=None)
    data = dict(battle_round=2, dice_values=values, hook_id="round", effect_kind=check.BLESSINGS, faction_id="army",
                source_rule_id="rule", bloodshed_points_spent=0)
    payload = dict(data, base_dice_count=8, target_unit_instance_ids=[units[B]], idol_source_model_ids=[models[B]],
                   game_id=GAME, phase="command", roll_state=state)
    option = dict(option_id="world_eaters:blessings:none", label="None", payload=dict(data, player_id=B))
    ui = dict(interaction_kind="opportunity_window", submission_kind="finite",
              constraints=dict(candidate_option_ids=[option["option_id"]]))
    request = dict(request_id="pending", actor_id=B, decision_type=check.NEXT, options=[option], payload=payload,
                   schema_version=SCHEMA, interaction=ui, is_parameterized=False)
    notice = dict(game_id=GAME, actor_id=B, battle_round=2, decision_type=check.NEXT, request_id="pending")
    return die, request, notice


def history(viewer):
    _, request, view = opening()
    before = dict(check.check_board(view), revision=100, cursor="here", request="stay",
                  decision=digest(fields(request)))
    answer = dict(proposal_request_id="stay", proposal_kind=STAY, unit_instance_id=units[B],
                  movement_phase_action=STAY, movement_mode=STAY)
    result = dict(actor_id=B, decision_type=MOVE, request_id="stay", result_id="stayed",
                  selected_option_id=SUBMIT, payload=answer)
    record = dict(request=fields(request), result=result, record_id="record")
    unit = dict(player_id=B, unit_instance_id=units[B], army_id=check.pile.rect.ARMIES[B])
    model = dict(unit, model_instance_id=models[B], pose=check.pile.pose((29.25, 57.46, 180)))
    endpoint = dict(objective_id=None, target_unit_instance_ids=[], moved_model_instance_ids=[],
                    engaged_before_unit_ids=[], engaged_after_unit_ids=[])
    resolution = dict(movement_mode=STAY, movement_phase_action=STAY, maximum_distance_inches=3.0,
                      endpoint_witness=endpoint, path_validation_results=[], terrain_path_legality_results=[],
                      coherency_result=None, rollback_record=None)
    completed = dict(TURN, request_id="stay", proposal_request_id="stay", result_id="stayed", proposal_kind=STAY,
                     phase_body_status="fight_movement_completed", unit_instance_id=units[B],
                     target_authority_witness=[],
                     transition_batch=dict(placements=[], removals=[], displacements=[]), resolution=resolution,
                     movement_endpoint_placement=dict(unit, model_placements=[model]))
    objective = dict(game_id=GAME, phase="fight", battle_round=1, source_rule_id="control", record_ids=["phase"])
    phase, turn, end = window("end_phase", B, phase="fight"), window("end_turn", B), window("end_battle_round", A)
    start = dict(game_id=GAME, battle_round=2, active_player_id=A)
    handoff = dict(start, completed_phase="fight", next_phase="command", phase_body_status="fight_phase_complete")
    die, pending, notice = next_decision()
    rows = [record, completed, step(False), objective, phase, step(True), phase, dict(objective, record_ids=["turn"]),
            turn, turn, end, end, start, handoff, window("start_battle_round", A, 2), die, fields(pending), notice]
    kinds = check.KINDS.copy()
    if viewer == B:
        kinds.insert(9, check.CHECKPOINT)
        rows.insert(9, dict(scoring_player_id=B, checkpoint=dict(TURN, player_id=B),
                            objective_control_record_id="turn"))
    events = [dict(event_id=f"event-{i}", event_type=k, sequence_number=101 + i, payload=deepcopy(value))
              for i, (k, value) in enumerate(zip(kinds, rows, strict=True))]
    view.update(start, viewer_player_id=viewer, current_battle_phase="command", pending_decision=pending,
                pending_proposal=None)
    return events, before, pending, view


def scoring(viewer):
    events, before, _, view = history(viewer)
    events = events[:10]
    record = "turn-" + viewer
    events[7]["payload"]["record_ids"] = [record]
    events[8]["payload"]["resolution_order"] = ["non_mission_rules", "mission_rules"]
    timing = window("end_turn", B)["timing_window"]
    timing["window_id"] = "mission-" + viewer
    timing["descriptor"].update(source_step="mission_rules", source_rule_id="end-turn")
    conflict = dict(active_player_id=B, conflict_id="tie", game_id=GAME, player_ids=[A, B],
                    timing_window=timing, sequence_exception_source_id="end-turn")
    ids = ["primary", "secondary"]
    missions = [dict(primary_mission_id="primary-outmaneuver"), dict(secondary_mission_id="bring-it-down", mode="fixed")]
    participants = [dict(origin="mission", player_id=B, participant_id=key, requirement="mandatory", secret=False,
                         source_rule_id=key, payload=dict(mission, objective_control_record_id=record))
                    for key, mission in zip(ids, missions, strict=True)]
    payload = dict(sequencing_conflict=conflict, sequencing_model="select_next_participant", participants=participants,
                   previously_selected_participant_ids=[], secret=False)
    options = [dict(option_id="next:" + key, label=key,
                    payload=dict(selected_participant_id=key, deciding_player_id=B, remaining_participant_ids=ids,
                                 previously_selected_participant_ids=[], timing_window=timing,
                                 sequencing_conflict_id="tie")) for key in ids]
    ui = dict(interaction_kind="ordered_sequencing", submission_kind="finite", required_inputs=["ordered_options"],
              constraints=dict(candidate_option_ids=[o["option_id"] for o in options]))
    pending = dict(request_id="sequence-" + viewer, actor_id=B, decision_type=check.ORDER, options=options,
                   payload=payload, schema_version=SCHEMA, interaction=ui, is_parameterized=False)
    events[9].update(event_type="decision_requested", payload=deepcopy(fields(pending)))
    view.update(battle_round=1, active_player_id=B, current_battle_phase="fight", pending_decision=pending)
    return events, before, pending, view


class ConsolidateTests(unittest.TestCase):
    def setUp(self):
        self.events, self.before, self.pending, self.view = history(B)
        self.payloads = [e["payload"] for e in self.events]

    def validate(self):
        return check.check_events(self.events, GAME, self.before, self.pending, B)

    def verify(self, make=history):
        first = make(A)
        saved = dict(session_id=SESSION, baseline={A: first[1], B: self.before})
        projections = [(events[-1]["sequence_number"], view) for events, view in (
            (first[0], first[3]), (self.events, self.view))]
        metadata = [dict(session_state="active", game_id=GAME, session_revision=r, event_cursor="next",
                         projection_state_hash=v["projection_state_hash"]) for r, v in projections]
        with patch.object(check.core, "projection", side_effect=projections), \
                patch.object(check.core, "request", side_effect=metadata), patch.object(check.core, "check_metadata"), \
                patch.object(check.pile.multi, "viewer_events", side_effect=[first[0], self.events]), \
                patch.object(check.core, "command") as sent:
            check.verify(saved)
            sent.assert_not_called()

    def prepare(self, *, survived):
        events, _, view = opening()
        last = dict(actor_id=A, decision_type="use_stratagem", request_id="last", payload={},
                    options=[dict(option_id="skip", payload=dict(submission_kind=check.damage.melee.DECLINE))])
        earlier = deepcopy(view)
        earlier["model_display_by_id"][models[A]]["wounds_remaining"] = 3
        initial = dict(revision=90, request="last", rows="before", decision=digest(fields(last)),
                       health=check.damage.display(earlier), ledgers=self.before["ledgers"],
                       removed=self.before["rows"], summary={"limit": 4})
        prior = dict(session_id=SESSION, baseline={p: initial.copy() for p in (A, B)})
        outcome = dict(actor=B, decision=MOVE, remaining={A: 3 if survived else 0, B: 6})
        projections = [(100, dict(view, viewer_player_id=p)) for p in (A, B)]
        meta = dict(session_state="active", game_id=GAME, session_revision=100, event_cursor="cursor",
                    projection_state_hash=view["projection_state_hash"])
        with patch.object(check.damage, "prepare", return_value=prior), \
                patch.object(check.pile, "snapshot", return_value=(initial, earlier, last)), \
                patch.object(check.damage, "verify", return_value=outcome), \
                patch.object(check.damage, "check_events", return_value=outcome), \
                patch.object(check.core, "projection", side_effect=projections) as projected, \
                patch.object(check.core, "request", return_value=meta), patch.object(check.core, "check_metadata"), \
                patch.object(check.pile.multi, "viewer_events", return_value=events), \
                patch.object(check.core, "command") as sent:
            if survived:
                with self.assertRaisesRegex(SystemExit, "^UNTESTED"):
                    check.prepare()
                projected.assert_not_called()
            else:
                saved = check.prepare()
                self.assertEqual([saved["baseline"][p]["summary"] for p in (A, B)], [{"limit": 4}] * 2)
            answer = dict(submission_kind="finite_option", option_id="skip")
            sent.assert_called_once_with(SESSION, A, 90, answer, "last")

    def test_prepare_answers_only_as_a_and_keeps_summary(self):
        self.prepare(survived=False)

    def test_surviving_a_is_untested_and_no_second_command(self):
        self.prepare(survived=True)

    def test_accepts_stay_and_distinct_viewer_histories(self):
        self.verify()

    def test_accepts_completed_fight_with_scoring_pending_and_viewer_ids(self):
        self.events, self.before, self.pending, self.view = scoring(B)
        self.verify(scoring)

    def test_rejects_unfinished_fight_and_wrong_turn_before_scoring(self):
        self.events, self.before, self.pending, self.view = scoring(B)
        state = self.events[5]["payload"]["fight_phase_state"]
        for obj, key, bad in ((state, "phase_complete", False), (self.view, "current_battle_phase", "command"),
                              (self.view, "active_player_id", A), (self.view, "battle_round", 2)):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                self.verify(scoring)

    def test_rejects_mixed_or_stale_scoring_order(self):
        self.events, self.before, self.pending, self.view = scoring(B)
        payload = self.pending["payload"]
        secondary = payload["participants"][1]["payload"]
        for obj, key, bad in ((self.pending, "request_id", "stay"), (self.pending, "actor_id", A),
                              (secondary, "objective_control_record_id", "turn-player-a"),
                              (secondary, "secondary_mission_id", "other"),
                              (payload["sequencing_conflict"]["timing_window"]["descriptor"], "trigger_kind", "end_phase"),
                              (self.pending["options"][1]["payload"], "selected_participant_id", "primary")):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                self.events[-1]["payload"] = deepcopy(fields(self.pending))
                self.validate()

    def test_rejects_extra_order_submission_or_divergent_players(self):
        self.events, self.before, self.pending, self.view = scoring(B)
        with self.assertRaises(SystemExit):
            self.verify()
        self.events.append(dict(event_type="decision_recorded"))
        with self.assertRaises(SystemExit):
            self.validate()

    def test_rejects_enemy_mode_wrong_actor_limit_or_stale_source(self):
        issued = self.payloads[0]["request"]
        proposal = issued["payload"]["proposal_request"]
        for obj, key, bad in ((issued, "actor_id", A), (proposal, "battle_round", True),
                              (proposal, "source_decision_request_id", "stay"),
                              (proposal, "unit_instance_id", units[A]),
                              (proposal["context"], "legal_consolidation_modes", ["enemy"]),
                              (proposal["context"], "maximum_distance_inches", 4.0)):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                check.check_request(issued, GAME)

    def test_rejects_duplicate_changed_or_unbound_objectives(self):
        _, request, view = opening()
        markers = request["payload"]["proposal_request"]["context"]["objective_markers"]
        board = view["battlefield_view"]["authoritative"]["objectives_by_id"]
        for key, bad in (("objective_marker_id", markers[1]["objective_marker_id"]), ("blocks_movement", True),
                         ("x_inches", 33.0), ("marker_diameter_mm", True), ("source_id", "wrong")):
            with self.subTest(key=key), patch.dict(markers[0], {key: bad}), self.assertRaises(SystemExit):
                check.check_request(fields(request), GAME, board)
        markers.pop()
        with self.assertRaises(SystemExit):
            check.check_request(fields(request), GAME, board)

    def test_rejects_witness_mode_target_or_missing_stay_key(self):
        result = self.payloads[0]["result"]
        for key in ("witness", "consolidation_mode", "objective_id", "consolidate_target_unit_instance_ids"):
            with self.subTest(key=key), patch.dict(result["payload"], {key: None}), self.assertRaises(SystemExit):
                self.validate()
        del result["payload"]["movement_mode"]
        with self.assertRaises(SystemExit):
            self.validate()

    def test_rejects_moved_rollback_or_bad_result_link(self):
        done = self.payloads[1]
        for obj, key, bad in ((done, "result_id", "stale"), (done["transition_batch"], "displacements", [{}]),
                              (done["resolution"], "rollback_record", {}), (done["resolution"], "coherency_result", {}),
                              (done["resolution"]["endpoint_witness"], "moved_model_instance_ids", [models[B]])):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                self.validate()

    def test_rejects_survivor_drift_and_missing_destroyed_model(self):
        rows = self.view["battlefield_view"]["authoritative"]["models_by_id"]
        with patch.dict(rows[models[A]], state="placed"), self.assertRaises(SystemExit):
            self.verify()
        rows[models[B]]["pose"]["position"]["x_inches"] = 29.5
        with self.assertRaises(SystemExit):
            self.verify()

    def test_rejects_another_decision_or_repeated_history(self):
        for event, key, bad in ((self.events[8], "event_type", "decision_recorded"),
                                (self.events[9], "event_id", self.events[8]["event_id"]),
                                (self.events[1], "sequence_number", True)):
            with self.subTest(key=key), patch.dict(event, {key: bad}), self.assertRaises(SystemExit):
                self.validate()

    def test_rejects_wrong_checkpoint_window_or_unfinished_fight(self):
        movement = self.payloads[2]["fight_phase_state"]["consolidate_state"]
        for target, key, bad in ((self.payloads[9], "scoring_player_id", A),
                                 (self.payloads[4]["timing_window"], "window_id", "other"),
                                 (self.payloads[5]["fight_phase_state"], "phase_complete", False),
                                 (movement, "completed_unit_ids", [])):
            with self.subTest(key=key), patch.dict(target, {key: bad}), self.assertRaises(SystemExit):
                self.validate()

    def test_rejects_stale_or_wrong_player_faction_decision(self):
        for target, key, bad in ((self.pending, "request_id", "stay"), (self.payloads[-1], "actor_id", A),
                                 (self.payloads[-3], "total", True), (self.payloads[-3]["spec"], "actor_id", A),
                                 (self.payloads[-5], "battle_round", 1)):
            with self.subTest(key=key), patch.dict(target, {key: bad}), self.assertRaises(SystemExit):
                self.validate()

    def test_rejects_wound_cp_or_proposal_drift(self):
        for obj, key, bad in ((self.view["model_display_by_id"][models[B]], "wounds_remaining", 5),
                              (self.view["public_command_point_ledgers"][0], "command_points", 2),
                              (self.view, "pending_proposal", {})):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                self.verify()


if __name__ == "__main__":
    unittest.main()
