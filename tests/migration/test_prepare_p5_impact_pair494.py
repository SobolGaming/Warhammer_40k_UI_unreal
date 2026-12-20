"""Synthetic two-enemy Crushing Impact on Core 49.4.0. All transport is mocked."""

import importlib.util
import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch
from urllib.parse import urlencode

spec = importlib.util.spec_from_file_location("impact_pair", Path(__file__).with_name("prepare_p5_impact_pair494.py"))
ch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ch)
base = SimpleNamespace(**runpy.run_path(str(ch.root / "tests/migration/test_prepare_p4_charge_pair494.py")))
A, B, GAME, SESSION = base.A, base.B, base.GAME, base.SESSION
HERO, LORD, UNIT, MODEL = base.HERO, base.LORD, base.UNIT, base.MODEL


def request(issued):
    ui = dict(schema_version="interaction-descriptor-v2-variants", interaction_kind="opportunity_window",
              submission_kind="finite", proposal_kind=None, selected_entity_ids=[], required_inputs=["selected_option"],
              constraints=dict(candidate_option_ids=[o["option_id"] for o in issued["options"]]))
    return dict(deepcopy(issued), schema_version=base.base.SCHEMA, is_parameterized=False, interaction=ui)


def fight(viewer):
    asked = base.impact.fight(viewer)
    context = asked["payload"]
    context.update(game_id=GAME, available_target_unit_instance_ids=[HERO, LORD])
    use, decline = asked["options"]
    decline["payload"].update(game_id=GAME, generic_rule_effect_records=[])
    uses, selected = [], []
    for target in (HERO, LORD):
        key = f"choose-{viewer}-{len(uses)}"
        selection = dict(option_id=key, target_unit_instance_id=target)
        selected.append(selection)
        effect = dict(source_unit_instance_id=UNIT, selected_target_unit_instance_id=target,
                      target_unit_instance_ids=[target], immediate_effect_kind="force_battle_shock_test")
        value = dict(deepcopy(use["payload"]), game_id=GAME, selected_catalog_target_effect=deepcopy(selection),
                     generic_rule_effect_records=[effect])
        uses.append(dict(option_id=key, label="Select " + target, payload=value))
    context["available_catalog_selected_target_options"] = selected
    asked["options"] = [uses[1], decline, uses[0]]
    return asked


def fixture(viewer, revision):
    p = base.fixture(viewer, revision)
    for option, enemy in zip(p.asked["options"][:2], (HERO, LORD), strict=True):
        option["option_id"] = f"use-stratagem:crushing-impact:target:{UNIT}:effect:enemy:{enemy}:model:{MODEL}"
        catalog = option["payload"]["catalog_record"]
        catalog.update(record_id="impact-catalog-" + viewer, detachment_id=None)
        spec = dict(target_kind="friendly_unit", enumerable=True, target_policy_id="crushing_impact_unit")
        catalog["definition"].update(target_spec=spec, effect_payload=None)
        catalog["definition"]["timing"]["timing_window_id"] = None
    if viewer == A:
        p.asked["options"].reverse()
    p.final["pending_decision"] = request(p.asked)
    p.offer_revision = p.start + len(p.delta)
    p.events = base.impact.history(viewer).events
    for i, event in enumerate(p.events, 1):
        event["sequence_number"] = p.offer_revision + i
        row = event["payload"]
        if "game_id" in row:
            row["game_id"] = GAME
        if "timing_window" in row:
            row["timing_window"]["game_id"] = GAME
    p.record = p.events[0]["payload"]
    p.record.update(record_id="record-impact-" + viewer, request=deepcopy(p.asked))
    p.ability = p.events[8]["payload"] = fight(viewer)
    p.fight = dict(deepcopy(p.final), current_battle_phase="fight", pending_decision=request(p.ability),
                   projection_state_hash="d" * 64)
    return p


class ImpactPairTests(unittest.TestCase):
    def setUp(self):
        self.players = {v: fixture(v, n) for v, n in ((A, 180), (B, 193))}
        self.step = "move"
        self.printed = self.enterContext(patch.object(ch, "print", create=True))
        self.enterContext(patch.object(ch, "os", SimpleNamespace(environ={ch.ENV: SESSION})))
        self.commands = self.enterContext(patch.object(ch.ow, "command", side_effect=self.command))
        self.projections = self.enterContext(patch.object(ch.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(ch.core, "request", side_effect=self.read))
        self.prior = {}
        for viewer in (A, B):
            frame = ch.pair.snapshot(SESSION, viewer, ch.pair.MOVE)
            summary = ch.pair.public_summary(frame.view["pending_proposal"]["context"], frame.points)
            self.prior[viewer] = dict(frame.row, summary=ch.digest(summary))
        saved = dict(session_id=SESSION, version="49.4.0", build=ch.ow.BUILD, baseline=self.prior)
        self.enterContext(patch.object(ch.move, "prepare", return_value=saved))
        self.reads.reset_mock()
        self.projections.reset_mock()

    def command(self, session, viewer, revision, submission, key, *, prefix):
        b = self.players[B]
        self.assertEqual(self.step, "move")
        self.assertEqual((session, viewer, revision, key, prefix),
                         (SESSION, B, b.start, b.issued["request_id"], "p5impactpair494-"))
        self.assertEqual(submission, dict(submission_kind="parameterized_payload", payload=b.body))
        self.step = "impact"

    def projection(self, session, viewer):
        self.assertEqual(session, SESSION)
        p = self.players[viewer]
        if self.step == "move":
            return p.start, p.after
        if self.step == "impact":
            return p.offer_revision, p.final
        return p.offer_revision + len(p.events), p.fight

    def read(self, viewer, path):
        n, view = self.projection(SESSION, viewer)
        p = self.players[viewer]
        req = view["pending_decision"]
        if path == f"/sessions/{SESSION}":
            status = dict(stage=view["stage"], status_kind="waiting_for_decision", actor_id=req["actor_id"],
                          decision_type=req["decision_type"], pending_request_id=req["request_id"])
            return dict(schema_version="session-metadata-v47-contract", session_id=SESSION, game_id=GAME,
                        server_contract_version="49.4.0", engine_build_id=ch.ow.BUILD, session_state="active",
                        visibility=dict(role="player", player_id=viewer), lifecycle_status=status, session_revision=n,
                        event_cursor=f"{viewer}-{n}", projection_state_hash=view["projection_state_hash"])
        self.assertIn(self.step, ("impact", "fight"))
        start, events = (p.start, p.delta) if self.step == "impact" else (p.offer_revision, p.events)
        cursor = f"{viewer}-{start}"
        self.assertEqual(path, f"/sessions/{SESSION}/events?" + urlencode(dict(cursor=cursor, limit=500)))
        return dict(schema_version="event-delta-v6-viewer-identities", visibility_role="player",
                    session_id=SESSION, game_id=GAME, supplied_cursor=cursor, from_revision=start, to_revision=n,
                    events=events, has_more=False, resync_required=False,
                    projection_state_hash=view["projection_state_hash"])

    def ready(self):
        saved = json.loads(json.dumps(ch.prepare()))
        self.commands.assert_called_once()
        self.assertEqual(self.projections.call_args_list, [call(SESSION, B), call(SESSION, A), call(SESSION, B)])
        self.assertEqual([c.args[0] for c in self.reads.call_args_list if "/events?" in c.args[1]], [A, B])
        self.assertEqual(self.step, "impact")
        self.commands.reset_mock()
        self.reads.reset_mock()
        self.projections.reset_mock()
        self.step = "fight"
        return saved

    def reject(self, saved, *changes):
        self.printed.reset_mock()
        for row, key, value in changes:
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                ch.verify(saved)
        self.printed.assert_not_called()
        self.commands.assert_not_called()

    def test_one_move_then_both_player_histories_with_no_fight_command(self):
        saved = self.ready()
        self.assertLess(len(json.dumps(saved)), 8192)
        self.assertNotIn("private-", json.dumps(saved))
        for viewer, p in self.players.items():
            row = saved["baseline"][viewer]
            self.assertEqual((row["revision"], row["cursor"], row["request"], row["decision"]),
                             (p.offer_revision, f"{viewer}-{p.offer_revision}", p.asked["request_id"],
                              ch.digest(p.asked)))
            self.assertEqual(row["models"], ch.digest(p.rows))
            self.assertNotEqual(row["models"], self.prior[viewer]["models"])
        ch.verify(saved)
        self.assertEqual(self.projections.call_args_list, [call(SESSION, A), call(SESSION, B)])
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.commands.assert_not_called()
        output = "\n".join(c.args[0] for c in self.printed.call_args_list)
        for word in ("Charge roll 9", "Khârn", "Lord of Skulls", "2 CP and 0 VP", "1 CP", "Decline once",
                     "PASS - both histories confirm", "Terror of Khorne", "unanswered"):
            self.assertIn(word, output)
        for word in (SESSION, GAME, UNIT, MODEL, "private-", "request-", "result-", "record-impact-"):
            self.assertNotIn(word, output)

    def test_stale_move_never_submitted_and_interruption_never_retried(self):
        for key, value in (("revision", 100), ("decision", "a" * 64), ("models", "b" * 64), ("cursor", "other")):
            with self.subTest(key=key), patch.dict(self.prior[B], {key: value}), self.assertRaises(SystemExit):
                ch.prepare()
        self.commands.assert_not_called()
        self.commands.side_effect = OSError("interrupted")
        with self.assertRaises(OSError):
            ch.prepare()
        self.commands.assert_called_once()

    def test_move_completion_checked_before_capturing_window(self):
        self.players[A].done["endpoint_witness"]["engaged_target_unit_instance_ids"] = [LORD]
        with self.assertRaises(SystemExit):
            ch.prepare()
        self.commands.assert_called_once()
        self.printed.assert_not_called()

    def test_two_same_label_choices_bind_one_source_and_distinct_targets_and_free_decline(self):
        p = self.players[B]
        hero, lord, skip = p.asked["options"]
        first = hero["payload"]
        rule = first["catalog_record"]["definition"]
        for row, key, value in ((hero, "option_id", lord["option_id"]), (lord, "label", "wrong"),
                                (first["effect_selection"], "enemy_target_unit_instance_id", LORD),
                                (first["effect_selection"], "model_instance_id", ch.pair.MODELS[LORD]),
                                (first["target_binding"], "target_player_id", A),
                                (rule, "command_point_cost", True), (rule, "command_point_cost", 2),
                                (rule["target_spec"], "target_policy_id", "other"),
                                (first["context"], "timing_window_id", "stale"),
                                (skip["payload"], "command_point_cost", 1)):
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                ch.offer(p.asked, GAME)
        p.final["pending_decision"]["interaction"]["constraints"]["candidate_option_ids"].reverse()
        with self.assertRaises(SystemExit):
            ch.prepare()
        self.commands.assert_called_once()

    def test_impact_ids_must_match_payload_even_if_both_copies_and_candidate_list_agree(self):
        p = self.players[A]
        skip, lord, hero = p.asked["options"]
        # Both legal enemies remain available, but exchanging the IDs would
        # attribute each identical label to the wrong enemy.
        hero["option_id"], lord["option_id"] = lord["option_id"], hero["option_id"]
        p.final["pending_decision"] = request(p.asked)
        with self.assertRaisesRegex(SystemExit, "Impact option ID"):
            ch.prepare()
        self.commands.assert_called_once()
        self.printed.assert_not_called()

    def test_each_structured_impact_id_checks_source_and_physical_model(self):
        issued = self.players[B].asked
        for option in issued["options"][:2]:
            key = option["option_id"]
            for malformed in (key.replace("target:" + UNIT, "target:" + HERO),
                              key.replace("model:" + MODEL, "model:" + ch.pair.MODELS[LORD]), key + "-suffix"):
                with patch.dict(option, option_id=malformed), self.assertRaisesRegex(SystemExit, "Impact option ID"):
                    ch.offer(issued, GAME)

    def test_wrong_receipt_or_session_blocks_all_reads(self):
        saved = self.ready()
        self.reject(saved, (saved, "build", "bad"), (saved, "version", "49.3.0"),
                    (saved, "session_id", "session-p5impactpair494-" + "f" * 32),
                    (saved["baseline"][B], "viewer", A), (saved["baseline"][B], "revision", True),
                    (saved["baseline"][A], "health", "invalid"), (ch.os.environ, ch.ENV, "wrong"))
        self.reads.assert_not_called()
        self.projections.assert_not_called()

    def test_decline_must_match_that_viewers_issued_request_and_window(self):
        saved = self.ready()
        a, b = self.players[A], self.players[B]
        result, declined = a.record["result"], a.events[1]["payload"]
        self.reject(saved, (a.record, "request", b.record["request"]), (result, "result_id", ""),
                    (result, "selected_option_id", a.asked["options"][1]["option_id"]), (result, "payload", {}),
                    (result, "actor_id", A), (declined, "timing_window_id", "stale"), (declined, "result_id", "stale"),
                    (declined, "battle_round", True), (saved["baseline"][B], "decision", "f" * 64))
        # Even a matching digest cannot authorize a malformed original offer.
        issued = b.record["request"]
        issued["options"][0]["payload"]["effect_selection"]["enemy_target_unit_instance_id"] = LORD
        saved["baseline"][B]["decision"] = ch.digest(issued)
        with self.assertRaisesRegex(SystemExit, "Impact option ID"):
            ch.verify(saved)

    def test_no_spend_damage_or_board_change_in_either_view(self):
        saved = self.ready()
        for p in self.players.values():
            view = p.fight
            board = view["battlefield_view"]["authoritative"]
            self.reject(saved, (view["public_command_point_ledgers"][1], "command_points", 1),
                        (view["public_command_point_ledgers"][0], "transactions", []),
                        (view["public_victory_point_ledgers"][0], "victory_points", 1),
                        (view, "public_stratagem_use_records", [{}]),
                        (view["model_display_by_id"][ch.pair.MODELS[HERO]], "wounds_remaining", 4),
                        (board["models_by_id"][MODEL]["pose"]["position"], "x_inches", 29.5),
                        (board, "objectives_by_id", {}))

    def test_exact_history_and_charge_to_fight_transition(self):
        saved = self.ready()
        p = self.players[B]
        done, control, start, end, advance, opened = [e["payload"] for e in p.events[2:8]]
        self.reject(saved, (p.events[1], "event_id", p.events[0]["event_id"]), (p.events[2], "sequence_number", 55),
                    (p.events[5], "event_type", "command_points_spent"), (done, "skipped_unit_ids", [UNIT]),
                    (control, "game_id", "other"), (end["timing_window"], "window_id", "stale"),
                    (advance, "active_player_id", A), (advance, "next_phase", "charge"),
                    (opened["timing_window"], "window_id", start["timing_window"]["window_id"]))
        p.events.append(dict(event_type="decision_recorded", payload={}, sequence_number=1 + p.offer_revision + 10))
        with self.assertRaises(SystemExit):
            ch.verify(saved)
        self.commands.assert_not_called()

    def test_fight_context_option_target_effect_and_decline_must_agree(self):
        saved = self.ready()
        p = self.players[A]
        req, asked = p.fight["pending_decision"], p.ability
        self.reject(saved, (p.fight, "current_battle_phase", "charge"), (req, "request_id", "wrong"),
                    (p.events[-1]["payload"], "request_id", "other"))
        req.update(asked)
        lord, skip, hero = req["options"]
        ctx = req["payload"]
        self.reject(saved, (ctx, "ability_name", "different"), (ctx, "source_unit_instance_id", LORD),
                    (ctx, "optional", 1), (ctx, "available_target_unit_instance_ids", [LORD, LORD]),
                    (ctx["available_catalog_selected_target_options"][0], "option_id", lord["option_id"]),
                    (hero, "label", lord["label"]), (skip["payload"], "use_ability", True),
                    (lord["payload"]["selected_catalog_target_effect"], "target_unit_instance_id", HERO),
                    (hero["payload"]["generic_rule_effect_records"][0], "target_unit_instance_ids", [LORD]),
                    (req["interaction"], "submission_kind", "parameterized"))


if __name__ == "__main__":
    unittest.main()
