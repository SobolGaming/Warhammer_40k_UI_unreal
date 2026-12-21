"""Synthetic two-viewer checks for both vehicles. No Core host or real sessions."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import Mock, call, mock_open, patch

helpers = Path(__file__).resolve().parent
check = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_vehicle_advance.py")))
rect = SimpleNamespace(**runpy.run_path(str(helpers / "test_prepare_p4_rect_move.py")))
oval = SimpleNamespace(**runpy.run_path(str(helpers / "test_prepare_p4_oval_move.py")))
miss = SimpleNamespace(**runpy.run_path(str(helpers / "test_prepare_p5_charge_miss.py")))
A, B, SHAPES = check.A, check.B, ("rectangle", "oval")


def roll(game, unit, player, face):
    spec = dict(expression=dict(quantity=1, sides=6, modifier=0), reason="Advance roll for " + unit,
                actor_id=unit, roll_type="advance_roll", reroll_forbidden_rule_ids=[])
    source = dict(request_id="rolled-" + player, game_id=game, player_id=A, battle_round=1,
                  spec=deepcopy(spec), unit_instance_id=unit, roll_modifiers=[], reroll_permission=None)
    die = dict(roll_id="die-" + player, source="rng", spec=spec, values=[face], total=face)
    state = dict(original_result=die, current_values=[face], current_total=face, rerolls=[], result_override=None)
    raw = dict(roll_id=die["roll_id"], roll_type="advance_roll", value=face, component_values=[face], result_override=None)
    trace = dict(unmodified=raw, intrinsic_offset=0, applied_modifier_ids=[], modifiers=[],
                 modified_value=face, unbounded_value=face, final_value=face)
    return dict(request=source, roll_state=state, value=face, modified_roll=trace)


def metadata(data, view, revision, cursor):
    meta = rect.metadata(view["viewer_player_id"], view, revision, cursor)
    meta.update(session_id=data.session, game_id=data.game)
    meta["lifecycle_status"]["actor_id"] = view["active_player_id"]
    return meta


def fixture(shape, player, face):
    base = rect if shape == "rectangle" else oval
    data = base.fixture(player)
    data.game = check.PREFIX[shape] + "a" * 32
    data.session = "session-" + data.game
    data.unit = base.UNIT
    data.roll = roll(data.game, data.unit, player, face)
    before = data.before
    before.update(game_id=data.game)
    for ledger in before["public_command_point_ledgers"]:
        ledger["transactions"] = [miss.gain(ledger["player_id"], A)["transaction"]]
    request = before["pending_decision"]
    request["interaction"]["proposal_kind"] = "advance"
    for p in (before["pending_proposal"], request["payload"]["proposal_request"],
              data.record["request"]["payload"]["proposal_request"]):
        p.update(game_id=data.game, movement_phase_action="advance", proposal_kind="advance")
        p["context"].update(source_selected_option_id="advance", movement_mode="advance", advance_roll=deepcopy(data.roll))
    data.record["result"]["payload"].update(movement_phase_action="advance", proposal_kind="advance", movement_mode="advance")
    data.activation.update(game_id=data.game, movement_phase_action="advance", movement_mode="advance",
                           displacement_kind="advance", advance_roll=deepcopy(data.roll),
                           advance_eligibility_grants=[], advance_move_grants=[])
    data.displacement["displacement_kind"] = data.activation["model_movements"][0]["movement_mode"] = "advance"
    data.initial["session_id"], data.initial["game_id"] = data.session, data.game

    # A's Advance and B's Command step use the original movement and Charge miss fixtures.
    next_turn = miss.history(player)
    unit = next_turn.request
    unit["payload"]["game_id"] = data.game
    data.after.update(game_id=data.game, active_player_id=B, current_battle_phase="movement", pending_decision=unit,
                      public_command_point_ledgers=next_turn.view["public_command_point_ledgers"])
    data.events[2]["payload"]["game_id"] = data.game
    del data.events[3:]
    for phase in ("shooting", "charge", "fight"):
        event = dict(game_id=data.game, active_player_id=A, battle_round=1, phase=phase,
                     phase_body_status=phase + "_phase_complete")
        if phase != "fight":
            event["skipped_unit_ids"] = []
        data.events.append(dict(event_type=phase + "_phase_completed", payload=event))
    data.events.extend(next_turn.events[-4:])
    data.events[-2]["payload"]["game_id"] = data.game
    data.events[-1]["payload"] = deepcopy(check.move.roll.decision_fields(unit))
    entry = dict(game_id=data.game, battle_round=1, phase="movement", active_player_id=B)
    data.events.insert(-1, dict(event_type="movement_phase_entered", payload=entry))
    for i, event in enumerate(data.events, data.initial["session_revision"] + 1):
        event.update(event_id=f"event-{player}-{i}", sequence_number=i)
    final = data.initial["session_revision"] + len(data.events)
    data.final = metadata(data, data.after, final, "final-" + player)
    data.delta.update(game_id=data.game, session_id=data.session, to_revision=final)
    return data


class VehicleAdvance(unittest.TestCase):
    def arrange(self, shape, face=3):
        self.shape = shape
        self.route = check.ROUTES[shape]
        self.core, self.roster = self.route.fixture.core, self.route.fixture.rect
        self.players = {p: fixture(shape, p, face) for p in (A, B)}
        self.a, self.b = self.players.values()
        self.session = self.a.session
        payload = dict(unit_instance_id=self.a.unit, movement_phase_action="advance", movement_mode="advance")
        request = dict(actor_id=A, decision_type=check.ACTION, is_parameterized=False, request_id="action-" + A,
                       payload=dict(game_id=self.a.game, phase="movement", active_player_id=A, battle_round=1,
                                    unit_instance_id=self.a.unit), schema_version=rect.base.SCHEMA,
                       options=[dict(option_id="normal_move"), dict(option_id="advance", payload=payload)])
        self.action = dict(deepcopy(self.a.before), pending_proposal=None, pending_decision=request)

    def prepare(self):
        unit = dict(request_id="unit", decision_type=check.UNIT, is_parameterized=False,
                    options=[dict(option_id=self.a.unit)])
        route = rect.base if self.shape == "rectangle" else oval
        steps = [(B, 20, route.placement(B)), (A, 35, route.placement(A)),
                 (A, 65, dict(self.action, pending_decision=unit)), (A, 68, self.action)]
        for _, _, v in steps[:2]:
            v["game_id"] = v["pending_proposal"]["game_id"] = self.a.game
            v["pending_decision"]["payload"]["proposal_request"]["game_id"] = self.a.game
        views = [(p, rev, view, view["pending_decision"]) for p, rev, view in steps]
        meta = [metadata(self.a, self.action, 68, "original"), self.a.initial, self.b.initial]
        reads = [(74, self.a.before), (53, self.b.before)]
        self.sent = Mock()
        with (patch.object(self.roster, "create", return_value=self.session),
              patch.object(self.roster.flow, "current", side_effect=views),
              patch.object(self.core, "projection", side_effect=reads),
              patch.object(self.core, "request", side_effect=meta),
              patch.object(self.core, "command", self.sent)):
            saved = check.prepare(self.shape)
        self.assertEqual(self.sent.call_count, 4)
        self.assertEqual(self.sent.call_args_list[3:], [
            call(self.session, A, 68, dict(submission_kind="finite_option", option_id="advance"), "action-" + A)])
        for issued, pos in zip(self.sent.call_args_list[:2], ((40, 57.4, 180), self.route.start), strict=True):
            entry, = issued.args[3]["payload"]["model_placements"]
            x, y, facing = pos
            self.assertEqual(entry["pose"], dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=facing)))
        return json.loads(json.dumps(saved))

    def verify(self, saved):
        def request(player, path):
            if path == f"/sessions/{self.session}":
                return self.players[player].final
            self.assertEqual(path, f"/sessions/{self.session}/events?cursor=initial-{player}&limit=500")
            return self.players[player].delta

        def projection(session, player):
            self.assertEqual(session, self.session)
            data = self.players[player]
            return data.final["session_revision"], data.after

        with (patch.object(self.core, "projection", side_effect=projection) as read,
              patch.object(self.core, "request", side_effect=request) as requests,
              patch.object(self.core, "command") as sent, patch.object(self.roster, "create") as create):
            try:
                check.verify(self.shape, saved)
                self.assertEqual(read.call_args_list, [call(self.session, p) for p in (A, B)])
                self.assertEqual(requests.call_count, 4)
            finally:
                sent.assert_not_called()
                create.assert_not_called()

    def test_both_supports_go_directly_to_the_path_on_low_and_high_rolls(self):
        for shape in SHAPES:
            for face in (1, 6):
                with self.subTest(shape=shape, face=face):
                    self.arrange(shape, face)
                    saved = self.prepare()
                    self.assertEqual(saved["session_id"], self.session)
                    for p, revision in ((A, 74), (B, 53)):
                        row = saved["baseline"][p]
                        self.assertEqual((row["request"], row["revision"]), ("path-" + p, revision))
                        self.assertEqual(set(row), {"revision", "cursor", "request", "decision", "rows", "ledgers"})
                    self.verify(saved)

    def test_game_configuration_is_distinct_and_wrong_session_is_rejected_before_a_command(self):
        for shape in SHAPES:
            self.arrange(shape)
            body = dict(config=dict(game_id="p3rect-" + "a" * 32, unchanged=9))
            with patch.object(check.oval.oval, "configure", side_effect=lambda p: p["config"].update(
                    game_id="p3oval-" + "a" * 32)) as configure:
                check.configure(body, shape)
            self.assertEqual(configure.call_count, int(shape == "oval"))
            self.assertEqual(body, dict(config=dict(game_id=self.a.game, unchanged=9)))
            with (patch.object(self.roster, "create", return_value=rect.SESSION),
                  patch.object(self.core, "command") as sent, patch.object(self.roster.flow, "current") as read):
                with self.assertRaisesRegex(SystemExit, "wrong vehicle session"):
                    check.prepare(shape)
                sent.assert_not_called()
                read.assert_not_called()

    def test_intervening_decisions_remain_unanswered(self):
        for shape in SHAPES:
            for kind in ("select_dice_reroll", "use_stratagem", "select_movement_action_grant", check.UNIT):
                with self.subTest(shape=shape, kind=kind):
                    self.arrange(shape)
                    request = dict(self.action["pending_decision"], request_id="other", decision_type=kind)
                    self.a.before.update(pending_proposal=None, pending_decision=request)
                    with self.assertRaisesRegex(SystemExit, "immediate Advance path"):
                        self.prepare()
                    self.assertEqual(self.sent.call_count, 4)
                    self.assertEqual(self.sent.call_args, call(
                        self.session, A, 68, dict(submission_kind="finite_option", option_id="advance"), "action-" + A))

    def test_wrong_path_actor_roll_shape_or_source_prevents_receipt(self):
        self.arrange("rectangle")
        before = self.a.before
        proposal = before["pending_proposal"]
        ctx = proposal["context"]
        die = deepcopy(self.a.roll["roll_state"]["original_result"])
        die["total"] = True
        for obj, key, value in (
            (proposal, "source_decision_request_id", "different"), (proposal, "unit_instance_id", oval.UNIT),
            (before["public_command_point_ledgers"][0], "command_points", 0),
            (ctx["advance_roll"]["request"], "reroll_permission", {}),
            (ctx, "selected_movement_action_grants", [{}]), (ctx, "movement_mode", "fly"),
            (ctx["advance_roll"]["request"], "roll_modifiers", [{}]),
            (ctx["advance_roll"]["roll_state"], "original_result", die),
            (ctx["advance_roll"]["roll_state"], "rerolls", [{}]),
            (ctx["advance_roll"]["modified_roll"], "final_value", 4),
            (self.b.initial["visibility"], "player_id", A), (self.a.initial, "server_contract_version", "49.4.0"),
            (self.b.before["pending_decision"], "actor_id", B),
        ):
            with self.subTest(field=key), patch.dict(obj, {key: value}), patch.dict(
                    before["pending_decision"]["payload"], proposal_request=deepcopy(proposal)), self.assertRaises(SystemExit):
                self.prepare()
        self.b = self.players[B] = fixture("rectangle", B, 5)
        with self.assertRaisesRegex(SystemExit, "different public"):
            self.prepare()

    def test_different_shape_or_invalid_receipt_stops_before_player_reads(self):
        self.arrange("rectangle")
        saved = self.prepare()
        with patch.object(self.core, "projection") as read, patch.object(check.oval.core, "projection") as other:
            with self.assertRaisesRegex(SystemExit, "wrong vehicle session"):
                check.verify("oval", saved)
            with patch.dict(saved["baseline"][A], revision=True), self.assertRaisesRegex(SystemExit, "invalid receipt"):
                check.verify("rectangle", saved)
            read.assert_not_called()
            other.assert_not_called()

    def test_one_direct_witness_and_identical_roll_must_reach_both_histories(self):
        for shape in SHAPES:
            self.arrange(shape)
            saved = self.prepare()
            for player, data in self.players.items():
                # Keep the face unchanged while replacing the roll in one viewer's history.
                changed = deepcopy(data.roll)
                changed["roll_state"]["original_result"]["roll_id"] = "replacement"
                changed["modified_roll"]["unmodified"]["roll_id"] = "replacement"
                context = data.record["request"]["payload"]["proposal_request"]["context"]
                with self.subTest(shape=shape, player=player, change="activation"), patch.dict(
                        data.activation, advance_roll=changed), self.assertRaisesRegex(SystemExit, "roll or grants"):
                    self.verify(saved)
                with self.subTest(shape=shape, player=player, change="both"), patch.dict(
                        data.activation, advance_roll=changed), patch.dict(
                        context, advance_roll=changed), self.assertRaisesRegex(SystemExit, "recorded decision"):
                    self.verify(saved)
            result = self.a.record["result"]["payload"]
            path = result["witness"]["model_paths"][0]
            for obj, key, value in (
                (result, "movement_mode", "normal"), (result, "advance_roll", self.a.roll),
                (path, "poses", [*path["poses"], path["poses"][0]]), (path, "model_id", rect.base.MODELS[B]),
                (path["poses"][1]["position"], "x", 10), (self.a.activation["advance_roll"], "value", 5),
                (self.b.activation, "advance_eligibility_grants", [{}]), (self.b.activation, "advance_move_grants", [{}]),
                (self.b.displacement["end_pose"]["position"], "y", 22), (self.b.displacement, "displacement_kind", "normal_move"),
                (self.b.activation["model_movements"][0], "movement_mode", "fly"),
                (self.b.rows[self.roster.MODELS[A]]["pose"]["position"], "x_inches", self.route.start[0]),
                (self.a.rows[self.roster.MODELS[B]]["geometry"]["support_shape"], "rotation_degrees", 1),
            ):
                with self.subTest(shape=shape, field=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                    self.verify(saved)

    def test_requires_one_movement_entry_for_b_immediately_before_the_unit_choice(self):
        for shape in SHAPES:
            self.arrange(shape)
            saved = self.prepare()
            for player, data in self.players.items():
                entry = data.events[-2]
                for obj, field, value in (
                    (entry, "event_type", "timing_window_resolved"),
                    (data.events[-1], "event_type", "movement_phase_entered"),
                    (entry["payload"], "active_player_id", A), (entry["payload"], "phase", "shooting"),
                    (entry["payload"], "game_id", "other"), (entry["payload"], "battle_round", True),
                ):
                    with self.subTest(shape=shape, player=player, field=field), patch.dict(
                            obj, {field: value}), self.assertRaises(SystemExit):
                        self.verify(saved)

    def test_stale_cross_viewer_or_spent_cp_and_later_choices_fail_verification(self):
        self.arrange("oval")
        saved = self.prepare()
        events = self.b.events
        for obj, key, value in (
            (events[0], "payload", self.a.record), (events[3], "event_type", "decision_recorded"),
            (events[3]["payload"], "skipped_unit_ids", [self.a.unit]), (events[5]["payload"], "active_player_id", B),
            (events[1], "event_id", events[2]["event_id"]), (events[1], "sequence_number", 0),
            (self.a.delta, "has_more", True), (self.b.delta, "supplied_cursor", "initial-" + A),
            (self.b.final, "session_revision", 53), (self.b.final["visibility"], "omniscient", True),
            (self.b.after["pending_decision"], "actor_id", A), (events[-1]["payload"], "request_id", "late"),
            (self.b.after["public_command_point_ledgers"][1], "command_points", 0),
            (self.b.after["public_command_point_ledgers"][0]["transactions"][0], "amount", 8),
            (self.a.events[-4]["payload"], "applied_amount", 0),
        ):
            with self.subTest(field=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                self.verify(saved)

    def test_cli_scopes_path_credentials_and_read_only_verification(self):
        self.arrange("oval")
        saved = self.prepare()
        env = {self.core.TOKENS[p]: "synthetic" for p in (A, B)}
        path = helpers / (self.a.game + ".json")
        out, create, verify = mock_open(), Mock(return_value=saved), Mock()
        cli = ["helper", "--shape", "oval"]
        with (patch.object(self.core, "LOCAL", helpers), patch("builtins.print"),
              patch.dict(check.main.__globals__, os=SimpleNamespace(environ=env), prepare=create, verify=verify)):
            with patch("sys.argv", [*cli, "--prepare", str(path)]), patch.object(Path, "open", out):
                with self.assertRaisesRegex(SystemExit, "invalid credentials"):
                    check.main()
                with patch.dict(env, {self.core.TOKENS[self.core.ADMIN]: "synthetic"}):
                    check.main()
                create.assert_called_once_with("oval")
                out.assert_called_once_with("x", encoding="utf-8")
            with patch("sys.argv", [*cli, "--verify", str(path.with_name("other.json"))]), self.assertRaises(SystemExit):
                check.main()
            data = json.dumps(saved).encode()
            with (patch("sys.argv", [*cli, "--verify", str(path)]), patch.object(Path, "is_file", return_value=True),
                  patch.object(Path, "stat", return_value=SimpleNamespace(st_size=len(data))),
                  patch.object(Path, "read_bytes", return_value=data)):
                check.main()
            verify.assert_called_once_with("oval", saved)


if __name__ == "__main__":
    unittest.main()
