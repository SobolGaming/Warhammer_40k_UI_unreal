"""Synthetic Standard 49.5.0 player views for A Fixed and B Tactical."""

import io
import json
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_redeploy495.py"))))
probe, A, B, GAME, BASE, SESSION = prior.probe, prior.A, prior.B, prior.GAME, prior.BASE, prior.SESSION
SCOUT, DEEP, VEHICLE = probe.SCOUT[A], probe.DEEP, probe.VEHICLE
TURN = dict(game_id=GAME, active_player_id=A, battle_round=1)
COMMAND = dict(TURN, phase="command")
MOVE = dict(TURN, phase="movement")
RULE = "gw-11e-core-rules:movement-phase:move-units-step"
STOPS = {4: "--after-fixed-prebattle", 5: "--after-scout-selection", 6: "--verify-fixed-move"}


def command_end(add, viewer):
    inventory = []
    for unit in (DEEP, SCOUT, VEHICLE):
        n = len(prior.UNITS[unit])
        wounds = 12 if unit == VEHICLE else None
        strength = dict(player_id=A, unit_instance_id=unit, starting_model_count=n, current_model_count=n,
                        is_below_starting_strength=False, is_at_half_strength=False, is_below_half_strength=False,
                        single_model_starting_wounds=wounds, single_model_wounds_remaining=wounds)
        inventory.append(dict(component_unit_instance_ids=[unit], unit_instance_id=unit,
                              is_battle_shocked=False, eligibility_reasons=[], forced_test_applications=[],
                              below_half_strength_context=strength))
    add("battle_shock_step_snapshot_created", dict(COMMAND, battle_shock_phase_start_unit_ids=[],
                                                  battle_shock_candidate_inventory=inventory))
    add("battle_shock_step_completed", dict(COMMAND, battle_shock_test_count=0, battle_shock_results=[],
                                           completed_battle_shock_test_request_ids=[]))

    def window(i, trigger, phase, step, source="core-rules-lifecycle-timing"):
        descriptor = dict(descriptor_id=f"desc-{i}", source_rule_id=source, source_step=step, phase=phase,
                          trigger_kind=trigger, metadata=None)
        data = dict(TURN, phase=phase, descriptor=descriptor, trigger_event_id=None,
                    window_id=f"view-window-{BASE[viewer] + i:064x}")
        for event in ("timing_window_opened", "timing_window_resolved"):
            add(event, dict(timing_window=data, resolution_order=["non_mission_rules", "mission_rules"] if i == 4 else []))

    window(3, "during_phase", "command", "command_abilities", "rule:08:08.04:1")
    add("end_boundary_objective_control_determined", dict(game_id=GAME, battle_round=1, phase="command",
        record_ids=["control"], source_rule_id="gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first"))
    window(4, "end_phase", "command", "command")
    if viewer == A:
        checkpoint = dict(COMMAND, schema_version="primary-mission-boundary-checkpoint-v1", player_id=A,
                          active_primary_marker_jsons=[], boundary_kind="primary_scoring_commit",
                          active_secondary_mission_ids=["assassination", "bring-it-down"])
        add("primary_scoring_commit_checkpoint_recorded", dict(scoring_player_id=A, scoring_boundary_kind="ordinary",
            objective_control_record_id="control", checkpoint=checkpoint))
    add("battle_phase_completed", dict(TURN, completed_phase="command", next_phase="movement",
                                       phase_body_status="command_phase_complete"))
    window(5, "start_phase", "movement", "movement")
    add("movement_phase_entered", MOVE)


def movement(viewer, count, add):
    def units(ids):
        labels = {DEEP: "CORE Deep Strike Unit", SCOUT: "CORE Intercessor-like Infantry", VEHICLE: "CORE Vehicle Monster"}
        return [dict(option_id=u, label=labels[u], payload=dict(
            component_unit_instance_ids=[u], model_instance_ids=prior.UNITS[u][:], unit_instance_id=u,
            unit_location="battlefield" if u != VEHICLE else "strategic_reserves")) for u in ids]

    hold = dict(unit_instance_id=SCOUT, movement_phase_action="remain_stationary", movement_inches=0,
                model_movements=[], witness=None)
    actions = [dict(option_id="advance", label="Advance", payload=dict(
                   unit_instance_id=SCOUT, movement_phase_action="advance", movement_mode="advance")),
               dict(option_id="normal_move", label="Normal Move", payload=dict(
                   unit_instance_id=SCOUT, movement_phase_action="normal_move", movement_mode="normal")),
               dict(option_id="remain_stationary", label="Remain Stationary", payload=hold)]
    stages = [units([DEEP, SCOUT, VEHICLE]), actions, units([DEEP, VEHICLE])]
    for n in range(4, count + 1):
        key = BASE[viewer] + n
        action = n == 5
        options = stages[n - 4]
        payload = dict(MOVE, source_rule_id=RULE)
        if action:
            payload["unit_instance_id"] = SCOUT
        request = dict(actor_id=A, request_id=f"view-request-{key:064x}", options=options, payload=payload,
                       decision_type="select_movement_action" if action else "select_movement_unit")
        add("decision_requested", request)
        if n == count:
            return request
        ids = dict(request_id=request["request_id"], result_id=f"view-result-{key:064x}")
        choice = options[2 if action else 1]
        result = dict(ids, actor_id=A, decision_type=request["decision_type"], selected_option_id=choice["option_id"],
                      payload=deepcopy(choice["payload"]))
        add("decision_recorded", dict(record_id=f"view-record-{key:064x}", request=request, result=result))
        if action:
            add("movement_activation_completed", dict(MOVE, **ids, **hold, phase_body_status="activation_complete"))
        else:
            add("movement_unit_selected", dict(payload, **ids, unit_instance_id=SCOUT, unit_location="battlefield",
                                               phase_body_status="unit_selected"))


def replies(viewer, count, deep_first=False):
    meta, data, delta = prior.replies(viewer, min(count, 4), deep_first)
    view = data["projection"]
    view["mission_setup"].update(attacker_player_id=A, defender_player_id=B, battlefield_layout_id=probe.LAYOUT,
        mission_pool_entry_id="mission-" + probe.LAYOUT, primary_mission_assignments=[
            dict(player_id=A, force_disposition_id="take-and-hold", primary_mission_id="primary-immovable-object"),
            dict(player_id=B, force_disposition_id="purge-the-foe", primary_mission_id="primary-unstoppable-force")])
    choices = view["public_secondary_mission_choices"]
    choices[0].update(mode="fixed", fixed_mission_ids=["assassination", "bring_it_down"])
    choices[1].update(mode="tactical", fixed_mission_ids=[])
    for card, key in zip(view["public_secondary_mission_card_states"], ("assassination", "bring-it-down"), strict=True):
        card.update(player_id=A, secondary_mission_id=key)
    if count == 0:
        return meta, data, delta
    events = delta["events"]
    events.pop()  # Fixed has no Tactical draw.

    def add(kind, payload):
        n = BASE[viewer] + len(events) + 1
        events.append(dict(event_id=f"view-event-{n:064x}", sequence_number=n, event_type=kind, payload=deepcopy(payload)))

    command_end(add, viewer)
    issued = movement(viewer, count, add)
    ids = [o["option_id"] for o in issued["options"]]
    action = count == 5
    kind = "finite_option_list" if action else "entity_selection"
    selected = [SCOUT] if action else []
    label = "Confirm Option" if action else "Confirm Selection"
    inputs = ["selected_option"] if action else ["selected_entities"]
    ui = view["pending_decision"]["interaction"]
    ui.update(interaction_kind=kind, display_hints=dict(confirm_label=label, decline_label=None),
              required_inputs=inputs, selected_entity_ids=selected)
    ui["submission_variants"][0].update(display_label=label, interaction_kind=kind, required_inputs=inputs[:])
    ui["constraints"].update(candidate_option_ids=ids, entity_kinds=[] if action else ["unit"], placement_kinds=[],
        maximum_distance_in=None, minimum_enemy_distance_in=None, may_enter_engagement_range=None,
        must_preserve_coherency=None, exact_model_count=None)
    view["pending_decision"].update(issued)
    view["current_battle_phase"] = "movement"
    refs = [] if action else [dict(reference_kind="decision_option", reference_id=o) for o in ids]
    view["battlefield_view"]["interaction"].update(request_id=issued["request_id"], legal_candidate_refs=refs,
                                                  selected_or_acting_entity_ids=selected[:])
    meta["lifecycle_status"].update(pending_request_id=issued["request_id"], decision_type=issued["decision_type"])
    revision = events[-1]["sequence_number"]
    cursor = f"{revision:064d}"
    view["projection_state_hash"] = f"{revision:064x}"
    for obj in (meta, data):
        obj.update(projection_state_hash=view["projection_state_hash"], event_cursor=cursor, session_revision=revision)
    delta.update(projection_state_hash=view["projection_state_hash"], to_revision=revision, next_cursor=cursor)
    return meta, data, delta


class FixedMove495(unittest.TestCase):
    get = prior.Redeploy495.get

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=SESSION))
        self.stage(0)
        self.saved = probe.prepare(fixed=True)

    def stage(self, count, deep_first=False):
        self.responses = {viewer: replies(viewer, count, deep_first) for viewer in (A, B)}

    def test_both_deployment_orders_and_stops(self):
        for deep_first in (True, False):
            self.stage(0, deep_first)
            saved = probe.prepare(fixed=True)
            self.assertEqual(self.calls[-4:], [A, A, B, B])
            for count, expected in ((4, [43, 42]), (5, [46, 45]), (6, [49, 48])):
                self.stage(count, deep_first)
                self.assertEqual([len(reply[2]["events"]) for reply in self.responses.values()], expected)
                probe.verify(saved, count, fixed=True)
                self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_receipt_and_mission_paths_cannot_mix(self):
        self.calls.clear()
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 4)
        with self.assertRaises(SystemExit):
            probe.verify(dict(self.saved, fixed_player=B), 4, fixed=True)
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 3, fixed=True)
        self.assertFalse(self.calls)
        for viewer in (A, B):
            self.stage(0)
            self.responses[viewer][1]["projection"]["public_secondary_mission_choices"][1]["mode"] = "fixed"
            with self.assertRaises(SystemExit):
                probe.prepare(fixed=True)
            self.stage(4)
            self.responses[viewer][1]["projection"]["public_secondary_mission_card_states"][0]["player_id"] = B
            with self.assertRaises(SystemExit):
                probe.verify(self.saved, 4, fixed=True)

    def test_fixed_pairs_are_ordered_and_specific_to_each_owner(self):
        for viewer in (A, B):
            for fixed, fixture, owner, missions, cards in (
                    (True, replies, 0, ["bring_it_down", "cleanse"], ["bring-it-down", "cleanse"]),
                    (False, prior.replies, 1, ["assassination", "bring_it_down"], ["assassination", "bring-it-down"])):
                self.responses[viewer] = fixture(viewer, 0)
                choice = self.responses[viewer][1]["projection"]["public_secondary_mission_choices"][owner]
                for pair in (missions, choice["fixed_mission_ids"][::-1]):
                    with patch.dict(choice, fixed_mission_ids=pair), self.assertRaisesRegex(
                            SystemExit, "unexpected public missions"):
                        probe.snapshot(SESSION, viewer, 0, fixed=fixed)
                self.responses[viewer] = fixture(viewer, 4)
                view = self.responses[viewer][1]["projection"]
                active = view["public_secondary_mission_card_states"]
                swapped = [dict(row, secondary_mission_id=key) for row, key in zip(active, cards, strict=True)]
                for rows in (swapped, active[::-1]):
                    with patch.dict(view, public_secondary_mission_card_states=rows), self.assertRaisesRegex(
                            SystemExit, "unexpected active cards"):
                        probe.snapshot(SESSION, viewer, 4, fixed=fixed)

    def test_stops_are_distinct(self):
        for actual in STOPS:
            self.stage(actual)
            for expected in STOPS:
                if actual != expected:
                    with self.assertRaises(SystemExit):
                        probe.verify(self.saved, expected, fixed=True)
            self.stage(actual, True)
            with self.assertRaises(SystemExit):
                probe.verify(self.saved, actual, fixed=True)

    def test_wrong_projection_or_offer(self):
        for viewer in (A, B):
            for count in STOPS:
                for case in range(18):
                    with self.subTest(viewer=viewer, count=count, case=case), self.assertRaises(SystemExit):
                        self.stage(count)
                        meta, data, _ = self.responses[viewer]
                        view = data["projection"]
                        pending = view["pending_decision"]
                        ui = pending["interaction"]
                        board = view["battlefield_view"]
                        rows = board["authoritative"]["models_by_id"]
                        target, change = [
                            (meta, dict(engine_build_id="other")), (meta["visibility"], dict(omniscient=True)),
                            (view["mission_setup"], dict(attacker_player_id=B)), (view, dict(battle_round=True)),
                            (view, dict(active_player_id=B)), (pending, dict(is_parameterized=True)),
                            (pending["payload"], dict(phase="command")), (pending, dict(actor_id=B)),
                            (pending["options"][-1]["payload"], dict(unit_location="battlefield")),
                            (ui, dict(selected_entity_ids=[DEEP])), (ui["constraints"], dict(candidate_option_ids=[])),
                            (ui["submission_variants"][0], dict(display_label="Submit")),
                            (board["interaction"], dict(legal_candidate_refs=[{}])),
                            (rows[prior.UNITS[SCOUT][2]]["pose"], dict(facing_degrees=180)),
                            (rows[prior.UNITS[VEHICLE][0]], dict(state="placed")),
                            (view["public_command_point_ledgers"][0], dict(command_points=0)),
                            (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                            (view, dict(public_stratagem_use_records=[{}])),
                        ][case]
                        target.update(change)
                        probe.verify(self.saved, count, fixed=True)

    def test_incomplete_or_wrong_history(self):
        for viewer in (A, B):
            for case in range(23):
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.stage(6)
                    delta = self.responses[viewer][2]
                    events = delta["events"]
                    payload = [e["payload"] for e in events]
                    unit, selection, action, result, held = payload[-6:-1]
                    target, change = [
                        (delta, dict(has_more=True)), (delta, dict(supplied_cursor="0" * 64)),
                        (events[-1], dict(event_type="decision_recorded")),
                        (events[-2], dict(sequence_number=0)), (events[-3], dict(event_id=events[-1]["event_id"])),
                        (payload[30], dict(battle_shock_candidate_inventory=[])),
                        (payload[31], dict(battle_shock_test_count=1)),
                        (payload[32]["timing_window"]["descriptor"], dict(trigger_kind="start_phase")),
                        (payload[34], dict(record_ids=["other", "control"])),
                        (payload[-11], dict(next_phase="shooting")), (payload[-8], dict(active_player_id=B)),
                        (payload[-7]["options"][1], dict(option_id=DEEP)),
                        (unit["result"], dict(selected_option_id=VEHICLE)), (selection, dict(unit_location="reserves")),
                        (action, dict(actor_id=B)), (result["result"], dict(selected_option_id="normal_move")),
                        (result["result"]["payload"], dict(witness={})), (result, dict(record_id=unit["record_id"])),
                        (held, dict(request_id=selection["request_id"])), (held, dict(result_id=selection["result_id"])),
                        (held, dict(model_movements=[{}])), (held, dict(movement_inches=1)),
                        (payload[-1], dict(options=payload[-7]["options"])),
                    ][case]
                    target.update(change)
                    probe.verify(self.saved, 6, fixed=True)

    def test_scoring_checkpoint_is_a_only(self):
        for change in (dict(player_id=B), dict(active_secondary_mission_card_jsons=[]),
                       dict(active_secondary_mission_ids=[]),
                       dict(active_secondary_mission_ids=["bring-it-down", "cleanse"])):
            self.stage(4)
            self.responses[A][2]["events"][37]["payload"]["checkpoint"].update(change)
            with self.assertRaises(SystemExit):
                probe.verify(self.saved, 4, fixed=True)
        self.stage(4)
        a, b = (self.responses[p][2]["events"] for p in (A, B))
        b[37].update(event_type=a[37]["event_type"], payload=a[37]["payload"])
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 4, fixed=True)

    def test_cli_reads_one_private_receipt(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        path = root / ("p4rd495-" + "a" * 32 + ".json")
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        probe.run(["--prepare-fixed", str(path)])
        for count, flag in STOPS.items():
            self.stage(count)
            probe.run([flag, str(path)])
            self.assertEqual(json.loads(path.read_bytes()), self.saved)
        self.assertIn("unanswered second Movement choice", output.getvalue())
        for secret in ("synthetic", SESSION, "view-request-"):
            self.assertNotIn(secret, output.getvalue())
        with self.assertRaises(SystemExit):
            probe.run(["--verify-prebattle", str(path)])


if __name__ == "__main__":
    unittest.main()
