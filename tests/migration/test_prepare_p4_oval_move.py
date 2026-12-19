"""Synthetic controls for one direct Forgefiend path. No Core process or session."""

import json
import runpy
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import Mock, call, patch

helpers = Path(__file__).resolve().parent
check = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_oval_move.py")))
vehicle = SimpleNamespace(**runpy.run_path(str(helpers / "test_prepare_p4_rect_move.py")))
oval = SimpleNamespace(**runpy.run_path(str(helpers / "test_prepare_p3_oval.py")))
A, B, UNIT, MODEL = oval.A, oval.B, oval.UNIT, oval.MODEL
OTHER = oval.base.MODELS[B]
GAME = "p4ovalmv-" + "b" * 32
SESSION = "session-" + GAME


def models(view):
    return view["battlefield_view"]["authoritative"]["models_by_id"]


def fixture(player):
    # Keep the existing ten-event history, replacing the synthetic A roster and path.
    shooting = vehicle.base.shooting(player)
    shooting["game_id"] = GAME
    shooting["battlefield_view"] = oval.movement(player)["battlefield_view"]
    request = shooting["pending_decision"]
    request["payload"]["game_id"] = GAME
    shooter, skip = request["options"]
    shooter.update(option_id=UNIT, payload=dict(unit_instance_id=UNIT))
    skip["payload"].update(game_id=GAME, skipped_unit_ids=[UNIT])
    with patch.dict(vehicle.fixture.__globals__, GAME=GAME, SESSION=SESSION, UNIT=UNIT, MODEL=MODEL,
                    TURN=dict(vehicle.TURN, game_id=GAME)), patch.object(vehicle.base, "shooting", return_value=shooting):
        data = vehicle.fixture(player)
    models(data.before)[MODEL]["pose"]["position"]["x_inches"] = 11.5
    data.rows[MODEL]["pose"]["position"]["x_inches"] = 17.5
    for witness in (data.record["result"]["payload"]["witness"], data.activation["witness"],
                    data.displacement["path_witness"]):
        start, end = witness["model_paths"][0]["poses"]
        start["position"].update(x=11.5, y=58)
        end["position"].update(x=17.5, y=58)
    for row in (data.displacement, data.activation["model_movements"][0]):
        row["start_pose"]["position"].update(x=11.5, y=58)
        row["end_pose"]["position"].update(x=17.5, y=58)
    return data


def placement(actor):
    view = oval.placement(actor)
    view["game_id"] = GAME
    view["pending_proposal"]["game_id"] = GAME
    view["pending_decision"]["payload"]["proposal_request"]["game_id"] = GAME
    return view


class OvalMoveTests(unittest.TestCase):
    def setUp(self):
        self.players = {p: fixture(p) for p in (A, B)}
        self.a, self.b = self.players.values()

    def prepare(self):
        selected = oval.movement(A)
        selected["game_id"] = selected["pending_decision"]["payload"]["game_id"] = GAME
        action = dict(request_id="action-" + A, actor_id=A, decision_type="select_movement_action",
                      options=[dict(option_id="normal_move")], is_parameterized=False, payload=dict(unit_instance_id=UNIT))
        steps = [(B, 12, placement(B)), (A, 21, placement(A)), (A, 65, selected),
                 (A, 70, dict(selected, pending_decision=action)), (A, 74, self.a.before)]
        offers = [(p, rev, view, view["pending_decision"]) for p, rev, view in steps]
        with patch.object(check.rect, "create", return_value=SESSION) as create, \
                patch.object(check.rect.flow, "current", side_effect=offers), \
                patch.object(check.core, "command") as sent, \
                patch.object(check.core, "projection", return_value=(53, self.b.before)) as read, \
                patch.object(check.core, "request", side_effect=lambda p, path: self.players[p].initial):
            saved = check.prepare()
        create.assert_called_once_with(equipment=check.configure)
        read.assert_called_once_with(SESSION, B)
        self.assertEqual(sent.call_count, 4)
        for submitted, (actor, revision, _), model, x, y, facing in (
            (sent.call_args_list[0], steps[0], OTHER, 40, 57.4, 180),
            (sent.call_args_list[1], steps[1], MODEL, 11.5, 58, 0),
        ):
            session, player, rev, answer, key = submitted.args
            self.assertEqual((session, player, rev, key), (SESSION, actor, revision, "deployment-" + actor))
            self.assertEqual(answer["submission_kind"], "parameterized_payload")
            placed, = answer["payload"]["model_placements"]
            self.assertEqual(placed["model_instance_id"], model)
            self.assertEqual(placed["pose"], dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=facing)))
        self.assertEqual(sent.call_args_list[2:], [
            call(SESSION, A, 65, dict(submission_kind="finite_option", option_id=UNIT), "move-" + A),
            call(SESSION, A, 70, dict(submission_kind="finite_option", option_id="normal_move"), "action-" + A)])
        return json.loads(json.dumps(saved))

    def verify(self, saved):
        def get(player, path):
            if path == f"/sessions/{SESSION}":
                return self.players[player].final
            self.assertEqual(path, f"/sessions/{SESSION}/events?cursor=initial-{player}&limit=500")
            return self.players[player].delta

        def current(session, player):
            data = self.players[player]
            return data.final["session_revision"], data.after

        with patch.object(check.core, "request", side_effect=get) as reads, \
                patch.object(check.core, "projection", side_effect=current) as projections, \
                patch.object(check.core, "command") as sent, patch.object(check.rect, "create") as create:
            try:
                check.verify(saved)
                self.assertEqual(projections.call_args_list, [call(SESSION, p) for p in (A, B)])
                self.assertEqual(reads.call_count, 4)
            finally:
                sent.assert_not_called()
                create.assert_not_called()

    def reject(self, *cases):
        saved = self.prepare()
        for target, key, value in cases:
            with self.subTest(field=key), patch.dict(target, {key: value}), self.assertRaises(SystemExit):
                self.verify(saved)

    def test_preparation_stops_before_path_and_verification_reads_both_histories(self):
        saved = self.prepare()
        self.assertEqual(saved["session_id"], SESSION)
        for player, revision in ((A, 74), (B, 53)):
            row = saved["baseline"][player]
            self.assertEqual((row["revision"], row["request"]), (revision, "path-" + player))
            self.assertEqual(set(row), {"revision", "cursor", "request", "decision", "rows", "ledgers"})
        self.verify(saved)
        self.assertEqual(check.move.rect.UNITS[A], vehicle.UNIT)
        self.assertEqual(check.move.RECTANGLE.end, (21.5, 57.4, 0))

    def test_creation_reuses_the_oval_roster_but_issues_a_distinct_game_prefix(self):
        payload = {"config": {"game_id": "p3oval-" + "b" * 32, "preserved": True}}
        with patch.object(check.oval, "configure") as configure:
            check.configure(payload)
            configure.assert_called_once_with(payload)
            self.assertEqual(payload, {"config": {"game_id": GAME, "preserved": True}})
            with self.assertRaisesRegex(SystemExit, "wrong oval game"):
                check.configure(payload)

    def test_wrong_created_session_stops_before_any_player_steps(self):
        with patch.object(check.rect, "create", return_value=oval.SESSION), \
                patch.object(check.rect.flow, "current") as current, patch.object(check.core, "command") as sent:
            with self.assertRaisesRegex(SystemExit, "wrong preparation game"):
                check.prepare()
            current.assert_not_called()
            sent.assert_not_called()

    def test_wrong_start_support_membership_or_viewer_prevents_a_receipt(self):
        row = models(self.a.before)[MODEL]
        for target, key, value in (
            (row["pose"]["position"], "x_inches", 10), (row["pose"]["position"], "z_inches", False),
            (row["geometry"]["support_shape"], "kind", "rectangle"),
            (row["geometry"]["support_shape"]["center"], "x_inches", 0.2),
            (row["geometry"]["measurement_shapes"][0], "width_inches", 92),
            (row, "rules_unit_instance_id", vehicle.UNIT), (row, "split_origin", {}),
            (row["state_context"], "transport_unit_instance_id", "transport"),
            (self.b.initial["visibility"], "player_id", A), (self.b.before, "battle_round", True),
        ):
            with self.subTest(field=key), patch.dict(target, {key: value}), self.assertRaises(SystemExit):
                self.prepare()

    def test_source_mode_grants_or_wrong_selected_unit_rejected_even_when_copies_agree(self):
        view = self.a.before
        proposal = view["pending_proposal"]
        other = view["pending_decision"]["payload"]["proposal_request"]
        context = proposal["context"]
        for key, value in (
            ("source_decision_request_id", "unrelated"), ("unit_instance_id", vehicle.UNIT),
            ("context", dict(context, movement_mode="fly")), ("context", dict(context, selected_movement_action_grants=[{}])),
            ("context", dict(context, selected_movement_action_grant_hook_ids=["hook"])),
        ):
            with self.subTest(field=key), patch.dict(proposal, {key: value}), patch.dict(other, {key: value}), \
                    self.assertRaises(SystemExit):
                self.prepare()

    def test_direct_witness_activation_and_displacement_must_all_match(self):
        answer = self.a.record["result"]["payload"]
        path = answer["witness"]["model_paths"][0]
        poses = path["poses"]
        self.reject((path, "model_id", OTHER), (path, "poses", [poses[0], *poses]),
                    (poses[0]["position"], "x", 10), (poses[1]["position"], "y", 57.4),
                    (poses[1]["facing"], "degrees", False), (answer, "spatial_context_hash", "a" * 64),
                    (self.a.activation, "result_id", "wrong"), (self.a.activation, "witness", {}),
                    (self.b.displacement, "model_instance_id", vehicle.MODEL),
                    (self.b.displacement["end_pose"]["position"], "x", 15.5),
                    (self.b.activation["model_movements"][0]["start_pose"]["position"], "z", 1))

    def test_changed_final_pose_geometry_opponent_or_command_points_rejected(self):
        self.reject((self.a.rows[MODEL]["pose"]["position"], "x_inches", 11.5),
                    (self.b.rows[MODEL]["geometry"]["support_shape"], "rotation_degrees", 90),
                    (self.b.rows[MODEL]["geometry"], "height_inches", 42),
                    (self.a.rows[OTHER]["pose"], "facing_degrees", 0), (self.b.rows[OTHER], "extra", True),
                    (self.b.after["public_command_point_ledgers"][0], "command_points", 0))

    def test_no_partial_duplicate_cross_viewer_or_unexpected_reaction_history(self):
        events = self.b.events
        self.reject((self.b.delta, "has_more", True), (self.b.delta, "supplied_cursor", "initial-" + A),
                    (events[0], "payload", self.a.record), (events[2], "event_id", events[1]["event_id"]),
                    (events[4], "event_type", "decision_recorded"), (events[4], "sequence_number", 0),
                    (self.b.final["visibility"], "omniscient", True), (self.b.final, "session_revision", 53),
                    (self.b.after["pending_decision"], "decision_type", "submit_stratagem_target_proposal"),
                    (self.a.after["pending_decision"]["options"][0], "option_id", vehicle.UNIT),
                    (events[-1]["payload"], "request_id", "path-" + B))

    def test_wrong_session_or_receipt_scope_rejected_before_reads(self):
        saved = self.prepare()
        with patch.object(check.core, "projection") as read:
            for target, key, value in ((saved, "session_id", oval.SESSION), (saved, "session_id", vehicle.SESSION),
                                       (saved["baseline"][A], "revision", True), (saved["baseline"][B], "decision", "")):
                with self.subTest(field=key), patch.dict(target, {key: value}), self.assertRaises(SystemExit):
                    check.verify(saved)
            read.assert_not_called()

    def test_verification_cli_accepts_only_private_oval_move_receipts_with_player_credentials(self):
        saved = self.prepare()
        data = json.dumps(saved).encode()
        env = {check.core.TOKENS[p]: "synthetic" for p in (A, B)}
        path = helpers / (GAME + ".json")
        verify = Mock()
        with patch.object(check.core, "LOCAL", helpers), patch("builtins.print"), \
                patch.dict(check.move.run_cli.__globals__, os=SimpleNamespace(environ=env)), \
                patch.dict(check.main.__globals__, verify=verify):
            for bad in (path.name, str(path.parent.parent / path.name), str(helpers / (oval.GAME + ".json"))):
                with patch("sys.argv", ["helper", "--verify", bad]), self.assertRaisesRegex(SystemExit, "expected private"):
                    check.main()
            with patch("sys.argv", ["helper", "--verify", str(path)]), patch.object(Path, "is_file", return_value=True), \
                    patch.object(Path, "stat", return_value=SimpleNamespace(st_size=len(data))), \
                    patch.object(Path, "read_bytes", return_value=data):
                check.main()
            verify.assert_called_once_with(saved)


if __name__ == "__main__":
    unittest.main()
