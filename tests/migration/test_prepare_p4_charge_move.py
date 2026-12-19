"""Synthetic event controls for one Charge Move through the next pending stratagem."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p4_charge_move.py")))
target = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_charge_target.py")))
A, B, GAME = target.A, target.B, target.GAME
CHARGER, ENEMY = target.CHARGER, target.ENEMY
MODEL, OTHER = target.check.rect.MODELS[B], target.check.rect.MODELS[A]
CONTEXT = dict(game_id=GAME, battle_round=1, phase="charge", active_player_id=B)
SUBMIT = "submit_parameterized_payload"


def pose(x):
    return dict(position=dict(x=x, y=57.46, z=0.0), facing=dict(degrees=180.0))


def completion(result):
    request_id, result_id = result["request_id"], result["result_id"]
    witness = result["payload"]["witness"]
    start, end = witness["model_paths"][0]["poses"]
    displacement = dict(model_instance_id=MODEL, displacement_kind="charge_move", source_phase="charge",
                        source_step="charge_move", source_rule_id=None, source_event_id=None,
                        start_pose=deepcopy(start), end_pose=deepcopy(end), path_witness=deepcopy(witness))
    movement = dict(model_instance_id=MODEL, movement_mode="charge", maximum_distance_inches=9.0,
                    start_pose=deepcopy(start), end_pose=deepcopy(end))
    distances = dict(target_distances_before_inches={ENEMY: 2.25}, target_distances_after_inches={ENEMY: 0.5},
                     engaged_target_unit_instance_ids=[ENEMY])
    effect = dict(effect_id="effect-" + result_id, source_rule_id="core-rules:charge:fights-first", owner_player_id=B,
                  target_unit_instance_ids=[CHARGER], started_battle_round=1, started_phase="charge",
                  expiration=dict(expiration_kind="end_turn", player_id=B, phase=None, battle_round=1),
                  effect_payload=dict(effect_kind="charge_grants_fights_first", proposal_request_id=request_id,
                                      decision_result_id=result_id))
    return dict(**CONTEXT, request_id=request_id, result_id=result_id, proposal_request_id=request_id,
                phase_body_status="charge_move_completed", movement_mode="charge", unit_instance_id=CHARGER,
                maximum_distance_inches=9.0, selected_target_unit_instance_ids=[ENEMY],
                proposal_validation=dict(proposal_request_id=request_id, proposal_kind="charge_move",
                                         is_valid=True, status="valid", violations=[]),
                transition_batch=dict(placements=[], removals=[], displacements=[displacement]),
                model_movements=[movement],
                endpoint_witness=dict(**distances, selected_target_unit_instance_ids=[ENEMY],
                                      non_target_engaged_unit_instance_ids=[]), persisting_effect=effect)


def next_decision(viewer, completed_id):
    # Use opaque viewer aliases and independent copies at the event and projection boundaries.
    trigger = dict(trigger_event_id=completed_id, triggering_unit_instance_id=CHARGER)
    context = dict(**CONTEXT, player_id=B, trigger_kind="after_unit_ends_charge_move",
                   timing_window_id="timing-" + viewer, trigger_payload=trigger)
    participant = "participant-" + viewer
    choice = dict(option_id="impact-" + viewer, label="Crushing Impact", payload=dict(context=deepcopy(context)))
    decline = dict(option_id="decline_stratagem_window", label="Decline Stratagem Window", payload={})
    asked = dict(request_id="next-" + viewer, decision_type="use_stratagem", actor_id=B, options=[choice, decline],
                 payload=dict(timing_participant_id=participant, stratagem_context=deepcopy(context)))
    request = dict(**deepcopy(asked), schema_version="decision-request-view-v6-viewer-identities", is_parameterized=False)
    opened = dict(**CONTEXT, player_id=B, request_id=asked["request_id"], timing_participant_id=participant,
                  stratagem_context=context)
    return asked, request, opened


def history(viewer):
    previous, _, _, _ = target.history(viewer)
    issued = previous[2]["payload"]
    original = dict(revision=previous[-1]["sequence_number"], request=issued["request_id"],
                    decision=target.check.digest(issued), summary=dict(roll=9, limit=9.0, distance=2.25))
    path = dict(model_id=MODEL, poses=[pose(31.25), pose(29.5)])
    payload = dict(proposal_request_id=issued["request_id"], proposal_kind="charge_move", movement_phase_action="charge_move",
                   movement_mode="charge", unit_instance_id=CHARGER, charge_target_unit_instance_ids=[ENEMY],
                   witness=dict(model_paths=[path]))
    result = dict(actor_id=B, decision_type="submit_movement_proposal", request_id=issued["request_id"],
                  result_id="moved-" + viewer, selected_option_id=SUBMIT, payload=payload)
    record = dict(record_id="move-record-" + viewer, request=issued, result=result)
    ids = [f"charge-{viewer}-{i}" for i in range(4)]
    asked, request, opened = next_decision(viewer, ids[1])
    rows = [("decision_recorded", record), ("charge_move_completed", completion(result)),
            ("decision_requested", asked), ("move_completed_stratagem_window_opened", opened)]
    events = [dict(event_id=ids[i], sequence_number=original["revision"] + i + 1, event_type=kind, payload=body)
              for i, (kind, body) in enumerate(rows)]
    return events, original, request


class ChargeMoveChecks(unittest.TestCase):
    def setUp(self):
        self.events, self.original, self.request = history(A)
        self.record, self.completed, self.asked, self.opened = (event["payload"] for event in self.events)
        self.result = self.record["result"]
        self.payload = self.result["payload"]
        self.path = self.payload["witness"]["model_paths"][0]
        self.batch = self.completed["transition_batch"]
        self.displacement = self.batch["displacements"][0]

    def verify(self, events=None):
        check.check_events(self.events if events is None else events, GAME, self.original, self.request)

    def reject(self, *changes):
        for row, key, value in changes:
            with self.subTest(key=key, value=value), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                self.verify()

    def test_both_player_histories_stop_before_the_stratagem(self):
        for viewer in (A, B):
            with self.subTest(viewer=viewer):
                events, original, request = history(viewer)
                check.check_events(events, GAME, original, request)
        with self.assertRaises(SystemExit):
            self.verify(history(B)[0])

    def test_only_one_record_and_completion_in_viewer_order(self):
        self.reject((self.events[2], "sequence_number", self.events[1]["sequence_number"]),
                    (self.events[3], "event_id", self.events[0]["event_id"]), (self.events[0], "event_id", ""),
                    (self.original, "revision", self.original["revision"] + 1),
                    (self.events[1], "event_type", "charge_move_invalid"),
                    (self.events[1], "event_type", "charge_move_declined"))
        for indices in ((1, 0, 2, 3), (0, 2, 3), (0, 1, 2), (0, 1, 2, 3, 0)):
            items = [{**self.events[i], "sequence_number": self.original["revision"] + n}
                     for n, i in enumerate(indices, 1)]
            with self.subTest(order=indices), self.assertRaises(SystemExit):
                self.verify(items)

    def test_committed_request_and_result_identity(self):
        self.reject((self.original, "decision", "stale"), (self.original, "request", "other"),
                    (self.record["request"], "actor_id", A), (self.result, "actor_id", A),
                    (self.result, "request_id", "other"), (self.result, "result_id", ""),
                    (self.result, "decision_type", "select_charge_targets"),
                    (self.result, "selected_option_id", "decline_charge_targets"),
                    (self.payload, "proposal_request_id", "stale"), (self.payload, "proposal_kind", "normal_move"),
                    (self.payload, "unit_instance_id", ENEMY), (self.payload, "movement_phase_action", "normal_move"),
                    (self.payload, "movement_mode", "normal"), (self.payload, "charge_target_unit_instance_ids", []),
                    (self.payload, "charge_target_unit_instance_ids", [CHARGER]),
                    (self.payload, "charge_target_unit_instance_ids", [ENEMY, ENEMY]))

    def test_committed_path_has_exactly_one_issued_model_and_two_poses(self):
        start, end = self.path["poses"]
        self.reject((self.path, "model_id", OTHER), (self.path, "poses", [end, start]),
                    (self.path, "poses", [start, pose(30.0), end]), (self.path, "poses", [start]),
                    (self.payload["witness"], "model_paths", [self.path, self.path]),
                    (start["position"], "x", 31.0), (end["position"], "x", 29.25), (end["position"], "z", 1.0),
                    (end["position"], "y", 57.45), (end["facing"], "degrees", 0.0))

    def test_boolean_is_not_a_coordinate_in_any_recorded_pose(self):
        move = self.completed["model_movements"][0]
        change = self.displacement
        for positions in (self.path["poses"], change["path_witness"]["model_paths"][0]["poses"],
                          [move["start_pose"], move["end_pose"]], [change["start_pose"], change["end_pose"]]):
            for point in positions:
                self.reject((point["position"], "z", False))

    def test_completed_move_matches_source_and_result(self):
        done = self.completed
        self.reject((done, "game_id", "other"), (done, "battle_round", 2), (done, "active_player_id", A),
                    (done, "phase", "movement"), (done, "phase_body_status", "charge_move_declined"),
                    (done, "request_id", "stale"), (done, "proposal_request_id", "other"), (done, "result_id", "other"),
                    (done, "unit_instance_id", ENEMY), (done, "movement_mode", "normal"),
                    (done, "maximum_distance_inches", 8.0), (self.original["summary"], "limit", 8.0),
                    (done, "selected_target_unit_instance_ids", [CHARGER]),
                    (done["proposal_validation"], "is_valid", False),
                    (done["proposal_validation"], "proposal_request_id", "other"))

    def test_authoritative_movement_and_displacement_match_the_recorded_path(self):
        move = self.completed["model_movements"][0]
        change = self.displacement
        self.reject((move, "model_instance_id", OTHER), (move, "movement_mode", "normal"),
                    (move, "start_pose", pose(31.0)), (move, "end_pose", pose(30.0)),
                    (self.batch, "placements", [{}]), (self.batch, "removals", [{}]),
                    (self.batch, "displacements", [change, change]), (change, "model_instance_id", OTHER),
                    (change, "displacement_kind", "normal_move"), (change, "source_phase", "movement"),
                    (change, "source_step", "normal_move"), (change, "start_pose", pose(30.0)),
                    (change, "end_pose", pose(29.0)), (change["path_witness"]["model_paths"][0], "model_id", OTHER),
                    (change["path_witness"]["model_paths"][0], "poses", [pose(31.25), pose(30.0), pose(29.5)]))
        # Consistent duplicate paths must still match the independently expected destination.
        with patch.dict(self.path, poses=[pose(31.25), pose(30.0)]), self.assertRaises(SystemExit):
            self.events[1]["payload"] = completion(self.result)
            self.verify()

    def test_target_engagement_and_fights_first_link_to_this_move(self):
        endpoint = self.completed["endpoint_witness"]
        effect = self.completed["persisting_effect"]
        bonus = effect["effect_payload"]
        self.reject((endpoint, "selected_target_unit_instance_ids", [CHARGER]),
                    (endpoint, "engaged_target_unit_instance_ids", []),
                    (endpoint, "non_target_engaged_unit_instance_ids", ["other"]),
                    (effect, "owner_player_id", A), (effect, "target_unit_instance_ids", [ENEMY]),
                    (bonus, "effect_kind", "other"), (bonus, "proposal_request_id", "stale"),
                    (bonus, "decision_result_id", "stale"))

    def test_next_window_corresponds_to_this_completion(self):
        self.reject((self.opened, "request_id", "unrelated"), (self.opened, "player_id", A),
                    (self.request, "actor_id", A), (self.request, "request_id", "old"),
                    (self.asked, "decision_type", "select_charging_unit"),
                    (self.opened["stratagem_context"]["trigger_payload"], "trigger_event_id", "other"))
        for key, value in (("trigger_kind", "after_dice_roll"), ("trigger_event_id", self.events[0]["event_id"]),
                           ("triggering_unit_instance_id", ENEMY)):
            context = deepcopy(self.opened["stratagem_context"])
            row = context if key == "trigger_kind" else context["trigger_payload"]
            row[key] = value
            with self.subTest(key=key), patch.dict(self.opened, stratagem_context=context), \
                    patch.dict(self.asked["payload"], stratagem_context=context), \
                    patch.dict(self.request["payload"], stratagem_context=context), self.assertRaises(SystemExit):
                self.verify()


if __name__ == "__main__":
    unittest.main()
