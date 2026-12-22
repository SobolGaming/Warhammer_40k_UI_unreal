"""Offline setup and spectator-only verification. All identities and responses are synthetic."""

import http.client
import io
import json
import os
import runpy
import secrets
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p7_missions494.py"))))
sim = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p7_watch494.py"))))
core, WATCH = check.core, check.WATCH


class Game(sim.SyntheticGame):
    def projection(self, viewer):
        envelope = super().projection(viewer)
        view = envelope["projection"]
        view.update(current_setup_step=sim.SELECT if self.anchor(viewer) < 3 else "declare_battle_formations",
                    battle_round=0, active_player_id=None, current_battle_phase=None)
        if viewer == WATCH:
            for card in view["public_secondary_mission_card_states"]:
                card.update(battle_round=1, discarded_result_id=None, scored_transaction_id=None, source_result_id=None)
        return envelope


class Missions(unittest.TestCase):
    def setUp(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.receipt = root / ("p7missions494-" + "a" * 32 + ".json")
        self.env = {core.TOKENS[role]: "synthetic-" + role for role in (*check.SETUP_ROLES, WATCH)}
        self.games = {}
        self.entropy = []
        self.calls = []
        self.change = None
        self.enterContext(patch.object(core, "LOCAL", root))
        self.enterContext(patch.object(os, "environ", self.env))
        self.enterContext(patch.object(http.client, "HTTPConnection", side_effect=AssertionError("unexpected HTTP")))
        self.enterContext(patch.object(core, "request", side_effect=self.request))
        self.enterContext(patch.object(secrets, "token_hex", side_effect=self.synthetic_hex))

    def synthetic_hex(self, size):
        self.entropy.append(size)
        return str(len(self.entropy)).zfill(size * 2)

    def request(self, viewer, path, body=None, expected=200):
        self.calls.append((viewer, path, body is not None))
        if path == "/sessions":
            self.assertEqual((viewer, expected), (core.ADMIN, 201))
            config = body["config"]
            self.assertEqual(config["private_rng_seed"], str(len(self.entropy)).zfill(64))
            game = Game(config)
            self.assertEqual(game.order, (core.A, core.B))
            self.assertNotIn(game.session, self.games)
            self.games[game.session] = game
            return game.metadata(core.ADMIN)
        session, _, route = path.removeprefix("/sessions/").partition("/")
        game = self.games[session]
        if route == "commands":
            self.assertNotEqual(viewer, WATCH)
            # The setup audit asserts the issued actor, revision, request and option for each command.
            data = sim.Audit().command(game, viewer, body)
        else:
            self.assertIsNone(body)
            self.assertIn(viewer, sim.READERS)
            self.assertIn(route, ("", "projection"))
            data = game.projection(viewer) if route else game.metadata(viewer)
        if self.change:
            self.change(viewer, game.step, route, data)
        return data

    def cli(self, mode, path=None):
        output = io.StringIO()
        with patch.object(sys, "argv", ["missions", mode, str(path or self.receipt)]), redirect_stdout(output):
            check.main()
        return output.getvalue()

    def prepared(self):
        self.assertTrue(self.cli("--prepare").startswith("PASS"))
        for role in check.SETUP_ROLES:
            del self.env[core.TOKENS[role]]
        self.calls.clear()
        return json.loads(self.receipt.read_bytes())

    def test_prepare_stops_at_both_boundaries_and_verify_is_repeatable(self):
        saved = self.prepared()
        self.assertEqual(self.entropy.count(32), 2)
        self.assertEqual(len(self.games), 2)
        self.assertEqual(self.games[saved["hidden_session_id"]].step, 3)
        self.assertEqual(self.games[saved["session_id"]].step, 4)
        before = self.receipt.read_bytes()
        self.assertLessEqual(len(before), 4096)
        expected = [(WATCH, "/sessions/" + saved[key] + suffix, False)
                    for key in ("hidden_session_id", "session_id") for suffix in ("/projection", "", "/projection")]
        for _ in range(2):
            output = self.cli("--verify")
            self.assertEqual(self.calls, expected)
            self.calls.clear()
            self.assertEqual(self.receipt.read_bytes(), before)
            self.assertEqual(output, "PASS - hidden delayed revision 1, released delayed revision 2\n")
        for private in ("synthetic-", "opaque-", "issued-", sim.FIXED, "assassination", "private_rng_seed"):
            self.assertNotIn(private, before.decode())
        for session in self.games:
            self.assertNotIn(session, output)

    def test_setup_stops_on_premature_release_or_ambiguous_option(self):
        for step, viewer in ((1, core.A), (3, WATCH)):
            def change(actor, position, route, row):
                if (actor, position, route) != (viewer, step, "projection"):
                    return
                if viewer == WATCH:
                    row["projection"]["public_secondary_mission_choices"][0].update(mode="fixed")
                else:
                    row["projection"]["pending_decision"]["options"].append(dict(option_id=sim.FIXED))

            self.change = change
            self.games.clear()
            with self.subTest(step=step), self.assertRaises(SystemExit):
                check.prepare()
            game, = self.games.values()
            self.assertEqual(game.step, step)

    def test_uncertain_command_is_not_retried_or_logged(self):
        def timeout(actor, step, route, row):
            if route == "commands":
                raise TimeoutError("private-response")

        self.change = timeout
        for _ in range(2):
            with self.assertRaises(SystemExit) as caught:
                self.cli("--prepare")
            self.assertNotIn("private-response", str(caught.exception))
            self.assertEqual(self.receipt.read_bytes(), b"")
            self.assertEqual(len(self.games), 1)
            self.assertEqual(sum(post for _, _, post in self.calls), 2)

    def test_invalid_roles_paths_and_arguments_never_contact_core(self):
        for invalid in ("", "x y", "x" * 257, self.env[core.TOKENS[core.A]]):
            with patch.dict(self.env, {core.TOKENS[WATCH]: invalid}), self.assertRaises(SystemExit):
                self.cli("--prepare")
        for path in (self.receipt.name, self.receipt.with_name("other.json"),
                     self.receipt.parent.parent / self.receipt.name):
            with self.assertRaises(SystemExit):
                self.cli("--prepare", path)
        with self.assertRaises(SystemExit) as caught:
            self.cli("--private-argument")
        self.assertNotIn("private-argument", str(caught.exception))
        self.assertEqual(self.calls, [])
        self.prepared()
        for role in check.SETUP_ROLES:
            with patch.dict(self.env, {core.TOKENS[role]: "synthetic"}), self.assertRaises(SystemExit):
                self.cli("--verify")
        self.assertEqual(self.calls, [])

    def test_invalid_receipts_are_rejected_before_reads(self):
        saved = self.prepared()
        cases = [dict(saved, version="49.3.0"), dict(saved, build="wrong"), dict(saved, session_id="../other"),
                 dict(saved, hidden_session_id=saved["session_id"]), dict(saved, other=None),
                 dict(saved, baseline={core.A: saved["baseline"][WATCH]}),
                 dict(saved, hidden_baseline={WATCH: dict(revision=True, digest="d" * 64)})]
        valid = json.dumps(saved)
        duplicate = '{"version":"49.3.0",' + valid[1:]
        for value in [*(json.dumps(case) for case in cases), valid + " " * 4097, duplicate, "{"]:
            self.receipt.write_text(value, encoding="utf-8")
            with self.assertRaises(SystemExit):
                self.cli("--verify")
        self.assertEqual(self.calls, [])

    def test_unstable_projection_must_fail_before_a_reserve_command(self):
        count = 0

        def changed(actor, step, route, row):
            nonlocal count
            if actor == WATCH and step == 3 and route == "projection":
                count += 1
                if count == 4:
                    row["projection"]["player_ids"].reverse()

        self.change = changed
        with self.assertRaises(SystemExit):
            self.cli("--prepare")
        self.assertEqual(count, 4)
        self.assertEqual([game.step for game in self.games.values()], [3, 3])

    def test_mixed_identity_or_checkpoint_and_disclosures_are_rejected(self):
        self.prepared()
        for step, route, corrupt in (
            (3, "", lambda row: row["visibility"].update(may_submit_decision=True)),
            (3, "", lambda row: row.update(engine_build_id="wrong")),
            (3, "projection", lambda row: row.update(event_cursor="other")),
            (3, "projection", lambda row: row.update(session_revision=True)),
            (3, "projection", lambda row: row["projection"].update(viewer_player_id=core.A)),
            (3, "projection", lambda row: row["projection"].update(public_secondary_mission_card_states=[{}])),
            (4, "", lambda row: row.update(projection_state_hash="a" * 64)),
            (4, "projection", lambda row: row["projection"]["public_secondary_mission_card_states"][0].update(
                source_result_id="issued-private")),
            (4, "projection", lambda row: row["projection"].update(current_setup_step=sim.SELECT)),
            (4, "projection", lambda row: row["projection"]["public_secondary_mission_choices"][0].update(hidden=True)),
            (4, "projection", lambda row: row["projection"].update(unexpected="changed without changing hash")),
        ):
            def change(actor, position, target, row):
                if (position, target) == (step, route):
                    corrupt(row)

            self.change = change
            with self.subTest(step=step, route=route), self.assertRaises(SystemExit):
                self.cli("--verify")
        self.assertTrue(all(viewer == WATCH and not post for viewer, _, post in self.calls))


if __name__ == "__main__":
    unittest.main()
