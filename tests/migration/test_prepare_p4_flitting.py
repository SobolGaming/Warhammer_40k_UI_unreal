"""Offline Flitting Shadows path checks with synthetic player projections and histories."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

helpers = Path(__file__).resolve().parent
move = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_flitting.py")))
base = SimpleNamespace(**runpy.run_path(str(helpers / "test_prepare_p4_focus.py")))
focus, core = move.focus, move.core
A, B, UNIT, GAME, SESSION = base.A, base.B, base.UNIT, base.GAME, base.SESSION
TURN = dict(game_id=GAME, battle_round=1, active_player_id=A)


def ambush(viewer, game):
    trigger = dict(selected_unit_instance_ids=[], shot_unit_instance_ids=[], skipped_unit_instance_ids=[])
    ctx = dict(game_id=game, battle_round=1, active_player_id=A, phase="shooting", player_id=A,
               timing_window_id=viewer + "-window", trigger_kind="during_phase", trigger_payload=trigger)
    definition = dict(stratagem_id="aeldari:corsair-coterie:outcast-ambush", command_point_cost=1,
                      timing=dict(phase="shooting", trigger_kind="during_phase", timing_window_id=None))
    use = dict(submission_kind="use_stratagem", context=deepcopy(ctx), effect_selection=None,
               catalog_record=dict(definition=definition, disabled=False),
               target_binding=dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=UNIT))
    return dict(actor_id=A, decision_type="use_stratagem", request_id=viewer + "-ambush",
                schema_version="decision-request-view-v6-viewer-identities", is_parameterized=False,
                payload=dict(finite=True, stratagem_context=ctx), options=[
                    dict(option_id="decline_stratagem_window", payload=dict(submission_kind="decline_stratagem_window")),
                    dict(option_id="use-stratagem:aeldari:corsair-coterie:outcast-ambush:target:" + UNIT, payload=use)])


def fixture(viewer):
    grant, path, selected = base.fixture(viewer)
    request = path["pending_decision"]
    request["interaction"].update(proposal_kind="normal_move", submission_kind="parameterized",
                                  selected_entity_ids=[UNIT], required_inputs=["model_paths", "final_poses"])
    request["options"][0]["payload"] = dict(submission_kind="parameterized")
    for p in (path["pending_proposal"], request["payload"]["proposal_request"]):
        p["spatial_context_hash"] = "a" * 64
    issued = move.ranger.decision(request)
    selected[2]["payload"] = deepcopy(issued)
    shooting = dict(actor_id=A, request_id=viewer + "-shoot", decision_type="select_shooting_unit",
                    payload=dict(TURN, phase="shooting"), options=[
                        dict(option_id=UNIT, payload=dict(unit_instance_id=UNIT)),
                        dict(option_id="complete_shooting_phase", payload=dict(skipped_unit_ids=[UNIT]))])
    after = dict(deepcopy(path), current_battle_phase="shooting", pending_proposal=None, projection_state_hash="c" * 64,
                 pending_decision=dict(deepcopy(shooting), schema_version=request["schema_version"], is_parameterized=False))
    rows = after["battlefield_view"]["authoritative"]["models_by_id"]
    paths, displacements, motions, checks = [], [], [], []
    for i, (x, y, facing) in enumerate(focus.POINTS[A]):
        model = f"ranger-{i}"
        rows[model]["pose"]["position"]["x_inches"] += 0.25
        poses = [dict(position=dict(x=u, y=y, z=0), facing=dict(degrees=facing)) for u in (x, x + 0.25)]
        path_row = dict(model_id=model, poses=poses)
        paths.append(path_row)
        endpoints = dict(model_instance_id=model, start_pose=deepcopy(poses[0]), end_pose=deepcopy(poses[1]))
        displacements.append(dict(endpoints, source_phase="movement", source_step="move_units",
                                  displacement_kind="normal_move", path_witness=dict(model_paths=[deepcopy(path_row)])))
        check = dict(is_valid=True, violations=[], model_id=model)
        checks.append(check)
        motions.append(dict(deepcopy(endpoints), movement_mode="normal", path_validation_result=deepcopy(check),
                            terrain_path_legality_result=deepcopy(check)))
    action = dict(proposal_request_id=request["request_id"], unit_instance_id=UNIT, movement_mode="normal",
                  movement_phase_action="normal_move", witness=dict(model_paths=paths))
    result = dict(actor_id=A, request_id=request["request_id"], result_id=viewer + "-accepted",
                  decision_type="submit_movement_proposal", selected_option_id="submit_parameterized_payload",
                  payload=dict(deepcopy(action), proposal_kind="normal_move"))
    recorded = dict(record_id=viewer + "-record", request=deepcopy(issued), result=result)
    activation = dict(TURN, **action, phase="movement", phase_body_status="activation_complete",
                      request_id=viewer + "-movement", result_id=viewer + "-original", component_unit_instance_ids=[UNIT],
                      displacement_kind="normal_move", model_movements=motions, path_validation_results=checks,
                      terrain_path_legality_results=deepcopy(checks),
                      transition_batch=dict(placements=[], removals=[], displacements=displacements),
                      coherency_result=dict(status="coherent", unit_instance_id=UNIT, violations=[],
                                            model_instance_ids=[m["model_id"] for m in paths]))
    done = dict(TURN, phase="movement", phase_body_status="move_units_complete", step="move_units",
                unarrived_reserve_count=0)
    control = dict(game_id=GAME, battle_round=1, phase="movement", record_ids=[viewer + "-control"])
    end = dict(timing_window=dict(TURN, phase="movement", window_id=viewer + "-end",
                                  descriptor=dict(phase="movement", trigger_kind="end_phase")))
    phase = dict(TURN, completed_phase="movement", next_phase="shooting", phase_body_status="move_units_complete")
    source = dict(TURN, phase="shooting", timing="phase_end", record_id=viewer + "-source")
    proximity = dict(TURN, phase="shooting", source_objective_control_record=source, snapshot_id=viewer + "-snapshot",
                     removed_model_ids=[], objective_ids_by_unit_instance_id={})
    start = dict(timing_window=dict(TURN, phase="shooting", window_id=viewer + "-start",
                                    descriptor=dict(phase="shooting", trigger_kind="start_phase")))
    offered = move.ranger.decision(ambush(viewer, GAME))
    ctx = offered["payload"]["stratagem_context"]
    scope = dict(TURN, phase="shooting", request_id=offered["request_id"], player_id=A)
    opened = dict(scope, phase_body_status="active_shooting_phase_stratagem_pending", stratagem_context=deepcopy(ctx))
    decline = dict(actor_id=A, request_id=offered["request_id"], decision_type="use_stratagem", result_id=viewer + "-decline",
                   selected_option_id="decline_stratagem_window", payload=dict(submission_kind="decline_stratagem_window"))
    choice = dict(record_id=viewer + "-choice", request=deepcopy(offered), result=decline)
    declined = dict(scope, decision_type="use_stratagem", timing_window_id=ctx["timing_window_id"],
                    trigger_kind="during_phase", result_id=decline["result_id"])
    history = [("decision_recorded", recorded), ("movement_activation_completed", activation), ("move_units_completed", done),
               ("end_boundary_objective_control_determined", control), ("timing_window_opened", end),
               ("timing_window_resolved", deepcopy(end)), ("battle_phase_completed", phase),
               ("objective_marker_phase_start_proximity_snapshot", proximity), ("timing_window_opened", start),
               ("timing_window_resolved", deepcopy(start)), ("decision_requested", offered),
               ("active_shooting_phase_stratagem_window_opened", opened), ("decision_recorded", choice),
               ("stratagem_window_declined", declined), ("decision_requested", shooting)]
    events = [dict(event_id=viewer + "-event-" + str(i), event_type=kind, payload=payload)
              for i, (kind, payload) in enumerate(history)]
    return SimpleNamespace(views=[grant, path, after], histories=[selected, events], result=result, activation=activation,
                           displacements=displacements, rows=rows, request=after["pending_decision"], events=events)


class FlittingTests(unittest.TestCase):
    def setUp(self):
        self.players = {viewer: fixture(viewer) for viewer in (A, B)}
        self.a, self.b = self.players[A], self.players[B]
        self.revisions = {A: [75, 79, 94], B: [53, 57, 72]}
        self.index, self.reads = 0, []
        self.enterContext(patch.dict(focus.prepare.__globals__, start=lambda: (SESSION, self.revisions[A][0], A + "-grant")))
        self.enterContext(patch.object(core, "projection", side_effect=self.projection))
        self.enterContext(patch.object(core, "request", side_effect=self.metadata))
        self.enterContext(patch.object(move.ranger.multi, "viewer_events", side_effect=self.delta))
        self.sent = self.enterContext(patch.object(core, "command", side_effect=self.choose))

    def choose(self, session, actor, revision, submission, request_id):
        self.assertEqual(self.index, 0, "setup must stop at the path and verification must be read-only")
        self.assertEqual((session, actor, revision, request_id), (SESSION, A, 75, A + "-grant"))
        self.assertEqual(submission, dict(submission_kind="finite_option", option_id=focus.GRANT))
        self.index = 1

    def projection(self, session, viewer):
        self.assertEqual(session, SESSION)
        return self.revisions[viewer][self.index], self.players[viewer].views[self.index]

    def metadata(self, viewer, path):
        self.assertEqual(path, "/sessions/" + SESSION)
        revision, view = self.projection(SESSION, viewer)
        request = view["pending_decision"]
        status = dict(stage="battle", status_kind="waiting_for_decision", actor_id=A,
                      pending_request_id=request["request_id"], decision_type=request["decision_type"])
        return dict(schema_version="session-metadata-v47-contract", session_id=SESSION, game_id=GAME,
                    engine_build_id=core.BUILD, server_contract_version="49.3.0", lifecycle_status=status,
                    session_state="active", visibility=dict(role="player", player_id=viewer),
                    projection_state_hash=view["projection_state_hash"], session_revision=revision,
                    event_cursor=f"{viewer}-{self.index}")

    def delta(self, session, viewer, old, row, view):
        self.assertEqual(session, SESSION)
        self.assertEqual(old["cursor"], f"{viewer}-{self.index - 1}")
        self.assertEqual(old["revision"], self.revisions[viewer][self.index - 1])
        self.assertEqual(row["revision"], self.revisions[viewer][self.index])
        self.assertIs(view, self.players[viewer].views[self.index])
        self.reads.append((self.index, viewer))
        return self.players[viewer].histories[self.index - 1]

    def prepare(self):
        receipt = json.loads(json.dumps(move.prepare()))
        self.sent.assert_called_once()
        self.assertEqual(self.index, 1)
        self.assertEqual(self.reads, [(1, A), (1, B)])
        self.index = 2
        return receipt

    def test_one_grant_and_two_histories_per_viewer(self):
        saved = self.prepare()
        self.assertNotEqual(saved["baseline"][A]["decision"], saved["baseline"][B]["decision"])
        move.verify(saved)
        self.sent.assert_called_once()
        self.assertEqual(self.reads, [(1, A), (1, B), (2, A), (2, B)])

    def test_wrong_grant_before_selection(self):
        self.a.views[0]["pending_decision"]["payload"]["available_grants"][0]["unit_effect_payload"]["fire_overwatch_forbidden"] = False
        with self.assertRaises(SystemExit):
            move.prepare()
        self.sent.assert_not_called()

    def test_missing_effect_after_selection(self):
        self.b.histories[0][1]["payload"]["persisting_effects"].pop()
        with self.assertRaises(SystemExit):
            move.prepare()
        self.sent.assert_called_once()

    def test_unrelated_editor(self):
        self.a.views[1]["pending_decision"]["interaction"]["selected_entity_ids"] = [focus.UNITS[B]]
        with self.assertRaises(SystemExit):
            move.prepare()

    def test_swapped_viewer_receipt_fails_before_reads(self):
        saved = self.prepare()
        saved["baseline"][B] = saved["baseline"][A]
        with self.assertRaises(SystemExit):
            move.verify(saved)
        self.assertEqual(self.reads, [(1, A), (1, B)])

    def test_viewer_specific_decisions(self):
        saved = self.prepare()
        self.b.events[:] = deepcopy(self.a.events)
        with self.assertRaises(SystemExit):
            move.verify(saved)

    def test_changed_model_or_cp(self):
        saved = self.prepare()
        for holder, key, value in (
            (self.a.rows["ranger-0"]["pose"], "facing_degrees", 1),
            (self.b.rows["ranger-4"]["pose"]["position"], "x_inches", 9),
            (self.a.rows[focus.FORGE]["pose"]["position"], "x_inches", 41),
            (self.b.views[2]["public_command_point_ledgers"][1], "command_points", 0),
        ):
            with self.subTest(key=key), patch.dict(holder, {key: value}), self.assertRaises(SystemExit):
                move.verify(saved)

    def test_wrong_path_order_mode_or_extra_field(self):
        saved = self.prepare()
        answer = self.a.result["payload"]
        paths = answer["witness"]["model_paths"]
        for changes in (dict(witness=dict(model_paths=list(reversed(paths)))), dict(witness=dict(model_paths=paths[:4])),
                        dict(movement_mode="advance"), dict(selected_movement_action_grant_hook_ids=[focus.GRANT])):
            with self.subTest(field=list(changes)), patch.dict(answer, changes), self.assertRaises(SystemExit):
                move.verify(saved)

    def test_stale_action_or_incomplete_displacement(self):
        saved = self.prepare()
        for holder, key, value in (
            (self.a.activation, "request_id", A + "-grant"),
            (self.a.result, "request_id", A + "-movement"),
            (self.b.displacements[4], "path_witness", self.b.displacements[0]["path_witness"]),
            (self.a.displacements[2]["end_pose"]["facing"], "degrees", False),
            (self.a.activation, "model_movements", self.a.activation["model_movements"][1:]),
            (self.b.activation["coherency_result"], "status", "broken"),
        ):
            with self.subTest(key=key), patch.dict(holder, {key: value}), self.assertRaises(SystemExit):
                move.verify(saved)

    def test_ambush_requires_current_finite_offer_and_friendly_target(self):
        request = ambush(A, GAME)
        decline, use = request["options"]
        request["options"].reverse()
        self.assertEqual(move.check_ambush(request, GAME), decline["option_id"])
        for holder, key, value in (
            (request, "actor_id", B),
            (request, "is_parameterized", True),
            (request["payload"], "finite", 1),
            (request["payload"]["stratagem_context"], "game_id", "different-game"),
            (decline, "option_id", use["option_id"]),
            (decline["payload"], "submission_kind", "use_stratagem"),
            (use["payload"]["target_binding"], "target_unit_instance_id", focus.UNITS[B]),
            (use["payload"]["catalog_record"]["definition"], "stratagem_id", "different-stratagem"),
            (use["payload"]["context"], "trigger_kind", "end_phase"),
        ):
            with self.subTest(key=key), patch.dict(holder, {key: value}), self.assertRaises(SystemExit):
                move.check_ambush(request, GAME)

    def test_shooting_proximity_and_bound_window(self):
        saved = self.prepare()
        for holder, key, value in (
            (self.a.events[7]["payload"], "removed_model_ids", ["ranger-1"]),
            (self.b.events[7]["payload"]["source_objective_control_record"], "phase", "movement"),
            (self.b.events[11]["payload"], "player_id", B),
            (self.a.events[11]["payload"]["stratagem_context"], "timing_window_id", "other-window"),
        ):
            with self.subTest(key=key), patch.dict(holder, {key: value}), self.assertRaises(SystemExit):
                move.verify(saved)

    def test_decline_must_match_issued_option_and_result(self):
        saved = self.prepare()
        choice, declined = self.b.events[12]["payload"], self.b.events[13]["payload"]
        for holder, key, value in (
            (choice["request"], "request_id", B + "-other"),
            (choice["result"], "actor_id", B),
            (choice["result"], "selected_option_id", move.USE),
            (choice["result"]["payload"], "submission_kind", "use_stratagem"),
            (declined, "result_id", self.b.result["result_id"]),
            (declined, "timing_window_id", "another-window"),
        ):
            with self.subTest(key=key), patch.dict(holder, {key: value}), self.assertRaises(SystemExit):
                move.verify(saved)

    def test_stopping_at_ambush_is_incomplete(self):
        saved = self.prepare()
        del self.a.events[12:]
        with self.assertRaises(SystemExit):
            move.verify(saved)
        self.sent.assert_called_once()

    def test_wrong_next_request_or_extra_decision(self):
        saved = self.prepare()
        for key, value in (("request_id", B + "-move"), ("actor_id", B), ("decision_type", "select_shooting_type"),
                           ("options", self.b.request["options"][1:])):
            with self.subTest(key=key), patch.dict(self.b.request, {key: value}), self.assertRaises(SystemExit):
                move.verify(saved)
        self.b.events.append(deepcopy(self.b.events[0]))
        with self.assertRaises(SystemExit):
            move.verify(saved)
        self.sent.assert_called_once()


if __name__ == "__main__":
    unittest.main()
