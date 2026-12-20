"""Offline checks for the P7 49.4.0 secondary audit. No server or registry access."""

import http.client
import io
import os
import runpy
import secrets
import sys
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch
from urllib.parse import parse_qs, urlsplit

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p7_watch494.py"))))
core = check.core
A, B, ADMIN, WATCH = core.A, core.B, core.ADMIN, "delayed_spectator"
READERS = (A, B, WATCH)
SELECT, RESERVE = "select_secondary_missions", "select_reserve_declaration"
FIXED, TACTICAL, COMPLETE = "fixed:assassination:bring_it_down", "tactical", "complete_reserve_declarations"
DEPLOY = "select_deployment_unit"


def request_for(order, stage):
    first, second = order
    actor, kind, options = {
        1: (first, SELECT, [FIXED, TACTICAL]),
        2: (second, SELECT, [FIXED, TACTICAL]),
        3: (A, RESERVE, [COMPLETE]),
        4: (B, DEPLOY, ["deploy:issued"]),
    }[stage]
    return dict(schema_version="decision-request-view-v6-viewer-identities", request_id=f"issued-{actor}-{stage}",
                actor_id=actor, decision_type=kind, options=[dict(option_id=option) for option in options],
                is_parameterized=False, payload={}, interaction=None)


def revealed(order):
    return sorted([dict(player_id=order[0], mode="fixed", fixed_mission_ids=["assassination", "bring_it_down"]),
                   dict(player_id=order[1], mode="tactical", fixed_mission_ids=[])], key=lambda row: row["player_id"])


class SyntheticGame:
    def __init__(self, config):
        self.game = config["game_id"]
        self.session = "session-" + self.game
        self.order = tuple(config["player_ids"])
        self.step = 0
        self.commands = []
        self.events = {viewer: [] for viewer in READERS}
        self.cursors = {viewer: {} for viewer in READERS}
        self.views = set()

    def revision(self, viewer):
        # Different starting points make crossing revision spaces detectable.
        return {A: 12, B: 4, WATCH: 0}[viewer] + len(self.events[viewer])

    def anchor(self, viewer):
        if viewer == ADMIN:
            return self.step
        if viewer == WATCH:
            return {0: 0, 1: 0, 2: 0, 3: 2, 4: 3}[self.step]
        return self.step

    def metadata(self, viewer):
        stage = self.anchor(viewer)
        player = viewer if viewer in (A, B) else None
        role = "player" if player else viewer
        status = dict(stage="setup", status_kind="advanced", actor_id=None, decision_type=None,
                      pending_request_id=None, message=None, payload=None)
        if stage:
            request = request_for(self.order, stage)
            status["status_kind"] = "waiting_for_decision"
            if stage == 4 or viewer == request["actor_id"]:
                status.update(actor_id=request["actor_id"], decision_type=request["decision_type"],
                              pending_request_id=request["request_id"])
            else:
                status["decision_type"] = "hidden_decision"
        scope = dict(role=role, player_id=player, may_mutate_lifecycle=viewer == ADMIN, omniscient=viewer == ADMIN,
                     may_submit_decision=player is not None, delay_revisions=int(viewer == WATCH))
        cursor = f"opaque-{viewer}-{stage}"
        revision = self.step if viewer == ADMIN else self.revision(viewer)
        if viewer != ADMIN:
            self.cursors[viewer][cursor] = (revision, len(self.events[viewer]))
        return dict(schema_version="session-metadata-v47-contract", server_contract_version="49.4.0",
                    engine_build_id=check.wire.BUILD, engine_version="0.1.0", session_id=self.session,
                    session_state="active" if stage else "created", game_id=self.game, session_revision=revision,
                    lifecycle_status=status, terminal_reason=None, event_cursor=cursor, visibility=scope,
                    projection_state_hash=str(stage) * 64, ruleset_id={}, source_hash="b" * 64,
                    ruleset_descriptor_hash="c" * 64, rules_overlay_ids=[], catalog_id="catalog",
                    source_package_id="package", created_at="2026-12-20T00:00:00Z", last_activity_at=None)

    def common(self, viewer):
        return dict(session_id=self.session, game_id=self.game, visibility_role=WATCH if viewer == WATCH else "player",
                    projection_state_hash=str(self.anchor(viewer)) * 64, retention_limit=4096, revision_retention_limit=64)

    def projection(self, viewer):
        meta = self.metadata(viewer)
        stage = self.anchor(viewer)
        first = self.order[0]
        pending = request_for(self.order, stage) if stage else None
        if meta["lifecycle_status"]["decision_type"] == "hidden_decision":
            pending = dict(schema_version="decision-request-view-v6-viewer-identities", decision_type="hidden_decision",
                           request_id="hidden-request", actor_id=None, payload=dict(secret=True, hidden=True),
                           interaction=None, is_parameterized=False, options=[])
        choices, cards = [], []
        if stage >= 3 or (stage == 2 and viewer == first):
            choices = [dict(c, selected=True, hidden=False) for c in revealed(self.order)
                       if stage >= 3 or c["player_id"] == first]
            cards = [dict(secondary_mission_id=card, mode="fixed", hidden=False, status="active", player_id=first,
                          selection_payload=None, source_result_id="issued-alias")
                     for card in ("bring-it-down", "assassination")]
        elif stage == 2:
            choices = [dict(player_id=first, selected=True, hidden=True)]
        view = dict(projection_schema="game-view-v14-viewer-identities", projection_state_hash=meta["projection_state_hash"],
                    game_id=self.game, stage="setup", player_ids=list(self.order), viewer_role=meta["visibility"]["role"],
                    viewer_player_id=meta["visibility"]["player_id"], pending_decision=pending, pending_proposal=None,
                    nested_interaction_requests=[], public_secondary_mission_choices=choices,
                    public_secondary_mission_card_states=cards, public_victory_point_ledgers=[
                        dict(player_id=actor, victory_points=0, transactions=[]) for actor in self.order])
        return dict(self.common(viewer), schema_version="session-projection-v10-viewer-identities",
                    session_revision=self.revision(viewer), event_cursor=meta["event_cursor"], projection=view)

    def publish(self, viewer, kind, payload):
        number = self.revision(viewer) + 1
        self.events[viewer].append(dict(event_id=f"event-{viewer}-{number}", event_type=kind,
                                        sequence_number=number, payload=payload))

    def advance(self, viewer):
        step = self.step
        if viewer == WATCH:
            if step == 3:
                self.publish(viewer, "setup_started", {})
            if step == 4:
                self.publish(viewer, "secondary_missions_revealed",
                             dict(game_id=self.game, setup_step=SELECT, choices=revealed(self.order)))
            return
        if step == 1:
            self.publish(viewer, "setup_started", {})
        if step > 1:
            prior = request_for(self.order, step - 1)
            if viewer == prior["actor_id"]:
                option = {2: FIXED, 3: TACTICAL, 4: COMPLETE}[step]
                self.publish(viewer, "decision_recorded", dict(request=prior, result=dict(
                    actor_id=viewer, selected_option_id=option, request_id=prior["request_id"],
                    decision_type=prior["decision_type"])))
                if step < 4:
                    self.publish(viewer, "secondary_mission_choice_recorded", dict(
                        game_id=self.game, setup_step=SELECT, player_id=viewer, mode_recorded=True,
                        fixed_choice_count=2 if step == 2 else 0))
        if step == 3:
            self.publish(viewer, "secondary_missions_revealed",
                         dict(game_id=self.game, setup_step=SELECT, choices=revealed(self.order)))
        issued = request_for(self.order, step)
        if step == 4 or viewer == issued["actor_id"]:
            self.publish(viewer, "decision_requested", issued)

    def delta(self, viewer, cursor):
        old, index = self.cursors[viewer][cursor]
        meta = self.metadata(viewer)
        return dict(self.common(viewer), schema_version="event-delta-v6-viewer-identities", from_revision=old,
                    to_revision=self.revision(viewer), supplied_cursor=cursor, next_cursor=meta["event_cursor"],
                    command_id=None, resync_required=False, resync_reason=None, has_more=False,
                    events=deepcopy(self.events[viewer][index:]))


class Audit(unittest.TestCase):
    def setUp(self):
        self.games = []
        self.entropy_calls = []
        self.change = None
        self.environment = {core.TOKENS[role]: "synthetic-" + role for role in (ADMIN, *READERS)}
        self.enterContext(patch.object(os, "environ", self.environment))
        self.enterContext(patch.object(sys, "argv", ["prepare_p7_watch494.py", "--probe"]))
        self.enterContext(patch.object(http.client, "HTTPConnection", side_effect=AssertionError("unexpected HTTP")))
        self.enterContext(patch.object(core, "request", side_effect=self.request))
        self.enterContext(patch.object(secrets, "token_hex", side_effect=self.synthetic_hex))

    def synthetic_hex(self, size):
        self.entropy_calls.append(size)
        return str(len(self.entropy_calls)).zfill(size * 2)

    def command(self, game, actor, body):
        self.assertEqual(body["schema_version"], "session-command-envelope-v3-viewer-identities")
        self.assertEqual(body["session_id"], game.session)
        self.assertNotIn("actor_id", body)
        self.assertNotIn("viewer_player_id", body)
        self.assertNotIn(body["command_id"], game.commands)
        self.assertLess(game.step, 4)
        if game.step == 0:
            self.assertEqual(actor, ADMIN)
            self.assertEqual(body["expected_session_revision"], 0)
            self.assertEqual(body["submission"], dict(submission_kind="start_session"))
            self.assertIsNone(body["request_id"])
            self.assertIsNone(body["result_id"])
            operation = "start_session"
        else:
            request = request_for(game.order, game.step)
            self.assertEqual(actor, request["actor_id"])
            self.assertEqual(body["expected_session_revision"], game.revision(actor))
            self.assertEqual(body["request_id"], request["request_id"])
            self.assertEqual(body["result_id"], body["command_id"] + "-result")
            self.assertEqual(body["submission"], dict(submission_kind="finite_option",
                                                       option_id=[FIXED, TACTICAL, COMPLETE][game.step - 1]))
            operation = "submit_finite_decision"
        game.commands.append(body["command_id"])
        game.step += 1
        for viewer in READERS:
            game.advance(viewer)
        meta = game.metadata(actor)
        checkpoint = dict(visibility_role=meta["visibility"]["role"], viewer_player_id=meta["visibility"]["player_id"],
                          session_revision=meta["session_revision"], event_cursor=meta["event_cursor"],
                          projection_state_hash=meta["projection_state_hash"])
        return dict(schema_version="session-command-outcome-v47-contract", command_id=body["command_id"],
                    operation=operation, outcome_code="command_committed", accepted=True, committed=True,
                    checkpoint=checkpoint, session=meta)

    def request(self, viewer, path, body=None, expected=200):
        if path == "/sessions":
            self.assertEqual((viewer, expected), (ADMIN, 201))
            config = body["config"]
            self.assertEqual(config["turn_order"], config["player_ids"])
            self.assertEqual([army["player_id"] for army in config["army_muster_requests"]], config["player_ids"])
            self.assertTrue(config["private_rng_seed"] == str(len(self.entropy_calls)).zfill(64))
            game = SyntheticGame(config)
            self.games.append(game)
            return game.metadata(ADMIN)
        game = self.games[-1]
        url = urlsplit(path)
        prefix = "/sessions/" + game.session
        self.assertTrue(url.path.startswith(prefix))
        route = url.path.removeprefix(prefix)
        self.assertEqual(expected, 200)
        if route == "/commands":
            self.assertNotEqual(viewer, WATCH)
            data = self.command(game, viewer, body)
        else:
            self.assertIn(viewer, READERS)
            self.assertIsNone(body)
            game.views.add((viewer, game.step, route))
            if route == "/projection":
                data = game.projection(viewer)
            elif route == "/events":
                query = parse_qs(url.query)
                self.assertEqual(set(query), {"cursor", "limit"})
                self.assertEqual(query["limit"], ["500"])
                data = game.delta(viewer, query["cursor"][0])
            else:
                self.assertEqual(route, "")
                data = game.metadata(viewer)
        if self.change:
            self.change(viewer, game.step, route, data)
        return data

    def test_two_games_both_orders_four_commands_and_all_viewers(self):
        output = io.StringIO()
        with redirect_stdout(output):
            check.main()
        self.assertEqual([game.order for game in self.games], [(A, B), (B, A)])
        self.assertEqual(self.entropy_calls.count(32), 2)
        self.assertEqual(len({cid for game in self.games for cid in game.commands}), 8)
        self.assertTrue(output.getvalue().startswith("PASS"))
        for game in self.games:
            self.assertEqual(game.step, 4)
            self.assertEqual(game.views, {(v, s, route) for v in READERS for s in range(5)
                                          for route in ("", "/projection", "/events")})
            self.assertNotIn(game.game, output.getvalue())
        for marker in ["synthetic-", "opaque-", "issued-", FIXED]:
            self.assertNotIn(marker, output.getvalue())

    def test_bad_credentials_stop_before_creation(self):
        for invalid in ("", "contains space", "x" * 257, "synthetic-player-a"):
            with self.subTest(invalid=invalid):
                self.environment[core.TOKENS[WATCH]] = invalid
                with self.assertRaises(SystemExit):
                    check.main()
                self.assertEqual(self.games, [])

    def reject(self, viewer, step, route, change):
        self.games.clear()
        hit = []

        def corrupt(role, index, target, data):
            if (role, index, target) == (viewer, step, route):
                hit.append(True)
                change(data)

        self.change = corrupt
        with self.assertRaises(SystemExit) as caught:
            check.audit((A, B))
        self.assertTrue(hit)
        self.assertEqual(len(self.games), 1)
        self.assertEqual(self.games[0].step, step)
        self.assertNotIn(self.games[0].game, str(caught.exception))
        self.assertNotIn("opaque-", str(caught.exception))

    def test_identity_role_and_checkpoint_guards(self):
        for key, value in (("server_contract_version", "49.3.0"), ("engine_build_id", "other"),
                           ("session_revision", False), ("event_cursor", "wrong"), ("session_id", "other"),
                           ("projection_state_hash", "e" * 64), ("last_activity_at", "activity")):
            with self.subTest(key=key):
                self.reject(WATCH, 1, "", lambda row: row.update({key: value}))
        for key, value in (("role", "player"), ("player_id", A), ("may_submit_decision", True),
                           ("may_mutate_lifecycle", True), ("delay_revisions", True), ("omniscient", True)):
            with self.subTest(key=key):
                self.reject(WATCH, 0, "", lambda row: row["visibility"].update({key: value}))
        self.reject(A, 2, "/commands", lambda row: row["checkpoint"].update(viewer_player_id=B))
        self.reject(A, 2, "/commands", lambda row: row.update(committed=False))
        self.reject(B, 2, "/projection", lambda row: row["projection"].update(viewer_player_id=A))

    def test_disclosure_and_option_guards(self):
        self.reject(B, 1, "/events", lambda row: row["events"][0]["payload"].update(mode="fixed"))
        self.reject(WATCH, 3, "", lambda row: row["lifecycle_status"].update(actor_id=B))
        self.reject(WATCH, 3, "/projection", lambda row: row["projection"]["pending_decision"].update(options=[{}]))
        self.reject(WATCH, 3, "/projection", lambda row: row["projection"].update(pending_proposal={"bad": 1}))
        self.reject(WATCH, 3, "/projection", lambda row: row["projection"].update(unexpected="cleanse"))
        self.reject(B, 2, "/projection", lambda row: row["projection"]["public_secondary_mission_choices"][0].update(mode="fixed"))
        self.reject(WATCH, 3, "/projection", lambda row: row["projection"]["public_secondary_mission_card_states"].append({}))
        self.reject(WATCH, 4, "/projection", lambda row: row["projection"]["public_secondary_mission_card_states"][0].update(selection_payload={}))
        self.reject(WATCH, 4, "/projection", lambda row: row["projection"]["public_victory_point_ledgers"][0]["transactions"].append({}))
        self.reject(A, 1, "/projection", lambda row: row["projection"]["pending_decision"]["options"].append(dict(option_id=FIXED)))
        self.reject(B, 2, "/projection", lambda row: row["projection"]["pending_decision"]["options"].pop())

    def test_cursor_and_history_guards(self):
        for key, value in (("resync_required", True), ("event_count", 1), ("next_cursor", "other"),
                           ("has_more", True), ("from_revision", False), ("to_revision", 500),
                           ("schema_version", "old"), ("command_id", "unrelated"), ("visibility_role", "player")):
            with self.subTest(key=key):
                self.reject(WATCH, 4, "/events", lambda row: row.update({key: value}))
        self.reject(A, 1, "/events", lambda row: row["events"][0].update(sequence_number=0))
        self.reject(A, 2, "/events", lambda row: row["events"][0]["payload"]["result"].update(actor_id=B))
        self.reject(B, 3, "/events", lambda row: row["events"][1]["payload"].update(player_id=A))
        self.reject(WATCH, 3, "/events", lambda row: row["events"][0].update(payload={"mode": "tactical"}))
        self.reject(WATCH, 4, "/events", lambda row: row["events"][0].update(event_type="unrelated"))
        self.reject(WATCH, 4, "/events", lambda row: row["events"][0]["payload"]["choices"][0].update(mode="tactical"))
        self.reject(WATCH, 4, "/events", lambda row: row["events"][0].update(
            event_type="decision_requested", payload=dict(decision_type=SELECT, actor_id=A)))

    def test_reveal_must_not_rewrite_prior_public_events(self):
        def rewrite(row):
            if len(row["events"]) > 1:
                row["events"][0]["payload"].update(mode="fixed")

        self.reject(WATCH, 4, "/events", rewrite)


if __name__ == "__main__":
    unittest.main()
