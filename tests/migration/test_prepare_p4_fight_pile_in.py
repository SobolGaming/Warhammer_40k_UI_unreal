"""Synthetic offline controls for B's Pile In, A's Stay and B's pending stratagem."""

import json
import runpy
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_fight_pile_in.py"))))
A, B, units, models = check.A, check.B, check.units, check.rect.MODELS
TURN = dict(game_id="game", battle_round=1, phase="fight", active_player_id=B)
MOVE, SUBMIT = "submit_movement_proposal", "submit_parameterized_payload"


def pose(x, angle):
    return dict(position=dict(x=x, y=57.46, z=0), facing=dict(degrees=angle))


def movement(actor):
    moving = actor == B
    enemy = A if moving else B
    unit, model = units[actor], models[actor]
    context = dict(eligible_unit_ids=[unit], legal_target_unit_instance_ids=[units[enemy]],
                   fight_movement_step="pile_in", maximum_distance_inches=3.0, movement_mode="pile_in")
    request_id = "move" if moving else "stay"
    common = dict(game_id="game", battle_round=1, phase="fight", unit_instance_id=unit,
                  proposal_kind="pile_in", request_id=request_id)
    proposal = dict(common, context=dict(context, active_player_id=B), actor_id=actor, decision_type=MOVE,
                    movement_phase_action="pile_in", placement_kinds=[],
                    spatial_context_hash=("b" if moving else "a") * 64,
                    source_decision_request_id="source", source_decision_result_id="source-result")
    option = dict(option_id=SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    request = dict(actor_id=actor, decision_type=MOVE, request_id=request_id, options=[option],
                   payload=dict(proposal_request=proposal))
    payload = dict(proposal_kind="pile_in", proposal_request_id=request_id, unit_instance_id=unit,
                   movement_phase_action="pile_in", movement_mode="pile_in")
    result = dict(actor_id=actor, decision_type=MOVE, request_id=request_id, result_id=request_id + "-result",
                  selected_option_id=SUBMIT, payload=payload)
    record = dict(record_id=request_id + "-record", request=request, result=result)
    required = dict(common, context=context, phase_body_status="fight_pile_in_required", player_id=actor)
    targets = [units[enemy]] if moving else []
    endpoint = dict(engaged_before_unit_ids=[units[enemy]], engaged_after_unit_ids=[units[enemy]],
                    moved_model_instance_ids=[model] if moving else [], objective_id=None, target_unit_instance_ids=targets)
    resolution = dict(endpoint_witness=endpoint, maximum_distance_inches=3.0, movement_mode="pile_in",
                      movement_phase_action="pile_in", rollback_record=None, coherency_result=None,
                      path_validation_results=[], terrain_path_legality_results=[])
    identity = dict(player_id=actor, army_id=check.rect.ARMIES[actor], unit_instance_id=unit)
    end = pose(29.25, 180) if moving else pose(21.5, 0)
    placed = dict(identity, model_placements=[dict(identity, model_instance_id=model, pose=end)])
    batch = dict(displacements=[], placements=[], removals=[])
    completed = dict(common, active_player_id=B, phase_body_status="fight_movement_completed",
                     proposal_request_id=request_id, result_id=result["result_id"], resolution=resolution,
                     movement_endpoint_placement=placed, transition_batch=batch, target_authority_witness=[])
    if moving:
        start = pose(29.5, 180)
        witness = dict(model_paths=[dict(model_id=model, poses=[start, end])])
        payload.update(pile_in_target_unit_instance_ids=targets, witness=witness)
        authority = dict(target_unit_instance_id=units[A], present_model_instance_ids=[models[A]])
        completed["target_authority_witness"] = [authority]
        batch["displacements"] = [dict(displacement_kind="pile_in", start_pose=start, end_pose=end,
                                       model_instance_id=model, path_witness=witness, source_event_id=None,
                                       source_rule_id=None, source_phase="fight", source_step="pile_in")]
        segment = dict(distance_inches=0.25, model_id=model, segment_index=0, start_pose=start, end_pose=end,
                       measurement_point="pose_anchor")
        budget = dict(max_distance_inches=3.0, straight_line_distance_inches=0.25, total_distance_inches=0.25,
                      exceeded_by_inches=0.0, remaining_distance_inches=2.75)
        distance = dict(model_id=model, rotation_events=[], segments=[segment], budget=budget)
        valid = dict(is_valid=True, sampled_pose_count=2, violations=[])
        resolution.update(coherency_result=dict(status="coherent", unit_instance_id=unit, model_instance_ids=[model],
                                                offending_model_instance_ids=[], violations=[]),
                          path_validation_results=[dict(valid, movement_distance_witness=distance,
                                                        engagement_check_count=1, model_collision_check_count=1,
                                                        terrain_collision_check_count=0)],
                          terrain_path_legality_results=[dict(valid, segments=[])])
    return record, completed, required


def stratagem():
    trigger = dict(eligible_unit_instance_ids=[units[B]], selected_to_fight_unit_instance_ids=[],
                   next_player_id=B, ordering_band="fights_first")
    context = dict(TURN, player_id=B, timing_window_id="window", trigger_kind="during_phase", trigger_payload=trigger)
    definition = dict(name="Hack and Slash", command_point_cost=1,
                      timing=dict(phase="fight", trigger_kind="during_phase", timing_window_id=None))
    catalog = dict(availability_kind="detachment", definition=definition, disabled=False)
    binding = dict(target_kind="friendly_unit", target_player_id=B, target_unit_instance_id=units[B])
    decline = dict(option_id="decline_stratagem_window", label="Decline Stratagem Window",
                   payload=dict(submission_kind="decline_stratagem_window"))
    choice = dict(submission_kind="use_stratagem", catalog_record=catalog, context=context, effect_selection=None,
                  target_binding=binding)
    use = dict(option_id="hack", label="Hack and Slash", payload=choice)
    asked = dict(actor_id=B, request_id="next", decision_type="use_stratagem", options=[decline, use],
                 payload=dict(finite=True, stratagem_context=context))
    opened = dict(TURN, phase_body_status="active_fight_phase_stratagem_pending", player_id=B, request_id="next",
                  stratagem_context=context)
    return asked, opened


def history():
    move, moved, _ = movement(B)
    stay, stayed, required = movement(A)
    pile = dict(step="pile_in", completed_player_ids=[A, B], completed_unit_ids=[units[A], units[B]], next_player_id=B)
    state = dict(active_player_id=B, battle_round=1, current_step="fight", phase_complete=False, pile_in_state=pile)
    done = dict(TURN, phase_body_status="pile_in_step_completed", fight_phase_state=state)
    asked, opened = stratagem()
    rows = [("decision_recorded", move), ("fight_movement_completed", moved),
            ("decision_requested", stay["request"]), ("fight_movement_requested", required),
            ("decision_recorded", stay), ("fight_movement_completed", stayed), ("pile_in_step_completed", done),
            ("decision_requested", asked), ("active_fight_phase_stratagem_window_opened", opened)]
    original = dict(revision=17, request="move", decision=check.digest(move["request"]))
    events = [dict(event_type=kind, event_id=f"event-{i}", sequence_number=i, payload=value)
              for i, (kind, value) in enumerate(rows, 18)]
    # Each event and projection has its own copy of the decision and path.
    return json.loads(json.dumps([events, original, dict(asked, is_parameterized=False)]))


class FightDeclineTests(unittest.TestCase):
    def test_b_decline_requires_exact_actor_and_empty_effects(self):
        request = dict(TURN, catalog_record_id="catalog", hook_id="hook", player_id=B, selection_clause_id="rule",
                       source_model_instance_id=None, source_rule_id="terror", source_unit_instance_id=units[B])
        option = dict(option_id="skip", payload=dict(use_ability=False))
        issued = dict(payload=request, options=[option])
        result = dict(actor_id=B, decision_type=check.impact.FIGHT, request_id="request", result_id="result",
                      selected_option_id="skip", payload=option["payload"])
        record = dict(record_id="record", request=issued, result=result)
        selected = dict(request, attack_sequence_id=None, persisting_effects=[], request_id="request",
                        result_id="result", selected_option_id="skip", target_unit_instance_id=None, use_ability=False)
        with patch.object(check.fight, "ability") as ability:
            check.check_nonuse(record, selected, "game", {"request": "request"}, B)
            ability.assert_called_once_with(issued, "game", B)
            for fault in (dict(persisting_effects=[{}]), dict(target_unit_instance_id=units[A]), dict(use_ability=True)):
                with self.assertRaises(SystemExit):
                    check.check_nonuse(record, dict(selected, **fault), "game", {"request": "request"}, B)
            with self.assertRaises(SystemExit):
                check.check_nonuse(record, selected, "game", {"request": "request"}, A)


class PileInHistoryTests(unittest.TestCase):
    def setUp(self):
        self.events, self.original, self.pending = history()
        (self.move, self.moved, self.asked, self.required, self.stay, self.stayed,
         self.done, self.next_choice, self.window) = (e["payload"] for e in self.events)

    def verify(self):
        check.check_events(self.events, "game", self.original, self.pending)

    def reject(self, *changes):
        for row, key, value in changes:
            with self.subTest(key=key, value=value), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                self.verify()

    def test_b_moves_and_a_stays_while_b_is_active(self):
        self.verify()

    def test_reciprocal_offer_distinguishes_actor_and_active_player(self):
        proposal = self.asked["payload"]["proposal_request"]
        for row, key, value in ((self.asked, "actor_id", B), (proposal, "actor_id", B),
                                (proposal["context"], "active_player_id", A)):
            with patch.dict(row, {key: value}), self.assertRaisesRegex(SystemExit, "wrong Pile In request"):
                check.check_request(self.asked, "game", A)
        self.reject((self.required, "player_id", B))

    def test_stale_board_or_changed_source_for_a(self):
        issued = self.asked["payload"]["proposal_request"]
        recorded = self.stay["request"]["payload"]["proposal_request"]
        for key, value in (("spatial_context_hash", "b" * 64), ("source_decision_result_id", "unrelated")):
            with (self.subTest(key=key), patch.dict(issued, {key: value}), patch.dict(recorded, {key: value}),
                  self.assertRaisesRegex(SystemExit, "stale or mismatched")):
                self.verify()

    def test_conflicting_issued_and_recorded_offer(self):
        recorded = self.stay["request"]["payload"]["proposal_request"]
        self.reject((recorded, "spatial_context_hash", "c" * 64), (self.original, "decision", "stale"),
                    (self.original, "request", "other"))

    def test_wrong_enemy_in_offer_or_answer(self):
        request = self.move["request"]
        context = request["payload"]["proposal_request"]["context"]
        with (patch.dict(context, legal_target_unit_instance_ids=[units[B]]),
              self.assertRaisesRegex(SystemExit, "wrong Pile In request")):
            check.check_request(request, "game", B)
        self.reject((self.move["result"]["payload"], "pile_in_target_unit_instance_ids", [units[B]]))

    def test_move_requires_path_and_target(self):
        payload = self.move["result"]["payload"]
        for key in ("witness", "pile_in_target_unit_instance_ids"):
            with self.subTest(key=key), patch.dict(payload), self.assertRaisesRegex(SystemExit, "wrong recorded Pile In"):
                del payload[key]
                self.verify()

    def test_false_is_not_a_zero_coordinate(self):
        path = self.move["result"]["payload"]["witness"]["model_paths"][0]
        displacement = self.moved["transition_batch"]["displacements"][0]
        self.reject((path["poses"][1]["position"], "z", False), (displacement["end_pose"]["position"], "z", False))

    def test_stay_omits_even_empty_path_and_target_fields(self):
        payload = self.stay["result"]["payload"]
        self.reject((payload, "witness", None), (payload, "pile_in_target_unit_instance_ids", []))

    def test_completion_must_match_its_own_result(self):
        self.reject((self.stayed, "result_id", self.move["result"]["result_id"]),
                    (self.moved, "proposal_request_id", "other"), (self.stayed, "active_player_id", A),
                    (self.moved, "target_authority_witness", []))

    def test_displacement_and_measured_distance_must_match_recorded_path(self):
        displacement = self.moved["transition_batch"]["displacements"][0]
        path = self.moved["resolution"]["path_validation_results"][0]
        self.reject((displacement["end_pose"]["position"], "x", 29.5), (displacement, "model_instance_id", models[A]),
                    (path, "is_valid", False), (path["movement_distance_witness"]["budget"], "total_distance_inches", 0))

    def test_stay_keeps_a_in_place(self):
        placed = self.stayed["movement_endpoint_placement"]["model_placements"][0]
        self.reject((placed["pose"]["position"], "x", 21.75), (self.stayed["transition_batch"], "displacements", [{}]),
                    (self.done["fight_phase_state"]["pile_in_state"], "completed_player_ids", [B]))

    def test_wrong_stratagem_even_when_projection_matches(self):
        for request in (self.next_choice, self.pending):
            use = request["options"][1]
            use["label"] = use["payload"]["catalog_record"]["definition"]["name"] = "Other stratagem"
        with self.assertRaisesRegex(SystemExit, "wrong Hack and Slash"):
            self.verify()

    def test_window_must_match_pending_request(self):
        self.reject((self.window, "request_id", "other"), (self.window, "player_id", A),
                    (self.pending, "actor_id", A), (self.window["stratagem_context"], "timing_window_id", "stale"))

    def test_duplicate_or_discontinuous_events(self):
        self.reject((self.events[4], "event_id", self.events[3]["event_id"]),
                    (self.events[4], "sequence_number", self.events[3]["sequence_number"]),
                    (self.events[1], "event_type", "fight_movement_invalid"))
