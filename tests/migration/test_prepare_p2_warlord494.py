"""Synthetic Two Warlords player projections, decisions and event pages. No host or installed Core."""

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
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p2_warlord494.py")))
fresh = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_fresh_match.py")))
pledge = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_pledge494.py")))
A, B = PLAYERS = fresh.PLAYERS
GAME, SESSION = fresh.GAME, fresh.SESSION
MODELS, UNITS = check.pledge.MODELS, check.pledge.UNITS
POINTS = {A: (4, 55.5, 0), B: (40, 4.5, 180)}
MISSION = dict(terrain_layout_id=check.pledge.LAYOUT, mission_pool_entry_id="mission-" + check.pledge.LAYOUT,
               attacker_player_id=A, defender_player_id=B)


def snapshot(viewer, pending, revision, after):
    meta, projection = fresh.snapshot(viewer, pending, revision, after)
    meta.update(server_contract_version="49.4.0", engine_build_id=check.ow.BUILD)
    view = projection["projection"]
    rows, cards = {}, {}
    for actor, model in MODELS.items():
        x, y, facing = POINTS[actor]
        pose = dict(position=dict(x_inches=x, y_inches=y, z_inches=0), facing_degrees=facing)
        rows[model] = dict(entity_kind="model", owner_player_id=actor, model_instance_id=model,
                           unit_instance_id=UNITS[actor], state="placed" if after else "undeployed",
                           rules_unit_instance_id=UNITS[actor] if after or actor == viewer else None,
                           state_context=dict(reserve_kind=None, transport_unit_instance_id=None),
                           pose=pose if after else None)
        cards[model] = dict(model_instance_id=model, unit_instance_id=UNITS[actor], visible_status="visible",
                            datasheet_id="000004077", starting_wounds=16, wounds_remaining=16)
    board = dict(battlefield_id="table", authoritative=dict(models_by_id=rows, objectives_by_id={}))
    view.update(battlefield_view=board, model_display_by_id=cards, mission_setup=deepcopy(MISSION),
                public_command_point_ledgers=[dict(player_id=p, command_points=0, transactions=[]) for p in PLAYERS],
                public_victory_point_ledgers=[dict(player_id=p, victory_points=0, transactions=[]) for p in PLAYERS],
                public_stratagem_use_records=[], public_secondary_mission_choices=[])
    if after:
        frame = pledge.offered(viewer)
        frame.request["payload"]["game_id"] = frame.view["pending_proposal"]["game_id"] = GAME
        view.update(current_battle_phase="command", pending_decision=frame.request,
                    pending_proposal=frame.view["pending_proposal"],
                    public_secondary_mission_choices=[dict(c, selected=True, hidden=False) for c in fresh.CHOICES])
    return meta, projection


def fixture(viewer):
    start = 9 if viewer == A else 8
    events = []

    def add(kind, payload):
        seq = start + len(events) + 1
        events.append(dict(sequence_number=seq, event_id=f"e-{viewer}-{seq}", event_type=kind, payload=deepcopy(payload)))

    def choose(actor, kind, payload, choices, choice, *, proposal=None, initial=False):
        key = f"q-{viewer}-{len(events)}"
        who = dict(actor_id=actor, request_id=key, decision_type=kind)
        if proposal is not None:
            payload["proposal_request"].update(who)
            proposal["proposal_request_id"] = key
        if kind == check.RESERVE:
            payload["reserve_declaration_request"].update(who)
        request = dict(who, payload=payload, options=[dict(option_id=k, payload=v) for k, v in choices.items()])
        if not initial:
            add("decision_requested", request)
            if kind == check.pledge.ORDER:
                add("battle_round_start_faction_rule_requested", dict(who, game_id=GAME, battle_round=1))
        result = dict(who, selected_option_id=choice, result_id=key + "-result", payload=proposal or choices[choice])
        add("decision_recorded", dict(request=request, result=result, record_id=key + "-record"))
        return request, dict(source_decision_record_id=key + "-record", source_decision_request_id=key,
                             source_decision_result_id=key + "-result")

    setup = dict(game_id=GAME, setup_step="select_secondary_missions", secret=True, fixed_choices_required=2)
    fixed = dict(mode="fixed", fixed_mission_ids=["assassination", "bring_it_down"])
    initial, _ = choose(viewer, setup["setup_step"], setup, {fresh.FIXED: fixed}, fresh.FIXED, initial=viewer == A)
    if viewer == B:
        initial = dict(actor_id=None, request_id="hidden-request", decision_type="hidden_decision",
                       payload=dict(secret=True, hidden=True), options=[])
    add("secondary_mission_choice_recorded", dict(game_id=GAME, player_id=viewer, fixed_choice_count=2))
    add("secondary_missions_revealed", dict(game_id=GAME, choices=fresh.CHOICES))
    add("setup_step_completed", dict(game_id=GAME, step="select_secondary_missions"))
    who = dict(game_id=GAME, setup_step="declare_battle_formations", player_id=viewer)
    reserve = dict(who, ruleset_descriptor_hash=check.RULESET)
    complete = dict(reserve, submission_kind=check.RESERVE, action_kind=check.COMPLETE,
                    unit_instance_id=None, reserve_kind=None, points_after_declaration=0)
    _, source = choose(viewer, check.RESERVE, dict(secret=True, reserve_declaration_request=reserve),
                       {check.COMPLETE: complete}, check.COMPLETE)
    add("reserve_declarations_completed", dict(source, **who, secret=True))
    add("battle_formations_revealed", dict(game_id=GAME, player_ids=list(PLAYERS), setup_step=who["setup_step"],
                                           reserve_states=[], transport_cargo_states=[]))
    for actor in (B, A):
        unit, model = UNITS[actor], MODELS[actor]
        who = dict(game_id=GAME, setup_step="deploy_armies", player_id=actor, unit_instance_id=unit)
        ids = dict(who, ruleset_descriptor_hash=check.RULESET)
        member = dict(ids, model_instance_ids=[model], terrain_layout_id=MISSION["terrain_layout_id"])
        deploy = "deploy:" + unit
        _, source = choose(actor, check.SELECT, member, {deploy: dict(member, submission_kind=check.SELECT)}, deploy)
        add("deployment_unit_selected", dict(source, **who, placement_request_id=f"q-{viewer}-{len(events) + 1}",
                                             selected_option_id=deploy))
        placement = dict(context=check.CONTEXT, placement_kind="deployment", proposal_kind="deployment_placement")
        proposal = dict(member, **placement, mission_setup=MISSION,
                        source_decision_request_id=source["source_decision_request_id"],
                        source_decision_result_id=source["source_decision_result_id"])
        pose = fresh.pose(POINTS[actor])
        placed = dict(player_id=actor, army_id=check.pledge.ARMY[actor], unit_instance_id=unit,
                      model_instance_id=model, pose=pose)
        result = dict(ids, **placement, model_placements=[placed])
        _, source = choose(actor, "submit_deployment_placement", dict(proposal_request=proposal),
                           {fresh.SUBMIT: dict(submission_kind="parameterized")}, fresh.SUBMIT, proposal=result)
        change = dict(model_instance_id=model, placement_kind="deployment", source_step="deploy_armies", pose=pose)
        batch = dict(placements=[change], removals=[], displacements=[])
        effect = dict(game_id=GAME, setup_step="deploy_armies", placement_kind="deployment", battlefield_id="table",
                      placed_model_count=1)
        resolution = dict(proposal=result, transition_batch=batch, is_valid=True, violations=[])
        add("deployment_unit_placed", dict(effect, player_id=actor, unit_instance_id=unit, resolution=resolution,
                                           source_decision_record_id=source["source_decision_record_id"]))
        add("battlefield_models_placed", dict(effect, transition_batch=batch))
    add("battle_started", dict(game_id=GAME, ruleset_descriptor_hash=check.RULESET, battle_round=1, active_player_id=A,
                               first_battle_phase="command", turn_order=[A, B]))
    window = dict(game_id=GAME, active_player_id=A, battle_round=1, descriptor=dict(trigger_kind="start_battle_round"))
    conflict = dict(game_id=GAME, timing_window=window, conflict_id="collision")
    participants = [dict(player_id=A, source_rule_id=check.pledge.ARMY_RULE, participant_id="army"),
                    dict(player_id=A, source_rule_id=check.pledge.SOURCE, participant_id=check.pledge.HOOK + ":" + A,
                         requirement="mandatory")]
    sequence = dict(participants=participants, sequencing_model="select_next_participant",
                    previously_selected_participant_ids=[], sequencing_conflict=conflict)
    choices = {f"option-{viewer}-{i}": dict(selected_participant_id=p["participant_id"], deciding_player_id=A,
                                            sequencing_conflict_id="collision", timing_window=window)
               for i, p in enumerate(participants)}
    choose(A, "resolve_sequencing_order", sequence, choices, f"option-{viewer}-1")
    pending = check.fresh.decision(pledge.offered(viewer).request)
    pending["payload"]["game_id"] = GAME
    add("decision_requested", pending)
    add("battle_round_start_faction_rule_requested", dict(game_id=GAME, actor_id=A, request_id=pending["request_id"],
                                                         decision_type=pending["decision_type"], battle_round=1))
    before = snapshot(viewer, initial, start, False)
    after = snapshot(viewer, pending, start + len(events), True)
    delta = dict(schema_version="event-delta-v6-viewer-identities", session_id=SESSION, game_id=GAME,
                 visibility_role="player", supplied_cursor=before[0]["event_cursor"],
                 next_cursor=after[0]["event_cursor"],
                 from_revision=start, to_revision=start + len(events), events=events, has_more=False,
                 projection_state_hash=after[0]["projection_state_hash"], resync_required=False, resync_reason=None)
    return SimpleNamespace(before=before, after=after, delta=delta, events=events, view=after[1]["projection"])


class WarlordTests(unittest.TestCase):
    def setUp(self):
        self.players = {v: fixture(v) for v in PLAYERS}
        directory = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.path = directory / ("p2warlord494-" + "a" * 32 + ".json")
        env = {check.fresh.TOKENS[p]: "test-" + p for p in PLAYERS}
        env[check.VARIABLE] = SESSION
        self.enterContext(patch.dict(os.environ, env, clear=True))
        self.enterContext(patch.dict(check.main.__globals__, LOCAL=directory))
        self.connection = self.enterContext(patch.object(check.http.client, "HTTPConnection")).return_value

    def run_mode(self, mode):
        replies, expected = [], []
        for viewer, data in self.players.items():
            replies.extend(data.before if mode == "--prepare" else data.after)
            suffixes = ["", "/projection"]
            if mode == "--verify":
                replies.append(data.delta)
                suffixes.append("/events?cursor=" + data.before[0]["event_cursor"] + "&limit=500")
            expected.extend((viewer, "/sessions/" + SESSION + suffix) for suffix in suffixes)
        self.connection.request.reset_mock()
        response = self.connection.getresponse.return_value
        response.status = 200
        response.read.side_effect = [json.dumps(reply).encode() for reply in replies]
        with redirect_stdout(io.StringIO()) as output:
            check.run([mode, str(self.path)])
        self.assertNotIn(SESSION, output.getvalue())
        for sent, (player, path) in zip(self.connection.request.call_args_list, expected, strict=True):
            self.assertEqual(sent.args, ("GET", path))
            self.assertEqual(sent.kwargs, dict(headers={"Authorization": "Bearer test-" + player}))

    def test_scoped_read_only_roundtrip(self):
        self.run_mode("--prepare")
        saved = self.path.read_text()
        self.assertEqual(json.loads(saved)["session_id"], SESSION)
        for forbidden in ("test-player", "fulgrim", "seed", "decision_recorded"):
            self.assertNotIn(forbidden, saved)
        with self.assertRaises(SystemExit):
            self.run_mode("--prepare")
        self.connection.request.assert_not_called()
        del os.environ[check.VARIABLE]
        self.run_mode("--verify")
        self.assertEqual(self.path.read_text(), saved)

    def test_prompt_and_invalid_receipts(self):
        del os.environ[check.VARIABLE]
        with patch.object(check.getpass, "getpass", side_effect=check.getpass.GetPassWarning), \
                self.assertRaises(SystemExit):
            self.run_mode("--prepare")
        self.connection.request.assert_not_called()
        with patch.object(check.getpass, "getpass", return_value=SESSION):
            self.run_mode("--prepare")
        saved = json.loads(self.path.read_text())
        self.connection.request.reset_mock()
        for obj, key, bad in ((saved, "version", "49.3.0"), (saved, "build", "other"),
                              (saved, "session_id", "session-p5pledge494-" + "f" * 32),
                              (saved["baseline"][B], "viewer", A), (saved["baseline"][A], "revision", True),
                              (os.environ, check.VARIABLE, SESSION + "0")):
            with self.subTest(field=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                check.verify(saved)
        self.connection.request.assert_not_called()

    def test_wrong_initial_state_or_opponent_disclosure(self):
        a, b = (game.before[1]["projection"] for game in self.players.values())
        opponent = b["battlefield_view"]["authoritative"]["models_by_id"][MODELS[A]]
        for obj, key, bad in ((a["pending_decision"]["payload"], "game_id", "other"),
                              (b["pending_decision"], "options", [dict(option_id=fresh.FIXED)]),
                              (self.players[B].before[0]["lifecycle_status"], "pending_request_id", "secret"),
                              (opponent, "rules_unit_instance_id", UNITS[A]),
                              (a["model_display_by_id"][MODELS[B]], "datasheet_id", "scouts"),
                              (a, "public_secondary_mission_choices", fresh.CHOICES)):
            with self.subTest(field=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                self.run_mode("--prepare")
            self.assertFalse(self.path.exists())

    def test_unexpected_action_in_otherwise_contiguous_history(self):
        self.run_mode("--prepare")
        for data in self.players.values():
            automatic = next(e for e in data.events if e["event_type"] == "setup_step_completed")
            for kind in ("decision_recorded", "reserve_unit_declared", "command_points_gained"):
                with self.subTest(extra=kind), patch.dict(automatic, event_type=kind), self.assertRaises(SystemExit):
                    self.run_mode("--verify")

    def test_round_start_notices_for_both_viewers(self):
        self.run_mode("--prepare")
        for viewer, data in self.players.items():
            order, pledge_notice = [event for event in data.events
                                    if event["event_type"] == "battle_round_start_faction_rule_requested"]
            for event, other in ((order, pledge_notice), (pledge_notice, order)):
                # Preserve the event count and sequence so only the missing notice fails.
                payload = event["payload"]
                kind = payload["decision_type"]
                with self.subTest(viewer=viewer, missing=kind), patch.dict(event, event_type="timing_window_opened"), \
                        self.assertRaises(SystemExit):
                    self.run_mode("--verify")
                for key, bad in (("request_id", other["payload"]["request_id"]),
                                 ("decision_type", other["payload"]["decision_type"]),
                                 ("actor_id", B), ("game_id", "wrong"), ("battle_round", True)):
                    with self.subTest(viewer=viewer, kind=kind, field=key), patch.dict(payload, {key: bad}), \
                            self.assertRaises(SystemExit):
                        self.run_mode("--verify")

    def test_both_histories_and_stop_boundary(self):
        self.run_mode("--prepare")
        for viewer, data in self.players.items():
            records = [e["payload"] for e in data.events if e["event_type"] == "decision_recorded"]
            missions, reserve, select_b, deploy_b, select_a, deploy_a, order = records
            view = data.view
            rows = view["battlefield_view"]["authoritative"]["models_by_id"]
            effect = next(e["payload"] for e in data.events if e["event_type"] == "deployment_unit_placed")
            reveal = next(e["payload"] for e in data.events if e["event_type"] == "battle_formations_revealed")
            for obj, key, bad in (
                (data.delta, "resync_required", True), (data.delta, "has_more", True),
                (data.delta, "supplied_cursor", "wrong"), (data.events[0], "sequence_number", 1),
                (data.events[1], "event_id", data.events[0]["event_id"]), (data.after[0], "game_id", "wrong"),
                (data.after[0], "engine_build_id", "other"), (view, "viewer_player_id", B if viewer == A else A),
                (missions["result"], "selected_option_id", "tactical"), (reserve["result"], "actor_id", "opponent"),
                (reserve["result"]["payload"], "reserve_kind", "deep_strike"), (reveal, "reserve_states", [{}]),
                (select_b["result"], "request_id", select_a["request"]["request_id"]),
                (deploy_b["request"]["payload"]["proposal_request"], "source_decision_result_id", "wrong"),
                (deploy_a["result"]["payload"]["model_placements"][0]["pose"]["position"], "x", 5),
                (effect["resolution"], "is_valid", False), (rows[MODELS[B]]["pose"], "facing_degrees", 0),
                (view["model_display_by_id"][MODELS[A]], "wounds_remaining", 15),
                (order["result"], "selected_option_id", f"option-{viewer}-0"),
                (order["result"]["payload"], "selected_participant_id", "army"),
                (view["public_command_point_ledgers"][0], "command_points", 1),
                (view["public_victory_point_ledgers"][1], "victory_points", True),
                (view["pending_proposal"], "model_instance_id", MODELS[B]),
                (data.events[-2]["payload"], "request_id", "wrong"), (data.events[-1], "event_type", "decision_recorded"),
            ):
                with self.subTest(viewer=viewer, field=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                    self.run_mode("--verify")


if __name__ == "__main__":
    unittest.main()
