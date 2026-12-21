"""Synthetic player projections and histories for the fresh-match observer. No host."""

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

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_fresh_match.py"))))
A, B = PLAYERS = check.PLAYERS
GAME = "unreal-live-" + "aB31" * 8
SESSION = "session-" + GAME
SCOUT, DEEP, STRATEGIC = check.SCOUT, check.DEEP, check.STRATEGIC
FIXED, SUBMIT = check.FIXED, check.SUBMIT
UNITS = {unit: [f"{unit}-model-{i}" for i in range(n)] for unit, n in (
    (SCOUT[A], 5), (SCOUT[B], 5), (DEEP, 3), (STRATEGIC, 1))}
CHOICES = [dict(player_id=p, mode="fixed", fixed_mission_ids=["assassination", "bring_it_down"]) for p in PLAYERS]
RESERVES = [dict(player_id=A, unit_instance_id=DEEP, reserve_kind="deep_strike"),
            dict(player_id=A, unit_instance_id=STRATEGIC, reserve_kind="strategic_reserves")]


def points(actor, moved=False):
    if actor == B:
        return [(3, 3, 180), (3, 4.8, 180), (3, 6.6, 180), (4.8, 3, 180), (4.8, 4.8, 180)]
    x = 6 if moved else 2
    return [(x, 50, 0), (x, 51.8, 0), (x, 53.6, 0), (x + 1.8, 50, 0), (x + 1.8, 51.8, 0)]


def pose(point):
    x, y, facing = point
    return dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=facing))


def models(viewer, after):
    rows = {}
    for unit, ids in UNITS.items():
        actor = B if unit == SCOUT[B] else A
        reserve = check.RESERVES.get(unit) if after else None
        for model, (x, y, f) in zip(ids, points(actor, moved=after)):
            projected = dict(position=dict(x_inches=x, y_inches=y, z_inches=0), facing_degrees=f)
            state = ("reserves" if reserve else "placed") if after else "undeployed"
            rows[model] = dict(model_instance_id=model, owner_player_id=actor, entity_kind="model",
                               rules_unit_instance_id=unit if after or actor == viewer else None,
                               unit_instance_id=unit, state=state,
                               state_context=dict(reserve_kind=reserve, transport_unit_instance_id=None),
                               pose=projected if state == "placed" else None)
    return rows


def transaction(actor):
    return dict(player_id=actor, source_kind="command_phase_start", amount=1, transaction_id="credit-" + actor)


def snapshot(viewer, pending, revision, after):
    hidden = viewer == B and not after
    scope = dict(player_id=viewer, role="player", may_mutate_lifecycle=False, may_submit_decision=True,
                 omniscient=False, delay_revisions=0)
    stage = "battle" if after else "setup"
    common = dict(session_id=SESSION, game_id=GAME, session_revision=revision,
                  projection_state_hash=("d" if after else "b") * 64, event_cursor=f"cursor-{viewer}-{revision}")
    status = dict(stage=stage, status_kind="waiting_for_decision", decision_type=pending["decision_type"],
                  actor_id=pending["actor_id"], pending_request_id=None if hidden else pending["request_id"],
                  message=None, payload=None)
    meta = dict(common, visibility=scope, schema_version="session-metadata-v47-contract",
                server_contract_version="49.3.0", engine_build_id=check.BUILD, session_state="active",
                terminal_reason=None, lifecycle_status=status)
    request = dict(deepcopy(pending), schema_version="decision-request-view-v6-viewer-identities",
                   is_parameterized=False, interaction=None if hidden else {})
    ledgers = [dict(player_id=p, command_points=int(after), transactions=[transaction(p)] if after else [])
               for p in PLAYERS]
    view = dict(game_id=GAME, projection_state_hash=common["projection_state_hash"], viewer_role="player",
                projection_schema="game-view-v14-viewer-identities", viewer_player_id=viewer, player_ids=list(PLAYERS),
                stage=stage, current_setup_step=None if after else "select_secondary_missions",
                current_battle_phase="movement" if after else None, active_player_id=A if after else None,
                battle_round=int(after), pending_decision=request, pending_proposal=None, nested_interaction_requests=[],
                public_command_point_ledgers=ledgers, battlefield_view=dict(authoritative=dict(models_by_id=models(viewer, after))))
    envelope = dict(common, schema_version="session-projection-v10-viewer-identities", visibility_role="player",
                    projection=view)
    return meta, envelope


def fixture(viewer):
    start = 9 if viewer == A else 8
    events = []

    def add(kind, body):
        idx = start + len(events) + 1
        events.append(dict(event_id=f"event-{viewer}-{idx}", sequence_number=idx, event_type=kind, payload=deepcopy(body)))

    def request(actor, kind, choices, payload=None):
        return dict(actor_id=actor, decision_type=kind, request_id=f"request-{viewer}-{len(events)}",
                    options=[dict(option_id=c, payload={}) for c in choices], payload=payload or {})

    def record(issued, payload=None):
        identity = {k: issued[k] for k in ("request_id", "actor_id", "decision_type")}
        answer = dict(identity, result_id="result-" + issued["request_id"],
                      selected_option_id=issued["options"][0]["option_id"], payload=payload or {})
        item = dict(request=issued, result=answer, record_id="record-" + issued["request_id"])
        add("decision_recorded", item)
        return item

    def choose(actor, kind, *choices, payload=None):
        issued = request(actor, kind, choices, payload)
        add("decision_requested", issued)
        return record(issued)

    first = request(viewer, "select_secondary_missions", [FIXED], dict(secret=True))
    initial = first
    if viewer == B:
        initial = dict(actor_id=None, decision_type="hidden_decision", request_id="hidden-request",
                       payload=dict(hidden=True, secret=True), options=[])
        add("decision_requested", first)
    record(first)
    add("secondary_missions_revealed", dict(game_id=GAME, choices=CHOICES))
    if viewer == A:
        choose(A, "select_reserve_declaration", "declare_strategic_reserves:" + STRATEGIC)
        choose(A, "select_reserve_declaration", "declare_deep_strike:" + DEEP)
    add("battle_formations_revealed", dict(game_id=GAME, reserve_states=RESERVES))
    for actor in (B, A):
        unit = SCOUT[actor]
        choose(actor, "select_deployment_unit", "deploy:" + unit)
        req = request(actor, "submit_deployment_placement", [SUBMIT])
        req["payload"]["proposal_request"] = dict(game_id=GAME, request_id=req["request_id"], player_id=actor,
                                                   unit_instance_id=unit, model_instance_ids=UNITS[unit])
        add("decision_requested", req)
        places = [dict(model_instance_id=model, pose=pose(point), player_id=actor,
                       army_id=check.ARMY[actor], unit_instance_id=unit)
                  for model, point in zip(UNITS[unit], points(actor))]
        payload = dict(proposal_request_id=req["request_id"], proposal_kind="deployment_placement",
                       model_placements=places)
        placed = record(req, payload)
        add("deployment_unit_placed", dict(game_id=GAME, player_id=actor, unit_instance_id=unit,
                                          source_decision_record_id=placed["record_id"],
                                          resolution=dict(proposal=payload, is_valid=True)))
        add("battlefield_models_placed", dict(game_id=GAME))
    for actor in PLAYERS:
        choose(actor, "select_redeploy_unit", "complete_redeploys")
    for actor in PLAYERS:
        choose(actor, "select_prebattle_action", "complete_prebattle_actions")
    for actor in PLAYERS:
        add("command_points_gained", dict(player_id=actor, transaction=transaction(actor), status="applied", applied_amount=1))
    choose(A, "select_movement_unit", SCOUT[A], DEEP, STRATEGIC)
    action = choose(A, "select_movement_action", "normal_move", payload=dict(unit_instance_id=SCOUT[A]))
    move = request(A, "submit_movement_proposal", [SUBMIT])
    source = action["request"]["request_id"], action["result"]["result_id"]
    move["payload"]["proposal_request"] = dict(game_id=GAME, request_id=move["request_id"], unit_instance_id=SCOUT[A],
                                               source_decision_request_id=source[0], source_decision_result_id=source[1],
                                               proposal_kind="normal_move", movement_phase_action="normal_move")
    add("decision_requested", move)
    paths = [dict(model_id=model, poses=[pose(s), pose(t)]) for model, s, t in zip(UNITS[SCOUT[A]], points(A), points(A, True))]
    path = dict(proposal_request_id=move["request_id"], movement_phase_action="normal_move", movement_mode="normal",
                unit_instance_id=SCOUT[A], witness=dict(model_paths=paths))
    record(move, dict(path, proposal_kind="normal_move"))
    displacements = [dict(model_instance_id=p["model_id"], start_pose=p["poses"][0], end_pose=p["poses"][1]) for p in paths]
    add("movement_activation_completed", dict(path, game_id=GAME, active_player_id=A, battle_round=1, phase="movement",
                                             displacement_kind="normal_move", request_id=source[0], result_id=source[1],
                                             transition_batch=dict(placements=[], removals=[], displacements=displacements)))
    final = request(A, "select_movement_unit", [DEEP, STRATEGIC])
    add("decision_requested", final)
    before = snapshot(viewer, initial, start, False)
    after = snapshot(viewer, final, start + len(events), True)
    delta = dict(schema_version="event-delta-v6-viewer-identities", session_id=SESSION, game_id=GAME,
                 visibility_role="player", supplied_cursor=before[0]["event_cursor"], next_cursor=after[0]["event_cursor"],
                 from_revision=start, to_revision=start + len(events), events=events,
                 projection_state_hash=after[0]["projection_state_hash"], has_more=False, resync_required=False,
                 resync_reason=None)
    return SimpleNamespace(before=before, after=after, delta=delta, events=events, view=after[1]["projection"])


class FreshMatchTests(unittest.TestCase):
    def setUp(self):
        self.players = {p: fixture(p) for p in PLAYERS}
        self.a, self.b = self.players.values()
        self.env = {check.TOKENS[p]: "test-" + p for p in PLAYERS}
        self.env[check.VARIABLE] = SESSION
        private = tempfile.TemporaryDirectory()
        self.addCleanup(private.cleanup)
        self.root = Path(private.name).resolve()
        self.path = self.root / ("p4fresh-" + "a" * 32 + ".json")
        self.enterContext(patch.dict(check.main.__globals__, LOCAL=self.root))
        self.enterContext(patch.dict(os.environ, self.env, clear=True))
        self.http = self.enterContext(patch.object(check.http.client, "HTTPConnection"))

    def run_mode(self, mode):
        replies = []
        expected = []
        for viewer, data in self.players.items():
            before = mode == "--prepare"
            replies.extend(data.before if before else data.after)
            paths = ["", "/projection"]
            if not before:
                replies.append(data.delta)
                paths.append("/events?cursor=" + data.before[0]["event_cursor"] + "&limit=500")
            expected.extend((viewer, "/sessions/" + SESSION + suffix) for suffix in paths)
        connection = self.http.return_value
        response = connection.getresponse.return_value
        response.status = 200
        response.read.side_effect = [json.dumps(reply).encode() for reply in replies]
        connection.request.reset_mock()
        with redirect_stdout(io.StringIO()) as output:
            check.main([mode, str(self.path)])
        self.assertNotIn(SESSION, output.getvalue())
        self.assertEqual(connection.request.call_count, len(expected))
        for call, (player, path) in zip(connection.request.call_args_list, expected):
            self.assertEqual(call.args, ("GET", path))
            self.assertEqual(call.kwargs, dict(headers={"Authorization": "Bearer test-" + player}))

    def test_read_only_workflow(self):
        self.run_mode("--prepare")
        saved = self.path.read_text()
        self.assertNotIn("test-player", saved)
        self.assertNotIn("model-", saved)
        self.run_mode("--verify")
        self.assertEqual(self.path.read_text(), saved)

    def test_hidden_input_or_fail_closed(self):
        del os.environ[check.VARIABLE]
        with patch.object(check.getpass, "getpass", side_effect=check.getpass.GetPassWarning):
            with self.assertRaises(check.getpass.GetPassWarning):
                check.main(["--prepare", str(self.path)])
        self.http.assert_not_called()
        with patch.object(check.getpass, "getpass", return_value=SESSION):
            self.run_mode("--prepare")

    def test_bad_session_and_cli_arguments_are_private(self):
        os.environ[check.VARIABLE] = SESSION + "/events"
        for args in (["--prepare", str(self.path)], ["--prepare", self.path.name], ["--verify", SESSION],
                     ["--prepare", str(self.path), SESSION]):
            with self.assertRaises(SystemExit) as caught:
                check.main(args)
            self.assertNotIn(SESSION, str(caught.exception))
        self.http.assert_not_called()

    def test_transport_failure_is_private_and_never_retried(self):
        connection = self.http.return_value
        connection.request.side_effect = OSError("private session " + SESSION)
        with self.assertRaises(SystemExit) as caught:
            check.run(["--prepare", str(self.path)])
        self.assertEqual(str(caught.exception), "P4 fresh match failed - OSError")
        connection.request.assert_called_once()
        connection.close.assert_called_once()
        self.assertFalse(self.path.exists())

    def test_receipt_is_exclusive_and_bound_to_the_game(self):
        self.run_mode("--prepare")
        self.http.reset_mock()
        original = self.path.read_bytes()
        with self.assertRaisesRegex(SystemExit, "already exists"):
            check.main(["--prepare", str(self.path)])
        self.assertEqual(self.path.read_bytes(), original)
        os.environ[check.VARIABLE] = "session-unreal-live-" + "0" * 32
        with self.assertRaisesRegex(SystemExit, "mismatched receipt"):
            check.main(["--verify", str(self.path)])
        self.http.assert_not_called()

    def test_initial_privacy_and_version(self):
        for side, owner, wrong in ((self.a, B, SCOUT[B]), (self.b, A, SCOUT[A]),
                                   (self.a, A, None), (self.b, B, None)):
            rows = side.before[1]["projection"]["battlefield_view"]["authoritative"]["models_by_id"]
            model = rows[UNITS[SCOUT[owner]][0]]
            with self.subTest(owner=owner, wrong=wrong), patch.dict(model, rules_unit_instance_id=wrong):
                with self.assertRaisesRegex(SystemExit, "model identity"):
                    self.run_mode("--prepare")
                self.assertFalse(self.path.exists())
        self.b.before[1]["projection"]["pending_decision"]["interaction"] = {}
        with self.assertRaisesRegex(SystemExit, "unredacted"):
            self.run_mode("--prepare")
        self.assertFalse(self.path.exists())
        self.a.before[0]["server_contract_version"] = "49.4.0"
        with self.assertRaisesRegex(SystemExit, "Core"):
            self.run_mode("--prepare")

    def test_final_projection_guards(self):
        self.run_mode("--prepare")
        rows = self.b.view["battlefield_view"]["authoritative"]["models_by_id"]
        for target, name, value in (
            (rows[UNITS[SCOUT[A]][0]], "rules_unit_instance_id", None),
            (rows[UNITS[SCOUT[A]][0]]["pose"]["position"], "x_inches", 2),
            (rows[UNITS[SCOUT[B]][4]]["pose"], "facing_degrees", 0),
            (rows[UNITS[DEEP][1]]["state_context"], "reserve_kind", "strategic_reserves"),
            (self.b.view["public_command_point_ledgers"][1], "command_points", True),
            (self.b.view["pending_decision"], "options", [dict(option_id=DEEP)]),
            (self.b.after[0]["visibility"], "player_id", A),
            (self.b.after[1], "session_revision", self.a.after[0]["session_revision"]),
        ):
            with self.subTest(field=name), patch.dict(target, {name: value}), self.assertRaises(SystemExit):
                self.run_mode("--verify")

    def test_crossed_or_incomplete_history(self):
        self.run_mode("--prepare")
        for field, value in (("supplied_cursor", self.a.delta["supplied_cursor"]), ("has_more", True),
                             ("events", self.b.events[1:]), ("resync_required", True), ("projection_state_hash", "1" * 64)):
            with self.subTest(field=field), patch.dict(self.b.delta, {field: value}), self.assertRaises(SystemExit):
                self.run_mode("--verify")

    def test_history_semantics(self):
        self.run_mode("--prepare")
        records = [e["payload"] for e in self.a.events if e["event_type"] == "decision_recorded"]
        effect = next(e["payload"] for e in self.b.events if e["event_type"] == "movement_activation_completed")
        for target, name, value in (
            (records[0]["result"], "selected_option_id", "tactical"),
            (records[1]["result"], "selected_option_id", "complete_reserve_declarations"),
            (records[4]["result"]["payload"], "model_placements", []),
            (records[-1]["result"]["payload"]["witness"]["model_paths"][1]["poses"][0]["position"], "z", False),
            (effect, "request_id", "stale"),
            (effect["transition_batch"], "displacements", []),
            (self.b.events[0], "event_type", "decision_recorded"),
            (self.a.events[-1], "sequence_number", 99),
        ):
            with self.subTest(field=name), patch.dict(target, {name: value}), self.assertRaises(SystemExit):
                self.run_mode("--verify")


if __name__ == "__main__":
    unittest.main()
