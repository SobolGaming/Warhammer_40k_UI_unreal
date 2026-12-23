"""Synthetic player GETs for the two remaining holds and B's unanswered Fire Overwatch."""

import io
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

first = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_fixed_move495.py"))))
probe, A, B, GAME = first.probe, first.A, first.B, first.GAME
DEEP, VEHICLE, MOVE = first.DEEP, first.VEHICLE, first.MOVE
HOLD = "remain_stationary"
REACTION = "submit_stratagem_target_proposal"
STEP = "end_movement_phase_reactions"
STOPS = {7: "--after-second-selection", 8: "--after-second-hold",
         9: "--after-last-selection", 10: "--verify-fixed-holds"}


def reaction_offer(alias, add):
    add("move_units_completed", dict(MOVE, step="move_units", phase_body_status="move_units_complete",
                                     unarrived_reserve_count=1))
    add("end_boundary_objective_control_determined", dict(game_id=GAME, battle_round=1, phase="movement",
        record_ids=[alias("record", 10)],
        source_rule_id="gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first"))
    end = dict(descriptor_id=f"timing-window:{GAME}:round-01:turn:player-a:phase:movement:end:descriptor",
               trigger_kind="end_phase", phase="movement", source_rule_id="core-rules-lifecycle-timing",
               source_step="movement", metadata=None)
    add("timing_window_opened", dict(timing_window=dict(MOVE, window_id=alias("window", 6), descriptor=end,
        trigger_event_id=None), resolution_order=["non_mission_rules", "mission_rules"]))
    key = alias("request", 10)
    window = alias("window", 7)
    trigger = dict(trigger_window="end_opponent_movement_phase", timing_window_id=window)
    descriptor = dict(descriptor_id="core-fire-overwatch-end-opponent-movement", trigger_kind="end_phase",
                      source_step=STEP, phase="movement", source_rule_id="core:fire-overwatch", metadata=trigger)
    timing = dict(MOVE, window_id=window, descriptor=descriptor, trigger_event_id=None)
    reaction = dict(timing_window=timing, blocks_parent=True, eligible_player_ids=[B])
    add("reaction_window_opened", dict(request_id=key, parent_phase="movement", parent_step=STEP,
                                       reaction_window=reaction))
    rule = dict(name="Fire Overwatch", stratagem_id="fire-overwatch", handler_id="core:fire-overwatch",
                source_id="gw-11e-core-stratagems:core:fire-overwatch", category="strategic_ploy", command_point_cost=1,
                target_descriptor="One friendly unengaged unit (excluding TITANIC units).",
                when_descriptor="End of your opponent\u2019s Movement phase.",
                effect_descriptor="Your unit shoots using Snap Shooting (15.09).",
                restrictions_descriptor="matched play same stratagem per phase",
                timing=dict(trigger_kind="end_phase", timing_window_id=None, phase="movement"),
                target_spec=dict(enumerable=False, target_kind="friendly_unit", required_keywords=[],
                    required_keywords_any=[], required_faction_keywords=[], excluded_keywords=[],
                    excluded_faction_keywords=[], target_policy_id="out_of_phase_shooting_unit"),
                restriction_policy=dict(once_per_turn=False, once_per_battle=False, same_stratagem_per_phase=True,
                    same_unit_target_per_phase=True, once_per_target_per_phase=False, allow_battle_shocked_targets=False),
                eligible_roll_types=[], effect_payload=None)
    catalog = dict(record_id=alias("record", 11), availability_kind="core", disabled=False, detachment_id=None,
                   definition=rule)
    context = dict(MOVE, player_id=B, trigger_kind="end_phase", timing_window_id=window, trigger_payload=trigger.copy())
    target = dict(request_id=key, actor_id=B, decision_type=REACTION, proposal_kind="stratagem_target_binding",
                  context=context, catalog_record=catalog, target_binding=None, effect_selection=None)
    handler = dict(declinable=True, proposal_request=target)
    payload = dict(handler, handler_payload=deepcopy(handler), interrupts_parent=True, reaction_window=reaction,
                   parent=dict(phase="movement", step=STEP))
    option = dict(option_id="submit_parameterized_payload", label="Submit Parameterized Payload",
                  payload=dict(submission_kind="parameterized"))
    return dict(request_id=key, actor_id=B, decision_type=REACTION, payload=payload, options=[option])


def action_offer(key, unit):
    hold = dict(unit_instance_id=unit, movement_phase_action=HOLD, movement_inches=0, model_movements=[], witness=None)
    if unit == VEHICLE:
        hold["unit_location"] = "strategic_reserves"
        options = [dict(option_id="ingress", label="Ingress", payload=dict(unit_instance_id=unit,
            unit_location="strategic_reserves", movement_phase_action="ingress", reserve_kind="strategic_reserves",
            reserve_origin="declare_battle_formations"))]
    else:
        options = [dict(option_id=kind, label=label, payload=dict(
            unit_instance_id=unit, movement_phase_action=kind, movement_mode=mode))
            for kind, label, mode in (("advance", "Advance", "advance"), ("normal_move", "Normal Move", "normal"))]
    options.append(dict(option_id=HOLD, label="Remain Stationary", payload=hold))
    return dict(actor_id=A, request_id=key, decision_type="select_movement_action",
                payload=dict(MOVE, unit_instance_id=unit, source_rule_id=first.RULE), options=options)


def replies(viewer, count, vehicle_first=False, deep_deployed_first=False):
    meta, data, delta = first.replies(viewer, 6, deep_deployed_first)
    events = delta["events"]
    base = first.BASE[viewer]

    def alias(kind, index):
        return f"view-{kind}-{base + index:064x}"

    def add(kind, body):
        n = len(events) + 1
        events.append(dict(event_id=alias("event", n), sequence_number=base + n,
                           event_type=kind, payload=deepcopy(body)))

    order = (VEHICLE, DEEP) if vehicle_first else (DEEP, VEHICLE)
    for n in range(6, count):
        issued = events[-1]["payload"]
        unit = order[(n - 6) // 2]
        action = n in (7, 9)
        choice = HOLD if action else unit
        selected = next(o["payload"] for o in issued["options"] if o["option_id"] == choice)
        ids = dict(request_id=issued["request_id"], result_id=alias("result", n))
        result = dict(ids, actor_id=A, decision_type=issued["decision_type"], selected_option_id=choice,
                      payload=deepcopy(selected))
        add("decision_recorded", dict(record_id=alias("record", n), request=issued, result=result))
        if action:
            add("movement_activation_completed", dict(MOVE, **ids, **selected, phase_body_status="activation_complete"))
            if n == 9:
                following = reaction_offer(alias, add)
            else:
                last = deepcopy(events[-6]["payload"])
                last["options"] = [o for o in last["options"] if o["option_id"] == order[1]]
                last["request_id"] = alias("request", 8)
                following = last
        else:
            add("movement_unit_selected", dict(MOVE, **ids, phase_body_status="unit_selected",
                unit_instance_id=unit, unit_location=selected["unit_location"], source_rule_id=first.RULE))
            following = action_offer(alias("request", n + 1), unit)
        add("decision_requested", following)

    request = deepcopy(events[-1]["payload"])
    view = data["projection"]
    pending = view["pending_decision"]
    pending.update(request)
    ui = pending["interaction"]
    variant = ui["submission_variants"][0]
    ids = [o["option_id"] for o in pending["options"]]
    ui["constraints"].update(candidate_option_ids=ids)
    if count in (7, 9):
        fields = dict(interaction_kind="finite_option_list", required_inputs=["selected_option"])
        ui.update(fields, selected_entity_ids=[request["payload"]["unit_instance_id"]])
        ui["constraints"]["entity_kinds"] = []
        ui["display_hints"]["confirm_label"] = "Confirm Option"
        variant.update(deepcopy(fields), display_label="Confirm Option")
    if count == 10:
        pending["is_parameterized"] = True
        view["pending_proposal"] = deepcopy(request["payload"]["proposal_request"])
        schema = "proposal-payload.schema.json#/$defs/stratagem_target_submission"
        ui.update(submission_kind="parameterized", proposal_kind="stratagem_target_binding")
        ui["constraints"].update(entity_kinds=["target"], submission_schema_ref="parameterized-submission.schema.json",
                                 proposal_schema_ref=schema)
        variant.update(variant_id="stratagem_target_binding", proposal_schema_ref=schema)
    refs = [dict(reference_kind="decision_option", reference_id=o) for o in ids] if count in (8, 10) else []
    view["battlefield_view"]["interaction"].update(request_id=request["request_id"], legal_candidate_refs=refs,
                                                  selected_or_acting_entity_ids=ui["selected_entity_ids"][:])
    meta["lifecycle_status"].update(pending_request_id=request["request_id"], decision_type=request["decision_type"],
                                    actor_id=request["actor_id"])
    revision = events[-1]["sequence_number"]
    cursor = f"{revision:064d}"
    view["projection_state_hash"] = f"{revision:064x}"
    for row in (data, meta):
        row.update(projection_state_hash=view["projection_state_hash"], session_revision=revision, event_cursor=cursor)
    delta.update(projection_state_hash=view["projection_state_hash"], to_revision=revision, next_cursor=cursor)
    return meta, data, delta


class FixedHolds495(unittest.TestCase):
    get = first.FixedMove495.get

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=first.SESSION))
        self.prepare(False)

    def prepare(self, deep_first):
        self.responses = {p: first.replies(p, 0, deep_first) for p in (A, B)}
        self.saved = probe.prepare(fixed=True)

    def stage(self, count, vehicle_first=False, deep_first=False):
        self.responses = {p: replies(p, count, vehicle_first, deep_first) for p in (A, B)}

    def test_all_orders_and_checkpoints(self):
        for deep_first in (False, True):
            self.prepare(deep_first)
            for vehicle_first in (False, True):
                for count, lengths in ((7, [52, 51]), (8, [55, 54]), (9, [58, 57]), (10, [65, 64])):
                    with self.subTest(count=count, deployment=deep_first, movement=vehicle_first):
                        self.stage(count, vehicle_first, deep_first)
                        self.assertEqual([len(reply[2]["events"]) for reply in self.responses.values()], lengths)
                        probe.verify(self.saved, count, fixed=True)
                        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_views_must_agree_on_order_even_at_overwatch(self):
        for count in STOPS:
            self.stage(count)
            self.responses[B] = replies(B, count, vehicle_first=True)
            with self.assertRaisesRegex(SystemExit, "disagree on the Movement order"):
                probe.verify(self.saved, count, fixed=True)

    def test_no_skipped_or_interchanged_stops(self):
        for count in STOPS:
            self.stage(count)
            for expected in range(4, 11):
                if expected != count:
                    with self.subTest(count=count, expected=expected), self.assertRaises(SystemExit):
                        probe.verify(self.saved, expected, fixed=True)

    def test_invalid_unit_action_or_singleton_on_either_view(self):
        for viewer in (A, B):
            for count in (7, 8, 9):
                for vehicle_first in (False, True):
                    for case in range(5):
                        with self.subTest(viewer=viewer, count=count, vehicle_first=vehicle_first, case=case):
                            self.stage(count, vehicle_first)
                            _, data, delta = self.responses[viewer]
                            view = data["projection"]
                            pending = view["pending_decision"]
                            ui = pending["interaction"]
                            request = delta["events"][-1]["payload"]
                            for source in (request, pending):
                                payload = source["options"][-1]["payload"]
                                if case == 0:
                                    payload["unit_instance_id"] = first.SCOUT
                                elif case == 1:
                                    payload["unit_location"] = "wrong"
                                elif case == 2:
                                    source["options"].append(deepcopy(source["options"][0]))
                                elif case == 3:
                                    ui["selected_entity_ids"] = [first.SCOUT]
                                elif count == 8:
                                    payload["model_instance_ids"] = []
                                else:
                                    source["options"][0]["label"] = "Other"
                            with self.assertRaises(SystemExit):
                                probe.verify(self.saved, count, fixed=True)

    def test_history_binds_remaining_selections_results_effects_and_boundary(self):
        for viewer in (A, B):
            for case in range(22):
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.stage(10)
                    events = self.responses[viewer][2]["events"]
                    p = [e["payload"] for e in events[-17:]]
                    target, changes = [
                        (p[1]["result"], dict(selected_option_id=first.SCOUT)),
                        (p[2], dict(unit_location="strategic_reserves")),
                        (p[3]["payload"], dict(unit_instance_id=VEHICLE)),
                        (p[4]["result"], dict(selected_option_id="normal_move")),
                        (p[5], dict(model_movements=[{}])), (p[5], dict(unit_location="battlefield")),
                        (p[6], dict(options=p[0]["options"])),
                        (p[7]["result"], dict(selected_option_id=DEEP)), (p[8], dict(unit_location="battlefield")),
                        (p[9]["options"][0]["payload"], dict(reserve_origin="other")),
                        (p[10]["result"], dict(selected_option_id="ingress")),
                        (p[10]["result"]["payload"], dict(unit_location="battlefield")),
                        (p[11], dict(request_id=p[8]["request_id"])), (p[11], dict(result_id=p[5]["result_id"])),
                        (p[11], dict(witness={})), (p[11], dict(movement_inches=1)),
                        (p[12], dict(unarrived_reserve_count=0)), (p[13], dict(record_ids=[])),
                        (p[14], dict(resolution_order=[])), (p[15], dict(parent_step="move_units")),
                        (p[15], dict(request_id=p[8]["request_id"])), (events[-1], dict(event_type="decision_recorded")),
                    ][case]
                    target.update(changes)
                    probe.verify(self.saved, 10, fixed=True)

    def test_both_views_end_at_unanswered_overwatch(self):
        for viewer in (A, B):
            for case in range(18):
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.stage(10)
                    meta, data, delta = self.responses[viewer]
                    view = data["projection"]
                    pending = view["pending_decision"]
                    ui = pending["interaction"]
                    board = view["battlefield_view"]
                    rows = board["authoritative"]["models_by_id"]
                    payload = pending["payload"]
                    target, changes = [
                        (meta["lifecycle_status"], dict(actor_id=A)), (view, dict(active_player_id=B)),
                        (view, dict(public_stratagem_use_records=[{}])),
                        (view["public_command_point_ledgers"][1], dict(command_points=0)),
                        (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                        (rows[first.prior.UNITS[DEEP][0]]["pose"], dict(facing_degrees=180)),
                        (rows[first.prior.UNITS[VEHICLE][0]], dict(state="placed")),
                        (view["pending_proposal"], dict(target_binding={})), (pending, dict(is_parameterized=False)),
                        (payload["handler_payload"], dict(declinable=False)),
                        (payload["reaction_window"], dict(eligible_player_ids=[A])),
                        (payload["parent"], dict(resume_token="private")), (payload, dict(interrupts_parent=False)),
                        (ui["constraints"], dict(entity_kinds=["unit"])),
                        (ui["submission_variants"][0], dict(proposal_schema_ref=None)),
                        (board["interaction"], dict(legal_candidate_refs=[])), (delta, dict(has_more=True)),
                        (delta["events"][-1]["payload"], dict(actor_id=A)),
                    ][case]
                    target.update(changes)
                    probe.verify(self.saved, 10, fixed=True)

    def test_consistently_wrong_proposal_is_rejected(self):
        for viewer in (A, B):
            for case in range(8):
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.stage(10)
                    _, data, delta = self.responses[viewer]
                    view = data["projection"]
                    copies = [view["pending_proposal"]]
                    for req in (view["pending_decision"], delta["events"][-1]["payload"]):
                        payload = req["payload"]
                        copies.extend([payload["proposal_request"], payload["handler_payload"]["proposal_request"]])
                    for proposal in copies:
                        rule = proposal["catalog_record"]["definition"]
                        target, changes = [
                            (proposal, dict(actor_id=A)), (proposal, dict(effect_selection={})),
                            (proposal["context"], dict(active_player_id=B)), (proposal["catalog_record"], dict(disabled=True)),
                            (rule, dict(handler_id="core:rapid-ingress")), (rule, dict(command_point_cost=True)),
                            (rule["target_spec"], dict(enumerable=True)), (rule["timing"], dict(phase="shooting")),
                        ][case]
                        target.update(changes)
                    probe.verify(self.saved, 10, fixed=True)

    def test_cli_uses_original_receipt_and_emits_no_private_data(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        path = root / ("p4rd495-" + "b" * 32 + ".json")
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        probe.run(["--prepare-fixed", str(path)])
        original = path.read_bytes()
        for count, flag in STOPS.items():
            self.stage(count, vehicle_first=True)
            probe.run([flag, str(path)])
            self.assertEqual(path.read_bytes(), original)
        self.assertIn("B's unanswered Fire Overwatch on A's turn", output.getvalue())
        for secret in ("synthetic", first.SESSION, "view-request-", "view-window-", DEEP, VEHICLE):
            self.assertNotIn(secret, output.getvalue())
        with self.assertRaises(SystemExit):
            probe.run(["--verify-fixed-move", str(path)])


if __name__ == "__main__":
    unittest.main()
