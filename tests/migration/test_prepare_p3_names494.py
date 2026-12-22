"""Synthetic inspection of the paid Charge fixture. All transport and receipt I/O are mocked."""

import http.client
import importlib.util
import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("names494", here / "prepare_p3_names494.py")
names = importlib.util.module_from_spec(spec)
spec.loader.exec_module(names)
base = SimpleNamespace(**runpy.run_path(str(names.root / "tests/migration/test_prepare_p5_heroic_single494.py")))
A, B, HERO, LORD, ENEMY = base.A, base.B, base.HERO, base.LORD, base.ENEMY
core, single = names.charge.hi.core, names.charge.hi.single


def add_cards(view):
    units = view["unit_display_by_id"] = {}
    for unit, owner in ((HERO, A), (LORD, A), (ENEMY, B)):
        model = base.hi.pair.MODELS[unit]
        member = view["model_display_by_id"][model]
        member["redaction"] = dict(hidden=False, reason=None)
        member["model_display_name"] = "Different model label"
        units[unit] = dict(unit_instance_id=unit, owner_player_id=owner, visible_status="visible",
                           model_instance_ids=[model], datasheet_id=member["datasheet_id"],
                           redaction=dict(hidden=False, reason=None),
                           unit_display_name="Khârn The Betrayer" if unit == HERO else "Khorne Lord of Skulls")


class PlacedNamesTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch.object(http.client, "HTTPConnection", side_effect=AssertionError("unexpected HTTP")))
        # Use the original synthetic setup unchanged. Stop before the test fixture's declaration step.
        setup = base.InterruptedChargeTests()
        self.addCleanup(setup.doCleanups)
        setup.setUp()
        self.saved = json.loads(json.dumps(base.ch.prepare()))
        self.players = setup.players
        for player in self.players.values():
            add_cards(player.final)
        self.enterContext(patch.object(names.paid, "os", SimpleNamespace(environ={names.charge.ENV: base.SESSION})))
        self.projections = self.enterContext(patch.object(core, "projection", side_effect=setup.projection))
        self.reads = self.enterContext(patch.object(core, "request", side_effect=setup.read))
        self.commands = self.enterContext(patch.object(names.charge.ow, "command", side_effect=AssertionError))
        self.enterContext(patch.object(single.core, "LOCAL", here))
        self.enterContext(patch.object(single.os, "environ", {single.core.TOKENS[p]: "synthetic" for p in (A, B)}))
        self.printed = self.enterContext(patch.object(names, "print", create=True))

    def tearDown(self):
        self.commands.assert_not_called()

    def reject(self, *changes):
        for row, key, value in changes:
            with self.subTest(field=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                names.verify(self.saved)
        self.printed.assert_not_called()

    def test_cli_reads_two_player_views_and_original_receipt_without_changing_them(self):
        original = deepcopy(self.players)
        path = here / ("p5herosingle494-" + "c" * 32 + ".json")
        blob = json.dumps(self.saved).encode()
        self.enterContext(patch.object(Path, "is_file", return_value=True))
        self.enterContext(patch.object(Path, "stat", return_value=SimpleNamespace(st_size=len(blob))))
        receipt = self.enterContext(patch.object(Path, "read_bytes", return_value=blob))
        names.main(["--verify", str(path)])
        receipt.assert_called_once_with()
        self.assertEqual(self.projections.call_args_list, [call(base.SESSION, A), call(base.SESSION, B)])
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.assertEqual(self.players, original)
        self.printed.assert_called_once()
        message = self.printed.call_args.args[0]
        for text in ("PASS", "Khârn The Betrayer", "Khorne Lord of Skulls", "unanswered"):
            self.assertIn(text, message)
        for secret in (base.GAME, HERO, LORD, ENEMY, "private-", "synthetic", path.name,
                       *self.saved["payments"].values()):
            self.assertNotIn(secret, message)

    def test_wrong_cli_or_receipt_route_never_opens_a_file(self):
        receipt = self.enterContext(patch.object(Path, "open"))
        path = here / ("p5herosingle494-" + "a" * 32 + ".json")
        for mode, file in (("--prepare", path), ("--verify", path.name), ("--verify", path.parent.parent / path.name),
                           ("--verify", here / path.name.replace("herosingle", "heroicpaid"))):
            with self.subTest(mode=mode), self.assertRaises(SystemExit) as failure:
                names.main([mode, str(file)])
            self.assertNotIn(path.name, str(failure.exception))
        receipt.assert_not_called()
        self.projections.assert_not_called()

    def test_validate_both_receipts_before_reading(self):
        self.reject((self.saved, "version", "49.3.0"), (self.saved, "build", "wrong"),
                    (names.paid.os.environ, names.charge.ENV, "stale"), (self.saved["baseline"][B], "viewer", A),
                    (self.saved, "payments", None), (self.saved, "payments", {A: "0" * 64}),
                    (self.saved["payments"], B, "invalid"), (self.saved, "extra", "field"))
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_original_digest_binds_even_a_valid_replacement_event_id(self):
        payments = self.saved["payments"]
        self.assertNotEqual(payments[A], payments[B])
        self.reject((payments, B, payments[A]), (self.players[A].delta[3], "event_id", "replacement"))

    def test_charge_submission_is_rejected_even_with_its_valid_next_request(self):
        for viewer, player in self.players.items():
            base.declaration(viewer, player, (4, 5))
        with self.assertRaises(SystemExit):
            names.verify(self.saved)

    def test_original_decision_turn_and_waiting_viewer_are_still_required(self):
        view = self.players[B].final
        pending = view["pending_decision"]
        self.reject((view, "active_player_id", A), (view, "viewer_player_id", A),
                    (pending, "actor_id", B), (pending, "request_id", "replacement"),
                    (pending["interaction"]["constraints"], "candidate_option_ids", [LORD]),
                    (pending["options"][0], "option_id", LORD))

    def test_unchanged_history_also_requires_the_original_board_and_ledgers(self):
        view = self.players[A].final
        model = names.pair.MODELS[HERO]
        placed = view["battlefield_view"]["authoritative"]["models_by_id"][model]
        self.reject((placed, "rules_unit_instance_id", LORD), (placed, "owner_player_id", B),
                    (placed["pose"]["position"], "x_inches", 22),
                    (view["model_display_by_id"][model], "wounds_remaining", 4),
                    (view["public_command_point_ledgers"][0], "command_points", 2),
                    (view["public_victory_point_ledgers"][1], "victory_points", 1))

    def test_each_name_is_required_even_when_the_issued_label_is_correct(self):
        for viewer in (A, B):
            units = self.players[viewer].final["unit_display_by_id"]
            self.reject((units[HERO], "unit_display_name", "Kharn The Betrayer"),
                        (units[HERO], "unit_display_name", "Khârn the Betrayer - EPIC HERO"),
                        (units[LORD], "unit_display_name", None), (units[ENEMY], "unit_display_name", "Wrong"))

    def test_identical_lord_names_cannot_substitute_for_owner_or_model_identity(self):
        units = self.players[B].final["unit_display_by_id"]
        self.reject((units[LORD], "owner_player_id", B), (units[ENEMY], "owner_player_id", A),
                    (units[LORD], "unit_instance_id", ENEMY),
                    (units[ENEMY], "model_instance_ids", units[LORD]["model_instance_ids"]),
                    (units[ENEMY], "datasheet_id", units[HERO]["datasheet_id"]), (units, "duplicate", units[LORD]))

    def test_cards_must_be_public_in_both_views(self):
        for viewer in (A, B):
            view = self.players[viewer].final
            for card in (view["unit_display_by_id"][HERO], view["model_display_by_id"][names.pair.MODELS[LORD]]):
                self.reject((card, "visible_status", "hidden"), (card["redaction"], "hidden", True),
                            (card["redaction"], "reason", "not_visible_to_viewer"))


if __name__ == "__main__":
    unittest.main()
