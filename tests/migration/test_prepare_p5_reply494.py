"""Synthetic setup checks. No Core, network, retained sessions or real credentials."""

import io
import os
import runpy
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_reply494.py"))))
core, match, ow = check.core, check.match, check.ow
A, B, ADMIN = check.A, check.B, core.ADMIN
GAME = "unreal-live-" + "a" * 32
SESSION = "session-" + GAME


def metadata(actor, revision=0):
    player = actor != ADMIN
    scope = dict(role="player" if player else ADMIN, player_id=actor if player else None, delay_revisions=0,
                 omniscient=not player, may_submit_decision=player, may_mutate_lifecycle=not player)
    return dict(schema_version="session-metadata-v47-contract", server_contract_version=ow.VERSION,
                engine_build_id=ow.BUILD, session_id=SESSION, game_id=GAME, session_revision=revision,
                session_state="active" if revision else "created", visibility=scope,
                projection_state_hash="1" * 64, event_cursor=actor + "-cursor")


class ReplyTests(unittest.TestCase):
    def setUp(self):
        root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.path = root / ("p4match494-" + "b" * 32 + ".json")
        self.argv = ["--prepare", str(self.path)]
        self.scope = check.main.__globals__
        self.enterContext(patch.dict(self.scope, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {v: "synthetic-" + k for k, v in core.TOKENS.items()}, clear=True))
        self.http = self.enterContext(patch.object(check.http.client, "HTTPConnection", side_effect=AssertionError))
        self.output = self.enterContext(redirect_stdout(io.StringIO()))

    def test_rejects_ambiguous_or_private_arguments_without_echo(self):
        for argv in ([], ["--prep", str(self.path)], ["--verify", "private"], self.argv * 2,
                     ["--prepare", self.path.name], ["--prepare", str(self.path.parent / "private.json")],
                     ["--prepare", str(self.path.parent.parent / self.path.name)], [*self.argv, "private"]):
            with self.subTest(count=len(argv)), self.assertRaises(SystemExit) as exit_info:
                check.run(argv)
            self.assertNotIn("private.json", str(exit_info.exception))
            self.assertNotIn(str(self.path), str(exit_info.exception))
        self.http.assert_not_called()

    def test_block_existing_files_before_creation(self):
        for path in [self.path, *(self.path.with_suffix("." + label + ".json") for label in
                     ("moved", "turn", "a2", "late-shoot", "late-declaration", "matrix-hold", "matrix-reply", "b2"))]:
            with self.subTest(suffix=path.suffix):
                path.write_bytes(b"existing")
                with self.assertRaisesRegex(SystemExit, "existing"):
                    check.run(self.argv)
                self.assertEqual(path.read_bytes(), b"existing")
                path.unlink()
        self.http.assert_not_called()

    def test_block_resume_and_bad_credentials(self):
        for name, value in ((match.VARIABLE, SESSION), (core.TOKENS[ADMIN], ""), (core.TOKENS[B], "bad value"),
                            (core.TOKENS[A], "x" * 257), (core.TOKENS[B], os.environ[core.TOKENS[A]])):
            with patch.dict(os.environ, {name: value}), self.assertRaises(SystemExit):
                check.run(self.argv)
        self.http.assert_not_called()

    def test_new_fixture_and_exact_start_receipt(self):
        recorded = []

        def request(actor, path, body, expected=200):
            recorded.append((actor, path, expected))
            if path == "/sessions":
                self.assertEqual(body["config"]["game_id"], GAME)
                self.assertTrue(body["config"]["private_rng_seed"] == "b" * 64)
                return metadata(ADMIN)
            self.assertEqual(body["expected_session_revision"], 0)
            self.assertEqual(body["submission"], {"submission_kind": "start_session"})
            self.assertIsNone(body["request_id"])
            self.assertIsNone(body["result_id"])
            meta = metadata(ADMIN, 1)
            checkpoint = dict(visibility_role=ADMIN, viewer_player_id=None, session_revision=1,
                              projection_state_hash=meta["projection_state_hash"], event_cursor=meta["event_cursor"])
            return dict(schema_version="session-command-outcome-v47-contract", session=meta, checkpoint=checkpoint,
                        accepted=True, committed=True, operation="start_session", command_id=body["command_id"],
                        outcome_code="command_committed")

        with patch.object(core, "request", side_effect=request), \
                patch.object(check.secrets, "token_hex", side_effect=["a" * 32, "b" * 64, "c" * 32]) as random:
            self.assertEqual(check.create(), SESSION)
        self.assertEqual([c.args for c in random.call_args_list], [(16,), (32,), (16,)])
        self.assertEqual(recorded, [(ADMIN, "/sessions", 201), (ADMIN, f"/sessions/{SESSION}/commands", 200)])

    def test_fail_closed_before_start(self):
        for changes in (dict(server_contract_version="49.3.0"), dict(engine_build_id="unknown"),
                        dict(session_revision=1), dict(session_id="other"), dict(visibility=metadata(A)["visibility"])):
            with patch.object(check.secrets, "token_hex", side_effect=["a" * 32, "b" * 64]), \
                    patch.object(core, "request", return_value=dict(metadata(ADMIN), **changes)) as send, \
                    self.assertRaises(SystemExit):
                check.run(self.argv)
            send.assert_called_once()
        with patch.object(check.secrets, "token_hex", side_effect=["a" * 32, OSError("private")]), \
                self.assertRaisesRegex(SystemExit, "OSError"):
            check.run(self.argv)
        self.http.assert_not_called()

    def test_wrong_player_stale_revision_or_repeated_request(self):
        actor, kind, choice = check.STEPS[0]
        request = dict(actor_id=actor, decision_type=kind, is_parameterized=False, request_id="first",
                       schema_version="decision-request-view-v6-viewer-identities", options=[dict(option_id=choice)])
        meta = metadata(A, 11)
        meta["lifecycle_status"] = dict(actor_id=actor, status_kind="waiting_for_decision", decision_type=kind,
                                        pending_request_id="first")
        view = dict(viewer_player_id=A, game_id=GAME, projection_state_hash=meta["projection_state_hash"],
                    pending_decision=request)
        last, seen = {}, set()
        with patch.object(core, "request", return_value=meta), patch.object(core, "projection", return_value=(11, view)):
            def current():
                return check.current(SESSION, actor, kind, choice, last, seen)

            for row, changes in ((view, dict(viewer_player_id=B)), (meta, dict(session_revision=12)),
                                 (request, dict(options=request["options"] * 2)), (request, dict(actor_id=B)),
                                 (request, dict(options=[])), (request, dict(request_id="wrong"))):
                with patch.dict(row, changes), self.assertRaises(SystemExit):
                    current()
            self.assertEqual(current(), (11, view, "first"))
            with self.assertRaises(SystemExit):
                current()
            last.clear()
            with self.assertRaises(SystemExit):
                current()

    def test_arrival_members_method_and_order(self):
        unit = match.DEEP
        ids = ["third", "first", "second"]
        proposal = dict(request_id="issued", unit_instance_id=unit, phase="movement", battle_round=2,
                        context=dict(model_instance_ids=ids, component_unit_instance_ids=[unit]),
                        proposal_kind="deep_strike_placement", placement_kinds=["deep_strike"])
        payload = check.arrival(proposal, unit)
        self.assertEqual(payload["proposal_request_id"], "issued")
        models = payload["attempted_placement"]["model_placements"]
        self.assertEqual([m["model_instance_id"] for m in models], ids)
        self.assertEqual([m["pose"] for m in models], [check.layout.pose(x, y, 0) for x, y in match.POINTS[unit]])
        for changes in (dict(unit_instance_id=match.VEHICLE), dict(placement_kinds=["strategic_reserves"]),
                        dict(context=dict(proposal["context"], model_instance_ids=ids[:1] * 3))):
            with self.assertRaises(SystemExit):
                check.arrival(dict(proposal, **changes), unit)

    def test_decline_only_the_issued_overwatch_request(self):
        context = dict(game_id=GAME, active_player_id=B, player_id=A,
                       trigger_payload=dict(trigger_window="end_opponent_movement_phase"))
        p = dict(request_id="issued", actor_id=A, decision_type=ow.REACTION, proposal_kind=ow.KIND,
                 catalog_record=dict(disabled=False, definition=dict(handler_id="core:fire-overwatch")),
                 context=context)
        request = dict(request_id="issued", payload=dict(proposal_request=p, declinable=True),
                       options=[dict(option_id=ow.SUBMIT, payload=dict(submission_kind="parameterized"))])
        view = dict(game_id=GAME, pending_proposal=p, pending_decision=request)

        def decline():
            return check.proposal_body(view, A, ow.REACTION, "previous", "source")

        self.assertEqual(decline(), dict(submission_kind="decline_stratagem_window"))
        for row, changes in ((request["payload"], dict(declinable=False)), (context, dict(player_id=B)),
                             (p, dict(actor_id=B)), (p["catalog_record"], dict(disabled=True)),
                             (p["catalog_record"]["definition"], dict(handler_id="other"))):
            with patch.dict(row, changes), self.assertRaises(SystemExit):
                decline()

    def test_only_empty_declaration_for_a(self):
        p = dict(proposal_kind="shooting_declaration", request_id="issued", game_id=GAME, actor_id=A,
                 decision_type=check.late.DECLARE, battle_round=2, selected_shooting_type="normal",
                 source_decision_request_id="source", source_decision_result_id="result",
                 unit_instance_id=match.SCOUT[A], visibility_cache_key="cache")
        request = dict(request_id="issued", payload=dict(proposal_request=dict(p)),
                       options=[dict(option_id=ow.SUBMIT, payload=dict(submission_kind="parameterized"))])
        view = dict(game_id=GAME, pending_proposal=p, pending_decision=request)
        body = check.proposal_body(view, A, check.late.DECLARE, "previous", "source")
        self.assertEqual(body["declarations"], [])
        self.assertEqual(body["proposal_request_id"], "issued")
        self.assertEqual(body["player_id"], A)
        for actor, source in ((A, "wrong"), (B, "source")):
            with self.assertRaises(SystemExit):
                check.proposal_body(view, actor, check.late.DECLARE, "previous", source)
        p["visibility_cache_key"] = "changed"
        with self.assertRaises(SystemExit):
            check.proposal_body(view, A, check.late.DECLARE, "previous", "source")

    def fixture(self, *, failure=None):
        self.commands, self.stages = [], []

        def current(session, actor, kind, option, last, seen):
            self.assertEqual(session, SESSION)
            self.assertEqual(os.environ[match.VARIABLE], SESSION)
            self.commands.append((actor, kind, option))
            return len(self.commands), dict(pending_proposal=None), f"{actor}-key-{len(self.commands)}"

        def observe(argv):
            self.assertEqual(argv[1], str(self.path))
            self.stages.append((len(self.commands), argv[0]))
            if argv[0] == failure:
                raise ValueError("private")

        self.scope.update(create=lambda: SESSION, current=current, proposal_body=lambda *args: {})
        for reader in (match, check.late, check.matrix):
            self.enterContext(patch.object(reader, "main", side_effect=observe))
        return self.enterContext(patch.object(ow, "command"))

    def test_reaches_all_readers_before_b_selects_a_rifle(self):
        command = self.fixture()
        check.run(self.argv)
        self.assertNotIn(match.VARIABLE, os.environ)
        self.assertEqual(self.stages, [(0, "--prepare"), (15, "--checkpoint"), (21, "--turn"), (25, "--a2"),
                                      (34, "--shoot"), (36, "--declaration"), (37, "--hold"), (43, "--reply")])
        self.assertEqual([a for a, k, _ in self.commands if k == check.late.DECLARE], [A])
        self.assertEqual(self.commands[-2:], [(B, check.late.UNIT, match.SCOUT[B]), (B, check.late.TYPE, "normal")])
        self.assertEqual(command.call_count, 43)
        for index, (issued, (actor, _, option)) in enumerate(zip(command.call_args_list, self.commands, strict=True), 1):
            self.assertEqual(issued.args[:3], (SESSION, actor, index))
            self.assertEqual(issued.args[4], f"{actor}-key-{index}")
            if option is not None:
                self.assertEqual(issued.args[3], dict(submission_kind="finite_option", option_id=option))

    def test_timeout_never_resubmits_or_leaks(self):
        command = self.fixture()
        command.side_effect = TimeoutError(SESSION)
        with self.assertRaises(SystemExit) as caught:
            check.run(self.argv)
        command.assert_called_once()
        self.assertNotIn(match.VARIABLE, os.environ)
        self.assertNotIn(SESSION, str(caught.exception) + self.output.getvalue())

    def test_checkpoint_failure_aborts_before_next_command(self):
        command = self.fixture(failure="--declaration")
        with self.assertRaisesRegex(SystemExit, "ValueError"):
            check.run(self.argv)
        self.assertEqual(command.call_count, 36)
        self.assertNotIn(match.VARIABLE, os.environ)

    def test_budget_exhausted_before_submission(self):
        command = self.fixture()
        self.scope["monotonic"] = iter((0, 1, check.SETUP_SECONDS + 1)).__next__
        with self.assertRaisesRegex(SystemExit, "timed out"):
            check.run(self.argv)
        command.assert_not_called()
        self.assertNotIn(match.VARIABLE, os.environ)


if __name__ == "__main__":
    unittest.main()
