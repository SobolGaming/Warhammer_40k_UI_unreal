"""Synthetic 49.4 round-two Blessings histories. No live sessions or credentials."""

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
spec = importlib.util.spec_from_file_location("blessings494", here / "prepare_p5_blessings494.py")
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)
base = SimpleNamespace(**runpy.run_path(str(check.root / "tests/migration/test_prepare_p5_heroic494.py")))
A, B, GAME, SESSION = base.A, base.B, base.GAME, base.SESSION
HERO, LORD, CHARGER = base.HERO, base.LORD, base.CHARGER
HOOK = "warhammer_40000_11th:world_eaters:army_rule:blessings_of_khorne"
RULE = "phase17f:phase17e:world-eaters:army-rule"
NONE = "world_eaters:blessings:none"
NEXT = "select_faction_rule_battle_round_option"
PREFIX = "p5blessingssecond494-"


def offer(viewer, actor, faces):
    effect = "world_eaters_blessings_of_khorne"
    spec = dict(actor_id=actor, roll_type=effect, reason="Blessings of Khorne roll",
                expression=dict(quantity=9, sides=6, modifier=0), reroll_forbidden_rule_ids=[])
    roll = dict(roll_id=f"roll-{actor}-{viewer}", values=list(faces), total=sum(faces), source="rng", spec=spec)
    state = dict(original_result=roll, current_values=list(faces), current_total=sum(faces),
                 rerolls=[], result_override=None)
    common = dict(battle_round=2, hook_id=HOOK, source_rule_id=RULE, faction_id="world-eaters", effect_kind=effect,
                  bloodshed_points_spent=0, dice_values=list(faces),
                  rules_update_sources=["warhammer_40000_11th:world_eaters:faction_pack:rules_updates:unbridled_bloodlust"])
    data = dict(common, game_id=GAME, phase="command", base_dice_count=8, roll_state=state,
                target_unit_instance_ids=[HERO, LORD] if actor == A else [CHARGER],
                idol_source_model_ids=[check.pair.MODELS[LORD if actor == A else CHARGER]])
    payload = dict(common, player_id=actor, submission_kind="select_world_eaters_blessings")
    empty = dict(deepcopy(payload), selected_blessing_ids=[], selected_blessing_labels=[], consumed_dice_by_blessing_id={})
    other = dict(deepcopy(payload), selected_blessing_ids=["unbridled_bloodlust"],
                 selected_blessing_labels=["Unbridled Bloodlust"], consumed_dice_by_blessing_id={"unbridled_bloodlust": [0, 1]})
    options = [dict(option_id=NONE, label="No Blessing", payload=empty),
               dict(option_id="world_eaters:blessings:unbridled_bloodlust", label="Unbridled Bloodlust", payload=other)]
    variant = dict(variant_id="finite_option", interaction_kind="opportunity_window", required_inputs=["selected_option"],
                   proposal_schema_ref=None, display_label="Resolve Opportunity")
    limits = dict(candidate_option_ids=[o["option_id"] for o in options], submission_schema_ref="finite-submission.schema.json",
                  proposal_schema_ref=None, minimum_selections=1, maximum_selections=1)
    ui = dict(schema_version="interaction-descriptor-v2-variants", submission_kind="finite", proposal_kind=None,
              selected_entity_ids=[], interaction_kind="opportunity_window", required_inputs=["selected_option"],
              submission_variants=[variant], constraints=limits)
    return dict(request_id=f"asked-{actor}-{viewer}", actor_id=actor, decision_type=NEXT, payload=data, options=options,
                interaction=ui, is_parameterized=False, schema_version="decision-request-view-v6-viewer-identities")


def choose_none(viewer, player, faces):
    """Simulate the one Unreal choice, keeping viewer-specific request, roll and result IDs."""
    player.start += len(player.delta)
    first = player.final["pending_decision"]
    choice = first["options"][0]["payload"]
    result = dict(request_id=first["request_id"], result_id="result-" + viewer, actor_id=A, decision_type=NEXT,
                  selected_option_id=NONE, payload=choice)
    record = dict(record_id="record-" + viewer, request=check.co.decision(first), result=result)
    detail = dict(choice, phase="command", request_id=first["request_id"], result_id=result["result_id"],
                  selected_option_id=NONE)
    del detail["submission_kind"]
    effect = dict(effect_id=HOOK + ":player-a:round-02:active-blessings", source_rule_id=RULE, owner_player_id=A,
                  target_unit_instance_ids=[HERO, LORD], started_battle_round=2, started_phase="command",
                  expiration=dict(expiration_kind="end_battle_round", battle_round=2, phase=None, player_id=None),
                  effect_payload=detail)
    selected = dict(game_id=GAME, battle_round=2, phase="command", player_id=A, selected_blessing_ids=[],
                    hook_id=HOOK, source_rule_id=RULE, bloodshed_points_spent=0, persisting_effect=effect)
    second = offer(viewer, B, faces)
    notice = dict(request_id=second["request_id"], actor_id=B, decision_type=NEXT, game_id=GAME, battle_round=2)
    rows = [("decision_recorded", record), ("world_eaters_blessings_of_khorne_selected", selected),
            ("dice_rolled", second["payload"]["roll_state"]["original_result"]),
            ("decision_requested", check.co.decision(second)), ("battle_round_start_faction_rule_requested", notice)]
    player.delta = base.single.returned.events(rows, player.start)
    player.final = dict(deepcopy(player.final), pending_decision=second, projection_state_hash="e" * 64)


class BlessingsTests(unittest.TestCase):
    projection = base.HeroicDeclineTests.projection
    read = base.HeroicDeclineTests.read

    def setUp(self):
        self.players = {p: base.fixture(p, n) for p, n in ((A, 180), (B, 193))}
        self.step = "final"
        self.enterContext(patch.object(check, "os", SimpleNamespace(environ={check.ENV: SESSION})))
        self.commands = self.enterContext(patch.object(check.ow, "command", side_effect=self.command))
        self.projections = self.enterContext(patch.object(check.hi.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(check.hi.core, "request", side_effect=self.read))
        self.reactions = {}
        for viewer in (A, B):
            frame = check.pair.capture_board(check.co.pending(check.co.read(SESSION, viewer)))
            catalog = dict(frame.view["pending_proposal"]["catalog_record"])
            del catalog["record_id"]
            self.reactions[viewer] = dict(frame.row, summary=check.digest([check.digest(catalog), frame.points]))
        saved = dict(session_id=SESSION, version="49.4.0", build=check.ow.BUILD, baseline=self.reactions)
        self.prior = self.enterContext(patch.object(check.hi, "prepare", return_value=saved))
        self.reads.reset_mock()
        self.projections.reset_mock()

    def command(self, session, actor, revision, submission, key, *, prefix):
        player = self.players[A]
        req = player.final["pending_decision"]
        self.assertEqual((session, actor, revision, key, prefix),
                         (SESSION, A, player.start + len(player.delta), req["request_id"], PREFIX))
        self.assertEqual(submission, dict(submission_kind="parameterized_payload",
                                         payload=dict(submission_kind="decline_stratagem_window")))
        for viewer, p in self.players.items():
            base.complete(viewer, p)
            self.opening(viewer, p)

    def opening(self, viewer, p):
        req = offer(viewer, A, [3] * 8 + [5])
        p.final["pending_decision"] = req
        p.delta[-3]["payload"] = deepcopy(req["payload"]["roll_state"]["original_result"])
        p.delta[-2]["payload"] = deepcopy(check.co.decision(req))
        p.delta[-1]["payload"]["request_id"] = req["request_id"]

    def ready(self, faces=None):
        self.saved = json.loads(json.dumps(check.prepare()))
        self.prior.assert_called_once_with()
        self.commands.assert_called_once()
        self.assertEqual([c.args[0] for c in self.reads.call_args_list if "/events?" in c.args[1]], [A, B])
        for viewer, player in self.players.items():
            choose_none(viewer, player, faces or [1, 1, 2, 3, 4, 5, 5, 6, 6])
        self.commands.reset_mock()
        self.projections.reset_mock()
        self.reads.reset_mock()

    def reject(self, *changes):
        for row, key, value in changes:
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                check.verify(self.saved)
        self.commands.assert_not_called()

    def test_decline_then_read_only_verification_of_both_histories(self):
        self.ready()
        rows = self.saved["baseline"]
        for key in ("request", "revision", "cursor", "decision", "cp", "vp"):
            self.assertNotEqual(rows[A][key], rows[B][key])
        self.assertEqual(rows[A]["summary"], rows[B]["summary"])
        self.assertLess(len(json.dumps(self.saved)), 8192)
        for text in ("roll_state", "dice_values", "catalog-", "private-", "persisting_effect"):
            self.assertNotIn(text, json.dumps(self.saved))
        check.verify(self.saved)
        self.assertEqual(self.projections.call_args_list, [call(SESSION, A), call(SESSION, B)])
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.commands.assert_not_called()

    def test_receipt_cli_requires_own_prefix_and_exclusive_creation(self):
        path = here / (PREFIX + "a" * 32 + ".json")
        other = here / ("p5blessings494-" + "a" * 32 + ".json")
        cli = check.hi.single
        self.enterContext(patch.object(cli.core, "LOCAL", here))
        self.enterContext(patch.object(cli.os, "environ", {key: "synthetic" for key in cli.core.TOKENS.values()}))
        printed = self.enterContext(patch.object(check, "print", create=True))
        stream = self.enterContext(patch.object(Path, "open", mock_open()))
        with patch.object(sys, "argv", ["helper", "--prepare", str(other)]), self.assertRaises(SystemExit):
            check.main()
        self.commands.assert_not_called()
        stream.assert_not_called()
        with patch.object(sys, "argv", ["helper", "--prepare", str(path)]):
            check.main()
        stream.assert_called_once_with("x", encoding="utf-8")
        self.assertEqual(json.loads(stream.return_value.write.call_args.args[0])["session_id"], SESSION)
        self.assertNotIn(SESSION, printed.call_args.args[0])

    def test_stale_or_mandatory_heroic_stops_before_command(self):
        before = self.reactions[A]
        req = self.players[A].final["pending_decision"]
        for row, key, value in ((before, "revision", before["revision"] - 1), (before, "request", "stale"),
                                (before, "decision", "a" * 64), (req["payload"], "declinable", False),
                                (req["interaction"], "submission_kind", "finite")):
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                check.prepare()
        self.commands.assert_not_called()

    def test_interrupted_decline_is_never_retried(self):
        self.commands.side_effect = OSError("interrupted")
        with self.assertRaises(OSError):
            check.prepare()
        self.commands.assert_called_once()

    def test_setup_requires_verified_free_decline_in_both_histories(self):
        original = self.opening

        def damage(viewer, p):
            original(viewer, p)
            if viewer == B:
                p.delta[1]["payload"]["player_id"] = B

        with patch.object(self, "opening", side_effect=damage), self.assertRaises(SystemExit):
            check.prepare()
        self.commands.assert_called_once()

    def test_setup_requires_empty_no_blessing_option_in_both_histories(self):
        original = self.opening

        def corrupt(viewer, p):
            original(viewer, p)
            req = p.final["pending_decision"]
            req["options"][0]["payload"]["consumed_dice_by_blessing_id"] = {"x": [0, 1]}
            p.delta[-2]["payload"] = deepcopy(check.co.decision(req))

        with patch.object(self, "opening", side_effect=corrupt), self.assertRaisesRegex(SystemExit, "dice map"):
            check.prepare()
        self.commands.assert_called_once()

    def test_invalid_receipts_rejected_before_reads(self):
        self.ready()
        row = self.saved["baseline"][B]
        self.reject((self.saved, "session_id", "session-p5heroic494-" + "a" * 32),
                    (check.os.environ, "WH_P5BLESSINGS494_DISPOSABLE_SESSION", SESSION + "x"),
                    (self.saved, "version", "49.3.0"), (self.saved, "build", "wrong"), (row, "viewer", A),
                    (row, "revision", True), (row, "cursor", ""), (row, "summary", "c" * 64),
                    (row, "decision", "bad"), (row, "board", "bad"))
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_exact_no_blessing_result_and_round_effect(self):
        self.ready()
        record, selected = (e["payload"] for e in self.players[B].delta[:2])
        result = record["result"]
        effect = selected["persisting_effect"]
        detail = effect["effect_payload"]
        other = record["request"]["options"][1]
        self.reject((record["request"], "actor_id", B), (result, "actor_id", B), (result, "request_id", "other"),
                    (result, "selected_option_id", other["option_id"]), (result, "payload", other["payload"]),
                    (selected, "player_id", B), (selected, "battle_round", 1), (selected, "selected_blessing_ids", ["x"]),
                    (selected, "bloodshed_points_spent", False), (effect, "owner_player_id", B),
                    (effect, "target_unit_instance_ids", [LORD]), (effect["expiration"], "battle_round", 3),
                    (detail, "result_id", "other"), (detail, "request_id", "other"),
                    (detail, "selected_option_id", other["option_id"]), (detail, "dice_values", [1] * 9),
                    (detail, "consumed_dice_by_blessing_id", {"x": [0, 1]}))

    def test_recorded_a_roll_must_match_the_original_dice(self):
        self.ready()
        req = self.players[A].delta[0]["payload"]["request"]
        state = req["payload"]["roll_state"]
        state["current_values"] = [4] * 9
        state["current_total"] = 36
        self.saved["baseline"][A]["decision"] = check.digest(req)
        with self.assertRaisesRegex(SystemExit, "verified pool"):
            check.verify(self.saved)
        self.commands.assert_not_called()

    def test_board_poses_wounds_ledgers_and_active_player_must_hold(self):
        self.ready()
        for p in self.players.values():
            view = p.final
            board = view["battlefield_view"]["authoritative"]
            hero = check.pair.MODELS[HERO]
            self.reject((view, "active_player_id", B), (view, "battle_round", 3),
                        (view, "current_battle_phase", "movement"), (view, "public_stratagem_use_records", [{}]),
                        (view, "nested_interaction_requests", [{}]), (view, "pending_proposal", {}),
                        (board, "objectives_by_id", {}), (board, "terrain_features_by_id", {"extra": {}}),
                        (board["models_by_id"][hero]["pose"]["position"], "x_inches", 0),
                        (view["model_display_by_id"][hero], "wounds_remaining", 4),
                        (view["public_command_point_ledgers"][0], "command_points", 3),
                        (view["public_command_point_ledgers"][1], "transactions", [{}]),
                        (view["public_victory_point_ledgers"][0], "victory_points", 7),
                        (view["public_victory_point_ledgers"][1], "transactions", [{}]))

    def test_all_five_events_once_in_order_and_no_b_answer(self):
        self.ready()
        p = self.players[A]
        self.reject((p.delta[2], "event_id", p.delta[0]["event_id"]), (p.delta[1], "sequence_number", 1),
                    (p.delta[-1]["payload"], "request_id", "other"), (p.delta[-1]["payload"], "actor_id", A))
        for i in range(len(p.delta)):
            missing = p.delta[:i] + p.delta[i + 1:]
            with self.subTest(removed=i), patch.object(p, "delta", missing), self.assertRaises(SystemExit):
                check.verify(self.saved)
        for kind in ("decision_recorded", "dice_rolled", "command_points_gained", "command_step_started"):
            extra = dict(event_id="extra", event_type=kind, payload={}, sequence_number=p.start + 6)
            with self.subTest(extra=kind), patch.object(p, "delta", [*p.delta, extra]), self.assertRaises(SystemExit):
                check.verify(self.saved)
        self.commands.assert_not_called()

    def test_equal_faces_require_distinct_roll_identities(self):
        self.ready([3] * 8 + [5])
        check.verify(self.saved)
        p = self.players[B]
        original = p.delta[0]["payload"]["request"]["payload"]["roll_state"]["original_result"]
        p.delta[2]["payload"]["roll_id"] = original["roll_id"]
        req = p.final["pending_decision"]
        req["payload"]["roll_state"]["original_result"]["roll_id"] = original["roll_id"]
        p.delta[3]["payload"] = deepcopy(check.co.decision(req))
        with self.assertRaisesRegex(SystemExit, "reused decision or roll"):
            check.verify(self.saved)
        self.commands.assert_not_called()

    def test_b_requires_own_lord_idol_pool_options_and_pending_descriptor(self):
        self.ready()
        p = self.players[A]
        req = p.final["pending_decision"]
        data = req["payload"]
        empty, other = req["options"]
        ui = req["interaction"]
        die = p.delta[2]["payload"]
        self.reject((die["spec"], "actor_id", A), (die, "total", 1), (die, "values", [9] * 9),
                    (ui["constraints"], "candidate_option_ids", [NONE]), (ui, "selected_entity_ids", [LORD]),
                    (ui, "submission_kind", "parameterized"), (ui["submission_variants"][0], "required_inputs", []))
        for row, key, value in ((req, "actor_id", A), (data, "target_unit_instance_ids", [HERO, LORD]),
                                (data, "idol_source_model_ids", [check.pair.MODELS[LORD]]),
                                (data, "base_dice_count", 9), (data, "bloodshed_points_spent", 1),
                                (data["roll_state"], "rerolls", [{}]), (data, "dice_values", [5] * 9),
                                (empty, "label", "Other"), (empty["payload"], "selected_blessing_ids", ["x"]),
                                (other["payload"], "player_id", A), (other["payload"], "rules_update_sources", []),
                                (other["payload"]["consumed_dice_by_blessing_id"], "unbridled_bloodlust", [0, 0])):
            with self.subTest(key=key), patch.dict(row, {key: value}), \
                    patch.dict(p.delta[3], payload=deepcopy(check.co.decision(req))), self.assertRaises(SystemExit):
                check.verify(self.saved)
        self.commands.assert_not_called()

    def test_internally_consistent_b_pools_must_agree_across_players(self):
        self.ready()
        p = self.players[B]
        req = offer(B, B, [6, 6, 1, 1, 2, 2, 4, 4, 5])
        p.final["pending_decision"] = req
        p.delta[2]["payload"] = deepcopy(req["payload"]["roll_state"]["original_result"])
        p.delta[3]["payload"] = deepcopy(check.co.decision(req))
        with self.assertRaisesRegex(SystemExit, "public B offers disagree"):
            check.verify(self.saved)
        self.commands.assert_not_called()

    def test_eight_faces_fail_even_if_both_histories_match(self):
        self.ready([1, 1, 2, 3, 4, 4, 5, 6])
        for p in self.players.values():
            req = p.final["pending_decision"]
            die = req["payload"]["roll_state"]["original_result"]
            die["spec"]["expression"]["quantity"] = 8
            p.delta[2]["payload"] = deepcopy(die)
            p.delta[3]["payload"] = deepcopy(check.co.decision(req))
        with self.assertRaisesRegex(SystemExit, "round-two pool"):
            check.verify(self.saved)
        self.commands.assert_not_called()


if __name__ == "__main__":
    unittest.main()
