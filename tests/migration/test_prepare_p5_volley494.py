"""Synthetic two-view Normal Scout volleys. No host, live calls or private data."""

import importlib.util
import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("prepare_p5_volley494", here / "prepare_p5_volley494.py")
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_second_hit494.py")))
squad, order = prior.squad, prior.prior.prior
A, B, SESSION = prior.A, prior.B, prior.SESSION
TARGET, UNIT, TURN = squad.TARGET, squad.UNIT, squad.TURN
RIFLE = "core-bolt-rifle:standard"
STEP = "attack_sequence_step"
ALLOCATE = "select_damage_allocation_model"
DECLINE = "decline_stratagem_window"
MISSES = ((2, 1), (), ())
FAILED_WOUND = ((1, 3), (1,), ())
SAVES = ((3, 6), (6, 5), (6, 2))
CASUALTY = ((4, 5), (4, 5), (2, 2))


def transaction(player, active):
    return dict(player_id=player, transaction_id=active + "-" + player, amount=1, battle_round=1,
                source_kind="command_phase_start", cap_exempt=True,
                source_id="gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-" + active)


class Journal:
    def __init__(self, viewer, groups, declaration, start, target):
        self.viewer, self.view, self.events = viewer, deepcopy(groups), deepcopy(declaration)
        self.sequence = viewer + "-sequence"
        self.start = start
        self.targets = [squad.SCOUTS[B][i] for i in (target, 4)]
        self.wounds = dict.fromkeys(squad.SCOUTS[B], 2)
        _, suffix = order.resolved(viewer, groups)
        self.events.append(suffix[0])

    def emit(self, kind, payload):
        event = dict(event_type=kind, payload=deepcopy(payload), event_id=f"{self.viewer}-e-{len(self.events)}")
        self.events.append(event)
        return event

    def choose(self, actor, kind, payload, options, selected):
        key = f"{self.viewer}-answer-{len(self.events)}"
        identity = dict(request_id=key, actor_id=actor, decision_type=kind)
        issued = dict(identity, payload=payload, options=options)
        self.emit("decision_requested", issued)
        option, = (o for o in options if o["option_id"] == selected)
        result = dict(identity, result_id=key + "-result", selected_option_id=selected, payload=option["payload"])
        self.emit("decision_recorded", dict(request=issued, record_id=key + "-record", result=result))
        return result

    def rolls(self, kind, attacks, faces):
        events = []
        actor = B if kind == "save.armour" else A
        roll_type = "attack_sequence." + kind
        for attack, face in zip(attacks, faces, strict=True):
            context = attack["attack_context_id"]
            reason = f"{kind.title()} roll for {RIFLE} attack {context}"
            if actor == B:
                reason = f"armour save for {squad.SCOUTS[B][0]} from {context}"
            spec = dict(actor_id=actor, roll_type=roll_type, expression=dict(quantity=1, sides=6, modifier=0),
                        reroll_forbidden_rule_ids=[], reason=reason)
            die = dict(roll_id=f"{self.viewer}-roll-{len(self.events)}", spec=spec, values=[face], total=face, source="rng")
            events.append(self.emit("dice_rolled", die))
        for attack, event in zip(attacks, events, strict=True):
            die = event["payload"]
            # Start from a complete finite offer. Bind both copies of each
            # action to this player's own turn, die, target and cursor.
            tag = f"die-{len(self.events)}"
            offer = dict(pending_decision=dict(request_id=tag, actor_id=actor, decision_type="use_stratagem"))
            order.armour.offer(tag, offer, [deepcopy(event), {}, None], die["total"])
            encoded = json.dumps(offer["pending_decision"]).replace('"movement"', '"shooting"')
            encoded = encoded.replace(order.armour.ROLL, roll_type).replace("synthetic save", die["spec"]["reason"])
            if actor == B:
                encoded = encoded.replace(UNIT, TARGET)
                for key in ("player_id", "target_player_id", "controller_id"):
                    encoded = encoded.replace(f'"{key}": "{A}"', f'"{key}": "{B}"')
                encoded = encoded.replace(f'["{A}"]', f'["{B}"]')
            request = json.loads(encoded)
            window = request["payload"]["opportunity_window"]
            window["sequence_number"] = self.start + len(self.events)
            for option in request["options"]:
                option["payload"]["opportunity_submission"]["sequence_number"] = window["sequence_number"]
            result = self.choose(actor, "use_stratagem", request["payload"], request["options"], DECLINE)
            declined = dict(TURN, player_id=actor, decision_type="use_stratagem", request_id=result["request_id"],
                            result_id=result["result_id"], timing_window_id=window["window_id"],
                            trigger_kind="after_dice_roll")
            self.emit("stratagem_window_declined", declined)
            state = dict(original_result=die, current_total=die["total"], current_values=die["values"],
                         rerolls=[], result_override=None)
            yield attack, state

    def steps(self, attacks, kind, faces):
        successful = []
        for attack, state in self.rolls(kind, attacks, faces):
            face = state["current_total"]
            detail = dict(roll_state=state, unmodified_roll=face, successful=face >= (3 if kind == "hit" else 4),
                          critical=face == 6, skipped=False, weapon_profile_id=RIFLE, is_psychic_attack=False,
                          selected_weapon_ability_ids=[])
            if kind == "hit":
                detail["generated_hits"] = 1
            self.emit(STEP, dict(attack, step=kind, payload=detail))
            if detail["critical"]:
                self.emit(STEP, dict(attack, step="critical_" + kind, payload=detail))
            if detail["successful"]:
                successful.append(attack)
        return successful

    def allocation(self):
        return dict(target_unit_instance_id=TARGET, alive_model_ids=[m for m, n in self.wounds.items() if n],
                    wounded_model_ids=[m for m, n in self.wounds.items() if n == 1])

    def rifle(self, pool, rolls):
        batch = f"{self.sequence}:pool-{pool + 1:03d}"
        attacks = [dict(sequence_id=self.sequence, pool_index=pool, attack_index=i,
                        attack_context_id=f"{batch}:attack-{i + 1:03d}") for i in range(2)]
        hits, wounds, saves = rolls
        successful = self.steps(self.steps(attacks, "hit", hits), "wound", wounds)
        if not successful:
            return
        context = self.allocation()
        group = dict(group_id=self.viewer + "-group", target_unit_instance_id=TARGET,
                     model_ids=context["alive_model_ids"], wounded_model_ids=context["wounded_model_ids"])
        payload = dict(attack_context_ids=[a["attack_context_id"] for a in successful], allocation_context=context,
                       allocation_group=group, allocation_groups=[group], allocation_order_group_ids=[group["group_id"]],
                       grouped_save_before_allocation=True, forced=True)
        self.emit(STEP, dict(attacks[0], attack_context_id=batch + ":grouped", step="allocate", payload=payload))
        pending = list(self.rolls("save.armour", successful, saves))
        for attack, state in sorted(pending, key=lambda item: item[1]["current_total"]):
            self.save(attack, group, state)

    def save(self, attack, group, state):
        face = state["current_total"]
        pool = attack["pool_index"]
        shot = self.events[1]["payload"]["attack_pools"][pool]
        current = self.allocation()
        model = next(m for m in self.targets if self.wounds[m])
        if not current["wounded_model_ids"]:
            context = dict(attack, source_phase="shooting", attacker_player_id=A, defender_player_id=B,
                           attacking_unit_instance_id=UNIT, target_unit_instance_id=TARGET, weapon_profile_id=RIFLE,
                           attacker_model_instance_id=shot["attacker_model_instance_id"],
                           weapon_instance_id=shot["weapon_instance_id"])
            die = dict(roll_state=state, value=face, attack_context=context)
            ids = current["alive_model_ids"]
            if self.viewer == B:
                ids = list(reversed(ids))
            offered = dict(attack_context=context, save_die=die, allocation_group=group, legal_model_ids=ids,
                           allocation_context=current, selection_kind="damage_allocation_model")
            options = [dict(option_id=m, label=m, payload=dict(selected_model_id=m, submission_kind=ALLOCATE)) for m in ids]
            self.choose(B, ALLOCATE, offered, options, model)
        option = dict(save_kind="armour", characteristic_target_number=3)
        save = dict(save_kind="armour", option=option, roll_state=state, successful=face >= 4,
                    unmodified_roll=face, final_roll=face - 1, target_number=3,
                    resolution_rule="armour_save" if face >= 4 else "failed")
        detail = dict(save, weapon_profile_id=RIFLE, allocated_model_id=model,
                      allocation_group_id=group["group_id"], save_options=[option])
        self.emit(STEP, dict(attack, step="save", payload=detail))
        damage = dict(weapon_profile_id=RIFLE, saving_throw=save, damage_application=None, feel_no_pain=None)
        if not save["successful"]:
            self.wounds[model] -= 1
            n = self.wounds[model]
            damage.update(damage_application=dict(target_unit_instance_id=TARGET, model_instance_id=model,
                          damage_kind="normal", requested_damage=1, wounds_lost=1, excess_damage_lost=0,
                          starting_wounds_remaining=n + 1, final_wounds_remaining=n, destroyed=n == 0),
                          feel_no_pain=dict(ignored_wounds=0, requested_wounds=1, remaining_wounds=1, source=None, rolls=[]))
        event = self.emit(STEP, dict(attack, step="damage", payload=damage))
        self.view["model_display_by_id"][model]["wounds_remaining"] = self.wounds[model]
        if not self.wounds[model]:
            row = self.view["battlefield_view"]["authoritative"]["models_by_id"][model]
            pose = row["pose"]
            point = {k: pose["position"][k + "_inches"] for k in "xyz"}
            placement = dict(player_id=B, unit_instance_id=TARGET, model_instance_id=model,
                             pose=dict(position=point, facing=dict(degrees=pose["facing_degrees"])))
            row.update(state="destroyed", pose=None)
            record = dict(source_step="damage", source_phase="shooting", source_event_id=event["event_id"],
                          model_instance_id=model, removal_kind="destroyed")
            self.emit("model_destroyed", dict(TURN, attack_context_id=attack["attack_context_id"],
                      sequence_id=self.sequence, model_instance_id=model, destroyed_model_placement=placement,
                      damage_event_id=event["event_id"], target_unit_instance_id=TARGET, damage_kind="normal",
                      destroying_player_id=A, attacking_unit_instance_id=UNIT, removal_record=record,
                      attacking_model_instance_id=shot["attacker_model_instance_id"], transition_batch=dict(removals=[record])))

    def fight(self, kind, step):
        complete = kind == "fight_phase_completed"
        movement = dict(completed_unit_ids=[])
        order = dict(engaged_at_fight_step_start_unit_ids=[], activation_selections=[], selected_to_fight_unit_ids=[])
        state = dict(battle_round=1, active_player_id=A, current_step=step, phase_complete=complete,
                     fight_order_state=order, active_activation=None, attack_sequence=None,
                     pile_in_state=movement, consolidate_state=movement)
        self.emit(kind, dict(TURN, phase="fight", phase_body_status="fight_phase_complete" if complete else kind,
                             fight_phase_state=state))

    def window(self, actor, trigger, phase=None):
        key = f"{self.viewer}-{trigger}-{phase}"
        end = trigger.startswith("end_")
        if end:
            self.emit("end_boundary_objective_control_determined", dict(
                game_id=squad.GAME, battle_round=1, phase=phase or "fight", record_ids=[key + "-control"],
                source_rule_id="gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first"))
        descriptor = dict(descriptor_id=key + "-descriptor", trigger_kind=trigger, phase=phase,
                          source_rule_id="core-rules-lifecycle-timing", source_step=phase or "player_turn", metadata=None)
        if trigger == "during_phase":
            descriptor.update(source_step="command_abilities", source_rule_id="rule:08:08.04:1")
        timing = dict(TURN, window_id=key, active_player_id=actor, phase=phase, descriptor=descriptor, trigger_event_id=None)
        payload = dict(timing_window=timing, resolution_order=["non_mission_rules", "mission_rules"] if end else [])
        self.emit("timing_window_opened", payload)
        if (phase, trigger) == ("fight", "end_phase"):
            self.fight("fight_phase_completed", "end")
        self.emit("timing_window_resolved", payload)
        if actor == self.viewer and (trigger == "end_turn" or (trigger, phase) == ("end_phase", "command")):
            checkpoint = dict(TURN, active_player_id=actor, phase=phase or "fight", player_id=actor)
            self.emit("primary_scoring_commit_checkpoint_recorded", dict(checkpoint=checkpoint,
                      scoring_player_id=actor, objective_control_record_id=key + "-control", scoring_boundary_kind="ordinary"))

    def finish(self, groups, one, two):
        self.rifle(1, one)
        for kind, payload in prior.last_rifle(self.viewer, groups):
            self.emit(kind, payload)
        self.rifle(0, two)
        attack = dict(sequence_id=self.sequence, attacking_unit_instance_id=UNIT)
        self.emit("attack_sequence_models_attacked", dict(TURN, **attack, attack_phase="shooting",
                                                         model_instance_ids=[squad.SCOUTS[A][1]]))
        self.emit("attack_sequence_completed", dict(attack, attacker_player_id=A))
        self.emit("shooting_phase_completed", dict(TURN, phase_body_status="shooting_phase_complete", skipped_unit_ids=[]))

        def transition(phase, following, actor):
            self.emit("battle_phase_completed", dict(game_id=squad.GAME, battle_round=1, active_player_id=actor,
                      completed_phase=phase, next_phase=following, phase_body_status=phase + "_phase_complete"))

        self.window(A, "end_phase", "shooting")
        transition("shooting", "charge", A)
        self.window(A, "start_phase", "charge")
        self.emit("charge_phase_completed", dict(TURN, phase="charge", phase_body_status="charge_phase_complete",
                                                skipped_unit_ids=[]))
        self.window(A, "end_phase", "charge")
        transition("charge", "fight", A)
        self.window(A, "start_phase", "fight")
        self.fight("fight_phase_started", "pile_in")
        self.fight("pile_in_step_completed", "fight")
        self.fight("fight_step_completed", "consolidate")
        self.fight("consolidate_step_completed", "end")
        self.window(A, "end_phase", "fight")
        self.window(A, "end_turn")
        self.emit("primary_turn_start_evidence_recorded", dict(game_id=squad.GAME, battle_round=1, active_player_id=B))
        transition("fight", "command", B)
        self.window(B, "start_turn")
        self.window(B, "start_phase", "command")
        command = dict(TURN, active_player_id=B, phase="command")
        hooks = dict(command, provider_registry_fingerprint="registry", provider_dispositions=[])
        self.emit("command_phase_start_synchronous_hooks_completed", dict(hooks, provider_binding_inventory=[]))
        self.emit("command_phase_start_effect_pass_completed", dict(hooks, effect_pass_index=1))
        self.emit("command_phase_start_boundary_completed", dict(hooks, provider_binding_inventory=[]))
        gains = []
        for ledger in self.view["public_command_point_ledgers"]:
            tx = transaction(ledger["player_id"], B)
            ledger["transactions"].append(tx)
            ledger["command_points"] = 2
            gain = dict(transaction=tx, player_id=ledger["player_id"], battle_round=1, requested_amount=1,
                        applied_amount=1, status="applied", capped_reason=None, source_kind="command_phase_start",
                        source_id=tx["source_id"])
            self.emit("command_points_gained", gain)
            gains.append(gain)
        self.emit("command_step_started", dict(command, command_point_gains=gains))
        self.emit("command_phase_scoring_hooks_resolved", dict(command, timing="command_step_after_cp_before_battle_shock"))
        alive = len(self.allocation()["alive_model_ids"])
        strength = dict(player_id=B, unit_instance_id=TARGET, current_model_count=alive, starting_model_count=5,
                        single_model_starting_wounds=None, single_model_wounds_remaining=None,
                        is_at_half_strength=False, is_below_half_strength=False, is_below_starting_strength=alive != 5)
        unit = dict(unit_instance_id=TARGET, component_unit_instance_ids=[TARGET], is_battle_shocked=False,
                    eligibility_reasons=[], forced_test_applications=[], below_half_strength_context=strength)
        self.emit("battle_shock_step_snapshot_created", dict(command, battle_shock_phase_start_unit_ids=[],
                                                           battle_shock_candidate_inventory=[unit]))
        self.emit("battle_shock_step_completed", dict(command, battle_shock_test_count=0, battle_shock_results=[],
                                                     completed_battle_shock_test_request_ids=[]))
        self.window(B, "during_phase", "command")
        self.window(B, "end_phase", "command")
        transition("command", "movement", B)
        self.window(B, "start_phase", "movement")
        movement = dict(TURN, active_player_id=B, phase="movement")
        self.emit("movement_phase_entered", movement)
        unit = dict(unit_instance_id=TARGET, component_unit_instance_ids=[TARGET], unit_location="battlefield",
                    model_instance_ids=self.allocation()["alive_model_ids"])
        asked = dict(actor_id=B, decision_type="select_movement_unit", request_id=self.viewer + "-movement",
                     options=[dict(option_id=TARGET, payload=unit)],
                     payload=dict(movement, source_rule_id="gw-11e-core-rules:movement-phase:move-units-step"))
        self.emit("decision_requested", asked)
        self.view.update(current_battle_phase="movement", active_player_id=B, pending_decision=dict(
            deepcopy(asked), is_parameterized=False, schema_version="decision-request-view-v6-viewer-identities"))
        return self.view, self.events


class VolleyTests(squad.prior.SnapCase):
    def setUp(self):
        self.views, self.events, self.delta = {}, {}, {}
        self.stage, self.base = 0, {A: 91, B: 66}
        for viewer in (A, B):
            views, decline = squad.setup_views(viewer)
            for view in views:
                for ledger in view["public_command_point_ledgers"]:
                    ledger["transactions"] = [transaction(ledger["player_id"], A)]
            groups, declaration = squad.history(viewer, views[-1])
            groups["model_display_by_id"] = {
                m: dict(model_instance_id=m, unit_instance_id=unit, visible_status="visible",
                        starting_wounds=2, wounds_remaining=2)
                for player, unit in ((A, UNIT), (B, TARGET)) for m in squad.SCOUTS[player]
            }
            self.views[viewer] = [*views, groups]
            self.events[viewer] = [[], decline, [{}], [{}], declaration]
        self.enterContext(patch.object(check.os, "environ", {"WH_P5NORMALVOLLEY494_DISPOSABLE_SESSION": SESSION}))
        self.enterContext(patch.object(check.order.use, "prepare", side_effect=self.opening))
        self.projections = self.enterContext(patch.object(check.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(check.core, "request", side_effect=self.read))
        self.sent = self.enterContext(patch.object(check.ow, "command", side_effect=self.advance))
        self.saved = json.loads(json.dumps(check.prepare()))
        self.projections.reset_mock()
        self.reads.reset_mock()

    def opening(self):
        baseline = {p: check.order.use.before_use(SESSION, p)[0] for p in (A, B)}
        return dict(session_id=SESSION, version="49.4.0", build=check.ow.BUILD, baseline=baseline)

    def advance(self, *args, **kwargs):
        self.assertLess(self.stage, 4, "unexpected group or later choice")
        self.stage += 1

    def play(self, one=MISSES, two=MISSES, alternate=()):
        for p in (A, B):
            groups = self.views[p][4]
            start = self.saved["baseline"][p]["revision"]
            journal = Journal(p, groups, self.events[p][4], start, 3 if p in alternate else 2)
            view, events = journal.finish(groups, one, two)
            self.views[p].append(view)
            self.events[p][4:] = [[], events]
        self.stage = 5
        return self.views[B][-1], self.events[B][-1]

    def test_only_normal_declaration_then_read_only_across_two_miss_batches(self):
        self.assertEqual(self.stage, 4)
        self.assertEqual(self.sent.call_args.args[3]["submission_kind"], "parameterized_payload")
        self.assertNotIn("weapon_instance_id", json.dumps(self.saved))
        self.play()
        one, two, models = check.verify(self.saved)
        self.assertEqual([row[2] for row in one + two], [2, 1, 2, 1])
        self.assertEqual(sum(n for _, n in models), 10)
        self.assertEqual([call.args[0] for call in self.reads.call_args_list], [A, A, B, B])
        self.assertEqual(self.sent.call_count, 4)

    def test_wound_miss_and_low_first_damage_force_remaining_save(self):
        self.play(FAILED_WOUND, SAVES)
        one, two, models = check.verify(self.saved)
        self.assertEqual(one[-1][:4], ("wound", 1, 1, False))
        self.assertEqual([(row[1], row[2], row[4]) for row in two[-2:]], [(1, 2, True), (0, 6, False)])
        self.assertEqual(sum(n for _, n in models), 9)

    def test_equal_dice_two_casualties_different_player_orders(self):
        self.play(CASUALTY, CASUALTY)
        one, two, models = check.verify(self.saved)
        self.assertEqual([row[1] for row in one[-2:] + two[-2:]], [0, 1, 0, 1])
        self.assertEqual([xy for xy, n in models if not n], [(1, 13.4), (2.8, 15.2)])

    def test_successful_save_still_has_a_model_choice(self):
        self.play(((1, 6), (4,), (6,)), SAVES)
        one, two, _ = check.verify(self.saved)
        self.assertTrue(one[-1][4])
        self.assertTrue(one[-1][-1][0])

    def test_wounded_recipient_dies_then_only_survivors_offered_within_same_batch(self):
        self.play(SAVES, CASUALTY)
        _, two, health = check.verify(self.saved)
        self.assertEqual([row[4] for row in two[-2:]], [False, True])
        self.assertEqual(sorted(n for _, n in health), [0, 1, 2, 2, 2])

    def test_matching_alternate_issued_recipient_passes(self):
        self.play(SAVES, alternate=(A, B))
        one, _, _ = check.verify(self.saved)
        self.assertEqual(one[-1][3], (2.8, 17))

    def test_two_coherent_but_disagreeing_models_fail(self):
        self.play(SAVES, alternate=(B,))
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            check.verify(self.saved)

    def test_each_viewer_requires_the_automatic_phase_and_turn_history(self):
        self.play(CASUALTY)
        for viewer in (A, B):
            events = self.events[viewer][-1]
            rows = {e["event_type"]: e["payload"] for e in events}
            candidate, = rows["battle_shock_step_snapshot_created"]["battle_shock_candidate_inventory"]
            changes = [
                ("charge_phase_completed", dict(skipped_unit_ids=[UNIT])),
                ("fight_phase_started", dict(game_id="other")),
                ("pile_in_step_completed", dict(battle_round=True)),
                ("fight_step_completed", dict(phase_body_status="fight_phase_complete")),
                ("consolidate_step_completed", dict(active_player_id=B)),
                ("fight_phase_completed", dict(fight_phase_state={})),
                ("end_boundary_objective_control_determined", dict(phase="fight")),
                ("primary_turn_start_evidence_recorded", dict(active_player_id=A)),
                ("command_phase_start_boundary_completed", dict(phase="movement")),
                ("command_phase_scoring_hooks_resolved", dict(timing="after_battle_shock")),
                ("battle_shock_step_snapshot_created", dict(battle_shock_candidate_inventory=[])),
                ("battle_shock_step_completed", dict(battle_shock_test_count=1)),
                ("battle_phase_completed", dict(active_player_id=A)),
            ]
            for kind, change in changes:
                with self.subTest(viewer=viewer, kind=kind), patch.dict(rows[kind], change), self.assertRaises(SystemExit):
                    check.verify(self.saved)
            with patch.dict(candidate["below_half_strength_context"], current_model_count=5), self.assertRaises(SystemExit):
                check.verify(self.saved)

    def test_missing_reordered_and_contradictory_timing_windows_fail(self):
        _, events = self.play()
        openings = [i for i, e in enumerate(events) if e["event_type"] == "timing_window_opened"]
        # Move a complete pair together, keeping each individual window self-consistent.
        first, second = openings[:2]
        reordered = events[:]
        reordered[first:first + 2], reordered[second:second + 2] = events[second:second + 2], events[first:first + 2]
        self.events[B][-1] = reordered
        with self.assertRaises(SystemExit):
            check.verify(self.saved)
        for i in openings:
            if events[i + 1]["event_type"] == "timing_window_resolved":
                self.events[B][-1] = events[:i] + events[i + 2:]
                with self.subTest(missing=i), self.assertRaises(SystemExit):
                    check.verify(self.saved)
        self.events[B][-1] = events
        start = openings[-1]
        opened, closed = (e["payload"]["timing_window"] for e in events[start:start + 2])
        with patch.dict(closed, window_id="unmatched"), self.assertRaises(SystemExit):
            check.verify(self.saved)
        for change in (dict(active_player_id=A), dict(window_id=events[first]["payload"]["timing_window"]["window_id"])):
            with patch.dict(opened, change), patch.dict(closed, change), self.assertRaises(SystemExit):
                check.verify(self.saved)

    def test_scoring_is_viewer_scoped_with_flexible_order(self):
        self.play()
        for viewer in (A, B):
            events = self.events[viewer][-1]
            i = next(i for i, e in enumerate(events) if e["event_type"] == "primary_scoring_commit_checkpoint_recorded")
            commit = events[i]["payload"]
            events[i - 1], events[i] = events[i], events[i - 1]
            check.verify(self.saved)
            with patch.dict(commit["checkpoint"], player_id=B if viewer == A else A), self.assertRaises(SystemExit):
                check.verify(self.saved)
            with patch.dict(commit, objective_control_record_id="unknown"), self.assertRaises(SystemExit):
                check.verify(self.saved)

    def test_defender_controls_the_save_during_attackers_turn(self):
        _, events = self.play(SAVES)
        i = next(i for i, e in enumerate(events) if e["event_type"] == "decision_requested"
                 and e["payload"]["actor_id"] == B)
        issued = events[i]["payload"]
        for change in (dict(acting_player_id=B), dict(priority_order=[A]), dict(eligible_player_ids=[A])):
            with self.subTest(fields=list(change)), patch.dict(issued["payload"]["opportunity_window"], change):
                events[i + 1]["payload"]["request"] = deepcopy(issued)
                with self.assertRaisesRegex(SystemExit, "wrong Command Re-roll offer"):
                    check.verify(self.saved)

    def test_invalid_receipt_fails_before_reads(self):
        for change in (dict(version="49.3.0"), dict(build="wrong"), dict(session_id="session-p5owuse494-" + "b" * 32),
                       dict(baseline={A: self.saved["baseline"][B], B: self.saved["baseline"][A]})):
            with self.subTest(change=list(change)), self.assertRaises(SystemExit):
                check.verify(dict(self.saved, **change))
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_wrong_choice_or_mismatched_attack_fails(self):
        view, events = self.play(SAVES, CASUALTY)
        records = [e["payload"] for e in events if e["event_type"] == "decision_recorded"]
        steps = [e["payload"] for e in events if e["event_type"] == STEP]
        rolls = [e["payload"] for e in events if e["event_type"] == "dice_rolled"]
        save = next(step for step in steps if step["step"] == "save")
        lethal = next(e["payload"] for e in events if e["event_type"] == "model_destroyed")
        allocation = next(r for r in records if r["request"]["decision_type"] == ALLOCATE)
        changes = [
            (records[2]["result"], dict(selected_option_id="wrong")),
            (records[3]["result"], dict(selected_option_id="use", actor_id=B)),
            (records[3], dict(record_id=records[1]["record_id"])),
            (rolls[1], dict(roll_id=rolls[0]["roll_id"])),
            (rolls[-1]["spec"], dict(actor_id=A)),
            (steps[0], dict(attack_index=True)),
            (save["payload"], dict(allocated_model_id=squad.SCOUTS[B][0])),
            (save["payload"]["roll_state"], dict(rerolls=[{}])),
            (allocation["result"]["payload"], dict(selected_model_id="other")),
            (lethal, dict(damage_event_id="wrong")),
            (view["model_display_by_id"][squad.SCOUTS[B][2]], dict(wounds_remaining=1)),
            (view["public_command_point_ledgers"][0], dict(command_points=1)),
            (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
            (view["pending_decision"], dict(actor_id=A)),
        ]
        for row, change in changes:
            with self.subTest(fields=list(change)), patch.dict(row, change), self.assertRaises(SystemExit):
                check.verify(self.saved)

    def test_extra_missing_duplicate_or_later_events_fail(self):
        _, events = self.play(CASUALTY, FAILED_WOUND)
        for kind in ("decision_recorded", "attack_sequence_auto_selection_recorded", "model_destroyed",
                     "attack_sequence_completed", "shooting_phase_completed", "command_points_gained",
                     "end_boundary_objective_control_determined", "timing_window_opened", "timing_window_resolved",
                     "command_phase_start_synchronous_hooks_completed", "command_phase_start_effect_pass_completed",
                     "command_phase_start_boundary_completed", "battle_shock_step_completed"):
            index = next(i for i, e in enumerate(events) if e["event_type"] == kind)
            for copies in (0, 2):
                changed = events[:index] + [events[index]] * copies + events[index + 1:]
                self.events[B][-1] = changed
                with self.subTest(kind=kind, copies=copies), self.assertRaises(SystemExit):
                    check.verify(self.saved)
        self.events[B][-1] = [*events, events[0]]
        with self.assertRaises(SystemExit):
            check.verify(self.saved)

    def test_truncated_delta_and_bad_cursor_fail(self):
        self.play()
        for change in (dict(has_more=True), dict(resync_required=True), dict(supplied_cursor="wrong")):
            with self.subTest(fields=list(change)), patch.dict(self.delta, change), self.assertRaises(SystemExit):
                check.verify(self.saved)


if __name__ == "__main__":
    unittest.main()
