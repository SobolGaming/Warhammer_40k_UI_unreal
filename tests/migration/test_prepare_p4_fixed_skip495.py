"""Synthetic player GETs from Standard 49.5.0 redeployment through B's unanswered draw."""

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

ow = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_fixed_ow495.py"))))
first, probe = ow.first, ow.probe
A, B, GAME = first.A, first.B, first.GAME
DEEP, SCOUT, VEHICLE = first.DEEP, first.SCOUT, first.VEHICLE
UNITS = first.prior.UNITS
FOLLOWING = dict(game_id=GAME, active_player_id=B, battle_round=1)
COMMAND = dict(FOLLOWING, phase="command")
DRAW = "draw_tactical_secondary_missions"


def finish(meta, data, delta):
    revision = delta["from_revision"] + len(delta["events"])
    for n, event in enumerate(delta["events"], delta["from_revision"] + 1):
        event["sequence_number"] = n
    cursor = f"{revision:064d}"
    projection = f"{revision:064x}"
    data["projection"]["projection_state_hash"] = projection
    for obj in (meta, data):
        obj.update(projection_state_hash=projection, event_cursor=cursor, session_revision=revision)
    delta.update(projection_state_hash=projection, next_cursor=cursor, to_revision=revision)
    return meta, data, delta


def replies(viewer, vehicle_first=False, deep_first=False):
    meta, data, delta = ow.replies(viewer, vehicle_first, deep_first)
    events, view = delta["events"], data["projection"]
    base = first.BASE[viewer]

    def alias(kind, n):
        return f"view-{kind}-{base + n:064x}"

    def add(kind, payload):
        events.append(dict(event_type=kind, payload=deepcopy(payload), event_id=alias("event", len(events) + 1)))

    # Supply the complete model inventory and record alias for the earlier synthetic turn.
    snapshots = view["primary_rules_unit_turn_start_snapshots"]
    memberships = []
    for unit, models in UNITS.items():
        component = dict(unit_instance_id=unit, evaluated_model_instance_ids=[] if unit == VEHICLE else models[:],
                         logical_terrain_area_ids=[], objective_marker_witnesses=[])
        memberships.append(dict(rules_unit_instance_id=unit, component_memberships=[component]))
    snapshots[0]["rules_unit_memberships"] = memberships
    for event in events:
        if event["event_type"] == "primary_turn_start_evidence_recorded":
            event["payload"]["primary_rules_unit_turn_start_snapshot"] = deepcopy(snapshots[0])
        if (event["event_type"] == "end_boundary_objective_control_determined"
                and event["payload"]["phase"] == "command"):
            event["payload"]["record_ids"] = [alias("record", 20)]
        if event["event_type"] == "primary_scoring_commit_checkpoint_recorded":
            event["payload"]["objective_control_record_id"] = alias("record", 20)

    def control(n, name):
        add("end_boundary_objective_control_determined", dict(game_id=GAME, battle_round=1, phase=name,
            record_ids=[alias("record", n)],
            source_rule_id="gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first"))

    def window(n, trigger, phase, turn=first.TURN, body=None):
        name = f"timing-window:{GAME}:round-01:turn:{turn['active_player_id']}"
        if phase:
            name += ":phase:" + phase
        ending = trigger.startswith("end")
        descriptor = dict(descriptor_id=name + (":end:descriptor" if ending else ":start:descriptor"),
                          trigger_kind=trigger, source_rule_id="core-rules-lifecycle-timing", phase=phase,
                          source_step=phase or "player_turn", metadata=None)
        timing = dict(turn, window_id=alias("window", n), phase=phase, descriptor=descriptor, trigger_event_id=None)
        payload = dict(timing_window=timing, resolution_order=["non_mission_rules", "mission_rules"] if ending else [])
        add("timing_window_opened", payload)
        if body:
            body()
        add("timing_window_resolved", payload)

    def fight(event, current, statuses, pile_in=False, consolidate=False):
        order = dict(engaged_at_fight_step_start_unit_ids=[], selected_to_fight_unit_ids=[], passed_player_ids=[],
                     eligible_passes=[], resolved_interrupts=[], activation_selections=[])
        steps = ("start", "pile_in", "fight", "consolidate", "end")
        states = [dict(step=step, status=status) for step, status in zip(steps, statuses.split(), strict=True)]
        done = event == "fight_phase_completed"
        state = dict(current_step=current, step_states=states, phase_complete=done, active_player_id=A, battle_round=1,
                     active_activation=None, attack_sequence=None, allocated_model_ids_this_phase=[],
                     overrun_pile_in_completed_activation_result_ids=[], fight_order_state=order)
        for name, complete in (("pile_in", pile_in), ("consolidate", consolidate)):
            state[name + "_state"] = dict(step=name, next_player_id=A, completed_player_ids=[A, B] if complete else [],
                                          completed_unit_ids=[])
        add(event, dict(first.TURN, phase="fight", fight_phase_state=state,
                        phase_body_status="fight_phase_complete" if done else event))

    def scoring():
        if viewer == A:
            checkpoint = dict(first.TURN, phase="fight", schema_version="primary-mission-boundary-checkpoint-v1",
                              player_id=A, boundary_kind="primary_scoring_commit", active_primary_marker_jsons=[],
                              active_secondary_mission_ids=["assassination", "bring-it-down"])
            add("primary_scoring_commit_checkpoint_recorded", dict(scoring_player_id=A, checkpoint=checkpoint,
                objective_control_record_id=alias("record", 17), scoring_boundary_kind="ordinary"))

    request = events[-1]["payload"]
    choice = request["options"][2]
    result = dict(request_id=request["request_id"], decision_type="select_shooting_unit", actor_id=A,
                  selected_option_id="complete_shooting_phase", payload=deepcopy(choice["payload"]),
                  result_id=alias("result", 11))
    add("decision_recorded", dict(request=request, record_id=alias("record", 13), result=result))
    done = dict(ow.SHOOT, skipped_unit_ids=[DEEP, SCOUT], phase_body_status="shooting_phase_complete")
    add("shooting_phase_completion_declared", done)
    add("shooting_phase_completed", dict(done, phase_body_status="complete"))
    control(14, "shooting")
    window(9, "end_phase", "shooting")
    add("battle_phase_completed", dict(first.TURN, completed_phase="shooting", next_phase="charge",
                                       phase_body_status="shooting_phase_complete"))
    window(10, "start_phase", "charge")
    add("charge_phase_completed", dict(first.TURN, phase="charge", skipped_unit_ids=[],
                                       phase_body_status="charge_phase_complete"))
    control(15, "charge")
    window(11, "end_phase", "charge")
    add("battle_phase_completed", dict(first.TURN, completed_phase="charge", next_phase="fight",
                                       phase_body_status="charge_phase_complete"))
    window(12, "start_phase", "fight")
    fight("fight_phase_started", "pile_in", "complete active pending pending pending")
    fight("pile_in_step_completed", "fight", "complete complete active pending pending", True)
    fight("fight_step_completed", "consolidate", "complete complete complete active pending", True)
    fight("consolidate_step_completed", "end", "complete complete complete complete active", True, True)
    control(16, "fight")
    window(13, "end_phase", "fight", body=lambda: fight(
        "fight_phase_completed", "end", "complete complete complete complete complete", True, True))
    control(17, "fight")
    window(14, "end_turn", None, body=scoring)
    snapshots.append(dict(FOLLOWING, snapshot_id="turn-two", rules_unit_memberships=deepcopy(memberships)))
    source = dict(COMMAND, timing="turn_start", record_id=alias("record", 18))
    add("primary_turn_start_evidence_recorded", dict(FOLLOWING, primary_rules_unit_turn_start_snapshot=snapshots[1],
        primary_objective_turn_start_state=dict(FOLLOWING, player_id=B, source_objective_control_record=source)))
    add("battle_phase_completed", dict(FOLLOWING, completed_phase="fight", next_phase="command",
                                       phase_body_status="fight_phase_complete"))
    window(15, "start_turn", None, FOLLOWING)
    window(16, "start_phase", "command", FOLLOWING)
    for event in ("command_phase_start_synchronous_hooks_completed", "command_phase_start_effect_pass_completed",
                  "command_phase_start_boundary_completed"):
        add(event, COMMAND)
    gains = []
    for ledger in view["public_command_point_ledgers"]:
        player = ledger["player_id"]
        source = dict(player_id=player, battle_round=1, source_kind="command_phase_start",
                      source_id="gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-b")
        tx = dict(source, amount=1, cap_exempt=True, transaction_id=f"command-point:{player}:round-01:000002")
        ledger["transactions"].append(tx)
        ledger["command_points"] = 2
        gain = dict(source, transaction=tx, requested_amount=1, applied_amount=1, status="applied", capped_reason=None)
        add("command_points_gained", gain)
        gains.append(gain)
    add("command_step_started", dict(COMMAND, command_point_gains=gains))
    add("command_phase_scoring_hooks_resolved", dict(COMMAND, timing="command_step_after_cp_before_battle_shock"))
    key = alias("request", 12)
    option = dict(option_id="draw", label="Draw tactical secondary missions",
                  payload=dict(battle_round=1, draw_count=2))
    draw = dict(actor_id=B, decision_type=DRAW, request_id=key, options=[option],
                payload=dict(game_id=GAME, battle_round=1, phase="command", draw_count=2))
    add("decision_requested", draw)
    view.update(active_player_id=B, current_battle_phase="command")
    view["pending_decision"].update(draw)
    ui = view["pending_decision"]["interaction"]
    ui.update(interaction_kind="confirmation", required_inputs=["selected_option"])
    ui["display_hints"]["confirm_label"] = "Confirm"
    ui["constraints"].update(candidate_option_ids=["draw"], entity_kinds=[])
    ui["submission_variants"][0].update(display_label="Confirm", interaction_kind="confirmation",
                                       required_inputs=["selected_option"])
    view["battlefield_view"]["interaction"].update(request_id=key, legal_candidate_refs=[])
    meta["lifecycle_status"].update(actor_id=B, decision_type=DRAW, pending_request_id=key)
    return finish(meta, data, delta)


class FixedSkip495(unittest.TestCase):
    get = first.FixedMove495.get
    prepare = ow.FixedOverwatch495.prepare

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=first.SESSION))
        self.prepare(False)

    def stage(self, vehicle_first=False, deep_first=False):
        self.responses = {p: replies(p, vehicle_first, deep_first) for p in (A, B)}

    def verify(self):
        probe.verify(self.saved, 12, fixed=True)

    def test_all_four_routes_require_the_new_stop_and_both_histories(self):
        for deep_first in (False, True):
            self.prepare(deep_first)
            for vehicle_first in (False, True):
                with self.subTest(deep_first=deep_first, vehicle_first=vehicle_first):
                    self.stage(vehicle_first, deep_first)
                    self.assertEqual([len(row[2]["events"]) for row in self.responses.values()], [116, 114])
                    self.verify()
                    self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])
                    for stop in range(4, 12):
                        with self.assertRaises(SystemExit):
                            probe.verify(self.saved, stop, fixed=True)
        self.prepare(False)
        self.responses = {p: ow.replies(p) for p in (A, B)}
        with self.assertRaises(SystemExit):
            self.verify()
        self.stage()
        self.responses[B] = replies(B, vehicle_first=True)
        with self.assertRaisesRegex(SystemExit, "disagree on the Movement order"):
            self.verify()

    def test_corrupt_skip_or_automatic_transition_on_either_view(self):
        for viewer in (A, B):
            for case in range(24):
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.stage()
                    events = self.responses[viewer][2]["events"]
                    p = [e["payload"] for e in events[73 if viewer == A else 72:]]
                    record = p[1]
                    result = record["result"]
                    other = self.responses[B if viewer == A else A][2]["events"]
                    target, changes = [
                        (p[0], dict(actor_id=B)), (record["request"]["payload"], dict(active_player_id=B)),
                        (record, dict(record_id=p[4]["record_ids"][0])), (result, dict(actor_id=B)),
                        (result, dict(request_id=other[-1]["payload"]["request_id"])),
                        (result, dict(result_id=events[0]["payload"]["result"]["result_id"])),
                        (result, dict(selected_option_id=DEEP)), (result["payload"], dict(skipped_unit_ids=[DEEP])),
                        (p[2], dict(skipped_unit_ids=[SCOUT, DEEP])),
                        (p[3], dict(phase_body_status="shooting_phase_complete")),
                        (p[4], dict(phase="movement")), (p[5], dict(resolution_order=[])),
                        (p[7], dict(next_phase="fight")), (p[10], dict(skipped_unit_ids=[SCOUT])),
                        (p[14], dict(active_player_id=B)),
                        (p[17]["fight_phase_state"], dict(active_activation={})),
                        (p[18]["fight_phase_state"]["pile_in_state"], dict(completed_unit_ids=[DEEP])),
                        (p[19]["fight_phase_state"]["fight_order_state"], dict(activation_selections=[{}])),
                        (p[20]["fight_phase_state"], dict(phase_complete=True)),
                        (p[23]["fight_phase_state"], dict(phase_complete=False)),
                        (p[24]["timing_window"], dict(window_id=p[8]["timing_window"]["window_id"])),
                        (p[25], dict(record_ids=p[21]["record_ids"])),
                        (p[26]["timing_window"]["descriptor"], dict(trigger_kind="end_battle_round")),
                        (events[-1], dict(event_id=events[-2]["event_id"])),
                    ][case]
                    target.update(changes)
                    self.verify()

    def test_consistently_rewritten_shooting_offer_is_rejected(self):
        for viewer in (A, B):
            self.stage()
            events = self.responses[viewer][2]["events"]
            at = 73 if viewer == A else 72
            record = events[at + 1]["payload"]
            for request in (events[at]["payload"], record["request"]):
                request["options"][2]["payload"]["skipped_unit_ids"].reverse()
            record["result"]["payload"]["skipped_unit_ids"].reverse()
            for event in events[at + 2:at + 4]:
                event["payload"]["skipped_unit_ids"].reverse()
            with self.assertRaisesRegex(SystemExit, "wrong Shooting"):
                self.verify()

    def test_turn_end_checkpoint_is_redacted_and_bound_to_a_turn_end_control(self):
        for case in range(6):
            with self.subTest(case=case), self.assertRaises(SystemExit):
                self.stage()
                events = self.responses[A][2]["events"]
                scoring = events[-16]["payload"]
                self.assertEqual(events[-16]["event_type"], "primary_scoring_commit_checkpoint_recorded")
                target, changes = [
                    (scoring, dict(scoring_player_id=B)),
                    (scoring, dict(objective_control_record_id=events[-22]["payload"]["record_ids"][0])),
                    (scoring["checkpoint"], dict(phase="command")),
                    (scoring["checkpoint"], dict(active_secondary_mission_card_jsons=["private"])),
                    (scoring["checkpoint"], dict(active_secondary_mission_ids=[])),
                    (scoring["checkpoint"], dict(active_secondary_mission_ids=["bring-it-down", "cleanse"])),
                ][case]
                target.update(changes)
                self.verify()

    def test_next_turn_snapshots_balances_command_and_draw(self):
        for viewer in (A, B):
            for case in range(29):
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.stage()
                    meta, data, delta = self.responses[viewer]
                    view = data["projection"]
                    p = [e["payload"] for e in delta["events"]]
                    snapshots = view["primary_rules_unit_turn_start_snapshots"]
                    pending = view["pending_decision"]
                    ui = pending["interaction"]
                    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
                    ledgers = view["public_command_point_ledgers"]
                    target, changes = [
                        (p[-14]["primary_objective_turn_start_state"], dict(player_id=A)),
                        (p[-14]["primary_rules_unit_turn_start_snapshot"], dict(active_player_id=A)),
                        (snapshots[0], dict(snapshot_id="replaced")), (snapshots[1], dict(rules_unit_memberships=[])),
                        (p[-13], dict(active_player_id=A)), (p[-12]["timing_window"], dict(phase="command")),
                        (p[-10]["timing_window"], dict(active_player_id=A)), (p[-8], dict(battle_round=2)),
                        (p[-5], dict(player_id=B)), (p[-4]["transaction"], dict(cap_exempt=False)),
                        (p[-3]["command_point_gains"][0], dict(applied_amount=0)), (p[-2], dict(timing="after_draw")),
                        (ledgers[0], dict(command_points=1)), (ledgers[1]["transactions"][0], dict(amount=0)),
                        (view["public_victory_point_ledgers"][1], dict(transactions=[{}])),
                        (view["public_secondary_mission_card_states"][0], dict(player_id=B)),
                        (view, dict(public_stratagem_use_records=[{}])), (view, dict(active_player_id=A)),
                        (rows[UNITS[SCOUT][0]]["pose"], dict(facing_degrees=90)),
                        (rows[UNITS[VEHICLE][0]], dict(state="placed")),
                        (view, dict(pending_proposal={})), (meta["lifecycle_status"], dict(actor_id=A)),
                        (pending, dict(is_parameterized=True)), (ui, dict(selected_entity_ids=[DEEP])),
                        (ui["constraints"], dict(candidate_option_ids=["replace"])),
                        (ui["submission_variants"][0], dict(display_label="Decline")),
                        (p[-1], dict(request_id=p[0]["request"]["request_id"])), (delta, dict(has_more=True)),
                        (delta, dict(next_cursor=delta["supplied_cursor"])),
                    ][case]
                    target.update(changes)
                    self.verify()

    def test_matching_but_repeated_cp_id_or_unissued_draw(self):
        for viewer in (A, B):
            for case in range(5):
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.stage()
                    meta, data, delta = self.responses[viewer]
                    view = data["projection"]
                    events = delta["events"]
                    if case == 0:
                        transactions = view["public_command_point_ledgers"][1]["transactions"]
                        for tx in (transactions[1], events[-4]["payload"]["transaction"],
                                   events[-3]["payload"]["command_point_gains"][1]["transaction"]):
                            tx["transaction_id"] = transactions[0]["transaction_id"]
                    else:
                        key = events[0]["payload"]["request"]["request_id"]
                        for request in (view["pending_decision"], events[-1]["payload"]):
                            if case == 1:
                                request["actor_id"] = A
                                meta["lifecycle_status"]["actor_id"] = A
                            elif case == 2:
                                request["request_id"] = key
                                meta["lifecycle_status"]["pending_request_id"] = key
                                view["battlefield_view"]["interaction"]["request_id"] = key
                            elif case == 3:
                                request["payload"]["draw_count"] = 1
                                request["options"][0]["payload"]["draw_count"] = 1
                            else:
                                request["options"][0]["payload"]["private_card"] = "hidden"
                    self.verify()

    def test_extra_or_missing_event_even_with_an_updated_cursor(self):
        for viewer in (A, B):
            for extra in ("decision_recorded", "primary_scoring_commit_checkpoint_recorded", None):
                with self.subTest(viewer=viewer, extra=extra):
                    self.stage()
                    events = self.responses[viewer][2]["events"]
                    if extra:
                        events.append(dict(event_type=extra, event_id="view-event-" + "f" * 64, payload={}))
                    else:
                        events.pop(-2)
                    finish(*self.responses[viewer])
                    with self.assertRaisesRegex(SystemExit, "incomplete or stale history"):
                        self.verify()

    def test_cli_is_read_only_and_prints_no_ids(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        path = root / ("p4rd495-" + "a" * 32 + ".json")
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        probe.run(["--prepare-fixed", str(path)])
        original = path.read_bytes()
        self.responses = {p: ow.replies(p) for p in (A, B)}
        probe.run(["--verify-fixed-ow", str(path)])
        self.stage()
        probe.run(["--verify-fixed-skip", str(path)])
        self.assertEqual(path.read_bytes(), original)
        self.assertIn("A ended Shooting once", output.getvalue())
        self.assertIn("B's unanswered two-card Tactical draw", output.getvalue())
        for secret in ("synthetic", first.SESSION, "view-", "command-point:", DEEP, SCOUT, VEHICLE):
            self.assertNotIn(secret, output.getvalue())


if __name__ == "__main__":
    unittest.main()
