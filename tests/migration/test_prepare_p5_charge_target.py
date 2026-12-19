"""Offline controls for selecting one enemy and stopping at the Charge Move proposal."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_charge_target.py")))
fixture = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_charge.py")))
A, B, GAME, UNITS = fixture.A, fixture.B, fixture.GAME, fixture.UNITS
CHARGER, ENEMY = UNITS[B], UNITS[A]


def history(viewer, faces=(3, 6)):
    previous, _, window = fixture.history(viewer, faces)
    started = previous[3]["payload"]
    source, state = started["charge_roll_request"], started["charge_roll_state"]
    source.update(unit_instance_id=CHARGER, player_id=B)
    source["spec"].update(actor_id=B, reason="Charge distance for " + CHARGER)
    state["original_result"]["spec"] = deepcopy(source["spec"])
    value, limit = state["current_total"], float(state["current_total"])
    unmodified = dict(roll_id=state["original_result"]["roll_id"], roll_type="charge_roll", value=value,
                      component_values=list(faces), result_override=None)
    modified = dict(unmodified=unmodified, intrinsic_offset=0, modifiers=[], unbounded_value=value,
                    modified_value=value, final_value=value, applied_modifier_ids=[])
    budget = dict(modified_roll=deepcopy(modified), distance_modifiers=[], maximum_distance_inches=limit, roll_limit=None)
    distances = {ENEMY: 2.25}
    roll = dict(request=source, roll_state=state, value=value, modified_roll=modified, movement_budget=deepcopy(budget),
                reachable_target_distances_inches=distances.copy(), move_available=True, status="move_pending")
    trigger = window["payload"]["stratagem_context"]["trigger_payload"]
    context = dict(game_id=GAME, phase="charge", battle_round=1, unit_instance_id=CHARGER,
                   source_rule_id="gw-11e-core-charge:modified-charge-targets-faq", action_id=trigger["charge_action_id"],
                   charge_roll=roll, movement_budget=budget, reachable_target_distances_inches=distances)
    chosen = dict(option_id="charge-targets:0000", label=ENEMY, payload=dict(context=deepcopy(context), target_ids=[ENEMY]))
    decline = dict(option_id="decline_charge_targets", label="Do not make a Charge move",
                   payload=dict(context=deepcopy(context), target_ids=None))
    identity = dict(actor_id=B, request_id="targets-" + viewer, decision_type="select_charge_targets")
    issued = dict(**identity, payload=context, options=[chosen, decline])
    original = dict(revision=fixture.base.REVISIONS[viewer], decision=check.digest(issued), request=issued["request_id"],
                    summary=dict(roll=roll["value"], limit=limit, distance=2.25), option=chosen["option_id"])
    result = dict(**identity, result_id="chosen-" + viewer, selected_option_id=chosen["option_id"],
                  payload=deepcopy(chosen["payload"]))
    selected = dict(request_id=issued["request_id"], result_id=result["result_id"], unit_instance_id=CHARGER,
                    target_ids=[ENEMY])

    # The movement source is the earlier charging-unit decision. Only target_selection links to this choice.
    move = dict(request_id="move-" + viewer, decision_type="submit_movement_proposal", actor_id=B)
    origin = {key: source[key] for key in ("source_decision_request_id", "source_decision_result_id")}
    bounds = dict(movement_mode="charge", maximum_distance_inches=limit, reachable_target_unit_instance_ids=[ENEMY],
                  charge_move_required_target_unit_instance_ids=[])
    movement = dict(**deepcopy(bounds), source_selected_option_id=CHARGER, target_selection=deepcopy(selected),
                    charge_roll=deepcopy(roll), movement_budget=deepcopy(budget), reachable_target_distances_inches=distances.copy())
    proposal = dict(**move, **origin, game_id=GAME, phase="charge", battle_round=1, unit_instance_id=CHARGER,
                    movement_phase_action="charge_move", proposal_kind="charge_move", placement_kinds=[],
                    spatial_context_hash="b" * 64, context=movement)
    submit = dict(option_id="submit_parameterized_payload", label="Submit Parameterized Payload",
                  payload={"submission_kind": "parameterized"})
    asked = dict(**move, payload={"proposal_request": deepcopy(proposal)}, options=[submit])
    request = dict(**deepcopy(asked), schema_version="decision-request-view-v6-viewer-identities", is_parameterized=True,
                   interaction=dict(schema_version="interaction-descriptor-v2-variants", interaction_kind="path_editor",
                                    submission_kind="parameterized", proposal_kind="charge_move", selected_entity_ids=[CHARGER]))
    pending = dict(**{**fixture.CONTEXT, "active_player_id": B}, **origin, **bounds, request_id=move["request_id"], unit_instance_id=CHARGER,
                   movement_phase_action="charge_move", proposal_kind="charge_move", phase_body_status="charge_move_proposal_required")
    records = [("decision_recorded", dict(record_id="record-" + viewer, request=issued, result=result)),
               ("charge_targets_selected", selected), ("decision_requested", asked), ("charge_move_proposal_requested", pending)]
    events = [dict(event_id=f"{viewer}-{i}", sequence_number=original["revision"] + i, event_type=kind, payload=payload)
              for i, (kind, payload) in enumerate(records, 1)]
    return events, original, request, proposal


class ChargeTargetChecks(unittest.TestCase):
    def setUp(self):
        self.events, self.original, self.request, self.proposal = history(A)
        self.record, self.selected, self.asked, self.pending = (item["payload"] for item in self.events)
        self.result = self.record["result"]
        self.context = self.proposal["context"]

    def verify(self, events=None, *, sync_proposal=False):
        if events is None:
            events = self.events
        request = self.request
        if sync_proposal:
            # Keep the event and both projected copies in agreement to test the underlying selection.
            request = {**request, "payload": {"proposal_request": deepcopy(self.proposal)}}
            events = [*events[:2], {**events[2], "payload": fixture.base.decision(request)}, events[3]]
        check.check_events(events, GAME, self.original, request, self.proposal)

    def reject(self, *changes, sync_proposal=False):
        for row, key, value in changes:
            with self.subTest(key=key, value=value), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                self.verify(sync_proposal=sync_proposal)

    def test_each_viewer_can_verify_its_own_selection_and_pending_move(self):
        for viewer in (A, B):
            for faces in ((1, 2), (3, 6), (6, 6)):
                with self.subTest(viewer=viewer, faces=faces):
                    events, original, request, proposal = history(viewer, faces)
                    check.check_events(events, GAME, original, request, proposal)
        with self.assertRaises(SystemExit):
            self.verify(history(B)[0])

    def test_trigger_must_match_action_not_aliased_request(self):
        issued = {**self.record["request"], "is_parameterized": False}
        context = issued["payload"]
        roll = context["charge_roll"]
        source = roll["request"]
        trigger = dict(charge_action_id=context["action_id"], dice_roll_state=deepcopy(roll["roll_state"]))
        self.assertNotEqual(source["request_id"], context["action_id"])
        check.check_targets(issued, GAME, trigger, source["source_decision_request_id"])
        for stale in ("different-charge", source["request_id"]):
            with self.subTest(stale=stale), self.assertRaises(SystemExit):
                check.check_targets(issued, GAME, {**trigger, "charge_action_id": stale}, source["source_decision_request_id"])

    def test_exact_event_order_and_viewer_revision(self):
        self.reject((self.events[1], "event_id", self.events[0]["event_id"]), (self.events[3], "event_id", ""),
                    (self.events[2], "sequence_number", self.events[1]["sequence_number"]),
                    (self.original, "revision", self.original["revision"] + 1))
        swapped = [self.events[i] for i in (0, 2, 1, 3)]
        swapped = [{**row, "sequence_number": self.original["revision"] + i} for i, row in enumerate(swapped, 1)]
        extra = dict(event_type="charge_move_completed", event_id="extra", payload={},
                     sequence_number=self.events[-1]["sequence_number"] + 1)
        for events in (swapped, self.events[:-1], self.events[1:], [*self.events, extra]):
            with self.subTest(kinds=[e["event_type"] for e in events]), self.assertRaises(SystemExit):
                self.verify(events)

    def test_issued_option_and_recorded_result(self):
        self.reject((self.original, "decision", "changed"), (self.original, "request", "old"),
                    (self.original, "option", "decline_charge_targets"), (self.result, "actor_id", A),
                    (self.result, "decision_type", "select_charging_unit"), (self.result, "request_id", "other"),
                    (self.result, "selected_option_id", "decline_charge_targets"), (self.result, "result_id", ""),
                    (self.result["payload"], "target_ids", [CHARGER]), (self.result["payload"]["context"], "game_id", "old"))
        decline = self.record["request"]["options"][1]
        with patch.dict(self.result, selected_option_id=decline["option_id"], payload=decline["payload"]), self.assertRaises(SystemExit):
            self.verify()

    def test_selection_must_link_to_the_record_and_single_enemy(self):
        for selection in (self.selected, self.context["target_selection"]):
            self.reject((selection, "request_id", "other"), (selection, "result_id", "other"),
                        (selection, "unit_instance_id", ENEMY), (selection, "target_ids", None),
                        (selection, "target_ids", [CHARGER]), (selection, "target_ids", [ENEMY, ENEMY]),
                        sync_proposal=True)

    def test_requested_and_projected_proposal_are_the_same(self):
        self.reject((self.request, "actor_id", A), (self.request, "request_id", "other"),
                    (self.request, "decision_type", "select_charge_targets"), (self.request, "is_parameterized", False),
                    (self.asked["payload"]["proposal_request"], "proposal_kind", "normal_move"),
                    (self.request["payload"]["proposal_request"], "request_id", "other"),
                    (self.proposal, "request_id", "stale"))

    def test_wrong_charge_move_despite_consistent_copies(self):
        self.reject((self.proposal, "proposal_kind", "normal_move"), (self.proposal, "movement_phase_action", "normal_move"),
                    (self.proposal, "game_id", "other"), (self.proposal, "unit_instance_id", ENEMY),
                    (self.proposal, "source_decision_request_id", self.selected["request_id"]),
                    (self.proposal, "source_decision_result_id", self.selected["result_id"]),
                    (self.context, "movement_mode", "normal"), (self.context, "reachable_target_unit_instance_ids", [CHARGER]),
                    (self.context, "reachable_target_distances_inches", {ENEMY: 2.5}),
                    (self.context["charge_roll"], "value", 8), (self.context["movement_budget"], "maximum_distance_inches", 8.0),
                    (self.context, "maximum_distance_inches", 8.0), sync_proposal=True)

    def test_last_event_and_prepared_summary_bound_the_move(self):
        self.reject((self.pending, "request_id", "different"), (self.pending, "unit_instance_id", ENEMY),
                    (self.pending, "reachable_target_unit_instance_ids", [CHARGER]), (self.pending, "maximum_distance_inches", 8.0),
                    (self.pending, "proposal_kind", "normal_move"), (self.original["summary"], "roll", 8),
                    (self.original["summary"], "limit", 8.0), (self.original["summary"], "distance", 2.5))


if __name__ == "__main__":
    unittest.main()
