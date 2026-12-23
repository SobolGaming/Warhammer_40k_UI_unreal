"""Synthetic 49.5.0 player GETs for redeployment, prebattle and the first unanswered draw."""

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

probe = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("verify_p4_redeploy495.py"))))
A, B = PLAYERS = probe.PLAYERS
GAME = "unreal-live-" + "0123abcd" * 4
SESSION = "session-" + GAME
RULES, SOURCE = "0" * 64, "1" * 64
UNITS = {unit: [f"{unit}:{profile}:{i:03d}" for i in range(1, count + 1)] for unit, profile, count in (
    (probe.SCOUT[A], "core-intercessor-like", 5), (probe.SCOUT[B], "core-intercessor-like", 5),
    (probe.DEEP, "core-deep-strike-model", 3), (probe.VEHICLE, "core-vehicle-monster", 1))}
BASE = {A: 50, B: 39}


def models(deep_first):
    first = [(2, 50), (2, 51.8), (2, 53.6), (3.8, 50), (3.8, 51.8)]
    last = [(2, 44), (2, 45.8), (2, 47.6), (3.8, 44), (3.8, 45.8)]
    places = {probe.SCOUT[A]: last if deep_first else first, probe.DEEP: first if deep_first else last,
              probe.SCOUT[B]: [(3, 3), (3, 4.8), (3, 6.6), (4.8, 3), (4.8, 4.8)], probe.VEHICLE: [(0, 0)]}
    rows = {}
    for unit, members in UNITS.items():
        owner = B if unit == probe.SCOUT[B] else A
        reserve = unit == probe.VEHICLE
        for key, (x, y) in zip(members, places[unit]):
            pose = dict(position=dict(x_inches=x, y_inches=y, z_inches=0), facing_degrees=180 if owner == B else 0)
            rows[key] = dict(entity_kind="model", owner_player_id=owner, unit_instance_id=unit,
                             rules_unit_instance_id=unit, model_instance_id=key, pose=None if reserve else pose,
                             state="reserves" if reserve else "placed", state_context=dict(
                             transport_unit_instance_id=None, reserve_kind="strategic_reserves" if reserve else None))
    return rows


def request(viewer, index):
    actor = (A, B, A, B, A)[index]
    key = "view-request-" + f"{BASE[viewer] + index:064x}"
    if index == 4:
        draw = dict(battle_round=1, draw_count=2)
        return dict(actor_id=A, decision_type="draw_tactical_secondary_missions", request_id=key,
                    payload=dict(draw, phase="command", game_id=GAME),
                    options=[dict(option_id="draw", label="Draw tactical secondary missions", payload=draw)])
    unit = probe.SCOUT[actor]
    scout = index >= 2
    step = "resolve_prebattle_actions" if scout else "redeploy_units"
    kind = "select_prebattle_action" if scout else "select_redeploy_unit"
    detail = dict(game_id=GAME, player_id=actor, setup_step=step, ruleset_descriptor_hash=RULES)
    end = "complete_prebattle_actions" if scout else "complete_redeploys"
    move = "scout_move" if scout else "redeploy"
    data = dict(detail, **probe.MISSION, submission_kind=kind, action_kind=move, unit_instance_id=unit,
                component_unit_instance_ids=[unit], is_attached_rules_unit=False, model_instance_ids=UNITS[unit][:],
                deployment_zone_ids=[probe.LAYOUT + ("-defender" if actor == B else "-attacker")],
                scout_distance_inches=6.0, proposal_kind="scout_move" if scout else "redeploy_placement",
                source_rule_id="core_rules:scouts" if scout else "core_rules:redeploy",
                scout_ability_instances=[dict(model_instance_id=m, distance_inches=6.0, source_id=probe.ABILITY)
                                         for m in UNITS[unit]])
    options = [dict(option_id=end, payload=dict(detail, submission_kind=kind, action_kind=end),
                    label="Complete Pre-battle Actions" if scout else "Complete Redeploys"),
               dict(option_id=f"{move}:{unit}", payload=data,
                    label="Scout Move " + unit + " (6 inches)" if scout else "Redeploy " + unit)]
    return dict(actor_id=actor, decision_type=kind, request_id=key, payload=detail, options=options)


def battle_events(add, viewer):
    turn = dict(game_id=GAME, active_player_id=A, battle_round=1)
    phase = dict(turn, phase="command")
    snapshot = dict(turn, snapshot_id="turn-one")
    add("primary_turn_start_evidence_recorded", dict(turn, primary_rules_unit_turn_start_snapshot=deepcopy(snapshot)))
    step = "resolve_prebattle_actions"
    ready = dict(game_id=GAME, current_setup_step=step, placed_model_count=13, unarrived_reserve_unit_count=1,
                 redeploy_next_player_id=None, prebattle_next_player_id=None)
    report = dict(is_legal=True, violations=[], readiness_snapshot=ready)
    add("setup_completion_gate_passed", dict(game_id=GAME, setup_step=step, setup_legality_report=deepcopy(report)))
    add("battle_started", dict(turn, turn_order=[A, B], first_battle_phase="command", completed_setup_step=step,
                               ruleset_descriptor_hash=RULES, readiness_snapshot=deepcopy(ready), setup_legality_report=report))
    add("setup_step_completed", dict(turn, step=step, stage="battle", battle_phase="command", next_setup_step=None))
    for i, trigger in enumerate(("start_battle_round", "start_turn", "start_phase")):
        window = dict(turn, window_id=f"view-window-{BASE[viewer] + i:064x}", phase="command" if i == 2 else None,
                      descriptor=dict(trigger_kind=trigger))
        for event in ("timing_window_opened", "timing_window_resolved"):
            add(event, dict(timing_window=deepcopy(window), resolution_order=[]))
    for event in ("command_phase_start_synchronous_hooks_completed", "command_phase_start_effect_pass_completed",
                  "command_phase_start_boundary_completed"):
        add(event, phase.copy())
    ledgers, gains = [], []
    for player in PLAYERS:
        source = dict(player_id=player, battle_round=1, source_kind="command_phase_start",
                      source_id="gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-a")
        tx = dict(source, amount=1, transaction_id="cp-" + player, cap_exempt=True)
        ledgers.append(dict(player_id=player, command_points=1, transactions=[tx]))
        gain = dict(source, requested_amount=1, applied_amount=1, status="applied", transaction=deepcopy(tx),
                    capped_reason=None)
        add("command_points_gained", gain)
        gains.append(deepcopy(gain))
    add("command_step_started", dict(phase, command_point_gains=gains))
    add("command_phase_scoring_hooks_resolved", dict(phase, timing="command_step_after_cp_before_battle_shock"))
    return ledgers, [snapshot]


def replies(viewer, count, deep_first=False):
    events = []

    def add(kind, payload):
        n = BASE[viewer] + len(events) + 1
        events.append(dict(sequence_number=n, event_id=f"view-event-{n:064x}", event_type=kind, payload=payload))

    battle = count == 4
    stage = "battle" if battle else "setup"
    cp = [dict(player_id=p, command_points=0, transactions=[]) for p in PLAYERS]
    snapshots = []
    for i, actor in enumerate((A, B, A, B)[:count]):
        issued = request(viewer, i)
        selected = issued["options"][0]
        result = dict(actor_id=actor, request_id=issued["request_id"], decision_type=issued["decision_type"],
                      result_id=f"view-result-{BASE[viewer] + i:064x}", selected_option_id=selected["option_id"],
                      payload=deepcopy(selected["payload"]))
        add("decision_recorded", dict(request=issued, result=result, record_id=f"view-record-{BASE[viewer] + i:064x}"))
        if i < 2:
            add("prebattle_redeploys_completed", dict(game_id=GAME, setup_step="redeploy_units", player_id=actor))
        else:
            add("prebattle_actions_completed", dict(game_id=GAME, setup_step="resolve_prebattle_actions", player_id=actor))
        if i == 1:
            for before, after in (("redeploy_units", "determine_first_turn"),
                                  ("determine_first_turn", "resolve_prebattle_actions")):
                add("setup_step_completed", dict(game_id=GAME, step=before, next_setup_step=after,
                    stage="setup", battle_round=0, active_player_id=None, battle_phase=None))
        if i == 3:
            cp, snapshots = battle_events(add, viewer)
        add("decision_requested", request(viewer, i + 1))
    issued = request(viewer, count)
    ids = [o["option_id"] for o in issued["options"]]
    ui = dict(interaction_kind="entity_selection" if count < 2 else "finite_option_list", submission_kind="finite",
              proposal_kind=None, selected_entity_ids=[], constraints=dict(candidate_option_ids=ids))
    if battle:
        variant = dict(variant_id="finite_option", interaction_kind="confirmation", display_label="Confirm",
                       required_inputs=["selected_option"], proposal_schema_ref=None)
        ui.update(schema_version="interaction-descriptor-v2-variants", interaction_kind="confirmation",
                  required_inputs=["selected_option"], submission_variants=[variant])
        ui["constraints"].update(minimum_selections=1, maximum_selections=1, entity_kinds=[],
                                 submission_schema_ref="finite-submission.schema.json", proposal_schema_ref=None)
    pending = dict(issued, schema_version="decision-request-view-v6-viewer-identities", is_parameterized=False,
                   interaction=ui)
    refs = [dict(reference_kind="decision_option", reference_id=key) for key in ids] if count < 2 else []
    board = dict(request_id=issued["request_id"], selected_or_acting_entity_ids=[], legal_candidate_refs=refs)
    revision = BASE[viewer] + len(events)
    common = dict(game_id=GAME, session_id=SESSION, session_revision=revision, event_cursor=f"{revision:064d}",
                  projection_state_hash=f"{revision:064x}")
    status = dict(stage=stage, status_kind="waiting_for_decision", pending_request_id=issued["request_id"],
                  actor_id=issued["actor_id"], decision_type=issued["decision_type"], message=None, payload=None)
    scope = dict(role="player", player_id=viewer, delay_revisions=0, omniscient=False,
                 may_submit_decision=True, may_mutate_lifecycle=False)
    meta = dict(common, **probe.CATALOG, schema_version="session-metadata-v47-contract", visibility=scope,
                server_contract_version="49.5.0", engine_build_id=probe.BUILD, source_hash=SOURCE,
                ruleset_descriptor_hash=RULES, session_state="active", terminal_reason=None, lifecycle_status=status)
    view = dict(game_id=GAME, projection_schema="game-view-v14-viewer-identities", viewer_player_id=viewer,
                projection_state_hash=common["projection_state_hash"], viewer_role="player", player_ids=[A, B],
                mission_setup=probe.MISSION.copy(), rules_catalog=dict(probe.CATALOG, source_hash=SOURCE),
                stage=stage, current_setup_step=issued["payload"].get("setup_step"), battle_round=int(battle),
                current_battle_phase="command" if battle else None, active_player_id=A if battle else None,
                pending_proposal=None, pending_decision=pending, primary_rules_unit_turn_start_snapshots=snapshots,
                nested_interaction_requests=[], public_stratagem_use_records=[], public_secondary_mission_choices=[
                    dict(player_id=A, mode="tactical", fixed_mission_ids=[], selected=True, hidden=False),
                    dict(player_id=B, mode="fixed", fixed_mission_ids=["bring_it_down", "cleanse"], selected=True, hidden=False)],
                public_secondary_mission_card_states=[dict(player_id=B, mode="fixed", hidden=False, status="active",
                    secondary_mission_id=key, battle_round=1, source_result_id=None, discarded_result_id=None,
                    scored_transaction_id=None, selection_payload=None) for key in ("bring-it-down", "cleanse")],
                public_command_point_ledgers=cp,
                public_victory_point_ledgers=[dict(player_id=p, victory_points=0, transactions=[]) for p in PLAYERS],
                battlefield_view=dict(interaction=board, authoritative=dict(models_by_id=models(deep_first)),
                                      bounds=dict(min_x_inches=0, min_y_inches=0, min_z_inches=0,
                                                  max_x_inches=44, max_y_inches=60)))
    projection = dict(common, schema_version="session-projection-v10-viewer-identities",
                      visibility_role="player", projection=view)
    delta = dict(schema_version="event-delta-v6-viewer-identities", game_id=GAME, session_id=SESSION,
                 projection_state_hash=common["projection_state_hash"], visibility_role="player",
                 supplied_cursor=f"{BASE[viewer]:064d}", next_cursor=common["event_cursor"], from_revision=BASE[viewer],
                 to_revision=revision, retention_limit=500, revision_retention_limit=500, events=events,
                 has_more=False, resync_required=False, resync_reason=None, command_id=None)
    return meta, projection, delta


class Redeploy495(unittest.TestCase):
    def setUp(self):
        # The only available endpoints are these two synthetic player histories.
        self.responses = {}
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=SESSION))
        self.stage(0)
        self.saved = probe.prepare()

    def stage(self, count, deep_first=False):
        self.responses = {viewer: replies(viewer, count, deep_first) for viewer in PLAYERS}

    def get(self, viewer, path):
        self.calls.append(viewer)
        meta, projection, delta = self.responses[viewer]
        root = f"/sessions/{SESSION}"
        return {root: meta, root + "/projection": projection,
                root + f"/events?cursor={BASE[viewer]:064d}&limit=500": delta}[path]

    def test_both_orders_and_stops(self):
        for deep_first in (False, True):
            self.stage(0, deep_first)
            saved = probe.prepare()
            self.assertEqual(self.calls[-4:], [A, A, B, B])
            for count in (1, 2, 3, 4):
                self.stage(count, deep_first)
                probe.verify(saved, count)
                self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_wrong_stop_or_swapped_viewer(self):
        self.stage(1)
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 2)
        self.stage(2)
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 1)
        self.responses[B] = self.responses[A]
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 2)

    def test_preparation_requires_the_public_a_offer_on_both_boards(self):
        for viewer in PLAYERS:
            self.stage(0)
            view = self.responses[viewer][1]["projection"]
            view["pending_decision"]["options"][0]["payload"]["secret"] = True
            with self.assertRaises(SystemExit):
                probe.prepare()
            self.stage(0)
            view = self.responses[viewer][1]["projection"]
            view["battlefield_view"]["authoritative"]["models_by_id"] = models(True)
            with self.assertRaises(SystemExit):
                probe.prepare()

    def test_after_a_requires_b_unanswered_and_joins_a_baseline(self):
        self.stage(1)
        events = self.responses[B][2]["events"]
        events[2]["payload"]["options"].reverse()
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 1)
        self.stage(1)
        self.saved["baseline"][A]["decision"] = self.saved["baseline"][B]["decision"]
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 1)

    def test_bad_scope_endpoint_or_choice(self):
        for viewer in PLAYERS:
            for case in range(13):
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.stage(2)
                    meta, data, _ = self.responses[viewer]
                    view = data["projection"]
                    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
                    pending = view["pending_decision"]
                    target, change = [
                        (meta, dict(engine_build_id="old")), (meta["visibility"], dict(omniscient=True)),
                        (data, dict(session_revision=BASE[viewer])), (view, dict(viewer_role="administrator")),
                        (rows[UNITS[probe.VEHICLE][0]], dict(state="placed")),
                        (rows[UNITS[probe.SCOUT[B]][4]]["pose"], dict(facing_degrees=0)),
                        (rows[UNITS[probe.DEEP][2]]["pose"]["position"], dict(z_inches=False)),
                        (view["public_command_point_ledgers"][1], dict(command_points=1)),
                        (view["public_victory_point_ledgers"][0], dict(transactions=[{}])),
                        (pending, dict(decision_type="resolve_sequencing_order")),
                        (pending["options"][1]["payload"], dict(model_instance_ids=UNITS[probe.SCOUT[B]])),
                        (meta["lifecycle_status"], dict(payload={"unexpected": True})),
                        (view["battlefield_view"]["interaction"], dict(legal_candidate_refs=[{}])),
                    ][case]
                    target.update(change)
                    probe.verify(self.saved, 2)

    def test_incomplete_wrong_or_private_events(self):
        for viewer in PLAYERS:
            for case in range(16):
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.stage(2)
                    delta = self.responses[viewer][2]
                    events = delta["events"]
                    event = [e["payload"] for e in events]
                    target, change = [
                        (delta, dict(resync_required=True)), (delta, dict(has_more=True)),
                        (delta, dict(next_cursor="x" * 64)), (delta, dict(command_id="private")),
                        (events[4], dict(sequence_number=0)), (events[5], dict(event_id=events[2]["event_id"])),
                        (event[0]["result"], dict(selected_option_id="redeploy:" + probe.SCOUT[A])),
                        (event[0]["result"]["payload"], dict(action_kind="redeploy")),
                        (event[1], dict(player_id=B)), (event[2], dict(request_id="view-request-" + "a" * 64)),
                        (event[3]["request"], dict(actor_id=A)), (event[4], dict(unexpected_secret=True)),
                        (event[6], dict(next_setup_step="battle")), (event[7], dict(request_id="decision-request-000001")),
                        (event[3], dict(record_id=event[0]["record_id"])), (events[7], dict(event_type="decision_recorded")),
                    ][case]
                    target.update(change)
                    probe.verify(self.saved, 2)

    def test_new_stops_cannot_be_interchanged_or_skip_a(self):
        for actual, expected in ((2, 3), (3, 2), (3, 4), (4, 3)):
            self.stage(actual)
            with self.assertRaises(SystemExit):
                probe.verify(self.saved, expected)
        for viewer in PLAYERS:
            for actual in (3, 4):
                self.stage(actual)
                events = self.responses[viewer][2]["events"]
                events[8]["payload"]["result"]["selected_option_id"] = "scout_move:" + probe.SCOUT[A]
                with self.assertRaises(SystemExit):
                    probe.verify(self.saved, actual)
            self.stage(3)
            self.responses[viewer][1]["projection"]["pending_decision"]["options"][1]["payload"]["player_id"] = A
            with self.assertRaises(SystemExit):
                probe.verify(self.saved, 3)

    def test_prebattle_rejects_bad_view_or_history(self):
        for viewer in PLAYERS:
            for case in range(22):
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.stage(4)
                    meta, data, delta = self.responses[viewer]
                    view = data["projection"]
                    pending = view["pending_decision"]
                    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
                    events = delta["events"]
                    event = [e["payload"] for e in events]
                    target, change = [
                        (meta["lifecycle_status"], dict(stage="setup")), (view, dict(current_battle_phase="movement")),
                        (view, dict(active_player_id=B)), (pending, dict(actor_id=B)),
                        (pending["options"][0]["payload"], dict(draw_count=1)),
                        (pending["interaction"], dict(interaction_kind="finite_option_list")),
                        (view["public_secondary_mission_card_states"][0], dict(player_id=A, mode="tactical")),
                        (rows[UNITS[probe.SCOUT[A]][0]]["pose"], dict(facing_degrees=180)),
                        (view["public_command_point_ledgers"][1]["transactions"][0], dict(amount=2)),
                        (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                        (event[9], dict(player_id=B)), (event[10], dict(request_id="view-request-" + "a" * 64)),
                        (event[11]["result"], dict(selected_option_id="scout_move:" + probe.SCOUT[B])),
                        (event[11]["result"]["payload"], dict(player_id=A)),
                        (events[12], dict(event_type="prebattle_action_selected")),
                        (event[14]["setup_legality_report"], dict(is_legal=False)),
                        (event[15], dict(turn_order=[B, A])), (event[16], dict(next_setup_step="movement")),
                        (event[17]["timing_window"]["descriptor"], dict(trigger_kind="end_turn")),
                        (event[26], dict(status="capped")), (event[-1], dict(actor_id=B)),
                        (events[-1], dict(event_type="decision_recorded")),
                    ][case]
                    target.update(change)
                    probe.verify(self.saved, 4)

    def test_bad_receipt_cannot_reuse_player_cursor(self):
        self.calls.clear()
        self.saved["baseline"][B] = self.saved["baseline"][A]
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 2)
        self.assertEqual(self.calls, [])

    def test_cli_reuses_one_private_receipt(self):
        directory = self.enterContext(tempfile.TemporaryDirectory())
        root = Path(directory).resolve()
        path = root / ("p4rd495-" + "b" * 32 + ".json")
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        probe.run(["--prepare", str(path)])
        receipt = json.loads(path.read_bytes())
        self.assertEqual(receipt, self.saved)
        self.assertNotIn("synthetic", path.read_text())
        with self.assertRaises(SystemExit):
            probe.run(["--prepare", str(path)])
        for count, flag in ((1, "--after-a"), (2, "--verify"), (3, "--after-prebattle-a"), (4, "--verify-prebattle")):
            self.stage(count)
            probe.run([flag, str(path)])
            self.assertEqual(json.loads(path.read_bytes()), receipt)
        self.assertIn("PASS", output.getvalue())
        self.assertIn("unanswered two-card Tactical draw", output.getvalue())
        self.assertNotIn(SESSION, output.getvalue())
        self.assertNotIn("view-", output.getvalue())
        self.assertNotIn("synthetic", output.getvalue())
        self.responses[B][1]["projection"]["pending_decision"]["request_id"] = SESSION
        with self.assertRaises(SystemExit) as failure:
            probe.run(["--verify-prebattle", str(path)])
        self.assertNotIn(SESSION, str(failure.exception))
        with self.assertRaises(SystemExit) as failure:
            probe.run(["--verify", SESSION])
        self.assertNotIn(SESSION, str(failure.exception))


if __name__ == "__main__":
    unittest.main()
