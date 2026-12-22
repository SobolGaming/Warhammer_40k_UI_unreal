"""Synthetic player-specific matrix receipts and histories. No server or real player data."""

import json
import os
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_matrix494.py"))))
tests = check.root / "tests/migration"
hold = SimpleNamespace(**runpy.run_path(str(tests / "test_prepare_p5_latehold494.py")))
volley = hold.prior.prior.opening.skip.volley
snap = volley.squad.prior
prior = hold.prior
A, B = PLAYERS = prior.PLAYERS
TURN = dict(game_id=prior.GAME, battle_round=2, active_player_id=B)
PHASE = dict(TURN, phase="shooting")
SHOOTER, TARGET = prior.SCOUT[B], prior.SCOUT[A]
UNIT = dict(PHASE, unit_instance_id=SHOOTER)


class Shot(volley.Journal):
    """Use the existing grouped dice fixture with the opposite shooter and defender."""

    def __init__(self, journal, rolls):
        self.viewer = journal.viewer + "-reply"
        self.events = journal.events
        self.sequence = journal.sequence
        self.view = journal.view
        self.start = journal.meta["session_revision"]
        self.targets = prior.MODELS[TARGET]
        self.wounds = dict.fromkeys(self.targets, 2)
        start = len(self.events)
        with patch.dict(self.rifle.__globals__, A=B, B=A, UNIT=SHOOTER, TARGET=TARGET, TURN=PHASE), \
                patch.dict(volley.order.armour.offer.__globals__, A=B, B=A, TARGET=SHOOTER, GAME=prior.GAME):
            self.rifle(0, rolls)
        for index in range(start, len(self.events)):
            event = self.events[index]
            event.update(sequence_number=self.start + index + 1)
            # The finite Command Re-roll template starts in round one.
            self.events[index] = json.loads(json.dumps(event).replace('"battle_round": 1', '"battle_round": 2'))


class Journal(hold.Journal):
    def __init__(self, viewer, data, rolls=volley.CASUALTY):
        super().__init__(viewer, data)
        self.pages["hold"] = self.pages.pop("verify")
        self.answer(prior.SKIP)
        done = dict(hold.PHASE, phase_body_status="shooting_phase_complete", skipped_unit_ids=[prior.DEEP, prior.VEHICLE])
        self.add("shooting_phase_completion_declared", done)
        self.add("shooting_phase_completed", dict(done, phase_body_status="complete"))
        self.transition(A, 2)
        self.current = TURN
        self.move(B, 2)
        self.reaction(B)
        self.declare()
        self.resolve(rolls)

    def resolve(self, rolls):
        self.shoot()
        Shot(self, rolls)
        context = dict(sequence_id=self.sequence, attacking_unit_instance_id=SHOOTER)
        self.add("attack_sequence_models_attacked", dict(PHASE, **context, attack_phase="shooting",
                 model_instance_ids=[self.shot["attacker_model_instance_id"]]))
        self.add("attack_sequence_completed", dict(context, attacker_player_id=B))
        self.add("shooting_phase_completed", dict(PHASE, phase_body_status="shooting_phase_complete", skipped_unit_ids=[]))
        self.transition(B, 2)

    def save(self, stage, *args):
        if stage == "b2":
            # Stay on the same event page through the B2 declaration.
            return
        if stage == "a3":
            self.view["pending_proposal"] = None
            options = self.pending["options"]
            scouts = next(o["payload"] for o in options if o["option_id"] == TARGET)
            scouts["model_instance_ids"] = [m for m in scouts["model_instance_ids"]
                                             if self.view["model_display_by_id"][m]["wounds_remaining"]]
            self.events[-1]["payload"] = deepcopy(self.pending)
            prior.Journal.save(self, stage)
            self.pages["verify"] = self.pages.pop(stage)
            return
        super().save(stage, *args)
        if stage == "reply":
            meta, envelope, _ = self.pages[stage]
            meta["lifecycle_status"]["actor_id"] = B
            envelope["projection"]["active_player_id"] = B

    def declare(self):
        skip = dict(PHASE, submission_kind=prior.SKIP, skipped_unit_ids=[SHOOTER], phase_body_status="shooting_phase_complete")
        self.issue(B, "select_shooting_unit", PHASE, {SHOOTER: dict(unit_instance_id=SHOOTER), prior.SKIP: skip})
        chosen = self.answer(SHOOTER)
        self.add("shooting_unit_selected", dict(UNIT, **chosen, phase_body_status="unit_selected"))
        source = dict(UNIT, source_decision_request_id=chosen["request_id"], source_decision_result_id=chosen["result_id"])
        context = dict(source, legal_shooting_types=["normal"])
        choice = dict(source, submission_kind="select_shooting_type", shooting_type="normal")
        self.issue(B, "select_shooting_type", context, {"normal": choice})
        self.add("shooting_type_selection_requested", dict(context, request_id=self.pending["request_id"]))
        ids = self.answer("normal")
        self.add("shooting_type_selected", dict(UNIT, **ids, shooting_type="normal", phase_body_status="shooting_type_selected"))
        _, view, _ = snap.matrix(self.viewer, grouped=True)
        request = view["pending_decision"]
        p = view["pending_proposal"]
        request["request_id"] = self.viewer + "-reply-request"
        p.update(source, request_id=request["request_id"], selected_shooting_type="normal")
        rows = []
        for c in p["target_candidates"]:
            binding = c["weapon_ability_selection_context"]
            binding.update(source_request_id=request["request_id"])
            profiles = binding["target_profiles"]
            profiles.extend(dict(profiles[0], target_unit_instance_id=u) for u in (prior.DEEP, prior.VEHICLE))
            if c["is_legal"]:
                c.update(shooting_types=["normal"])
            excluded = dict(c, is_legal=False, shooting_types=[], violation_code="out_of_range", observer_model_id=None,
                            line_of_sight_witness=None, target_visible_model_ids=[], target_in_range_model_ids=[],
                            targeting_rule_ids=[])
            rows.extend([dict(excluded, target_unit_instance_id=prior.DEEP), c,
                         dict(excluded, target_unit_instance_id=prior.VEHICLE)])
        p["target_candidates"] = rows[::-1] if self.viewer == B else rows
        request["payload"] = dict(proposal_request=p, request_context=None, nested_interaction_requests=[])
        self.pending = prior.check.fresh.decision(request)
        self.add("decision_requested", self.pending)
        self.add("shooting_declaration_requested", dict(source, request_id=request["request_id"],
                 selected_shooting_type="normal", available_weapon_count=5, target_candidate_count=15,
                 visibility_cache_key=p["visibility_cache_key"]))
        self.save("reply", request["interaction"], deepcopy(p))

    def shoot(self):
        p = self.pending["payload"]["proposal_request"]
        key = self.viewer + "-copy-0"
        c = next(row for row in p["target_candidates"] if row["weapon_instance_id"] == key and row["is_legal"])
        shot = dict(weapon_instance_id=key, attacker_model_instance_id=prior.MODELS[SHOOTER][0],
                    weapon_profile_id="core-bolt-rifle:standard", wargear_id="core-bolt-rifle", target_unit_instance_id=TARGET,
                    shooting_type="normal", selected_weapon_ability_ids=[], firing_deck_source_unit_instance_id=None,
                    firing_deck_source_model_instance_id=None)
        self.shot = shot
        body = dict(proposal_kind="shooting_declaration", player_id=B, battle_round=2, unit_instance_id=SHOOTER,
                    proposal_request_id=p["request_id"], visibility_cache_key=p["visibility_cache_key"],
                    source_decision_request_id=p["source_decision_request_id"],
                    source_decision_result_id=p["source_decision_result_id"], firing_deck_selection=None, declarations=[shot])
        ids = self.answer(prior.SUBMIT, body)
        pool = dict(shot, attacks=2, targeting_rule_ids=[], weapon_selection_context=c["weapon_ability_selection_context"],
                    target_visible_model_ids=c["target_visible_model_ids"], target_in_range_model_ids=c["target_in_range_model_ids"],
                    weapon_profile=snap.PROFILE, hit_roll_modifier=0)
        ranged = dict(ids, player_id=B, active_player_id=B, phase="shooting", battle_round=2, unit_instance_id=SHOOTER)
        self.add("shooting_declaration_accepted", dict(UNIT, **ids, proposal_request_id=ids["request_id"],
                 visibility_cache_key=p["visibility_cache_key"], phase_body_status="declaration_accepted",
                 attack_pools=[pool], ranged_attack_history_record=ranged, one_shot_weapon_use_records=[],
                 ineligible_unit_instance_ids=[]))
        self.sequence = self.viewer + "-reply-sequence"
        for kind in ("select_resolve_target_unit", "select_attack_weapon_group"):
            context = dict(game_id=prior.GAME, phase="shooting", battle_round=2, attacker_player_id=B,
                           attacking_unit_instance_id=SHOOTER, sequence_id=self.sequence, submission_kind=kind)
            selected = dict(submission_kind=kind, sequence_id=self.sequence, target_unit_instance_id=TARGET)
            if kind == "select_resolve_target_unit":
                key = TARGET
                context.update(target_unit_instance_ids=[TARGET])
            else:
                group = snap.group_request(self.viewer, {}, context, selected, [shot], [pool])
                key = group["options"][0]["option_id"]
                selected = group["options"][0]["payload"]
                selected["gathered_group"]["signature"].update(shooting_type="normal", targeting_rule_ids=[])
                context = group["payload"]
            self.issue(B, kind, context, {key: selected})
            ids = self.answer(key)
            self.add("attack_sequence_auto_selection_recorded", dict(ids, decision_type=kind, selected_option_id=key))


class MatrixTests(unittest.TestCase):
    split = hold.HoldTests.split

    def setUp(self):
        self.http = self.enterContext(patch.object(check.http.client, "HTTPConnection"))
        self.players = {p: prior.prior.fixture(p) for p in PLAYERS}
        self.pages = {p: Journal(p, data).pages for p, data in self.players.items()}
        root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.path = root / ("p4match494-" + "b" * 32 + ".json")
        for reader in (prior.check, hold.check, check):
            self.enterContext(patch.dict(reader.main.__globals__, LOCAL=root))
        env = {prior.check.TOKENS[p]: "test-" + p for p in PLAYERS}
        env[prior.check.VARIABLE] = prior.SESSION
        self.enterContext(patch.dict(os.environ, env, clear=True))

    def observe(self, stage):
        reader = check.run if stage in ("hold", "reply", "verify") else hold.check.run if stage in (
            "shoot", "declaration") else prior.check.run
        with patch.object(prior.check, "run", reader):
            result = prior.MatchTests.observe(self, stage)
        for call in self.http.call_args_list:
            self.assertEqual(call.args, ("127.0.0.1", 19159))
            self.assertEqual(call.kwargs, {"timeout": 30})
        return result

    def before(self, stage):
        for name in ("prepare", "checkpoint", "turn", "a2", "shoot", "declaration", "hold", "reply"):
            if name == stage:
                break
            self.observe(name)

    def reject(self, stage, cases):
        for record, key, value in cases:
            with self.subTest(stage=stage, key=key), patch.dict(record, {key: value}), self.assertRaises(SystemExit):
                self.observe(stage)
            self.assertFalse(self.path.with_suffix(f".matrix-{stage}.json").exists())

    def test_original_receipt_both_histories_reopened_and_rechecked(self):
        self.before("hold")
        original = {p: p.read_bytes() for p in self.path.parent.glob("*.json")}
        self.assertEqual(len(original), 6)
        self.assertIn("37 decisions", self.observe("hold"))
        self.assertIn("43 decisions", self.observe("reply"))
        saved = {p: p.read_bytes() for p in self.path.parent.glob("*.json")}
        self.assertEqual(len(saved), 8)
        for path, content in saved.items():
            if path in original:
                self.assertEqual(content, original[path])
            else:
                self.assertNotIn(prior.SESSION.encode(), content)
                self.assertNotIn(b"test-player", content)
                self.assertNotIn(b"weapon_instance_id", content)
        self.assertIn("15 pairs", self.observe("reply"))
        self.assertIn("2 wounds lost", self.observe("verify"))
        self.assertIn("5 CP and 0 VP", self.observe("verify"))
        self.assertEqual({p: p.read_bytes() for p in self.path.parent.glob("*.json")}, saved)

    def test_misses_wounds_saves_and_allocations(self):
        self.before("verify")
        for rolls, dice, allocations, lost in ((volley.MISSES, 2, 0, 0), (volley.FAILED_WOUND, 3, 0, 0),
                (((2, 4), (5,), (3,)), 4, 1, 1), (volley.SAVES, 6, 1, 1),
                (((6, 4), (5, 6), (6, 4)), 6, 2, 0), (volley.CASUALTY, 6, 1, 2)):
            with self.subTest(rolls=rolls):
                self.pages = {p: Journal(p, data, rolls).pages for p, data in self.players.items()}
                result = self.observe("verify")
                self.assertIn(f"{dice} kept dice, {allocations} allocation", result)
                choices = result.split("Defenders chosen: ")[1]
                # The first defender in the pre-shot fixture is at (1, 39),
                # even when that model is later removed as a casualty.
                expected_positions = ", ".join(["(1.00, 39.00)"] * allocations) or "none"
                self.assertEqual(choices.strip(), expected_positions + ".")
                self.assertIn(f"{lost} wound", result)
                # Includes saves offered as 6 then 4, but resolved as 4 then 6.
                expected = ", ".join(f"{kind} {face}" for kind, values in
                                     zip(("hit", "wound", "save"), rolls, strict=True) for face in values)
                self.assertIn(f"Verified rolls in order: {expected}.", result)

    def test_original_or_mixed_receipt_missing_or_changed(self):
        self.before("hold")
        with self.assertRaises(SystemExit):
            self.observe("reply")
        self.http.assert_not_called()
        self.observe("hold")
        with self.assertRaises(SystemExit):
            self.observe("hold")
        self.http.assert_not_called()
        self.observe("reply")
        for suffix in (".json", ".moved.json", ".turn.json", ".a2.json", ".late-shoot.json",
                       ".late-declaration.json", ".matrix-hold.json", ".matrix-reply.json"):
            with self.subTest(suffix=suffix):
                path = self.path.with_suffix(suffix)
                original = path.read_bytes()
                changed = json.loads(original)
                if suffix == ".json":
                    changed["baseline"][B]["decision"] = "a" * 64
                elif suffix == ".moved.json":
                    changed["pages"][A]["events"].pop()
                else:
                    changed["pages"][B]["viewer"] = A
                path.write_text(json.dumps(changed))
                with self.assertRaises(SystemExit):
                    self.observe("verify")
                self.http.assert_not_called()
                path.write_bytes(original)
        with patch.dict(os.environ, {check.match.VARIABLE: "unrelated"}), self.assertRaises(SystemExit):
            self.observe("verify")
        self.http.assert_not_called()

    def test_hold_cannot_skip_or_fire_a_rifle(self):
        self.before("hold")
        events = self.pages[A]["hold"][2]["events"]
        self.reject("hold", [(events[0]["payload"]["result"]["payload"], "declarations", [{}]),
                             (events[1]["payload"], "attack_pools", [{}]),
                             (events[2]["payload"], "model_instance_ids", [prior.MODELS[TARGET][0]]),
                             (events[-1]["payload"], "actor_id", B)])

    def test_a_skip_and_b_stationary_overwatch_and_normal_sources(self):
        self.before("reply")
        events = self.pages[B]["reply"][2]["events"]
        result = [e["payload"]["result"] for e in events if e["event_type"] == "decision_recorded"]
        rows = {e["event_type"]: e["payload"] for e in events}
        self.reject("reply", [(result[0], "selected_option_id", prior.DEEP),
                              (rows["shooting_phase_completion_declared"], "skipped_unit_ids", [prior.VEHICLE]),
                              (rows["shooting_phase_completed"], "skipped_unit_ids", [prior.VEHICLE, prior.DEEP]),
                              (result[1], "actor_id", A), (result[2], "selected_option_id", "normal_move"),
                              (rows["movement_activation_completed"], "movement_inches", 1),
                              (result[3]["payload"], "submission_kind", "use_stratagem"),
                              (rows["stratagem_window_declined"], "player_id", B),
                              (result[4], "selected_option_id", prior.VEHICLE),
                              (result[5], "selected_option_id", "snap"),
                              (rows["shooting_type_selection_requested"], "source_decision_result_id", "old"),
                              (rows["shooting_declaration_requested"], "target_candidate_count", 5)])

    def test_all_pairs_targets_profiles_and_visibility_even_with_matching_copies(self):
        self.before("reply")
        _, page, delta = self.pages[A]["reply"]
        view = page["projection"]
        p = view["pending_proposal"]
        view["pending_decision"]["payload"]["proposal_request"] = p
        delta["events"][-2]["payload"]["payload"]["proposal_request"] = p
        rows = p["target_candidates"]
        legal = next(c for c in rows if c["is_legal"])
        excluded = next(c for c in rows if c["target_unit_instance_id"] == prior.DEEP)
        binding = excluded["weapon_ability_selection_context"]
        profiles = binding["target_profiles"]
        weapons = p["available_weapons"]
        self.reject("reply", [(p, "target_candidates", rows[:-1]), (p, "target_candidates", rows[:-1] + [rows[0]]),
                              (weapons[0], "weapon_instance_id", weapons[1]["weapon_instance_id"]),
                              (weapons[0], "model_instance_id", weapons[1]["model_instance_id"]),
                              (excluded, "violation_code", "hidden"), (excluded, "is_legal", True),
                              (excluded, "target_unit_instance_id", SHOOTER), (excluded, "shooting_types", ["normal"]),
                              (excluded, "target_in_range_model_ids", [prior.MODELS[TARGET][0]]),
                              (legal, "target_visible_model_ids", []), (legal, "visibility_cache_key", "stale"),
                              (legal, "shooting_types", ["snap"]), (legal, "observer_model_id", "alien"),
                              (binding, "target_profiles", profiles[:-1]), (binding, "source_request_id", "different"),
                              (profiles[1], "weapon_profile", {}), (profiles[1], "target_unit_instance_id", TARGET)])

    def test_reply_recheck_refuses_new_revision_or_changed_history(self):
        self.before("verify")
        original = self.path.with_suffix(".matrix-reply.json").read_bytes()
        meta, page, delta = self.pages[B]["reply"]
        for item in (meta, page, page["projection"], delta):
            item.update(projection_state_hash="e" * 64)
        with self.assertRaisesRegex(SystemExit, "changed during review"):
            self.observe("reply")
        self.assertEqual(self.path.with_suffix(".matrix-reply.json").read_bytes(), original)

    def test_viewer_scope_event_retention_points_and_turn(self):
        self.before("reply")
        meta, page, delta = self.pages[B]["reply"]
        view = page["projection"]
        events = delta["events"]
        self.reject("reply", [(meta, "server_contract_version", "49.3.0"), (meta["visibility"], "player_id", A),
                              (page, "event_cursor", "stale"), (delta, "has_more", True), (delta, "resync_required", True),
                              (delta, "supplied_cursor", self.pages[A]["reply"][2]["supplied_cursor"]),
                              (delta, "next_cursor", self.pages[A]["reply"][2]["next_cursor"]),
                              (events[0], "event_id", self.pages[B]["hold"][2]["events"][0]["event_id"]),
                              (events[0], "sequence_number", 0), (events[-1], "event_type", "dice_rolled"),
                              (view, "viewer_player_id", A), (view, "active_player_id", A), (view, "battle_round", 1),
                              (view["public_command_point_ledgers"][0], "command_points", 3),
                              (view["public_command_point_ledgers"][1]["transactions"][1], "amount", 0),
                              (view["public_victory_point_ledgers"][0], "victory_points", False),
                              (view, "public_stratagem_use_records", [{}]),
                              (view["model_display_by_id"][prior.MODELS[TARGET][0]], "wounds_remaining", 1)])

    def test_wrong_shot_pool_or_automatic_resolution(self):
        self.before("verify")
        events = self.pages[A]["verify"][2]["events"]
        record, accepted, target, auto, evidence, group, chosen, attested = [e["payload"] for e in events[:8]]
        body = record["result"]["payload"]
        shot, = body["declarations"]
        pool, = accepted["attack_pools"]
        self.reject("verify", [(record["request"], "request_id", "stale"), (body, "declarations", []),
                               (body, "declarations", [shot, shot]), (shot, "weapon_instance_id", A + "-copy-2"),
                               (shot, "attacker_model_instance_id", prior.MODELS[SHOOTER][1]),
                               (shot, "target_unit_instance_id", prior.DEEP), (pool, "attacks", 3),
                               (pool, "weapon_selection_context", {}), (accepted, "attack_pools", [pool, pool]),
                               (target, "actor_id", A), (auto["result"], "selected_option_id", "stale"),
                               (evidence, "result_id", "old"), (group["payload"], "group_ids", []),
                               (chosen["result"]["payload"]["gathered_group"], "pool_indices", [1]),
                               (attested, "request_id", "stale")])

    def test_kept_rolls_free_decline_and_real_allocations(self):
        self.before("verify")
        events = self.pages[B]["verify"][2]["events"]
        dice = [e for e in events if e["event_type"] == "dice_rolled"]
        kept = [e["payload"] for e in events if e["event_type"] == "stratagem_window_declined"]
        choices = [e["payload"] for e in events if e["event_type"] == "decision_recorded"]
        allocation = choices[-1]
        self.reject("verify", [(dice[0]["payload"]["spec"], "actor_id", A), (dice[1]["payload"], "total", 7),
                               (dice[-1]["payload"]["spec"], "roll_type", "attack_sequence.hit"),
                               (choices[3]["result"], "selected_option_id", "use_stratagem"),
                               (choices[3]["request"]["payload"]["opportunity_window"], "anchor_event_ids", []),
                               (kept[0], "result_id", "old"), (kept[-1], "player_id", B),
                               (allocation["result"], "actor_id", B),
                               (allocation["result"], "selected_option_id", prior.MODELS[SHOOTER][0]),
                               (allocation["request"]["payload"], "legal_model_ids", [])])

    def test_no_extra_actions_damage_casualty_or_board_change(self):
        self.before("verify")
        _, page, delta = self.pages[B]["verify"]
        events = delta["events"]
        view = page["projection"]
        models = view["battlefield_view"]["authoritative"]["models_by_id"]
        rows = {e["event_type"]: e["payload"] for e in events}
        damage = rows["attack_sequence_step"]["payload"]["damage_application"]
        casualty = rows["model_destroyed"]
        self.reject("verify", [(damage, "wounds_lost", 2), (damage, "destroyed", False),
                               (casualty, "damage_event_id", "unrelated"), (casualty["removal_record"], "source_step", "move"),
                               (casualty["destroyed_model_placement"]["pose"]["position"], "x", 30),
                               (models[prior.MODELS[prior.VEHICLE][0]]["pose"]["position"], "x_inches", 2),
                               (view["model_display_by_id"][prior.MODELS[TARGET][0]], "wounds_remaining", 1),
                               (rows["attack_sequence_completed"], "attacker_player_id", A),
                               (rows["shooting_phase_completed"], "skipped_unit_ids", [SHOOTER]),
                               (view["pending_decision"], "options", []), (view, "battle_round", 2),
                               (view["public_command_point_ledgers"][0], "command_points", 4),
                               (events[-1], "event_type", "decision_recorded"), (delta, "events", events + [events[-1]])])

    def test_individually_valid_histories_must_agree_on_dice(self):
        self.pages[A] = Journal(A, self.players[A], volley.MISSES).pages
        self.before("verify")
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            self.observe("verify")

    def test_transport_and_path_failures_hide_private_values(self):
        for args in (["--bad-" + prior.SESSION], ["--verify", "private"], ["--reply", str(self.path), prior.SESSION]):
            with self.assertRaises(SystemExit) as caught:
                check.run(args)
            self.assertNotIn(prior.SESSION, str(caught.exception))
        self.http.assert_not_called()
        self.before("hold")
        with patch.dict(os.environ, {check.match.TOKENS[B]: "test-" + A}), self.assertRaises(SystemExit):
            self.observe("hold")
        self.http.assert_not_called()
        self.http.return_value.getresponse.side_effect = OSError(prior.SESSION + " test-player-a")
        with self.assertRaises(SystemExit) as caught:
            check.run(["--hold", str(self.path)])
        self.assertNotIn(prior.SESSION, str(caught.exception))
        self.assertNotIn("test-player", str(caught.exception))


if __name__ == "__main__":
    unittest.main()
