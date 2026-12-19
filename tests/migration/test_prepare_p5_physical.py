"""Synthetic checks for duplicate weapon selection. No host or live session."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).resolve().parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_physical.py")))
oval = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p3_oval.py")))
prior = SimpleNamespace(**runpy.run_path(str(check.oval.helpers / "test_prepare_p5_declaration.py")))
A, B = oval.A, oval.B
GAME = "p5physical-" + "a" * 32
SESSION = "session-" + GAME
UNIT, MODEL = oval.UNIT, oval.MODEL
ENEMY, TARGET = prior.UNITS[B], prior.MODELS[B]
CTX = dict(game_id=GAME, battle_round=1, active_player_id=A, phase="shooting")
GEAR = "000002638:ectoplasma-cannon"
PROFILE = GEAR + ":standard"
EXPRESSION = dict(quantity=1, sides=3, modifier=0)
COPIES = ["z-last", "a-first", "m-middle"]
REVS = {A: 94, B: 71}


def view(player, kind):
    v = oval.movement(player)
    v.update(game_id=GAME, current_battle_phase="shooting",
             public_command_point_ledgers=[dict(player_id=p, command_points=1, transactions=[]) for p in (A, B)])
    request = v["pending_decision"]
    source = dict(source_decision_request_id="shooter-" + player, source_decision_result_id="result-" + player,
                  unit_instance_id=UNIT)
    if kind == "shooter":
        request = prior.shooting(player)["pending_decision"]
        request["payload"].update(CTX)
        request["options"][0].update(option_id=UNIT, payload=dict(unit_instance_id=UNIT))
        request["options"][1]["payload"].update(CTX, skipped_unit_ids=[UNIT])
    elif kind in ("before", "after"):
        request = prior.window(player, kind == "after")["pending_decision"]
        ctx = request["payload"]["stratagem_context"]
        ctx.update(CTX)
        trigger = ctx["trigger_payload"]
        if kind == "before":
            trigger.update(selected_unit_instance_id=UNIT)
            trigger["shooting_unit_selection"].update(unit_instance_id=UNIT)
        else:
            trigger.update(affected_unit_instance_id=UNIT)
            request["options"][0].update(option_id="use-stratagem:command-reroll:target:" + UNIT)
    elif kind == "normal":
        request = prior.normal()["pending_decision"]
        request["payload"].update(CTX, **source)
        request["options"][0]["payload"].update(CTX, **source)
    else:
        v.update(offer(player, source))
        return v
    v["pending_decision"] = request
    return v


def offer(player, source):
    base = prior.pending(player)
    request, p = base["pending_decision"], base["pending_proposal"]
    request["interaction"].update(selected_entity_ids=[UNIT])
    p.update(CTX, **source, ruleset_descriptor_hash="9" * 64)
    p["available_weapons"], p["target_candidates"] = [], []
    for copy in COPIES:
        profile = dict(profile_id=PROFILE, attack_profile=dict(fixed_attacks=None, dice_expression=deepcopy(EXPRESSION)))
        binding = dict(weapon_instance_id=copy, source_request_id=request["request_id"],
                       target_profiles=[dict(target_unit_instance_id=ENEMY, weapon_profile=deepcopy(profile))])
        witness = dict(observer_model_id=MODEL, unit_visible=True, visible_model_ids=[TARGET], target_model_ids=[TARGET],
                       los_cache_key=p["visibility_cache_key"], ruleset_descriptor_hash=p["ruleset_descriptor_hash"])
        p["available_weapons"].append(dict(weapon_instance_id=copy, weapon_profile_id=PROFILE, wargear_id=GEAR,
                                           model_instance_id=MODEL, weapon_profile=profile))
        p["target_candidates"].insert(0, dict(weapon_instance_id=copy, weapon_profile_id=PROFILE,
            is_legal=True, shooting_types=["normal"], violation_code=None, attacker_unit_instance_id=UNIT,
            target_unit_instance_id=ENEMY, observer_model_id=MODEL, target_visible_model_ids=[TARGET],
            target_in_range_model_ids=[TARGET], required_weapon_ability_selections=[], visibility_cache_key=p["visibility_cache_key"],
            weapon_ability_selection_context=binding, line_of_sight_witness=witness))
    request["payload"]["proposal_request"] = deepcopy(p)
    return dict(pending_decision=request, pending_proposal=p)


def metadata(v, rev):
    meta = prior.metadata(v, rev)
    request = v["pending_decision"]
    meta["visibility"].update(delay_revisions=0, may_mutate_lifecycle=False, omniscient=False, may_submit_decision=True)
    status = dict(stage="battle", status_kind="waiting_for_decision", actor_id=A,
                  pending_request_id=request["request_id"], decision_type=request["decision_type"])
    meta.update(session_id=SESSION, game_id=GAME, last_activity_at=None, lifecycle_status=status, terminal_reason=None)
    return meta


def issued(request):
    return deepcopy({k: request[k] for k in ("request_id", "decision_type", "actor_id", "payload", "options")})


def history(player):
    before = view(player, "pending")
    request, proposal = before["pending_decision"], before["pending_proposal"]
    identity = dict(request_id=request["request_id"], result_id="submitted-" + player)
    result = dict(identity, actor_id=A, decision_type="submit_shooting_declaration",
                  selected_option_id="submit_parameterized_payload")
    link = dict(unit_instance_id=UNIT, proposal_request_id=request["request_id"], visibility_cache_key="cache-" + player)
    rows, pools, contributions = [], [], []
    for i, copy in enumerate(("z-last", "m-middle")):
        item = dict(weapon_instance_id=copy, attacker_model_instance_id=MODEL, target_unit_instance_id=ENEMY,
                    weapon_profile_id=PROFILE, wargear_id=GEAR, firing_deck_source_model_instance_id=None,
                    firing_deck_source_unit_instance_id=None)
        contributions.append(dict(item, pool_index=i, attacks=0))
        rows.append(dict(item, selected_weapon_ability_ids=[], shooting_type="normal"))
        binding = proposal["target_candidates"][2 - 2 * i]["weapon_ability_selection_context"]
        pools.append(dict(rows[i], target_visible_model_ids=[TARGET], target_in_range_model_ids=[TARGET],
                          attacks=0, pending_attack_count_bonus=0, weapon_selection_context=deepcopy(binding),
                          weapon_profile=deepcopy(proposal["available_weapons"][2 * i]["weapon_profile"])))
    result["payload"] = dict(link, proposal_kind="shooting_declaration", player_id=A, battle_round=1,
                             declarations=rows, source_decision_request_id="shooter-" + player,
                             source_decision_result_id="result-" + player, firing_deck_selection=None)
    log = dict(identity, player_id=A, unit_instance_id=UNIT, battle_round=1, active_player_id=A, phase="shooting")
    accepted = dict(CTX, **identity, **link, phase_body_status="declaration_accepted", attack_pools=pools,
                    one_shot_weapon_use_records=[], ineligible_unit_instance_ids=[], ranged_attack_history_record=log)
    group = dict(group_id="group", pool_indices=[0, 1], total_attacks=0,
                 target_unit_instance_id=ENEMY, contributions=contributions)
    auto = [*prior.automatic_choice("select_resolve_target_unit", "resolve-target:" + ENEMY),
            *prior.automatic_choice("select_attack_weapon_group", "group", group)]
    for i in (0, 3):
        auto[i]["payload"]["payload"].update(game_id=GAME, attacking_unit_instance_id=UNIT)
        auto[i + 1]["payload"]["request"] = deepcopy(auto[i]["payload"])
    delta = prior.events()
    dice, count = delta["events"][-3:-1]
    dice["payload"]["spec"].update(expression=deepcopy(EXPRESSION))
    count["payload"]["roll_state"]["original_result"] = deepcopy(dice["payload"])
    scope = "ranged-gather:attack-sequence:pool-001:z-last"
    count["payload"].update(scope_id=scope)
    after = view(player, "after")
    pending = after["pending_decision"]
    pending["payload"]["stratagem_context"]["trigger_payload"].update(
        roll_id="count-roll", roll_type="number_of_attacks_roll", source_phase="shooting",
        dice_roll_state=deepcopy(count["payload"]["roll_state"]), ranged_attack_count_scope_id=scope)
    events = [dict(event_type="decision_recorded", payload=dict(request=issued(request), result=result)),
              dict(event_type="shooting_declaration_accepted", payload=accepted), *auto, dice, count,
              dict(event_type="decision_requested", payload=issued(pending))]
    for index, event in enumerate(events, 1):
        event.update(sequence_number=REVS[player] + index, event_id=f"{player}-{index}")
    delta.update(game_id=GAME, session_id=SESSION, from_revision=REVS[player], to_revision=REVS[player] + len(events),
                 events=events, supplied_cursor="cursor-" + player, projection_state_hash=after["projection_state_hash"])
    return after, delta


class PhysicalCannons(unittest.TestCase):
    def setUp(self):
        self.command = self.enterContext(patch.object(check.core, "command"))
        self.read = self.enterContext(patch.object(check.core, "projection"))
        self.get = self.enterContext(patch.object(check.core, "request"))
        self.before = {p: view(p, "pending") for p in (A, B)}
        self.after = {p: history(p) for p in (A, B)}

    def prepare(self):
        setup = [(81, view(A, "shooter")), (86, view(A, "before")), (90, view(A, "normal"))]
        reads = setup + [(REVS[p], self.before[p]) for p in (A, B)]
        self.read.side_effect = reads
        self.get.side_effect = [metadata(v, rev) for rev, v in reads]
        with patch.object(check.rect, "prepare", return_value=SESSION) as create:
            saved = check.prepare()
        create.assert_called_once_with(equipment=check.configure)
        self.assertEqual(self.command.call_args_list, [
            call(SESSION, A, rev, dict(submission_kind="finite_option", option_id=option), v["pending_decision"]["request_id"])
            for (rev, v), option in zip(setup, (UNIT, prior.DECLINE, "normal"), strict=True)])
        self.command.reset_mock()
        return saved

    def verify(self, saved):
        replies, reads = [], []
        for p in (A, B):
            v, delta = self.after[p]
            rev = delta["to_revision"]
            reads.append((rev, v))
            replies.extend((metadata(v, rev), delta))
        self.read.reset_mock()
        self.get.reset_mock()
        self.read.side_effect, self.get.side_effect = reads, replies
        check.verify(saved)

    def test_config_reuses_oval_poses_and_selects_the_forgefiend_to_remain_stationary(self):
        config = dict(game_id=oval.GAME)
        with patch.object(check.oval, "configure") as configure:
            check.configure(dict(config=config))
        configure.assert_called_once()
        self.assertEqual(config["game_id"], GAME)
        self.assertEqual(check.rect.POSES[A], (11.5, 58, 0))
        move = oval.movement(A)
        move.update(game_id=GAME)
        action = deepcopy(move)
        action["pending_decision"].update(request_id="action", decision_type="select_movement_action",
            options=[dict(option_id="normal_move"), dict(option_id="remain_stationary")])
        steps = [(A, rev, v, v["pending_decision"])
                 for rev, v in ((74, move), (77, action), (81, view(A, "shooter")))]
        with patch.dict(check.rect.prepare.__globals__, create=lambda **kwargs: SESSION), \
                patch.object(check.rect.flow, "current", side_effect=steps):
            self.assertEqual(check.rect.prepare(equipment=check.configure), SESSION)
        self.assertEqual(self.command.call_args_list, [
            call(SESSION, A, 74, dict(submission_kind="finite_option", option_id=UNIT), "move-" + A),
            call(SESSION, A, 77, dict(submission_kind="finite_option", option_id="remain_stationary"), "action")])

    def test_declaration_with_a_different_shooter_is_never_submitted_or_saved(self):
        p = self.before[A]["pending_proposal"]
        p.update(source_decision_result_id="other")
        self.before[A]["pending_decision"]["payload"]["proposal_request"] = deepcopy(p)
        with self.assertRaisesRegex(SystemExit, "stale declaration source"):
            self.prepare()
        self.assertEqual([c.args[3]["option_id"] for c in self.command.call_args_list], [UNIT, prior.DECLINE, "normal"])

    def test_client_only_declaration_and_two_independent_read_only_histories(self):
        saved = self.prepare()
        self.verify(saved)
        self.assertEqual(self.read.call_args_list, [call(SESSION, p) for p in (A, B)])
        self.assertEqual(self.get.call_args_list, [call(p, f"/sessions/{SESSION}" + suffix)
                         for p in (A, B) for suffix in ("", f"/events?cursor=cursor-{p}&limit=500")])
        self.command.assert_not_called()

    def test_reversed_candidates_join_by_copy_and_all_three_must_be_eligible(self):
        v = self.before[B]
        request, p = v["pending_decision"], v["pending_proposal"]
        result = check.declaration(v, request)
        self.assertEqual([r["weapon_instance_id"] for r in result["declarations"]], ["z-last", "m-middle"])
        weapons, candidates = p["available_weapons"], p["target_candidates"]
        for element, drift in (
            (weapons[1], dict(weapon_instance_id=COPIES[0])), (weapons[1], dict(weapon_profile_id="other")),
            (weapons[2], dict(firing_deck_source_unit_instance_id="borrowed")),
            (candidates[1], dict(is_legal=False)), (candidates[0], dict(weapon_instance_id=COPIES[0])),
            (candidates[1]["weapon_ability_selection_context"], dict(weapon_instance_id=COPIES[2])),
            (candidates[1]["line_of_sight_witness"], dict(observer_model_id=TARGET)),
            (candidates[2], dict(target_unit_instance_id=UNIT)), (p, dict(shooting_weapon_selection_limits=[{}])),
        ):
            with self.subTest(drift=drift), patch.dict(element, drift), patch.dict(
                    request["payload"], proposal_request=deepcopy(p)), self.assertRaises(SystemExit):
                check.declaration(v, request)

    def test_order_omission_pool_membership_and_automatic_selection_are_bound(self):
        saved = self.prepare()
        for p in (A, B):
            events = self.after[p][1]["events"]
            data = [e["payload"] for e in events]
            submitted = data[0]["result"]["payload"]
            rows = submitted["declarations"]
            pools = data[1]["attack_pools"]
            for element, drift in (
                (submitted, dict(declarations=rows[::-1])), (rows[1], dict(weapon_instance_id=COPIES[1])),
                (data[1], dict(attack_pools=pools[::-1])), (pools[1], dict(weapon_instance_id=COPIES[0])),
                (pools[0]["weapon_selection_context"], dict(weapon_instance_id=COPIES[1])),
                (data[4], dict(result_id="wrong")), (data[7], dict(request_id="wrong")),
                (events[1], dict(sequence_number=REVS[p])), (events[7], dict(event_id=events[6]["event_id"])),
                (events[-1], dict(event_type="decision_recorded")),
            ):
                with self.subTest(player=p, drift=drift), patch.dict(element, drift), self.assertRaises(SystemExit):
                    self.verify(saved)
            # Keep all copies of the automatic choice consistent, but change its physical owner.
            for selection in (data[5]["options"][0], data[6]["request"]["options"][0], data[6]["result"]):
                selection["payload"]["gathered_group"]["contributions"][1]["weapon_instance_id"] = COPIES[1]
            with self.assertRaisesRegex(SystemExit, "physical contributions"):
                self.verify(saved)
            self.after[p] = history(p)
        self.command.assert_not_called()

    def test_wrong_roll_or_viewer_and_extra_answer_fail(self):
        saved = self.prepare()
        after, delta = self.after[B]
        events = delta["events"]
        for element, drift in (
            (delta, dict(supplied_cursor="cursor-" + A)), (delta, dict(has_more=True)),
            (after, dict(viewer_player_id=A)), (after["public_command_point_ledgers"][0], dict(command_points=0)),
            (events[-3]["payload"]["spec"]["expression"], dict(sides=6)),
            (events[-2]["payload"], dict(scope_id="ranged-gather:attack-sequence:pool-001:m-middle")),
            (after["pending_decision"], dict(request_id="unbound")),
            (delta, dict(events=events + [events[0]], to_revision=delta["to_revision"] + 1)),
        ):
            with self.subTest(drift=drift), patch.dict(element, drift), self.assertRaises(SystemExit):
                self.verify(saved)
        self.command.assert_not_called()

    def test_bad_receipt_and_paths_rejected_before_reads(self):
        with self.assertRaises(SystemExit):
            check.verify(dict(session_id=oval.SESSION, baseline={}))
        name = GAME + ".json"
        for path in (Path(".local") / name, check.core.ROOT / name, check.core.LOCAL / (oval.GAME + ".json")):
            with patch("sys.argv", ["helper", "--verify", str(path)]), self.assertRaisesRegex(SystemExit, "expected private"):
                check.main()
        self.read.assert_not_called()
        self.get.assert_not_called()
        self.command.assert_not_called()


if __name__ == "__main__":
    unittest.main()
