"""Synthetic Ranger shooting controls. No server, credentials or game process."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

helpers = Path(__file__).resolve().parent
rifle = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p5_rifle.py")))
bf = SimpleNamespace(**runpy.run_path(str(helpers / "test_prepare_p4_focus.py")))
flitting = SimpleNamespace(**runpy.run_path(str(helpers / "test_prepare_p4_flitting.py")))
prior = SimpleNamespace(**runpy.run_path(str(helpers / "test_prepare_p5_declaration.py")))
focus, core = rifle.focus, rifle.core
A, B, UNIT, ENEMY, FORGE = rifle.A, rifle.B, rifle.UNIT, rifle.ENEMY, rifle.FORGE
GAME = "p5rifle-" + "a" * 32
SESSION = "session-" + GAME
CTX = dict(game_id=GAME, battle_round=1, active_player_id=A, phase="shooting")
RIFLE, PISTOL = "000000592:long-rifle:standard", "000000592:shuriken-pistol:standard"
REVS = {A: 95, B: 71}


def shooting(viewer):
    view = prior.shooting(viewer)
    with patch.object(bf.bf, "POINTS", rifle.MOVED):
        view.update(game_id=GAME, battlefield_view=bf.board(),
                    public_command_point_ledgers=[dict(player_id=p, command_points=1) for p in (A, B)])
    request = view["pending_decision"]
    request["payload"].update(CTX)
    request["options"][0].update(option_id=UNIT, payload=dict(unit_instance_id=UNIT))
    request["options"][1]["payload"].update(CTX, skipped_unit_ids=[UNIT])
    return view


def source(viewer):
    return dict(unit_instance_id=UNIT, source_decision_request_id="shooter-" + viewer,
                source_decision_result_id="result-" + viewer)


def setup():
    with patch.dict(bf.fixture.__globals__, GAME=GAME), patch.object(bf.bf, "POINTS", rifle.POINTS):
        grant, move, events = bf.fixture(A)
    ambush = shooting(A)
    ambush.update(pending_decision=flitting.ambush(A, GAME))
    normal = shooting(A)
    request = normal["pending_decision"]
    ctx = dict(CTX, **source(A))
    request.update(decision_type="select_shooting_type", request_id="type", payload=dict(ctx, legal_shooting_types=["normal"]),
                   options=[dict(option_id="normal", payload=dict(ctx, submission_kind="select_shooting_type",
                                                                  shooting_type="normal"))])
    return [(67, grant), (71, move), (81, ambush), (84, shooting(A)), (87, normal)], events


def pending(viewer):
    view = shooting(viewer)
    request = prior.pending(viewer)["pending_decision"]
    p = request["payload"]["proposal_request"]
    request["interaction"]["selected_entity_ids"] = [UNIT]
    p.update(CTX, **source(viewer), ruleset_descriptor_hash="7" * 64, available_weapons=[], target_candidates=[])
    for i in range(5):
        for profile_id in (RIFLE, PISTOL):
            legal = i == 0 and profile_id == RIFLE
            model = f"ranger-{i}"
            profile = dict(profile_id=profile_id, attack_profile=dict(fixed_attacks=1, dice_expression=None),
                           keywords=["Heavy", "Precision"] if profile_id == RIFLE else ["Pistol"])
            key = f"{model}-{profile_id}"
            weapon = dict(weapon_instance_id=key, weapon_profile_id=profile_id, model_instance_id=model,
                          wargear_id=profile_id.rsplit(":", 1)[0], weapon_profile=profile)
            binding = dict(source_request_id=request["request_id"], weapon_instance_id=key,
                           target_profiles=[dict(target_unit_instance_id=ENEMY, weapon_profile=deepcopy(profile))])
            witness = dict(observer_model_id=model, unit_visible=True, visible_model_ids=[FORGE], target_model_ids=[FORGE],
                           los_cache_key=p["visibility_cache_key"], ruleset_descriptor_hash=p["ruleset_descriptor_hash"],
                           model_records=[dict(target_model_id=FORGE, model_visible=True)])
            candidate = dict(weapon_instance_id=key, weapon_profile_id=profile_id, attacker_unit_instance_id=UNIT,
                             target_unit_instance_id=ENEMY, required_weapon_ability_selections=[], hit_roll_modifier=0,
                             weapon_ability_selection_context=binding, visibility_cache_key=p["visibility_cache_key"],
                             is_legal=legal, shooting_types=["normal"] if legal else [],
                             violation_code=None if legal else "out_of_range", observer_model_id=model if legal else None,
                             target_visible_model_ids=[FORGE] if legal else [], target_in_range_model_ids=[FORGE] if legal else [],
                             line_of_sight_witness=witness if legal else None)
            p["available_weapons"].append(weapon)
            p["target_candidates"].insert(0, candidate)
    view.update(pending_decision=request, pending_proposal=deepcopy(p))
    return view


def fixture(viewer):
    before = pending(viewer)
    request, p = before["pending_decision"], before["pending_proposal"]
    issued = deepcopy(rifle.ranger.decision(request))
    identity = dict(request_id=issued["request_id"], result_id="accepted-" + viewer)
    link = dict(proposal_request_id=issued["request_id"], visibility_cache_key=p["visibility_cache_key"])
    physical = dict(attacker_model_instance_id="ranger-0", weapon_instance_id="ranger-0-" + RIFLE, weapon_profile_id=RIFLE,
                    wargear_id="000000592:long-rifle", target_unit_instance_id=ENEMY, firing_deck_source_unit_instance_id=None,
                    firing_deck_source_model_instance_id=None)
    shot = dict(physical, shooting_type="normal", selected_weapon_ability_ids=[])
    answer = dict(link, **source(viewer), proposal_kind="shooting_declaration", player_id=A, battle_round=1,
                  declarations=[shot], firing_deck_selection=None)
    result = dict(identity, actor_id=A, decision_type=issued["decision_type"],
                  selected_option_id="submit_parameterized_payload", payload=answer)
    record = dict(request=issued, result=result)
    heavy = dict(modifier_id="declaration:weapon-ability:heavy", source_id="weapon-ability:heavy",
                 operation="add", operand=1, priority=0)
    pool = dict(deepcopy(shot), attacks=1, hit_roll_modifier=1, hit_roll_modifiers=[heavy],
                weapon_profile=deepcopy(p["available_weapons"][0]["weapon_profile"]),
                weapon_selection_context=deepcopy(p["target_candidates"][-1]["weapon_ability_selection_context"]),
                target_visible_model_ids=[FORGE], target_in_range_model_ids=[FORGE])
    history = dict(identity, player_id=A, unit_instance_id=UNIT, battle_round=1, active_player_id=A, phase="shooting")
    accepted = dict(CTX, **identity, **link, unit_instance_id=UNIT, attack_pools=[pool], phase_body_status="declaration_accepted",
                    ranged_attack_history_record=history, ineligible_unit_instance_ids=[], one_shot_weapon_use_records=[])
    group = dict(group_id="group", target_unit_instance_id=ENEMY, total_attacks=1, pool_indices=[0],
                 contributions=[dict(physical, pool_index=0, attacks=1)])
    with patch.dict(prior.automatic_choice.__globals__, GAME=GAME, UNITS=focus.UNITS):
        auto = [*prior.automatic_choice("select_resolve_target_unit", "resolve-target:" + ENEMY),
                *prior.automatic_choice("select_attack_weapon_group", "group", group)]
    dice = dict(roll_id="die-" + viewer, values=[4], total=4, source="rng",
                spec=dict(actor_id=A, roll_type="attack_sequence.hit", reroll_forbidden_rule_ids=[],
                          expression=dict(quantity=1, sides=6, modifier=0),
                          reason=f"Hit roll for {RIFLE} attack attack-sequence:pool-001:attack-001"))
    after = shooting(viewer)
    offered = prior.window(viewer, True)["pending_decision"]
    offered["options"][0]["option_id"] = "use-stratagem:command-reroll:target:" + UNIT
    ctx = offered["payload"]["stratagem_context"]
    ctx.update(CTX)
    state = dict(original_result=deepcopy(dice), current_values=[4], current_total=4, rerolls=[], result_override=None)
    ctx["trigger_payload"].update(affected_unit_instance_id=UNIT, source_phase="shooting", roll_id=dice["roll_id"],
                                  roll_type="attack_sequence.hit", dice_roll_state=state)
    after.update(pending_decision=offered, projection_state_hash="9" * 64)
    events = [dict(event_type="decision_recorded", payload=record),
              dict(event_type="shooting_declaration_accepted", payload=accepted), *auto,
              dict(event_type="dice_rolled", payload=dice),
              dict(event_type="decision_requested", payload=deepcopy(rifle.ranger.decision(offered)))]
    for i, event in enumerate(events):
        event["event_id"] = f"{viewer}-{i}"
    return SimpleNamespace(before=before, after=after, events=events, pool=pool, shot=shot, dice=dice, offered=offered)


class RifleTests(unittest.TestCase):
    def setUp(self):
        self.steps, self.grant_events = setup()
        self.players = {viewer: fixture(viewer) for viewer in (A, B)}
        self.a, self.b = self.players.values()
        self.stage, self.reads = 0, []
        self.start = self.enterContext(patch.object(focus, "start", return_value=(SESSION, 67, A + "-grant")))
        self.sent = self.enterContext(patch.object(core, "command", side_effect=self.command))
        self.enterContext(patch.object(core, "projection", side_effect=self.projection))
        self.enterContext(patch.object(core, "request", side_effect=self.metadata))
        self.enterContext(patch.object(rifle.multi, "viewer_events", side_effect=self.events))

    def command(self, session, actor, revision, body, request):
        self.assertLess(self.stage, len(self.steps), "only the client may submit the declaration")
        rev, view = self.steps[self.stage]
        self.assertEqual((session, actor, revision, request), (SESSION, A, rev, view["pending_decision"]["request_id"]))
        if self.stage == 1:
            paths = body["payload"]["witness"]["model_paths"]
            self.assertEqual(body["submission_kind"], "parameterized_payload")
            self.assertEqual(body["payload"]["proposal_request_id"], request)
            self.assertEqual(len(paths), 5)
            for i, (start, end) in enumerate(zip(rifle.POINTS[A], rifle.MOVED[A], strict=True)):
                self.assertEqual(paths[i], dict(model_id=f"ranger-{i}", poses=[
                    rifle.ranger.pose(*start), rifle.ranger.pose(*end)]))
        else:
            option = {0: focus.GRANT, 2: rifle.decl.DECLINE, 3: UNIT, 4: "normal"}[self.stage]
            self.assertEqual(body, dict(submission_kind="finite_option", option_id=option))
        self.stage += 1

    def projection(self, session, viewer):
        self.assertEqual(session, SESSION)
        if self.stage < len(self.steps):
            self.assertEqual(viewer, A)
            return self.steps[self.stage]
        game = self.players[viewer]
        return (REVS[viewer], game.before) if self.stage == len(self.steps) else (REVS[viewer] + len(game.events), game.after)

    def metadata(self, viewer, path):
        self.assertEqual(path, "/sessions/" + SESSION)
        revision, view = self.projection(SESSION, viewer)
        meta = prior.metadata(view, revision)
        request = view["pending_decision"]
        status = dict(stage="battle", status_kind="waiting_for_decision", actor_id=A,
                      pending_request_id=request["request_id"], decision_type=request["decision_type"])
        meta.update(game_id=GAME, session_id=SESSION, terminal_reason=None, lifecycle_status=status)
        return meta

    def events(self, session, viewer, old, row, view):
        self.assertEqual((session, old["cursor"]), (SESSION, "cursor-" + viewer))
        if self.stage == 1:
            self.assertEqual((viewer, old["revision"], row["revision"]), (A, 67, 71))
            return self.grant_events
        self.assertEqual((self.stage, old["revision"]), (len(self.steps) + 1, REVS[viewer]))
        self.reads.append(viewer)
        return self.players[viewer].events

    def prepare(self):
        saved = json.loads(json.dumps(rifle.prepare()))
        self.start.assert_called_once_with(prefix="p5rifle-", points=rifle.POINTS)
        self.assertEqual(self.stage, 5)
        self.stage += 1
        return saved

    def test_one_rifle_both_histories_and_no_other_commands(self):
        saved = self.prepare()
        self.assertNotEqual(saved["baseline"][A]["expected"], saved["baseline"][B]["expected"])
        rifle.verify(saved)
        self.assertEqual(self.reads, [A, B])
        self.assertEqual(self.sent.call_count, 5)

    def test_reject_bad_grant_before_moving(self):
        self.grant_events[1]["payload"]["persisting_effects"].pop()
        with self.assertRaises(SystemExit):
            rifle.prepare()
        self.assertEqual(self.sent.call_count, 1)

    def test_swapped_lead_ranger_at_shooting(self):
        models = self.steps[-2][1]["battlefield_view"]["authoritative"]["models_by_id"]
        lead, other = models["ranger-0"], models["ranger-2"]
        lead["pose"], other["pose"] = other["pose"], lead["pose"]
        with self.assertRaises(SystemExit):
            rifle.prepare()
        self.assertEqual(self.sent.call_count, len(self.steps) - 2)

    def test_wrong_ambush_target_before_decline(self):
        offer = self.steps[2][1]["pending_decision"]
        use, = (o["payload"] for o in offer["options"] if o["option_id"] != rifle.decl.DECLINE)
        use["target_binding"]["target_unit_instance_id"] = ENEMY
        with self.assertRaises(SystemExit):
            rifle.prepare()
        self.assertEqual(self.sent.call_count, 2)

    def test_wrong_source_or_rifle_context(self):
        view = self.b.before
        p, request = view["pending_proposal"], view["pending_decision"]
        weapon, candidate = p["available_weapons"][0], p["target_candidates"][-1]
        cases = [(weapon, "model_instance_id", "ranger-1"), (candidate, "observer_model_id", "ranger-2"),
                 (candidate, "target_unit_instance_id", UNIT), (candidate, "weapon_profile_id", PISTOL),
                 (candidate["weapon_ability_selection_context"], "source_request_id", "declare-" + A),
                 (candidate["weapon_ability_selection_context"], "weapon_instance_id", "another"),
                 (candidate["line_of_sight_witness"], "los_cache_key", "stale"),
                 (candidate["line_of_sight_witness"], "target_model_ids", ["other"]),
                 (candidate["line_of_sight_witness"]["model_records"][0], "model_visible", False),
                 (p["target_candidates"][0], "is_legal", True), (candidate, "hit_roll_modifier", 1)]
        for holder, key, value in cases:
            with self.subTest(key=key), patch.dict(holder, {key: value}), self.assertRaises(SystemExit):
                request["payload"]["proposal_request"] = deepcopy(p)
                rifle.declaration(view, request)

    def test_wrong_shooter(self):
        self.steps[-1][1]["pending_decision"]["payload"]["source_decision_request_id"] = "stale"
        with self.assertRaises(SystemExit):
            rifle.prepare()
        self.assertEqual(self.sent.call_count, len(self.steps) - 1)

    def test_drift_in_second_inventory(self):
        self.b.before["pending_proposal"]["available_weapons"].pop()
        with self.assertRaises(SystemExit):
            rifle.prepare()
        self.assertEqual(self.sent.call_count, 5)

    def test_swapped_receipt(self):
        saved = self.prepare()
        saved["baseline"][B] = saved["baseline"][A]
        with self.assertRaises(SystemExit):
            rifle.verify(saved)
        self.assertFalse(self.reads)

    def test_wrong_history(self):
        saved = self.prepare()
        self.b.events[:] = deepcopy(self.a.events)
        with self.assertRaises(SystemExit):
            rifle.verify(saved)

    def test_changed_attack_or_wrong_physical_copy(self):
        saved = self.prepare()
        for holder, key, value in (
            (self.a.shot, "weapon_instance_id", "ranger-1-" + RIFLE),
            (self.b.shot, "attacker_model_instance_id", "ranger-4"),
            (self.a.pool, "target_visible_model_ids", ["other"]),
            (self.b.pool, "attacks", True),
            (self.b.pool, "hit_roll_modifier", True),
            (self.b.pool["weapon_profile"]["attack_profile"], "fixed_attacks", 2),
            (self.b.pool["weapon_selection_context"], "source_request_id", "wrong"),
            (self.a.events[4]["payload"], "result_id", "stale"),
            (self.b.dice["spec"], "reason", "unrelated"),
        ):
            with self.subTest(key=key), patch.dict(holder, {key: value}), self.assertRaises(SystemExit):
                rifle.verify(saved)

    def test_heavy_is_recorded_only_at_declaration(self):
        saved = self.prepare()
        effect = self.b.pool["hit_roll_modifiers"][0]
        for holder, key, value in (
            (self.a.pool, "hit_roll_modifier", 0),
            (self.a.pool, "hit_roll_modifiers", []),
            (self.b.pool, "hit_roll_modifiers", [effect, effect]),
            (effect, "source_id", "other"),
            (effect, "operation", "set"),
            (effect, "operand", True),
        ):
            with self.subTest(key=key), patch.dict(holder, {key: value}), self.assertRaises(SystemExit):
                rifle.verify(saved)

    def test_stale_next_request_or_extra_decision(self):
        saved = self.prepare()
        with patch.dict(self.a.offered, request_id="declare-" + A), self.assertRaises(SystemExit):
            rifle.verify(saved)
        self.b.events.append(deepcopy(self.b.events[0]))
        with self.assertRaises(SystemExit):
            rifle.verify(saved)
        self.assertEqual(self.sent.call_count, 5)

    def test_changed_board_or_cp(self):
        saved = self.prepare()
        rows = self.b.after["battlefield_view"]["authoritative"]["models_by_id"]
        with patch.dict(rows[FORGE]["pose"]["position"], x_inches=40), self.assertRaises(SystemExit):
            rifle.verify(saved)
        self.a.after["public_command_point_ledgers"][0]["command_points"] = 0
        with self.assertRaises(SystemExit):
            rifle.verify(saved)


if __name__ == "__main__":
    unittest.main()
