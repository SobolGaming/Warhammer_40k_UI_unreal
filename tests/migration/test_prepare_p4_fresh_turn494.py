"""Synthetic fresh-game, Movement, Overwatch and skipped Shooting histories. No host."""

import io
import json
import os
import runpy
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).resolve().parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p4_fresh_turn494.py")))
fresh = SimpleNamespace(**runpy.run_path(str(here / "fresh_match_fixture.py")))
skip = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_skip494.py")))
A, B = PLAYERS = fresh.PLAYERS
GAME, SESSION, SUBMIT = fresh.GAME, fresh.SESSION, fresh.SUBMIT
SCOUT, DEEP, STRATEGIC = fresh.SCOUT, fresh.DEEP, fresh.STRATEGIC
UNITS = {SCOUT[p]: skip.ow.SCOUTS[p] for p in PLAYERS}
UNITS.update({unit: [f"{unit}-model-{i}" for i in range(n)] for unit, n in ((DEEP, 3), (STRATEGIC, 1))})
TURN = dict(game_id=GAME, active_player_id=A, battle_round=1)
MOVE = dict(TURN, phase="movement")
CONTEXT = dict(MOVE, source_rule_id="gw-11e-core-rules:movement-phase:move-units-step")


def points(player, moved=False):
    if player == B:
        return [(1, 17, 180), (1, 15.2, 180), (1, 13.4, 180), (2.8, 17, 180), (2.8, 15.2, 180)]
    if moved:
        return [(1, 39, 0), (1, 40.8, 0), (1, 42.6, 0), (2.8, 39, 0), (2.8, 40.8, 0)]
    return [(1, 43, 0), (1, 44.8, 0), (1, 46.6, 0), (2.8, 43, 0), (2.8, 44.8, 0)]


def movement(viewer):
    events = []

    def add(kind, payload):
        events.append(dict(event_type=kind, payload=deepcopy(payload)))

    def choose(kind, payload, options, selected, proposal=None):
        key = f"{viewer}-move-{len(events)}"
        who = dict(actor_id=A, decision_type=kind, request_id=key)
        choices = [dict(option_id=k, payload=v) for k, v in options.items()]
        if proposal:
            proposal["request_id"] = key
            payload = dict(proposal_request=proposal)
        request = dict(who, options=choices, payload=payload)
        add("decision_requested", request)
        if proposal:
            notice = {k: v for k, v in proposal.items() if k not in ("actor_id", "decision_type")}
            add("movement_proposal_requested", dict(notice, active_player_id=A,
                                                     phase_body_status="movement_proposal_required"))
        result = dict(who, selected_option_id=selected, result_id=key + "-answer", payload=options[selected])
        if proposal:
            result.update(payload=dict(path, proposal_request_id=key, proposal_kind="normal_move"))
        add("decision_recorded", dict(request=request, result=result, record_id=key + "-record"))
        return dict(request_id=key, result_id=result["result_id"])

    gains = []
    for player in PLAYERS:
        tx = skip.volley.transaction(player, A)
        gain = dict(player_id=player, transaction=tx, status="applied", applied_amount=1, requested_amount=1,
                    capped_reason=None, battle_round=1, source_id=tx["source_id"], source_kind="command_phase_start")
        add("command_points_gained", gain)
        gains.append(gain)
    add("command_step_started", dict(TURN, phase="command", command_point_gains=gains))
    add("movement_phase_entered", MOVE)
    remaining = {unit: dict(unit_instance_id=unit, component_unit_instance_ids=[unit], model_instance_ids=UNITS[unit],
                            unit_location="battlefield" if unit == SCOUT[A] else "strategic_reserves")
                 for unit in (SCOUT[A], DEEP, STRATEGIC)}
    for unit in (SCOUT[A], DEEP, STRATEGIC):
        who = choose("select_movement_unit", CONTEXT, remaining, unit)
        location = remaining.pop(unit)["unit_location"]
        add("movement_unit_selected", dict(CONTEXT, **who, unit_instance_id=unit, unit_location=location,
                                          phase_body_status="unit_selected"))
        action = dict(CONTEXT, unit_instance_id=unit)
        if unit != SCOUT[A]:
            hold = dict(movement_phase_action="remain_stationary", unit_location="strategic_reserves",
                        unit_instance_id=unit, witness=None, movement_inches=0, model_movements=[])
            ingress = dict(movement_phase_action="ingress", unit_location="strategic_reserves", unit_instance_id=unit,
                           reserve_kind=check.fresh.RESERVES[unit], reserve_origin="declare_battle_formations")
            choices = {"ingress": ingress, "remain_stationary": hold}
            ids = choose("select_movement_action", action, choices, "remain_stationary")
            add("movement_activation_completed", dict(MOVE, **hold, **ids, phase_body_status="activation_complete"))
            continue
        normal = dict(movement_phase_action="normal_move", unit_instance_id=unit, movement_mode="normal")
        ids = choose("select_movement_action", action, {"normal_move": normal}, "normal_move")
        proposal = dict(game_id=GAME, phase="movement", battle_round=1,
                        source_decision_request_id=ids["request_id"], source_decision_result_id=ids["result_id"],
                        actor_id=A, decision_type="submit_movement_proposal", unit_instance_id=unit,
                        proposal_kind="normal_move", movement_phase_action="normal_move")
        paths, moves = [], []
        for model, start, end in zip(UNITS[unit], points(A), points(A, True), strict=True):
            poses = [fresh.pose(start), fresh.pose(end)]
            paths.append(dict(model_id=model, poses=poses))
            moves.append(dict(model_instance_id=model, start_pose=poses[0], end_pose=poses[1]))
        path = dict(normal, witness=dict(model_paths=paths))
        sent = choose("submit_movement_proposal", None, {SUBMIT: dict(submission_kind="parameterized")}, SUBMIT, proposal)
        displacements = [dict(m, source_phase="movement", source_step="move_units", displacement_kind="normal_move",
                              path_witness=dict(model_paths=[p])) for m, p in zip(moves, paths, strict=True)]
        add("movement_activation_completed", dict(MOVE, **ids, **path, proposal_request_id=sent["request_id"],
            phase_body_status="activation_complete", displacement_kind="normal_move", model_movements=moves,
            transition_batch=dict(displacements=displacements, placements=[], removals=[])))
    add("move_units_completed", dict(MOVE, step="move_units", unarrived_reserve_count=2,
                                     phase_body_status="move_units_complete"))
    return events


def models(viewer, after):
    rows = {}
    for unit, ids in UNITS.items():
        actor = B if unit == SCOUT[B] else A
        reserve = check.fresh.RESERVES.get(unit) if after else None
        for model, (x, y, f) in zip(ids, points(actor, moved=after)):
            projected = dict(position=dict(x_inches=x, y_inches=y, z_inches=0), facing_degrees=f)
            state = ("reserves" if reserve else "placed") if after else "undeployed"
            rows[model] = dict(model_instance_id=model, owner_player_id=actor, entity_kind="model",
                               rules_unit_instance_id=unit if after or actor == viewer else None,
                               unit_instance_id=unit, state=state,
                               state_context=dict(reserve_kind=reserve, transport_unit_instance_id=None),
                               pose=projected if state == "placed" else None)
    return rows


def setup(viewer):
    events = []

    def add(kind, body):
        events.append(dict(event_type=kind, payload=deepcopy(body)))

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

    def choose(actor, kind, choice):
        issued = request(actor, kind, [choice])
        add("decision_requested", issued)
        record(issued)

    first = request(viewer, "select_secondary_missions", [fresh.FIXED], dict(secret=True))
    initial = first
    if viewer == B:
        initial = dict(actor_id=None, decision_type="hidden_decision", request_id="hidden-request",
                       payload=dict(hidden=True, secret=True), options=[])
        add("decision_requested", first)
    record(first)
    add("secondary_missions_revealed", dict(game_id=GAME, choices=fresh.CHOICES))
    if viewer == A:
        choose(A, "select_reserve_declaration", "declare_strategic_reserves:" + STRATEGIC)
        choose(A, "select_reserve_declaration", "declare_deep_strike:" + DEEP)
    add("battle_formations_revealed", dict(game_id=GAME, reserve_states=fresh.RESERVES))
    for actor in (B, A):
        unit = SCOUT[actor]
        choose(actor, "select_deployment_unit", "deploy:" + unit)
        req = request(actor, "submit_deployment_placement", [SUBMIT])
        req["payload"]["proposal_request"] = dict(game_id=GAME, request_id=req["request_id"], player_id=actor,
                                                   unit_instance_id=unit, model_instance_ids=UNITS[unit])
        add("decision_requested", req)
        places = [dict(model_instance_id=model, pose=fresh.pose(point), player_id=actor,
                       army_id=check.fresh.ARMY[actor], unit_instance_id=unit)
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
    return initial, events


def fixture(viewer):
    initial, events = setup(viewer)
    identities = {p: dict(game_id=GAME, player_id=p, unit_instance_id=SCOUT[p], placement_kind="deployment",
                          setup_step="deploy_armies", proposal_kind="deployment_placement") for p in PLAYERS}
    selections = {}
    for e in events:
        if e["event_type"] == "deployment_unit_placed":
            e["payload"]["resolution"]["proposal"].update(identities[e["payload"]["player_id"]])
        if e["event_type"] not in ("decision_requested", "decision_recorded"):
            continue
        req = e["payload"].get("request", e["payload"])
        actor = req["actor_id"]
        if req["decision_type"] == "select_deployment_unit" and e["event_type"] == "decision_recorded":
            selections[actor] = e["payload"]["result"]
        if req["decision_type"] == "submit_deployment_placement":
            req["options"][0]["payload"] = dict(submission_kind="parameterized")
            req["payload"]["proposal_request"].update(identities[actor], actor_id=actor, decision_type=req["decision_type"],
                source_decision_request_id=selections[actor]["request_id"], source_decision_result_id=selections[actor]["result_id"])
            if e["event_type"] == "decision_recorded":
                e["payload"]["result"]["payload"].update(identities[actor])
    events.extend(movement(viewer))
    views, parts = json.loads(json.dumps(skip.fixture(viewer)).replace(skip.ow.GAME, GAME))
    _, decline, shooting = parts
    offer = decline[0]["payload"]["request"]
    opened = dict(reaction_window=offer["payload"]["reaction_window"], parent_phase="movement",
                  parent_step="end_movement_phase_reactions", request_id=offer["request_id"])
    end = dict(timing_window=dict(MOVE, window_id="end-of-movement"))
    decline[4]["payload"] = deepcopy(end)
    control = dict(game_id=GAME, battle_round=1, phase="movement", source_rule_id=check.volley.CONTROL_SOURCE)
    for kind, payload in (("end_boundary_objective_control_determined", control), ("timing_window_opened", end),
                          ("reaction_window_opened", opened), ("decision_requested", offer)):
        events.append(dict(event_type=kind, payload=deepcopy(payload)))
    events.extend(decline + shooting)
    start = 9 if viewer == A else 8
    for idx, e in enumerate(events, start + 1):
        e.update(event_id=f"{viewer}-event-{idx}", sequence_number=idx)
    final = views[-1]
    revision = start + len(events)
    before = fresh.snapshot(viewer, initial, start, False, check.ow.BUILD)
    after = fresh.snapshot(viewer, final["pending_decision"], revision, True, check.ow.BUILD)
    for moved, (_, envelope) in ((False, before), (True, after)):
        board = dict(authoritative=dict(models_by_id=models(viewer, moved)))
        envelope["projection"].update(battlefield_view=board, public_stratagem_use_records=[],
                                      public_victory_point_ledgers=[
                                          dict(player_id=p, victory_points=0, transactions=[]) for p in PLAYERS])
    after[1]["projection"].update(active_player_id=B, public_command_point_ledgers=final["public_command_point_ledgers"],
                                  model_display_by_id=final["model_display_by_id"])
    delta = dict(schema_version="event-delta-v6-viewer-identities", session_id=SESSION, game_id=GAME,
                 visibility_role="player", supplied_cursor=before[0]["event_cursor"], next_cursor=after[0]["event_cursor"],
                 from_revision=start, to_revision=revision, events=events,
                 projection_state_hash=after[0]["projection_state_hash"], has_more=False, resync_required=False,
                 resync_reason=None)
    return SimpleNamespace(before=before, after=after, delta=delta, events=events, view=after[1]["projection"])


def payloads(data, kind):
    return [e["payload"] for e in data.events if e["event_type"] == kind]


class FreshTurnTests(unittest.TestCase):
    def setUp(self):
        self.players = {p: fixture(p) for p in PLAYERS}
        self.a, self.b = self.players.values()
        root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.path = root / ("p4turn494-" + "a" * 32 + ".json")
        self.enterContext(patch.dict(check.main.__globals__, LOCAL=root))
        env = {check.TOKENS[p]: "test-" + p for p in PLAYERS}
        env[check.VARIABLE] = SESSION
        self.enterContext(patch.dict(os.environ, env, clear=True))
        self.http = self.enterContext(patch.object(check.http.client, "HTTPConnection"))

    def split(self, p):
        data = self.players[p]
        i = next(i for i, e in enumerate(data.events) if e["event_type"] == "movement_activation_completed") + 1
        cursor = "moved-" + p
        revision = data.delta["from_revision"] + i
        status = dict(data.after[0]["lifecycle_status"], actor_id=A, decision_type=check.UNIT)
        meta = dict(data.after[0], session_revision=revision, event_cursor=cursor, lifecycle_status=status)
        page = dict(data.delta, to_revision=revision, next_cursor=cursor, events=data.events[:i])
        rest = dict(data.delta, from_revision=revision, supplied_cursor=cursor, events=data.events[i:])
        return meta, page, rest

    def observe(self, mode, *, split=False):
        expected, replies = [], []
        for p, data in self.players.items():
            if mode == "--checkpoint":
                meta, page, _ = self.split(p)
                replies.extend([meta, page])
                paths = ["", "/events?cursor=" + data.before[0]["event_cursor"] + "&limit=500"]
                expected.extend((p, "/sessions/" + SESSION + suffix) for suffix in paths)
                continue
            replies.extend(data.before if mode == "--prepare" else data.after)
            paths = ["", "/projection"]
            if mode == "--verify":
                delta = self.split(p)[2] if split else data.delta
                cursor = "moved-" + p if split else data.before[0]["event_cursor"]
                paths.append("/events?cursor=" + cursor + "&limit=500")
                replies.append(delta)
            expected.extend((p, "/sessions/" + SESSION + suffix) for suffix in paths)
        self.http.reset_mock()
        connection = self.http.return_value
        reply = connection.getresponse.return_value
        reply.status = 200
        reply.read.side_effect = [json.dumps(r).encode() for r in replies]
        with redirect_stdout(io.StringIO()) as output:
            check.run([mode, str(self.path)])
        self.assertNotIn(SESSION, output.getvalue())
        self.assertNotIn("test-player", output.getvalue())
        self.assertEqual(connection.close.call_count, len(expected))
        for call in self.http.call_args_list:
            self.assertEqual(call.args, ("127.0.0.1", 19159))
        for call, (player, path) in zip(connection.request.call_args_list, expected, strict=True):
            self.assertEqual(call.args, ("GET", path))
            self.assertEqual(call.kwargs, dict(headers={"Authorization": "Bearer test-" + player}))
        return output.getvalue()

    def test_two_pages_per_viewer_without_replaying_a_choice(self):
        self.observe("--prepare")
        self.observe("--checkpoint")
        pages = self.path.with_suffix(".moved.json").read_bytes()
        self.assertNotIn(b"test-player", pages)
        with self.assertRaisesRegex(SystemExit, "already exists"):
            self.observe("--checkpoint")
        self.assertIn("21 decisions", self.observe("--verify", split=True))
        self.assertEqual(pages, self.path.with_suffix(".moved.json").read_bytes())

    def test_checkpoint_must_follow_only_the_normal_move(self):
        self.observe("--prepare")
        with patch.dict(payloads(self.b, "movement_activation_completed")[0], unit_instance_id=DEEP):
            with self.assertRaisesRegex(SystemExit, "expected the Normal Move"):
                self.observe("--checkpoint")
        self.assertFalse(self.path.with_suffix(".moved.json").exists())

    def test_checkpoint_binding_gap_and_duplicate_event(self):
        self.observe("--prepare")
        self.observe("--checkpoint")
        path = self.path.with_suffix(".moved.json")
        saved = json.loads(path.read_bytes())
        first = saved["pages"][A]
        for field, key, value in (
            (saved, "baseline", "different"),
            (first, "viewer", B),
            (first, "revision", first["revision"] - 1),
            (first, "cursor", "other"),
            (first["events"][-1], "sequence_number", 1),
            (first["events"][-1], "event_id", self.a.events[-1]["event_id"]),
        ):
            with self.subTest(key=key), patch.dict(field, {key: value}):
                path.write_text(json.dumps(saved), encoding="utf-8")
                with self.assertRaises(SystemExit):
                    self.observe("--verify", split=True)

    def test_only_player_gets_from_started_game_through_b_movement(self):
        self.observe("--prepare")
        saved = self.path.read_bytes()
        self.assertNotIn(b"test-player", saved)
        self.assertNotIn(b"model-", saved)
        self.assertNotIn(b"proposal", saved)
        self.assertIn("21 decisions", self.observe("--verify"))
        self.assertEqual(saved, self.path.read_bytes())
        for viewer, count in ((A, 15), (B, 6)):
            records = payloads(self.players[viewer], "decision_recorded")
            self.assertEqual(sum(r["request"]["actor_id"] == viewer for r in records), count)

    def test_hidden_prompt_and_fail_closed_transport(self):
        del os.environ[check.VARIABLE]
        with patch.object(check.getpass, "getpass", side_effect=check.getpass.GetPassWarning):
            with self.assertRaisesRegex(SystemExit, "GetPassWarning"):
                check.run(["--prepare", str(self.path)])
        self.http.assert_not_called()
        with patch.object(check.getpass, "getpass", return_value=SESSION):
            self.http.return_value.request.side_effect = OSError(SESSION)
            with self.assertRaisesRegex(SystemExit, "OSError") as caught:
                check.run(["--prepare", str(self.path)])
            self.assertNotIn(SESSION, str(caught.exception))
        self.http.return_value.close.assert_called_once()
        self.http.return_value.request.assert_called_once()
        self.assertFalse(self.path.exists())

    def test_proposal_order_can_differ_from_sorted_model_ids(self):
        for viewer, data in self.players.items():
            first, last = UNITS[SCOUT[A]][0], UNITS[SCOUT[A]][-1]
            raw = json.dumps(vars(data)).replace(first, "swap-model").replace(last, first).replace("swap-model", last)
            self.players[viewer] = SimpleNamespace(**json.loads(raw))
        self.observe("--prepare")
        self.assertIn("21 decisions", self.observe("--verify"))

    def test_invalid_paths_arguments_and_session_are_private(self):
        os.environ[check.VARIABLE] = SESSION + "/events"
        for args in (["--prepare", str(self.path)], ["--prepare", self.path.name], ["--verify", SESSION],
                     ["--prepare", str(self.path), SESSION], ["--prepare", str(self.path.with_name("other.json"))]):
            with self.subTest(mode=args[0]), self.assertRaises(SystemExit) as error:
                check.run(args)
            self.assertNotIn(SESSION, str(error.exception))
        self.http.assert_not_called()

    def test_exclusive_receipt_bound_to_session_profile_and_viewers(self):
        self.observe("--prepare")
        self.http.reset_mock()
        original = self.path.read_bytes()
        with self.assertRaisesRegex(SystemExit, "already exists"):
            check.main(["--prepare", str(self.path)])
        self.assertEqual(original, self.path.read_bytes())
        saved = json.loads(original)
        for change in (dict(session_id="session-unreal-live-" + "b" * 32), dict(version="49.3.0"),
                       dict(build="other"), dict(baseline={A: saved["baseline"][B], B: saved["baseline"][A]})):
            with self.subTest(change=list(change)), self.assertRaises(SystemExit):
                check.verify(dict(saved, **change))
        self.http.assert_not_called()

    def test_preparation_requires_fresh_game_and_redacted_b(self):
        for viewer, data in self.players.items():
            rows = data.before[1]["projection"]["battlefield_view"]["authoritative"]["models_by_id"]
            for owner in PLAYERS:
                unit = SCOUT[owner]
                wrong = None if owner == viewer else unit
                with (self.subTest(viewer=viewer, owner=owner),
                      patch.dict(rows[UNITS[unit][0]], rules_unit_instance_id=wrong),
                      self.assertRaisesRegex(SystemExit, "model identity")):
                    self.observe("--prepare")
                self.assertFalse(self.path.exists())
        view = self.b.before[1]["projection"]
        for target, key, value in (
            (self.a.before[0], "server_contract_version", "49.3.0"),
            (self.b.before[0], "engine_build_id", "wrong"),
            (self.b.before[0], "session_state", "created"),
            (view["pending_decision"], "interaction", {}),
            (view["pending_decision"], "options", [dict(option_id="secret")]),
            (view["public_command_point_ledgers"][0], "command_points", 1),
            (self.a.before[1]["projection"]["pending_decision"], "options", []),
        ):
            with self.subTest(field=key), patch.dict(target, {key: value}), self.assertRaises(SystemExit):
                self.observe("--prepare")
            self.assertFalse(self.path.exists())

    def test_projection_scope_inventory_geometry_wounds_and_points(self):
        self.observe("--prepare")
        view = self.b.view
        rows = view["battlefield_view"]["authoritative"]["models_by_id"]
        for target, key, value in (
            (self.a.after[0], "server_contract_version", "49.3.0"),
            (self.b.after[0]["visibility"], "player_id", A),
            (self.b.after[1], "session_revision", self.a.after[0]["session_revision"]),
            (rows[UNITS[SCOUT[A]][0]], "rules_unit_instance_id", None),
            (rows[UNITS[SCOUT[B]][0]]["pose"], "facing_degrees", 0),
            (rows[UNITS[SCOUT[A]][4]]["pose"]["position"], "y_inches", 44.8),
            (rows[UNITS[DEEP][1]]["state_context"], "reserve_kind", "strategic_reserves"),
            (view["model_display_by_id"][UNITS[SCOUT[B]][2]], "wounds_remaining", 1),
            (view["public_command_point_ledgers"][1], "command_points", 1),
            (view["public_victory_point_ledgers"][0], "victory_points", False),
            (view["public_command_point_ledgers"][0]["transactions"][0], "transaction_id", "wrong"),
            (view, "public_stratagem_use_records", [{}]),
            (view["pending_decision"], "actor_id", A),
            (view["pending_decision"], "options", [dict(option_id=DEEP)]),
        ):
            with self.subTest(field=key), patch.dict(target, {key: value}), self.assertRaises(SystemExit):
                self.observe("--verify")

    def test_crossed_or_truncated_event_stream(self):
        self.observe("--prepare")
        for key, value in (("supplied_cursor", self.a.delta["supplied_cursor"]), ("has_more", True),
                           ("events", self.b.events[1:]), ("resync_required", True), ("projection_state_hash", "1" * 64)):
            with self.subTest(field=key), patch.dict(self.b.delta, {key: value}), self.assertRaises(SystemExit):
                self.observe("--verify")
        for key, value in (("event_id", self.b.events[0]["event_id"]), ("sequence_number", True)):
            with self.subTest(field=key), patch.dict(self.b.events[-1], {key: value}), self.assertRaises(SystemExit):
                self.observe("--verify")

    def test_secret_decisions_and_public_setup_effects(self):
        self.observe("--prepare")
        a, b = (payloads(player, "decision_recorded") for player in (self.a, self.b))
        for target, key, value in (
            (a[0]["result"], "selected_option_id", "tactical"),
            (b[0]["result"], "selected_option_id", "tactical"),
            (a[1]["result"], "selected_option_id", a[2]["result"]["selected_option_id"]),
            (a[2]["result"], "actor_id", B),
            (a[4]["result"]["payload"], "model_placements", []),
            (payloads(self.b, "secondary_missions_revealed")[0], "choices", []),
            (payloads(self.b, "battle_formations_revealed")[0], "reserve_states", []),
            (payloads(self.a, "deployment_unit_placed")[1], "source_decision_record_id", "other"),
            (payloads(self.b, "deployment_unit_placed")[0]["resolution"], "is_valid", False),
            (payloads(self.a, "command_points_gained")[0], "applied_amount", 2),
        ):
            with self.subTest(field=key), patch.dict(target, {key: value}), self.assertRaises(SystemExit):
                self.observe("--verify")

    def test_both_histories_bind_movement_choices_paths_and_reserve_activations(self):
        self.observe("--prepare")
        for viewer, data in self.players.items():
            normal, deep, vehicle = payloads(data, "movement_activation_completed")
            move = next(r for r in payloads(data, "decision_recorded") if r["request"]["decision_type"] == check.fresh.MOVE)
            hold = next(r["request"] for r in payloads(data, "decision_recorded")
                        if r["result"]["selected_option_id"] == "remain_stationary")
            offered = next(r for r in payloads(data, "decision_requested") if r["request_id"] == hold["request_id"])
            with (self.subTest(viewer=viewer, field="conflicting ingress"),
                  patch.dict(hold["options"][0]["payload"], reserve_kind="strategic_reserves"),
                  patch.dict(offered["options"][0]["payload"], reserve_kind="strategic_reserves"),
                  self.assertRaisesRegex(SystemExit, "wrong reserve options")):
                self.observe("--verify")
            proposal = move["request"]["payload"]["proposal_request"]
            issued = next(r for r in payloads(data, "decision_requested") if r["decision_type"] == check.fresh.MOVE)
            self.assertNotIn("active_player_id", proposal)
            with (self.subTest(viewer=viewer, field="proposal actor"), patch.dict(proposal, actor_id=B),
                  patch.dict(issued["payload"]["proposal_request"], actor_id=B), self.assertRaises(SystemExit)):
                self.observe("--verify")
            for target, key, value in (
                (payloads(data, "movement_proposal_requested")[0], "active_player_id", B),
                (payloads(data, "movement_unit_selected")[1], "unit_instance_id", STRATEGIC),
                (payloads(data, "movement_proposal_requested")[0], "source_decision_result_id", "other"),
                (move["result"]["payload"]["witness"]["model_paths"][0]["poses"][0]["position"], "z", False),
                (normal, "result_id", "wrong"),
                (normal["transition_batch"], "displacements", []),
                (normal["model_movements"][0]["end_pose"]["position"], "y", 39.2),
                (deep, "movement_inches", False),
                (vehicle, "witness", {}),
                (payloads(data, "move_units_completed")[0], "unarrived_reserve_count", 1),
            ):
                with self.subTest(viewer=viewer, field=key), patch.dict(target, {key: value}), self.assertRaises(SystemExit):
                    self.observe("--verify")

    def test_one_free_decline_explicit_skip_and_unanswered_b(self):
        self.observe("--prepare")
        for viewer, data in self.players.items():
            reply, skip_record = payloads(data, "decision_recorded")[-2:]
            for target, key, value in (
                (payloads(data, "reaction_window_opened")[0], "request_id", "wrong"),
                (reply["result"], "payload", dict(submission_kind="use_stratagem")),
                (payloads(data, "stratagem_window_declined")[0], "player_id", A),
                (payloads(data, "reaction_parent_resumed")[0], "parent_step", "wrong"),
                (skip_record["result"], "selected_option_id", SCOUT[A]),
                (payloads(data, "shooting_phase_completion_declared")[0], "skipped_unit_ids", []),
                (payloads(data, "shooting_phase_completed")[0], "phase_body_status", "shooting_phase_complete"),
                (payloads(data, "command_points_gained")[-1], "applied_amount", 0),
                (data.events[-1]["payload"], "request_id", "changed"),
            ):
                with self.subTest(viewer=viewer, field=key), patch.dict(target, {key: value}), self.assertRaises(SystemExit):
                    self.observe("--verify")

    def test_extra_decision_attack_or_missing_completion(self):
        self.observe("--prepare")
        data = self.a
        start = data.delta["from_revision"]
        index = next(i for i, e in enumerate(data.events) if e["event_type"] == "shooting_phase_completion_declared")
        for kind in ("decision_recorded", "attack_sequence_completed", None):
            events = deepcopy(data.events)
            if kind:
                events.insert(index + 1, dict(event_type=kind, event_id="extra", payload={}))
            else:
                events.pop(index)
            for i, e in enumerate(events, start + 1):
                e["sequence_number"] = i
            revision = start + len(events)
            with (self.subTest(event=kind), patch.dict(data.delta, events=events, to_revision=revision),
                  patch.dict(data.after[0], session_revision=revision), patch.dict(data.after[1], session_revision=revision),
                  self.assertRaises(SystemExit)):
                self.observe("--verify")


if __name__ == "__main__":
    unittest.main()
