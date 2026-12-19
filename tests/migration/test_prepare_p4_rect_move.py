"""Offline controls for one vehicle path. All snapshots and events are synthetic."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import Mock, call, mock_open, patch

helpers = Path(__file__).resolve().parent
check = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_rect_move.py")))
base = SimpleNamespace(**runpy.run_path(str(helpers / "test_prepare_p3_rect.py")))
A, B, GAME, SESSION = base.A, base.B, base.GAME, base.SESSION
UNIT, MODEL = base.UNITS[A], base.MODELS[A]
TURN = dict(game_id=GAME, battle_round=1, active_player_id=A)
MOVE, SUBMIT = "submit_movement_proposal", "submit_parameterized_payload"


def metadata(player, view, revision, cursor):
    scope = dict(role="player", player_id=player, delay_revisions=0, may_mutate_lifecycle=False,
                 may_submit_decision=True, omniscient=False)
    request = view["pending_decision"]
    status = dict(stage="battle", status_kind="waiting_for_decision", actor_id=A,
                  pending_request_id=request["request_id"], decision_type=request["decision_type"])
    return dict(schema_version="session-metadata-v47-contract", server_contract_version="49.3.0",
                engine_build_id=check.core.BUILD, session_id=SESSION, game_id=GAME, visibility=scope,
                session_state="active", lifecycle_status=status, terminal_reason=None, last_activity_at=None,
                session_revision=revision, event_cursor=cursor, projection_state_hash=view["projection_state_hash"])


def fixture(player):
    revision = 74 if player == A else 53
    key = "path-" + player
    identity = dict(request_id=key, decision_type=MOVE, actor_id=A)
    action = dict(unit_instance_id=UNIT, movement_phase_action="normal_move", proposal_kind="normal_move")
    context = dict(source_selected_option_id="normal_move", movement_mode="normal",
                   selected_movement_action_grants=[], selected_movement_action_grant_hook_ids=[])
    proposal = dict(**identity, **action, context=context, game_id=GAME, battle_round=1, phase="movement",
                    source_decision_request_id="action-" + player, source_decision_result_id="choice-" + player,
                    placement_kinds=[], spatial_context_hash="a" * 64)
    limits = dict(candidate_option_ids=[SUBMIT], entity_kinds=["unit", "model"], must_preserve_coherency=True,
                  may_enter_engagement_range=False, proposal_schema_ref="proposal-payload.schema.json#/$defs/movement",
                  submission_schema_ref="parameterized-submission.schema.json")
    interaction = dict(schema_version="interaction-descriptor-v2-variants", submission_kind="parameterized",
                       interaction_kind="path_editor", proposal_kind="normal_move", selected_entity_ids=[UNIT],
                       required_inputs=["model_paths", "final_poses"], constraints=limits)
    issued = dict(identity, options=[dict(option_id=SUBMIT, payload=dict(submission_kind="parameterized"))],
                  payload=dict(proposal_request=deepcopy(proposal)))
    request = dict(deepcopy(issued), schema_version=base.SCHEMA, is_parameterized=True, interaction=interaction)
    after = base.shooting(player)
    after.update(player_ids=[A, B], nested_interaction_requests=[], public_command_point_ledgers=[
        dict(player_id=p, command_points=1, transactions=[]) for p in (A, B)])
    rows = after["battlefield_view"]["authoritative"]["models_by_id"]
    rows[MODEL]["pose"]["position"]["x_inches"] = 21.5
    before = dict(deepcopy(after), pending_decision=request, pending_proposal=proposal,
                  current_battle_phase="movement", projection_state_hash="c" * 64)
    before["battlefield_view"]["authoritative"]["models_by_id"][MODEL]["pose"]["position"]["x_inches"] = 10
    initial = metadata(player, before, revision, "initial-" + player)

    poses = [dict(position=dict(x=x, y=57.4, z=0.0), facing=dict(degrees=0.0)) for x in (10, 21.5)]
    witness = dict(model_paths=[dict(model_id=MODEL, poses=poses)])
    answer = dict(action, proposal_request_id=key, movement_mode="normal", witness=deepcopy(witness))
    result = dict(identity, selected_option_id=SUBMIT, result_id="path-result-" + player, payload=answer)
    record = dict(record_id="record-" + player, request=issued, result=result)
    motion = dict(model_instance_id=MODEL, start_pose=deepcopy(poses[0]), end_pose=deepcopy(poses[1]))
    displacement = dict(motion, source_phase="movement", source_step="move_units", displacement_kind="normal_move",
                        path_witness=deepcopy(witness))
    batch = dict(placements=[], removals=[], displacements=[displacement])
    activation = dict(TURN, phase="movement", unit_instance_id=UNIT, component_unit_instance_ids=[UNIT],
                      request_id="action-" + player, result_id="choice-" + player, proposal_request_id=key,
                      movement_mode="normal", movement_phase_action="normal_move", displacement_kind="normal_move",
                      phase_body_status="activation_complete", witness=witness, transition_batch=batch,
                      model_movements=[dict(deepcopy(motion), movement_mode="normal")])
    done = dict(TURN, phase="movement", phase_body_status="move_units_complete", step="move_units",
                unarrived_reserve_count=0)
    control = dict(game_id=GAME, battle_round=1, phase="movement", record_ids=["objectives-" + player])
    end = dict(timing_window=dict(TURN, phase="movement", window_id="end-" + player,
                                  descriptor=dict(phase="movement", trigger_kind="end_phase")))
    phase = dict(TURN, completed_phase="movement", next_phase="shooting", phase_body_status="move_units_complete")
    start = dict(timing_window=dict(TURN, phase="shooting", window_id="start-" + player,
                                    descriptor=dict(phase="shooting", trigger_kind="start_phase")))
    asked = {k: deepcopy(after["pending_decision"][k]) for k in identity.keys() | {"options", "payload"}}
    items = [("decision_recorded", record), ("movement_activation_completed", activation), ("move_units_completed", done),
             ("end_boundary_objective_control_determined", control), ("timing_window_opened", end),
             ("timing_window_resolved", deepcopy(end)), ("battle_phase_completed", phase), ("timing_window_opened", start),
             ("timing_window_resolved", deepcopy(start)), ("decision_requested", asked)]
    events = [dict(event_type=kind, sequence_number=i, event_id=f"{player}-{i}", payload=body)
              for i, (kind, body) in enumerate(items, revision + 1)]
    final = metadata(player, after, revision + len(events), "final-" + player)
    delta = dict(schema_version="event-delta-v6-viewer-identities", session_id=SESSION, game_id=GAME,
                 visibility_role="player", supplied_cursor=initial["event_cursor"], from_revision=revision,
                 to_revision=final["session_revision"], projection_state_hash=after["projection_state_hash"],
                 has_more=False, resync_required=False, events=events)
    return SimpleNamespace(before=before, initial=initial, after=after, final=final, rows=rows, delta=delta,
                           events=events, activation=activation, record=record, displacement=displacement)


class VehicleMoveTests(unittest.TestCase):
    def setUp(self):
        self.players = {p: fixture(p) for p in (A, B)}
        self.a, self.b = self.players.values()

    def steps(self):
        unit = dict(request_id="unit", decision_type="select_movement_unit", is_parameterized=False,
                    options=[dict(option_id=UNIT)])
        action = dict(request_id="action-" + A, decision_type="select_movement_action", is_parameterized=False,
                      options=[dict(option_id="normal_move")], payload=dict(unit_instance_id=UNIT))
        view = self.a.before
        return [(A, 65, dict(view, pending_decision=unit), unit), (A, 70, dict(view, pending_decision=action), action),
                (A, 74, view, view["pending_decision"])]

    def prepare(self):
        forbidden = Mock(side_effect=AssertionError("setup reached the path submission"))
        with patch.object(check.rect, "create", return_value=SESSION), \
                patch.object(check.rect.flow, "current", side_effect=self.steps()), \
                patch.dict(check.charge.start.__globals__, move=forbidden), \
                patch.object(check.core, "command") as sent, \
                patch.object(check.core, "projection", return_value=(53, self.b.before)) as projection, \
                patch.object(check.core, "request", side_effect=lambda p, path: self.players[p].initial):
            saved = check.prepare()
        forbidden.assert_not_called()
        projection.assert_called_once_with(SESSION, B)
        self.assertEqual(sent.call_args_list, [
            call(SESSION, A, 65, dict(submission_kind="finite_option", option_id=UNIT), "unit"),
            call(SESSION, A, 70, dict(submission_kind="finite_option", option_id="normal_move"), "action-" + A)])
        return json.loads(json.dumps(saved))

    def read(self, player, path):
        if path == f"/sessions/{SESSION}":
            return self.players[player].final
        self.assertEqual(path, f"/sessions/{SESSION}/events?cursor=initial-{player}&limit=500")
        return self.players[player].delta

    def verify(self, saved):
        def snapshot(session, player):
            row = self.players[player]
            return row.final["session_revision"], row.after

        with patch.object(check.core, "projection", side_effect=snapshot) as projected, \
                patch.object(check.core, "request", side_effect=self.read) as reads, \
                patch.object(check.core, "command") as sent, patch.object(check.rect, "create") as created:
            try:
                check.verify(saved)
                self.assertEqual(projected.call_args_list, [call(SESSION, p) for p in (A, B)])
                self.assertEqual(reads.call_count, 4)
            finally:
                sent.assert_not_called()
                created.assert_not_called()

    def reject(self, *cases):
        saved = self.prepare()
        for row, field, value in cases:
            with self.subTest(field=field), patch.dict(row, {field: value}), self.assertRaises(SystemExit):
                self.verify(saved)

    def test_setup_stops_before_move_and_verification_only_reads_two_scoped_histories(self):
        saved = self.prepare()
        for p, revision in ((A, 74), (B, 53)):
            row = saved["baseline"][p]
            self.assertEqual((row["revision"], row["request"]), (revision, "path-" + p))
            self.assertEqual(set(row), {"revision", "request", "cursor", "decision", "rows", "ledgers"})
        self.verify(saved)

    def test_existing_charge_route_still_submits_the_path_and_skips_shooting(self):
        shooter = self.a.after
        request = dict(request_id="charge", decision_type="select_charging_unit")
        charge = dict(shooter, current_battle_phase="charge", pending_decision=request)
        steps = self.steps() + [(A, 84, shooter, shooter["pending_decision"]), (A, 95, charge, request)]
        offer = Mock(return_value=UNIT)
        with patch.object(check.rect, "create", return_value=SESSION), \
                patch.object(check.rect.flow, "current", side_effect=steps), \
                patch.dict(check.charge.start.__globals__, offer=offer), \
                patch.object(check.core, "command") as sent, patch("builtins.print"):
            self.assertEqual(check.charge.start(check.rect), (SESSION, 95, "charge", UNIT))
        answer = dict(submission_kind="parameterized_payload", payload=self.a.record["result"]["payload"])
        self.assertEqual(sent.call_args_list[2:], [
            call(SESSION, A, 74, answer, "path-" + A),
            call(SESSION, A, 84, dict(submission_kind="finite_option", option_id="complete_shooting_phase"), "shooter-" + A)])

    def test_wrong_offer_start_source_or_active_player(self):
        request = self.b.before["pending_decision"]
        proposal = self.b.before["pending_proposal"]
        pose = self.a.before["battlefield_view"]["authoritative"]["models_by_id"][MODEL]["pose"]
        for row, field, value in (
            (self.b.initial["lifecycle_status"], "actor_id", B), (self.a.before, "battle_round", True),
            (self.b.before, "viewer_player_id", A), (pose, "facing_degrees", 180),
            (proposal, "source_decision_result_id", "wrong"), (proposal, "unit_instance_id", base.UNITS[B]),
            (request["interaction"], "selected_entity_ids", [base.UNITS[B]]), (request, "is_parameterized", False),
        ):
            with self.subTest(field=field), patch.dict(row, {field: value}), self.assertRaises(SystemExit):
                self.prepare()

    def test_changed_grant_or_non_normal_mode_even_if_projection_copies_agree(self):
        view = self.a.before
        for key, value in (("movement_mode", "advance"), ("source_selected_option_id", "advance"),
                           ("selected_movement_action_grants", ["grant"]), ("fall_back_mode", "ordered_retreat")):
            with self.subTest(key=key), patch.dict(view["pending_proposal"]["context"], {key: value}), \
                    patch.dict(view["pending_decision"]["payload"]["proposal_request"]["context"], {key: value}), \
                    self.assertRaises(SystemExit):
                self.prepare()

    def test_pending_proposal_links_back_to_the_action_just_selected(self):
        view = self.a.before
        with patch.dict(view["pending_proposal"], source_decision_request_id="different-action"), \
                patch.dict(view["pending_decision"]["payload"]["proposal_request"], source_decision_request_id="different-action"), \
                self.assertRaisesRegex(SystemExit, "wrong Normal Move action source"):
            self.prepare()

    def test_stale_or_mismatched_snapshot(self):
        self.reject((self.a.final, "session_revision", 74), (self.b.final, "projection_state_hash", "a" * 64),
                    (self.b.final["visibility"], "omniscient", True), (self.b.final["visibility"], "player_id", A),
                    (self.a.final["lifecycle_status"], "pending_request_id", "shooter-" + B),
                    (self.a.after, "current_battle_phase", "movement"), (self.b.after, "pending_proposal", {}),
                    (self.a.after["pending_decision"], "actor_id", B), (self.b.after, "nested_interaction_requests", [{}]))

    def test_wrong_final_pose_model_or_cp(self):
        self.reject((self.a.rows[MODEL]["pose"]["position"], "x_inches", 21.4),
                    (self.b.rows[base.MODELS[B]]["pose"], "facing_degrees", 0),
                    (self.a.rows[MODEL]["geometry"], "height_inches", 12),
                    (self.b.rows[base.MODELS[B]], "extra", True), (self.b.rows, "extra-model", {}),
                    (self.a.after["public_command_point_ledgers"][1], "command_points", 0))

    def test_no_cursor_drift_partial_stream_gaps_duplicates_or_extra_actions(self):
        delta, events = self.b.delta, self.b.events
        self.reject((delta, "supplied_cursor", "initial-" + A), (delta, "has_more", True),
                    (delta, "resync_required", True), (delta, "events", events[:-1]),
                    (events[2], "sequence_number", 58), (events[1], "event_id", events[0]["event_id"]),
                    (events[3], "event_type", "decision_recorded"), (events[0], "payload", self.a.record))
        saved = self.prepare()
        for kind in ("decision_recorded", "movement_activation_completed", "command_points_spent", "decision_requested"):
            extra = dict(event_id="extra", sequence_number=64, event_type=kind, payload={})
            with self.subTest(kind=kind), patch.dict(delta, events=events + [extra], to_revision=64), \
                    patch.dict(self.b.final, session_revision=64), self.assertRaises(SystemExit):
                self.verify(saved)

    def test_source_action_ids_are_separate_from_the_recorded_path(self):
        record, activation = self.a.record, self.a.activation
        result = record["result"]
        self.reject((result, "actor_id", B), (result, "selected_option_id", "normal_move"),
                    (result, "request_id", "action-" + A), (result, "result_id", "choice-" + A),
                    (record["request"], "request_id", "path-" + B), (activation, "request_id", "path-" + A),
                    (activation, "result_id", result["result_id"]), (activation, "proposal_request_id", "path-" + B),
                    (activation, "component_unit_instance_ids", [base.UNITS[B]]))

    def test_no_extra_waypoint_boolean_or_unreviewed_displacement(self):
        answer = self.b.record["result"]["payload"]
        path = answer["witness"]["model_paths"][0]
        poses = path["poses"]
        self.reject((path, "poses", [poses[0], *poses]), (path, "model_id", base.MODELS[B]),
                    (poses[0]["position"], "z", False), (poses[1]["position"], "x", 22),
                    (answer, "movement_mode", "fly"), (answer, "extra", {}),
                    (self.b.activation, "witness", {}), (self.b.activation["transition_batch"], "removals", [{}]),
                    (self.a.activation, "model_movements", []), (self.a.displacement, "source_phase", "shooting"),
                    (self.b.displacement, "path_witness", {}), (self.b.displacement, "model_instance_id", base.MODELS[B]))

    def test_wrong_phase_transition_or_missing_shooter(self):
        events = self.a.events
        self.reject((events[2]["payload"], "unarrived_reserve_count", 1), (events[3]["payload"], "record_ids", []),
                    (events[4]["payload"]["timing_window"], "phase", "shooting"),
                    (events[6]["payload"], "next_phase", "charge"), (events[9]["payload"], "request_id", "stale"),
                    (self.b.after["pending_decision"]["options"][0], "option_id", base.UNITS[B]))

    def test_bad_receipt_rejected_before_any_reads(self):
        saved = self.prepare()
        with patch.object(check.core, "projection") as read:
            for row, field, value in ((saved, "session_id", "other"), (saved["baseline"][A], "decision", "bad"),
                                      (saved["baseline"][B], "revision", True), (saved["baseline"][B], "cursor", "")):
                with self.subTest(field=field), patch.dict(row, {field: value}), self.assertRaises(SystemExit):
                    check.verify(saved)
            read.assert_not_called()

    def test_cli_private_receipt_and_player_only_verification(self):
        saved = self.prepare()
        path = helpers / ("p4rectmove-" + "a" * 32 + ".json")
        env = {check.core.TOKENS[p]: "synthetic" for p in (A, B)}
        output = mock_open()
        prepare, verify = Mock(return_value=saved), Mock()
        with patch.object(check.core, "LOCAL", helpers), patch("builtins.print") as printed, \
                patch.dict(check.main.__globals__, os=SimpleNamespace(environ=env), prepare=prepare, verify=verify):
            with patch("sys.argv", ["helper", "--prepare", str(path)]), patch.object(Path, "open", output):
                with self.assertRaisesRegex(SystemExit, "invalid credentials"):
                    check.main()
                prepare.assert_not_called()
                with patch.dict(env, {check.core.TOKENS[check.core.ADMIN]: "synthetic"}):
                    check.main()
            prepare.assert_called_once_with()
            output.assert_called_once_with("x", encoding="utf-8")
            data = "".join(c.args[0] for c in output().write.call_args_list).encode()
            self.assertEqual(json.loads(data), saved)
            with patch("sys.argv", ["helper", "--verify", str(path)]), patch.object(Path, "is_file", return_value=True), \
                    patch.object(Path, "stat", return_value=SimpleNamespace(st_size=len(data))), \
                    patch.object(Path, "read_bytes", return_value=data):
                check.main()
            verify.assert_called_once_with(saved)
            self.assertTrue(printed.call_args.args[0].startswith("PASS"))
            with patch("sys.argv", ["helper", "--verify", str(path.with_name("other.json"))]), \
                    self.assertRaisesRegex(SystemExit, "expected private"):
                check.main()


if __name__ == "__main__":
    unittest.main()
