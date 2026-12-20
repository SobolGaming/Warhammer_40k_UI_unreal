"""Offline P7 watch controls. All four roles and every HTTP response are synthetic."""

import http.client
import json
import os
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, mock_open, patch

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p7_status494.py"))))
core = check.core
A, B, ADMIN, WATCH = core.A, core.B, core.ADMIN, "delayed_spectator"
CREATED, ACTIVE = ("session-p7status494-" + c * 32 for c in "ab")
RECEIPT = core.LOCAL / ("p7status494-" + "c" * 32 + ".json")


def metadata(session, state, revision):
    status = dict(stage="setup", status_kind="advanced", decision_type=None, actor_id=None,
                  pending_request_id=None, message=None, payload=None)
    if state == "active":
        status.update(status_kind="waiting_for_decision", decision_type="hidden_decision")
    return dict(schema_version="session-metadata-v47-contract", server_contract_version="49.4.0",
                session_id=session, game_id=session.removeprefix("session-"), session_state=state,
                session_revision=revision, engine_version="0.1.0", engine_build_id=check.wire.BUILD,
                projection_state_hash="a" * 64, event_cursor="opaque-private-cursor", terminal_reason=None,
                lifecycle_status=status, created_at="2026-12-19T00:00:00Z", last_activity_at=None,
                ruleset_id={"edition": "11e"}, ruleset_descriptor_hash="b" * 64, rules_overlay_ids=[],
                catalog_id="catalog", source_package_id="package", source_hash="e" * 64,
                visibility=dict(role=WATCH, player_id=None, delay_revisions=1, may_submit_decision=False,
                                may_mutate_lifecycle=False, omniscient=False))


def projection(session, player, revision, actor, kind, option):
    request = dict(schema_version="decision-request-view-v6-viewer-identities", actor_id=actor,
                   decision_type=kind, is_parameterized=False, request_id="issued-" + player,
                   options=[dict(option_id=option)])
    view = dict(projection_schema="game-view-v14-viewer-identities", game_id=session.removeprefix("session-"),
                viewer_role="player", viewer_player_id=player, player_ids=[A, B], stage="setup",
                pending_decision=request, projection_state_hash="d" * 64)
    return dict(schema_version="session-projection-v10-viewer-identities", session_id=session,
                visibility_role="player", session_revision=revision, projection_state_hash="d" * 64,
                projection=view)


class Watch(unittest.TestCase):
    def setUp(self):
        self.env = {core.TOKENS[actor]: "synthetic-" + actor for actor in (ADMIN, A, B, WATCH)}
        self.enterContext(patch.object(os, "environ", self.env))
        self.enterContext(patch.object(http.client, "HTTPConnection", side_effect=self.connection))
        self.calls = []
        self.meta = {CREATED: metadata(CREATED, "created", 1), ACTIVE: metadata(ACTIVE, "active", 14)}
        self.views = {
            (CREATED, A): projection(CREATED, A, 8, *core.STEPS[0]),
            (CREATED, B): projection(CREATED, B, 7, None, "hidden_decision", None),
            (ACTIVE, A): projection(ACTIVE, A, 31, *core.STEPS[2]),
            (ACTIVE, B): projection(ACTIVE, B, 24, None, "hidden_decision", None),
        }

    def connection(self, host, port, timeout):
        self.assertEqual((host, port), ("127.0.0.1", 19159))
        self.assertIn(timeout, (30, 120))
        response = SimpleNamespace(status=200)

        def request(method, path, body, headers):
            actor = headers["Authorization"].removeprefix("Bearer synthetic-")
            self.calls.append((actor, method, path))
            self.assertEqual(method, "GET")
            self.assertIsNone(body)
            session = path.split("/")[2]
            if actor == WATCH:
                self.assertEqual(path, f"/sessions/{session}")
                data = self.meta[session]
            else:
                self.assertIn(actor, (A, B))
                self.assertEqual(path, f"/sessions/{session}/projection")
                data = self.views[session, actor]
            response.read = lambda limit: json.dumps(data).encode()

        return SimpleNamespace(request=request, getresponse=lambda: response, close=lambda: None)

    def prepared(self):
        with patch.dict(check.prepare.__globals__, start=unittest.mock.Mock(side_effect=[CREATED, ACTIVE])):
            start = check.prepare.__globals__["start"]
            saved = check.prepare()
        self.assertEqual(start.call_args_list, [call(()), call(core.STEPS[:2])])
        return saved

    def test_preparation_starts_both_and_only_answers_the_two_issued_secondary_choices(self):
        read, view = core.request, core.projection

        def create_or_read(actor, path, body=None, expected=200):
            if actor != ADMIN:
                return read(actor, path, body, expected)
            self.assertEqual((path, expected), ("/sessions", 201))
            session = "session-" + body["config"]["game_id"]
            self.assertIn(session, (CREATED, ACTIVE))
            result = metadata(session, "created", 0)
            result["visibility"] = dict(role=ADMIN, player_id=None)
            return result

        first = [(A, 12), (B, 9)]

        def player_read(session, actor):
            if not first:
                return view(session, actor)
            player, revision = first.pop(0)
            self.assertEqual((session, actor), (ACTIVE, player))
            row = projection(session, player, revision, actor, "select_secondary_missions", core.FIXED)
            return revision, row["projection"]

        with patch.object(check.secrets, "token_hex", side_effect=["a"*32, "1"*64, "b"*32, "2"*64]), \
                patch.object(core, "request", side_effect=create_or_read), \
                patch.object(core, "projection", side_effect=player_read), patch.object(check.wire, "command") as command:
            saved = check.prepare()
        self.assertEqual((saved["created_session_id"], saved["session_id"]), (CREATED, ACTIVE))
        start = dict(submission_kind="start_session")
        choice = dict(submission_kind="finite_option", option_id=core.FIXED)
        self.assertEqual(command.call_args_list, [
            call(CREATED, ADMIN, 0, start, prefix=check.PREFIX), call(ACTIVE, ADMIN, 0, start, prefix=check.PREFIX),
            call(ACTIVE, A, 12, choice, "issued-" + A, prefix=check.PREFIX),
            call(ACTIVE, B, 9, choice, "issued-" + B, prefix=check.PREFIX),
        ])

    def test_previous_runtime_stops_before_start_or_verify_reads(self):
        old = metadata(CREATED, "created", 0)
        old.update(server_contract_version="49.3.0", engine_build_id=core.BUILD,
                   visibility=dict(role=ADMIN, player_id=None))
        with patch.object(check.secrets, "token_hex", side_effect=["a"*32, "1"*64]), \
                patch.object(core, "request", return_value=old) as create, \
                patch.object(check.wire, "command") as command, self.assertRaises(SystemExit):
            check.start(())
        create.assert_called_once()
        command.assert_not_called()
        saved = self.prepared()
        self.calls.clear()
        for change in (dict(version="49.3.0"), dict(build=core.BUILD)):
            with patch.dict(saved, change), self.assertRaises(SystemExit):
                check.verify(saved)
        self.assertFalse(self.calls)

    def test_only_spectator_metadata_and_player_projections_in_both_read_passes(self):
        saved = self.prepared()
        self.assertEqual((saved["session_id"], saved["created_session_id"]), (ACTIVE, CREATED))
        self.assertEqual([saved["baseline"][p]["revision"] for p in (WATCH, A, B)], [14, 31, 24])
        self.assertEqual([saved["created_baseline"][p]["revision"] for p in (WATCH, A, B)], [1, 8, 7])
        encoded = json.dumps(saved)
        for private in ("synthetic-", "opaque-private-cursor", "issued-", "pending_decision", "hidden_decision"):
            self.assertNotIn(private, encoded)
        check.verify(json.loads(encoded))
        reads = [(p, "GET", f"/sessions/{s}" + ("" if p == WATCH else "/projection"))
                 for s in (ACTIVE, CREATED) for p in (WATCH, A, B)]
        self.assertEqual(self.calls, reads * 2)

    def test_wrong_permissions_delay_or_viewer_fail_before_player_reads(self):
        for key, value in (("role", "player"), ("player_id", A), ("delay_revisions", True),
                           ("delay_revisions", 0), ("delay_revisions", 2), ("omniscient", True),
                           ("may_submit_decision", True), ("may_mutate_lifecycle", True),
                           ("may_submit_decision", 0), ("extra", "unexpected")):
            with self.subTest(field=key, value=value), patch.dict(self.meta[ACTIVE]["visibility"], {key: value}), \
                    self.assertRaises(SystemExit):
                check.snapshot(ACTIVE, "active")
        self.assertTrue(all(actor == WATCH for actor, _, _ in self.calls))

    def test_wrong_session_build_state_status_or_private_fields_fail(self):
        for session, expected in ((CREATED, "created"), (ACTIVE, "active")):
            meta = self.meta[session]
            status = meta["lifecycle_status"]
            for target, change in (
                (meta, dict(session_id="another")), (meta, dict(game_id="different")),
                (meta, dict(server_contract_version="49.2.0")), (meta, dict(engine_build_id="wrong")),
                (meta, dict(schema_version="wrong")), (meta, dict(session_revision=True)),
                (meta, dict(session_revision=-1)), (meta, dict(session_revision=2**53)),
                (meta, dict(session_state="terminal")), (meta, dict(last_activity_at="now")),
                (meta, dict(projection={})), (meta, dict(terminal_reason={})), (meta, dict(event_cursor=" ")),
                (status, dict(stage="battle")), (status, dict(status_kind="terminal")),
                (status, dict(decision_type="select_secondary_missions")), (status, dict(actor_id=A)),
                (status, dict(payload={})), (status, dict(message="private")), (status, dict(pending_request_id="id")),
            ):
                with self.subTest(state=expected, change=change), patch.dict(target, change), self.assertRaises(SystemExit):
                    check.snapshot(session, expected)

    def test_changed_revision_or_content_in_any_view_fails_even_at_same_hash(self):
        saved = self.prepared()
        for session in (ACTIVE, CREATED):
            meta = self.meta[session]
            for change in (dict(session_revision=99), dict(event_cursor="another-cursor"), dict(catalog_id="other")):
                with self.subTest(change=change), patch.dict(meta, change), self.assertRaises(SystemExit):
                    check.verify(saved)
            for player in (A, B):
                envelope = self.views[session, player]
                view = envelope["projection"]
                for target, change in (
                    (envelope, dict(session_revision=80)), (view, dict(viewer_player_id="other")),
                    (view, dict(stage="battle")), (view, dict(game_id="wrong")),
                    (view["pending_decision"], dict(request_id="changed")),
                ):
                    with self.subTest(player=player, change=change), patch.dict(target, change), self.assertRaises(SystemExit):
                        check.verify(saved)

    def test_invalid_receipt_for_either_session_stops_all_reads(self):
        saved = self.prepared()
        self.calls.clear()
        for key, value in (("session_id", CREATED), ("created_session_id", "session-other"),
                           ("session_id", ACTIVE + "/events"), ("created_baseline", {}), ("baseline", {})):
            with self.subTest(key=key), patch.dict(saved, {key: value}), self.assertRaises(SystemExit):
                check.verify(saved)
        changed = deepcopy(saved)
        changed["created_baseline"][WATCH]["revision"] = True
        with self.assertRaises(SystemExit):
            check.verify(changed)
        self.assertEqual(self.calls, [])

    def test_cli_rejects_unscoped_receipts_and_missing_role(self):
        for path in (Path(".local") / RECEIPT.name, core.ROOT / RECEIPT.name,
                     core.LOCAL / ("p7status494-" + "A" * 32 + ".json")):
            with patch("sys.argv", ["helper", "--verify", str(path)]), self.assertRaisesRegex(SystemExit, "private"):
                check.main()
        del self.env["WH_CORE_SPECTATOR_TOKEN"]
        with patch("sys.argv", ["helper", "--prepare", str(RECEIPT)]), self.assertRaisesRegex(SystemExit, "credentials"):
            check.main()
        self.assertEqual(self.calls, [])

    def test_cli_exclusive_prepare_and_read_only_verify_print_just_the_delayed_revisions(self):
        saved = self.prepared()
        output = mock_open()
        with patch("sys.argv", ["helper", "--prepare", str(RECEIPT)]), patch("builtins.print") as printed, \
                patch.dict(check.main.__globals__, prepare=lambda: saved), patch.object(Path, "open", output):
            check.main()
        output.assert_called_once_with("x", encoding="utf-8")
        expected = "PASS - delayed created setup revision 1, active setup revision 14"
        printed.assert_called_once_with(expected)
        data = "".join(c.args[0] for c in output().write.call_args_list).encode()
        self.assertEqual(json.loads(data), saved)
        del self.env[core.TOKENS[ADMIN]]
        with patch("sys.argv", ["helper", "--verify", str(RECEIPT)]), patch("builtins.print") as printed, \
                patch.object(Path, "is_file", return_value=True), patch.object(Path, "read_bytes", return_value=data), \
                patch.object(Path, "stat", return_value=SimpleNamespace(st_size=len(data))):
            check.main()
        printed.assert_called_once_with(expected)


if __name__ == "__main__":
    unittest.main()
