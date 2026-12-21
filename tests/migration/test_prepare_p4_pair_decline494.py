"""Synthetic two-target Charge Move decline on 49.4.0. All transport is mocked."""

import importlib.util
import json
import runpy
import sys
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, mock_open, patch

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("pair_decline", here / "prepare_p4_pair_decline494.py")
ch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ch)
base = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_charge_pair494.py")))
single = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_ch494.py")))
A, B, GAME, SESSION = base.A, base.B, base.GAME, base.SESSION
HERO, LORD, CHARGER = base.HERO, base.LORD, base.UNIT


def fixture(viewer, revision):
    p = base.base.fixture(viewer, revision)
    for view in (p.before, p.after):
        view["public_command_point_ledgers"][0]["transactions"].append(dict(event_id="private-" + viewer))
        view["public_victory_point_ledgers"][1]["transactions"].append(dict(request_id="local-" + viewer))
    p.start = revision + len(p.events)
    # Reuse only the shared no-move prefix. A can intervene before Charge ends here.
    events, _ = single.returned.rebind(single.completed(viewer, p.after, p.start), {single.GAME: GAME})
    key, timing = "reaction-" + viewer, "window-" + viewer
    turn = dict(game_id=GAME, phase="charge", battle_round=1, active_player_id=B)
    step = "charge_phase_end_reactions"
    descriptor = dict(trigger_kind="end_phase", phase="charge", source_step=step)
    window = dict(blocks_parent=True, eligible_player_ids=[A],
                  timing_window=dict(turn, descriptor=descriptor, window_id=timing))
    trigger = dict(trigger_window="end_opponent_charge_phase", timing_window_id=timing,
                   reacting_player_id=A, active_player_id=B)
    ctx = dict(turn, timing_window_id=timing, trigger_kind="end_phase", player_id=A, trigger_payload=trigger)
    rule = dict(handler_id="core:heroic-intervention", command_point_cost=1)
    record = dict(definition=rule, disabled=False, record_id="catalog-" + viewer)
    kind = "submit_stratagem_target_proposal"
    proposal = dict(request_id=key, actor_id=A, decision_type=kind, proposal_kind="stratagem_target_binding",
                    context=ctx, catalog_record=record, target_binding=None, effect_selection=None)
    handler = dict(declinable=True, proposal_request=proposal)
    payload = dict(handler, handler_payload=deepcopy(handler), parent=dict(phase="charge", step=step),
                   interrupts_parent=True, reaction_window=window)
    issued = dict(request_id=key, actor_id=A, decision_type=kind, options=deepcopy(p.after["pending_decision"]["options"]),
                  payload=payload)
    asked = dict(issued, schema_version=p.after["pending_decision"]["schema_version"], is_parameterized=True,
                 interaction=dict(submission_kind="parameterized", interaction_kind="entity_selection"))
    opened = dict(request_id=key, reaction_window=deepcopy(window), parent_phase="charge", parent_step=step)
    p.delta = events[:2] + single.returned.events(
        [("reaction_window_opened", opened), ("decision_requested", deepcopy(issued))], p.start + 2)
    for j, event in enumerate(p.delta):
        event["event_id"] = f"event-{viewer}-{j}"
    p.final = dict(deepcopy(p.after), pending_decision=asked, pending_proposal=proposal, projection_state_hash="c" * 64)
    return p


class PairDeclineTests(unittest.TestCase):
    # Same target command, metadata and per-viewer event transport as the path fixture.
    command = base.PairMoveTests.command
    projection = base.PairMoveTests.projection
    read = base.PairMoveTests.read

    def setUp(self):
        self.players = {p: fixture(p, n) for p, n in ((A, 180), (B, 193))}
        self.step = "targets"
        self.enterContext(patch.object(ch, "os", SimpleNamespace(environ={ch.ENV: SESSION})))
        self.commands = self.enterContext(patch.object(ch.ow, "command", side_effect=self.command))
        self.projections = self.enterContext(patch.object(ch.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(ch.core, "request", side_effect=self.read))
        targets = {}
        for viewer in (A, B):
            frame = ch.pair.snapshot(SESSION, viewer, ch.pair.TARGETS)
            summary = ch.pair.public_summary(frame.issued["payload"], frame.points)
            targets[viewer] = dict(frame.row, option="charge-targets:0002", summary=ch.digest(summary))
        saved = dict(session_id=SESSION, version="49.4.0", build=ch.ow.BUILD, baseline=targets)
        self.enterContext(patch.object(ch.pair, "prepare", return_value=saved))

    def ready(self):
        self.saved = json.loads(json.dumps(ch.prepare()))
        self.assertEqual(self.step, "move")
        self.commands.assert_called_once()
        self.assertEqual([c.args[0] for c in self.reads.call_args_list if "/events?" in c.args[1]], [A, B])
        self.step = "final"
        self.reads.reset_mock()
        self.commands.reset_mock()
        self.projections.reset_mock()

    def reject(self, *changes):
        for row, key, value in changes:
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                ch.verify(self.saved)
        self.commands.assert_not_called()

    def test_one_pair_selection_then_two_read_only_histories(self):
        self.ready()
        rows = self.saved["baseline"]
        self.assertEqual([rows[p]["revision"] for p in (A, B)], [184, 197])
        self.assertNotEqual(rows[A]["request"], rows[B]["request"])
        self.assertNotEqual(rows[A]["cp"], rows[B]["cp"])
        self.assertNotIn("private-", json.dumps(self.saved))
        self.assertNotIn("proposal_request", json.dumps(self.saved))
        self.assertLess(len(json.dumps(self.saved)), 8192)
        ch.verify(self.saved)
        self.assertEqual(self.projections.call_args_list, [call(SESSION, A), call(SESSION, B)])
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.commands.assert_not_called()

    def test_cli_uses_exclusive_creation_and_rejects_other_receipt_families(self):
        path = here / ("p4pairdecline494-" + "a" * 32 + ".json")
        other = here / ("p4ch494-" + "b" * 32 + ".json")
        self.enterContext(patch.object(ch.single.core, "LOCAL", here))
        self.enterContext(patch.object(ch.single.os, "environ", {k: "synthetic" for k in ch.single.core.TOKENS.values()}))
        self.enterContext(patch.object(ch, "print", create=True))
        stream = self.enterContext(patch.object(Path, "open", mock_open()))
        with patch.object(sys, "argv", ["helper", "--prepare", str(other)]), self.assertRaises(SystemExit):
            ch.main()
        stream.assert_not_called()
        self.commands.assert_not_called()
        with patch.object(sys, "argv", ["helper", "--prepare", str(path)]):
            ch.main()
        stream.assert_called_once_with("x", encoding="utf-8")
        self.assertEqual(json.loads(stream.return_value.write.call_args.args[0])["session_id"], SESSION)
        self.commands.assert_called_once()

    def test_required_target_stops_preparation_after_the_pair_selection(self):
        p = self.players[A]
        for proposal in (p.after["pending_proposal"], p.after["pending_decision"]["payload"]["proposal_request"],
                         p.events[2]["payload"]["payload"]["proposal_request"]):
            proposal["context"][single.REQUIRED] = [HERO]
        p.events[3]["payload"][single.REQUIRED] = [HERO]
        with self.assertRaises(SystemExit):
            ch.prepare()
        self.commands.assert_called_once()

    def test_mismatched_session_build_or_receipt_blocks_all_reads(self):
        self.ready()
        row = self.saved["baseline"][B]
        self.reject((self.saved, "session_id", "session-p4pairdecline494-" + "a" * 32),
                    (ch.os.environ, ch.ENV, SESSION + "x"), (self.saved, "version", "49.3.0"),
                    (self.saved, "build", "different"), (row, "viewer", A), (row, "revision", True),
                    (row, "summary", "f" * 64), (row, "decision", "bad"))
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_decline_must_be_for_both_committed_targets_with_no_witness(self):
        self.ready()
        events = self.players[B].delta
        record, declined = (e["payload"] for e in events[:2])
        result, issued = record["result"], record["request"]
        self.reject((result, "actor_id", A), (result, "request_id", "stale"), (result, "selected_option_id", "decline"),
                    (result["payload"], "charge_target_unit_instance_ids", [HERO, LORD]),
                    (result["payload"], "witness", None), (result["payload"], "witness", dict(model_paths=[])),
                    (declined, "result_id", "other"), (declined, "transition_batch", dict(displacements=[])),
                    (declined, "persisting_effect", dict(effect_kind="charge_grants_fights_first")),
                    (declined["proposal_validation"], "is_valid", 1), (events[1], "event_type", "charge_move_completed"))
        ctx = issued["payload"]["proposal_request"]["context"]
        for row, key, value in ((ctx["target_selection"], "target_ids", [LORD]), (ctx, single.REQUIRED, [HERO]),
                                (ctx, "reachable_target_unit_instance_ids", [HERO]), (ctx["charge_roll"], "value", 8)):
            with self.subTest(key=key), patch.dict(row, {key: value}), \
                    patch.dict(self.saved["baseline"][B], decision=ch.digest(issued)), self.assertRaises(SystemExit):
                ch.verify(self.saved)

    def test_no_fights_first_or_additional_commands(self):
        self.ready()
        p = self.players[A]
        self.reject((p.delta[1], "sequence_number", 2), (p.delta[3], "event_id", p.delta[0]["event_id"]),
                    (p.delta[2]["payload"], "parent_step", "fight"),
                    (p.delta[2]["payload"]["reaction_window"], "blocks_parent", False))
        for kind in ("decision_recorded", "charge_move_declined", "charge_move_completed", "stratagem_used"):
            extra = dict(event_type=kind, event_id="extra", sequence_number=p.start + len(p.delta) + 1, payload={})
            with self.subTest(kind=kind), patch.object(p, "delta", [*p.delta, extra]), self.assertRaises(SystemExit):
                ch.verify(self.saved)
        self.commands.assert_not_called()

    def test_both_views_retain_positions_wounds_points_and_player_a_reaction(self):
        self.ready()
        p = self.players[A]
        view = p.final
        rows = view["battlefield_view"]["authoritative"]["models_by_id"]
        ask = view["pending_decision"]
        self.reject((rows[base.MODEL]["pose"]["position"], "x_inches", 26.25),
                    (rows[ch.pair.MODELS[HERO]]["pose"], "facing_degrees", 90),
                    (view["model_display_by_id"][ch.pair.MODELS[LORD]], "wounds_remaining", 23),
                    (view["public_command_point_ledgers"][1], "command_points", 1),
                    (view["public_command_point_ledgers"][0], "transactions", []),
                    (view["public_victory_point_ledgers"][1], "victory_points", 1),
                    (view, "public_stratagem_use_records", [{}]), (view, "current_battle_phase", "fight"),
                    (view, "active_player_id", A), (ask, "actor_id", B), (ask, "decision_type", "use_stratagem"),
                    (p.delta[-1]["payload"], "request_id", "stale"))
        for path, key, bad in (
            (("catalog_record", "definition"), "command_point_cost", True),
            (("catalog_record", "definition"), "handler_id", "core:fire-overwatch"),
            (("catalog_record",), "record_id", ""),
            (("context", "trigger_payload"), "reacting_player_id", B),
            (("context",), "active_player_id", A),
            (("context",), "timing_window_id", "another"),
            ((), "target_binding", dict(unit_instance_id=HERO)),
        ):
            other = deepcopy(ask)
            payload = other["payload"]
            row = payload["proposal_request"]
            for part in path:
                row = row[part]
            row[key] = bad
            payload["handler_payload"]["proposal_request"] = deepcopy(payload["proposal_request"])
            with self.subTest(key=key), patch.dict(view, pending_decision=other,
                    pending_proposal=payload["proposal_request"]), patch.dict(p.delta[-1], payload=ch.co.decision(other)), \
                    self.assertRaises(SystemExit):
                ch.verify(self.saved)


if __name__ == "__main__":
    unittest.main()
