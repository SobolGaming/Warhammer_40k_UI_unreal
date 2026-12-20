"""Synthetic paired Terror of Khorne on Core 49.4.0. All transport is mocked."""

import importlib.util
import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch
from urllib.parse import urlencode

spec = importlib.util.spec_from_file_location("fight_pair", Path(__file__).with_name("prepare_p5_fight_pair494.py"))
ch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ch)
base = SimpleNamespace(**runpy.run_path(str(ch.root / "tests/migration/test_prepare_p5_impact_pair494.py")))
shock_fixture = runpy.run_path(str(ch.root / "tests/migration/test_prepare_p5_fight_start.py"))["shock_fixture"]
A, B, GAME, SESSION = base.A, base.B, base.GAME, base.SESSION
HERO, LORD, UNIT, MODEL = base.HERO, base.LORD, base.UNIT, base.MODEL
RULE = "gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:rampaging-terrors"
TURN = dict(game_id=GAME, battle_round=1, active_player_id=B, phase="fight")


def request(issued):
    req = base.request(issued)
    ui = req["interaction"]
    ui["constraints"].update(minimum_selections=1, maximum_selections=1,
                             submission_schema_ref="finite-submission.schema.json")
    ui["submission_variants"] = [dict(variant_id="finite_option", interaction_kind="opportunity_window",
                                      required_inputs=["selected_option"], proposal_schema_ref=None)]
    return req


def parameters(**values):
    return [dict(key=k, value=v) for k, v in values.items()]


def ability(viewer, actor):
    source = UNIT if actor == B else LORD
    targets = [HERO, LORD] if actor == B else [UNIT]
    identity = dict(source_unit_instance_id=source, source_model_instance_id=None, selection_clause_id="terror-01-target",
                    catalog_record_id=RULE + ":rule", ability_name="Terror of Khorne", ability_id=RULE + ":terror-of-khorne")
    hook = dict(submission_kind="catalog_selected_target_fight_start_effect", hook_id="catalog-ir:selected-target-effect")
    trigger = dict(kind="timing_window", parameters=parameters(edge="start", owner=None, phase="fight", optional=True))
    clause = dict(clause_id="terror-01-target", trigger=trigger,
                  target=dict(kind="enemy_unit", parameters=parameters(allegiance="enemy")))
    common = dict(**TURN, **identity, **hook, player_id=actor, source_rule_id=RULE, rule_ir_hash="d" * 64,
                  selection_clause=clause, effect_clause_ids=["terror-02-battle-shock"], optional=True)
    skip = dict(option_id="catalog-ir:selected-target-effect:" + RULE + ":rule:decline", label="Do not use this ability",
                payload=dict(common, use_ability=False, selected_catalog_target_effect=None, generic_rule_effect_records=[]))
    options, mappings = [skip], []
    for enemy in targets:
        key = f"catalog-ir:selected-target:{RULE}:rule:{source}:model:unit:terror-01-target:target:{enemy}"
        mapping = dict(option_id=key, target_unit_instance_id=enemy)
        mappings.append(mapping)
        params = parameters(reason="forced_by_ability", required=True, roll_modifier=-1, rules_context="battle_shock",
                            selected_target_unit_instance_id=enemy, status="force_battle_shock_test", target_scope="selected_unit")
        trigger = dict(selected_target_unit_instance_id=enemy, selected_target_unit_instance_ids=[enemy],
                       catalog_record_id=RULE + ":rule", selection_clause_id="terror-01-target", target_unit_statuses=[],
                       submission_kind=hook["submission_kind"])
        context = dict(TURN, player_id=actor, source_unit_instance_id=source, source_model_instance_id=None,
                       timing_window_id="view-window-" + ("a" if viewer == A else "b") * 64, target_player_id=None,
                       target_unit_instance_ids=[enemy], record_persisting_effects=False, trigger_payload=trigger)
        binding = dict(**identity, **hook, selected_target_unit_instance_id=enemy, attack_sequence_id=None)
        target = dict(kind="selected_target", parameters=[], source_span=dict(start=0, end=5, text="enemy"))
        effect = dict(effect_kind="generic_rule_execution", rule_id=RULE + ":rule", source_id=RULE, rule_ir_hash="d" * 64,
                      clause_id="terror-02-battle-shock", effect_index=0, duration=None, conditions=[],
                      target=target, target_unit_instance_ids=[enemy],
                      catalog_selected_target=binding, context=context, effect=dict(kind="set_contextual_status", parameters=params))
        expiration = dict(battle_round=1, phase="fight", expiration_kind="end_phase", player_id=B)
        record = dict(identity, source_rule_id=RULE, owner_player_id=actor, started_phase="fight", started_battle_round=1,
                      expiration=expiration, effect_clause_id="terror-02-battle-shock", effect_index=0, effect_payload=effect,
                      selected_target_unit_instance_id=enemy, target_unit_instance_ids=[enemy],
                      immediate_effect_kind="force_battle_shock_test")
        value = dict(common, use_ability=True, selected_catalog_target_effect=mapping, generic_rule_effect_records=[record])
        options.append(dict(option_id=key, label="Select " + enemy, payload=value))
    if viewer == A:
        options.reverse()
    ctx = dict(common, available_target_unit_instance_ids=targets, available_catalog_selected_target_options=mappings)
    return json.loads(json.dumps(dict(request_id=("fight-" if actor == B else "reply-") + viewer,
                                      actor_id=actor, decision_type="select_faction_rule_fight_phase_start_option",
                                      payload=ctx, options=options)))


def selection(viewer, issued, reply, revision, passed):
    # Reuse the original vehicle test's dice and state updates, with the complete pair offer
    # embedded in each public copy. Deliberately use different request and result aliases.
    shock, _, _, _ = shock_fixture(passed)
    choice, = (o for o in issued["options"] if o["label"] == "Select " + LORD)
    payload = choice["payload"]
    effect = payload["generic_rule_effect_records"][0]["effect_payload"]
    result = dict(actor_id=B, decision_type=issued["decision_type"], request_id=issued["request_id"],
                  result_id="result-fight-" + viewer, selected_option_id=choice["option_id"], payload=payload)
    record = dict(record_id="record-fight-" + viewer, request=issued, result=result)
    catalog = dict(hook_id="catalog-ir:selected-target-effect", catalog_record_id=RULE + ":rule",
                   source_rule_id=RULE, source_unit_instance_id=UNIT, selection_clause_id="terror-01-target")
    for i in (0, 2, 3, 4):
        row = shock[i]
        row.update(**catalog, game_id=GAME, effect_clause_id="terror-02-battle-shock", effect_payload=effect,
                   selected_target_decision_request=issued, selected_target_decision_result=result,
                   selected_target_payload=payload)
        if i < 3:
            row["battle_shock_test_request"]["game_id"] = GAME
        else:
            outcome = row["battle_shock_result"]
            outcome["request"]["game_id"] = GAME
            outcome["modified_roll"]["modifiers"][0]["source_id"] = RULE
    application = shock[2]["battle_shock_modifier_applications"][0]
    application["source_id"] = application["modifiers"][0]["source_id"] = RULE
    selected = dict(**TURN, **catalog, player_id=B, source_model_instance_id=None, request_id=issued["request_id"],
                    result_id=result["result_id"], selected_option_id=choice["option_id"], target_unit_instance_id=LORD,
                    attack_sequence_id=None, use_ability=True, persisting_effects=[shock[3]])
    opened = dict(**TURN, request_id=reply["request_id"], actor_id=A, decision_type=reply["decision_type"])
    rows = [record, *shock, selected, reply, opened]
    events = [dict(event_type=kind, event_id=f"terror-{i}-{viewer}", sequence_number=revision + i, payload=data)
              for i, (kind, data) in enumerate(zip(ch.fight.KINDS, rows, strict=True), 1)]
    return json.loads(json.dumps(events))


def fixture(viewer, revision, passed=True):
    p = base.fixture(viewer, revision)
    p.final["pending_decision"] = request(p.asked)
    p.ability = p.events[8]["payload"] = ability(viewer, B)
    p.fight["pending_decision"] = request(p.ability)
    p.fight_revision = p.offer_revision + len(p.events)
    p.reply = ability(viewer, A)
    p.after = dict(deepcopy(p.fight), pending_decision=request(p.reply), projection_state_hash="e" * 64)
    p.selected = selection(viewer, p.ability, p.reply, p.fight_revision, passed)
    return p


class FightPairTests(unittest.TestCase):
    def setUp(self):
        self.players = {v: fixture(v, n) for v, n in ((A, 180), (B, 193))}
        self.step = "impact"
        self.printed = self.enterContext(patch.object(ch, "print", create=True))
        self.enterContext(patch.object(ch, "os", SimpleNamespace(environ={ch.ENV: SESSION})))
        self.commands = self.enterContext(patch.object(ch.ow, "command", side_effect=self.decline))
        self.projections = self.enterContext(patch.object(ch.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(ch.core, "request", side_effect=self.read))
        self.prior = {v: ch.impact.capture(ch.co.pending(ch.co.read(SESSION, v))) for v in (A, B)}
        saved = dict(session_id=SESSION, version="49.4.0", build=ch.ow.BUILD, baseline=self.prior)
        self.enterContext(patch.object(ch.impact, "prepare", return_value=saved))
        self.reads.reset_mock()
        self.projections.reset_mock()

    def decline(self, session, viewer, revision, submission, key, *, prefix):
        p = self.players[B]
        self.assertEqual(self.step, "impact")
        self.assertEqual((session, viewer, revision, key, prefix),
                         (SESSION, B, p.offer_revision, p.asked["request_id"], "p5fightpair494-"))
        self.assertEqual(submission, dict(submission_kind="finite_option", option_id="decline_stratagem_window"))
        self.step = "fight"

    def projection(self, session, viewer):
        self.assertEqual(session, SESSION)
        p = self.players[viewer]
        if self.step == "impact":
            return p.offer_revision, p.final
        if self.step == "fight":
            return p.fight_revision, p.fight
        return p.fight_revision + len(p.selected), p.after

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
        self.assertIn(self.step, ("fight", "reply"))
        start, events = (p.offer_revision, p.events) if self.step == "fight" else (p.fight_revision, p.selected)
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
        self.commands.reset_mock()
        self.reads.reset_mock()
        self.projections.reset_mock()
        self.step = "reply"
        return saved

    def reject(self, saved, *changes):
        self.printed.reset_mock()
        for row, key, value in changes:
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                ch.verify(saved)
        self.printed.assert_not_called()
        self.commands.assert_not_called()

    def test_one_free_decline_then_read_only_verification_with_distinct_revisions_and_choice_orders(self):
        saved = self.ready()
        self.assertLess(len(json.dumps(saved)), 8192)
        self.assertNotIn("private-", json.dumps(saved))
        for viewer, p in self.players.items():
            row = saved["baseline"][viewer]
            self.assertEqual((row["revision"], row["cursor"], row["request"], row["decision"]),
                             (p.fight_revision, f"{viewer}-{p.fight_revision}", p.ability["request_id"], ch.digest(p.ability)))
            self.assertEqual(row["option"], ch.digest(p.ability["options"][0 if viewer == A else -1]))
        self.assertEqual(ch.verify(saved), dict(dice=[1, 6], modifier=-1, total=6, leadership=6, passed=True))
        self.assertEqual(self.projections.call_args_list, [call(SESSION, A), call(SESSION, B)])
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.commands.assert_not_called()
        output = "\n".join(" ".join(c.args) for c in self.printed.call_args_list)
        for word in ("Crushing Impact", "Khârn", "Lord of Skulls", "Terror of Khorne", "unanswered", "Battle-shock"):
            self.assertIn(word, output)
        for word in (SESSION, GAME, UNIT, MODEL, "private-", "request-", "result-", "record-fight-", "view-window-"):
            self.assertNotIn(word, output)

    def test_failed_test_with_consistent_state_update_is_valid(self):
        self.players = {v: fixture(v, n, False) for v, n in ((A, 180), (B, 193))}
        self.assertEqual(ch.verify(self.ready()), dict(dice=[1, 5], modifier=-1, total=5, leadership=6, passed=False))
        self.commands.assert_not_called()

    def test_stale_or_inconsistent_impact_offer_never_submitted_and_interruption_never_retried(self):
        for key, value in (("revision", 100), ("decision", "a" * 64), ("models", "b" * 64), ("cursor", "other")):
            with self.subTest(key=key), patch.dict(self.prior[B], {key: value}), self.assertRaises(SystemExit):
                ch.prepare()
        req = self.players[B].final["pending_decision"]
        with patch.dict(req["interaction"]["constraints"], maximum_selections=True), self.assertRaises(SystemExit):
            ch.prepare()
        self.commands.assert_not_called()
        self.commands.side_effect = OSError("interrupted")
        with self.assertRaises(OSError):
            ch.prepare()
        self.commands.assert_called_once()

    def test_decline_checked_in_both_histories_before_capturing_terror(self):
        self.players[B].record["result"]["selected_option_id"] = "other"
        with self.assertRaises(SystemExit):
            ch.prepare()
        self.commands.assert_called_once()
        self.printed.assert_not_called()

    def test_both_target_ids_nested_identity_trigger_modifier_and_decline_must_agree(self):
        req = self.players[A].ability
        lord, hero, skip = req["options"]
        first = hero["payload"]["generic_rule_effect_records"][0]
        detail = first["effect_payload"]
        binding, context = detail["catalog_selected_target"], detail["context"]
        for row, key, value in ((req["payload"], "optional", 1), (lord, "option_id", hero["option_id"]),
                                (skip, "option_id", "wrong"), (hero, "label", lord["label"]),
                                (first, "source_unit_instance_id", LORD), (first, "effect_index", False),
                                (binding, "selected_target_unit_instance_id", LORD),
                                (context, "timing_window_id", "view-window-" + "c" * 64),
                                (context["trigger_payload"], "selected_target_unit_instance_ids", [LORD]),
                                (detail["effect"]["parameters"][2], "value", -1.0),
                                (skip["payload"], "use_ability", True)):
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                ch.offer(req, GAME, B)

    def test_swapping_target_ids_even_in_every_matching_copy_fails(self):
        p = self.players[A]
        lord, hero, _ = p.ability["options"]
        lord["option_id"], hero["option_id"] = hero["option_id"], lord["option_id"]
        for mapping, option in zip(p.ability["payload"]["available_catalog_selected_target_options"], (hero, lord)):
            mapping["option_id"] = option["option_id"]
            option["payload"]["selected_catalog_target_effect"] = deepcopy(mapping)
        p.fight["pending_decision"] = request(p.ability)
        with self.assertRaisesRegex(SystemExit, "Terror option ID"):
            ch.prepare()
        self.commands.assert_called_once()
        self.printed.assert_not_called()

    def test_wrong_receipt_or_session_blocks_all_reads(self):
        saved = self.ready()
        self.reject(saved, (saved, "build", "bad"), (saved, "version", "49.3.0"),
                    (saved, "session_id", "session-p5fightpair494-" + "f" * 32),
                    (saved["baseline"][B], "viewer", A), (saved["baseline"][B], "revision", True),
                    (saved["baseline"][A], "option", "invalid"), (ch.os.environ, ch.ENV, "wrong"))
        self.reads.assert_not_called()
        self.projections.assert_not_called()

    def test_original_viewer_choice_and_unchanged_public_points_health_and_board(self):
        saved = self.ready()
        for viewer, p in self.players.items():
            view, record = p.after, p.selected[0]["payload"]
            hero, = [o for o in p.ability["options"] if o["label"] == "Select " + HERO]
            board = view["battlefield_view"]["authoritative"]
            self.reject(saved, (saved["baseline"][viewer], "option", ch.digest(hero)),
                        (record, "request", self.players[ch.co.fight.OTHER[viewer]].ability),
                        (record["result"], "selected_option_id", hero["option_id"]), (record["result"], "actor_id", A),
                        (record["result"], "payload", hero["payload"]), (record, "record_id", " "),
                        (view["public_command_point_ledgers"][1], "command_points", 1),
                        (view["public_command_point_ledgers"][0], "transactions", []),
                        (view["public_victory_point_ledgers"][0], "victory_points", 1),
                        (view, "public_stratagem_use_records", [{}]),
                        (view["model_display_by_id"][ch.pair.MODELS[HERO]], "wounds_remaining", 4),
                        (board["models_by_id"][MODEL]["pose"]["position"], "x_inches", 29.5),
                        (board, "objectives_by_id", {}))

    def test_complete_effect_dice_and_resolution_copies_must_agree(self):
        saved = self.ready()
        events = self.players[B].selected
        _, asked, dice, applied, resolved, catalog, selected, _, _ = [e["payload"] for e in events]
        self.reject(saved, (asked["selected_target_decision_request"]["payload"], "available_target_unit_instance_ids", [LORD]),
                    (asked["battle_shock_test_request"], "unit_instance_id", HERO), (dice, "values", [True, 6]),
                    (applied["battle_shock_modifier_applications"][0]["modifiers"][0], "operand", 0),
                    (resolved["battle_shock_result"], "passed", False), (catalog, "state_update", "recorded_battle_shocked"),
                    (selected, "target_unit_instance_id", HERO), (selected, "persisting_effects", []))
        for row in (resolved, catalog, selected["persisting_effects"][0]):
            row["battle_shock_result"]["total"] = 7
        with self.assertRaisesRegex(SystemExit, "Battle-shock result"):
            ch.verify(saved)
        self.commands.assert_not_called()

    def test_valid_but_different_viewer_outcomes_are_rejected(self):
        saved = self.ready()
        self.players[B] = fixture(B, 193, False)
        with self.assertRaisesRegex(SystemExit, "different public Battle-shock outcomes"):
            ch.verify(saved)
        self.commands.assert_not_called()

    def test_exact_event_sequence_and_same_turn_reciprocal_offer_left_unanswered(self):
        saved = self.ready()
        p = self.players[A]
        events, req = p.selected, p.after["pending_decision"]
        self.reject(saved, (events[1], "event_id", events[0]["event_id"]), (events[2], "sequence_number", 55),
                    (events[5], "event_type", "command_points_spent"), (events[-1]["payload"], "actor_id", B),
                    (req, "request_id", p.ability["request_id"]), (req["interaction"], "submission_kind", "parameterized"),
                    (req["interaction"]["constraints"], "candidate_option_ids", []), (p.after, "active_player_id", A),
                    (req["payload"], "source_unit_instance_id", HERO))
        events.append(dict(event_type="decision_recorded", payload={}, sequence_number=1 + p.fight_revision + len(events)))
        with self.assertRaises(SystemExit):
            ch.verify(saved)
        self.commands.assert_not_called()


if __name__ == "__main__":
    unittest.main()
