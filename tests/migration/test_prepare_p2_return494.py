"""Synthetic Core 49.4 player openings and empty history pages. No server."""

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

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p2_return494.py"))))
standard = SimpleNamespace(**runpy.run_path(str(check.here / "test_prepare_p4_fresh_turn494.py")))
warlords = SimpleNamespace(**runpy.run_path(str(check.here / "test_prepare_p2_warlord494.py")))
A, B = PLAYERS = check.PLAYERS
FIRST, SECOND = standard.SESSION, "session-unreal-live-" + "c" * 32


def opening(session, viewer):
    source, armies = ((standard, check.fresh.ARMY) if session == FIRST else (warlords, check.warlords.pledge.ARMY))
    game = session.removeprefix("session-")
    meta, envelope = json.loads(json.dumps(source.fixture(viewer).before).replace(source.GAME, game))
    view = envelope["projection"]
    rows = [dict(player_id=p, army_id=armies[p], attachment_declarations=[] if p == viewer else None,
                 dedicated_transport_manifests=[] if p == viewer else None) for p in PLAYERS]
    view.update(public_army_rosters=rows, public_secondary_mission_choices=[], public_secondary_mission_card_states=[])
    revision = meta["session_revision"]
    cursor = meta["event_cursor"] = envelope["event_cursor"] = f"opaque-{viewer}-{game[-3:]}"
    delta = dict(schema_version="event-delta-v6-viewer-identities", session_id=session, game_id=game,
                 visibility_role="player", supplied_cursor=cursor, next_cursor=cursor, command_id=None,
                 from_revision=revision, to_revision=revision, projection_state_hash=view["projection_state_hash"],
                 events=[], has_more=False, resync_required=False, resync_reason=None)
    return SimpleNamespace(meta=meta, envelope=envelope, view=view, delta=delta)


class ReturnTests(unittest.TestCase):
    def setUp(self):
        root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.path = root / ("p2return494-" + "a" * 32 + ".json")
        self.first = self.path.with_suffix(".first.json")
        self.enterContext(patch.dict(check.main.__globals__, LOCAL=root))
        env = {check.fresh.TOKENS[p]: "test-" + p for p in PLAYERS}
        env.update({check.standard.VARIABLE: FIRST, check.warlords.VARIABLE: SECOND})
        self.enterContext(patch.dict(os.environ, env, clear=True))
        self.http = self.enterContext(patch.object(check.http.client, "HTTPConnection"))
        self.games = {(s, p): opening(s, p) for s in (FIRST, SECOND) for p in PLAYERS}
        self.output = self.enterContext(redirect_stdout(io.StringIO()))

    def mode(self, flag):
        expected, replies = [], []
        sessions = (FIRST,) if flag == "--first" else (FIRST, SECOND)
        for session in sessions:
            for viewer in PLAYERS:
                game = self.games[session, viewer]
                base = "/sessions/" + session
                replies.extend([game.meta, game.envelope])
                expected.extend([(viewer, base), (viewer, base + "/projection")])
                if flag == "--verify" or (flag == "--prepare" and session == FIRST):
                    cursor = f"opaque-{viewer}-{session[-3:]}"
                    expected.append((viewer, base + "/events?cursor=" + cursor + "&limit=500"))
                    replies.append(game.delta)
        self.http.reset_mock()
        connection = self.http.return_value
        reply = connection.getresponse.return_value
        reply.status = 200
        reply.read.side_effect = [json.dumps(r).encode() for r in replies]
        check.run([flag, str(self.path)])
        for sent, (viewer, path) in zip(connection.request.call_args_list, expected, strict=True):
            self.assertEqual(sent.args, ("GET", path))
            self.assertEqual(sent.kwargs, dict(headers={"Authorization": "Bearer test-" + viewer}))
        for request in self.http.call_args_list:
            self.assertEqual(request.args, ("127.0.0.1", 19159))

    def prepare(self):
        self.mode("--first")
        self.mode("--prepare")

    def reject(self, flag, obj, key, value):
        with self.subTest(key=key, flag=flag), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
            self.mode(flag)

    def test_private_get_only_roundtrip(self):
        self.prepare()
        pair = self.path.read_bytes()
        self.assertEqual(json.loads(pair)["standard"], json.loads(self.first.read_bytes())["standard"])
        for reader in check.GAMES.values():
            del os.environ[reader.VARIABLE]
        for game in self.games.values():
            game.meta["event_cursor"] = game.envelope["event_cursor"] = game.delta["next_cursor"] = "new-opaque"
        self.mode("--verify")
        self.assertEqual(self.path.read_bytes(), pair)
        for text in (FIRST, SECOND, "opaque", "test-player", "hidden-request", "fulgrim"):
            self.assertNotIn(text, self.output.getvalue())
        for text in ("test-player", "hidden-request", "fulgrim", "select_secondary_missions", "secret", "seed"):
            self.assertNotIn(text, pair.decode())

    def test_hidden_prompts_or_stop_without_echo(self):
        for reader in check.GAMES.values():
            del os.environ[reader.VARIABLE]
        with patch.object(check.getpass, "getpass", side_effect=check.getpass.GetPassWarning), \
                self.assertRaises(SystemExit):
            self.mode("--first")
        self.http.assert_not_called()
        with patch.object(check.getpass, "getpass", side_effect=[FIRST, SECOND]) as prompt:
            self.prepare()
            self.mode("--verify")
            self.assertEqual(prompt.call_count, 2)

    def test_checkpoint_order_and_no_overwrite(self):
        for flag in ("--prepare", "--verify"):
            with self.assertRaises(SystemExit):
                self.mode(flag)
            self.http.assert_not_called()
        self.mode("--first")
        with self.assertRaises(SystemExit):
            self.mode("--first")
        self.http.assert_not_called()
        self.mode("--prepare")
        for flag in ("--first", "--prepare"):
            with self.assertRaises(SystemExit):
                self.mode(flag)
            self.http.assert_not_called()

    def test_second_requires_a_distinct_game_and_unchanged_first(self):
        self.mode("--first")
        self.reject("--prepare", os.environ, check.warlords.VARIABLE, FIRST)
        self.http.assert_not_called()
        self.reject("--prepare", self.games[FIRST, B].delta, "resync_required", True)
        self.reject("--prepare", self.games[FIRST, A].view["pending_decision"], "interaction", {"new": True})
        self.reject("--prepare", self.games[SECOND, A].meta, "session_id", FIRST)
        self.assertFalse(self.path.exists())

    def test_opening_is_private_for_each_viewer(self):
        for session, flag in ((FIRST, "--first"), (SECOND, "--prepare")):
            a, b = (self.games[session, p] for p in PLAYERS)
            self.reject(flag, b.view["pending_decision"], "options", a.view["pending_decision"]["options"])
            self.reject(flag, b.view["pending_decision"], "unexpected", {"private": True})
            self.reject(flag, a.view["pending_decision"], "options", a.view["pending_decision"]["options"] * 2)
            self.reject(flag, b.meta["lifecycle_status"], "payload", {"private": True})
            self.reject(flag, a.view["public_army_rosters"][1], "attachment_declarations", [])
            self.reject(flag, b.view["public_army_rosters"][0], "dedicated_transport_manifests", [])
            self.reject(flag, a.view["public_army_rosters"][0], "army_id", "wrong")
            self.reject(flag, a.view, "public_secondary_mission_choices", [{"selected": True}])
            self.reject(flag, b.view, "public_secondary_mission_card_states", [{}])
            self.reject(flag, a.meta, "server_contract_version", "49.3.0")
            self.reject(flag, b.meta, "engine_build_id", "other")
            self.reject(flag, b.view, "viewer_player_id", A)
            self.mode(flag)

    def test_changed_revision_hash_or_decision_fails_even_when_replies_agree(self):
        self.prepare()
        for game in self.games.values():
            revision = game.meta["session_revision"] + 1
            with patch.dict(game.meta, session_revision=revision), patch.dict(game.envelope, session_revision=revision):
                self.reject("--verify", game.delta, "to_revision", revision)
            change = dict(projection_state_hash="f" * 64)
            with patch.dict(game.meta, change), patch.dict(game.envelope, change), patch.dict(game.delta, change):
                self.reject("--verify", game.view, "projection_state_hash", change["projection_state_hash"])
            if game.view["viewer_player_id"] == A:
                request = game.view["pending_decision"]
                self.reject("--verify", request["options"][0], "label", "different")
                with patch.dict(game.meta["lifecycle_status"], pending_request_id="different"):
                    self.reject("--verify", request, "request_id", "different")

    def test_empty_history_must_match_each_original_cursor(self):
        self.prepare()
        for game in self.games.values():
            for key, value in (("events", [{}]), ("supplied_cursor", "other"), ("has_more", True),
                               ("resync_required", True), ("from_revision", 0), ("to_revision", 0),
                               ("game_id", "other"), ("visibility_role", "admin"), ("projection_state_hash", "c" * 64)):
                self.reject("--verify", game.delta, key, value)

    def test_invalid_pair_is_rejected_before_reading_either_game(self):
        self.prepare()
        pair = json.loads(self.path.read_bytes())
        del os.environ[check.warlords.VARIABLE]
        for field, value in (("version", "49.3.0"), ("build", "other"), ("session_id", FIRST),
                             ("session_id", "../bad"), ("viewer", A), ("revision", True),
                             ("projection", "bad"), ("cursor", ""), ("decision", None)):
            saved = deepcopy(pair)
            if field == "session_id":
                saved["warlords"]["session_id"] = value
            elif field in ("version", "build"):
                saved[field] = value
            else:
                saved["warlords"]["players"][B][field] = value
            self.path.write_text(json.dumps(saved))
            with self.subTest(field=field), self.assertRaises(SystemExit):
                self.mode("--verify")
            self.http.assert_not_called()

    def test_private_input_errors(self):
        self.reject("--first", os.environ, check.fresh.TOKENS[B], "invalid token")
        self.reject("--first", os.environ, check.standard.VARIABLE, "../invalid")
        for args in (["--first", self.path.name], ["--first", str(self.path.with_name("wrong.json"))],
                     ["--verify", str(self.path), "--prepare", str(self.path)], ["--other", FIRST]):
            with self.assertRaises(SystemExit) as error:
                check.run(args)
            self.assertNotIn(FIRST, str(error.exception))
        self.http.assert_not_called()


if __name__ == "__main__":
    unittest.main()
