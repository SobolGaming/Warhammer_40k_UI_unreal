"""Synthetic checks for A's return activation and both Ongoing Consolidation answers. No host."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_return_fight.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_melee_reroll.py")))
melee = prior.prior.prior
A, B, SESSION, GAME = prior.A, prior.B, prior.SESSION, prior.GAME
models, units, digest, fields = prior.models, prior.units, prior.digest, prior.fields
TURN = dict(game_id=GAME, battle_round=1, phase="fight")
POSES = {A: (21.5, 57.46, 0), B: (29.25, 57.46, 180)}
REASONS = ["engaged_at_fight_step_start", "currently_engaged"]
MARKERS = [dict(objective_marker_id=f"flag-{i}", name=f"marker-{i}", source_id=f"source-{i}",
                x_inches=10.0 + i, y_inches=20.0, z_inches=0.0, control_horizontal_inches=3.0,
                control_vertical_inches=5.0, is_flat=True, blocks_movement=False, blocks_placement=False,
                marker_diameter_mm=40.0, measurement_anchor="center") for i in range(5)]
OBJECTIVES = {m["objective_marker_id"]: dict(entity_kind="objective", objective_id=m["objective_marker_id"],
              source_id=m["source_id"], measurement_anchor="center", marker_diameter_inches=40/25.4,
              position={k: m[k] for k in ("x_inches", "y_inches", "z_inches")}) for m in MARKERS}


def rebind(value, aliases, key=None):
    if isinstance(value, dict):
        return {k: rebind(v, aliases, k) for k, v in value.items()}
    if isinstance(value, (list, tuple)):
        return [rebind(v, aliases) for v in value]
    if key in ("active_player_id", "acting_player_id"):
        return value
    return aliases.get(value, value)


def events(rows, revision):
    return [dict(event_id=f"e{i}", event_type=kind, sequence_number=i, payload=deepcopy(p))
            for i, (kind, p) in enumerate(rows, revision + 1)]


def row(request, revision, health, ledgers):
    return dict(revision=revision, request=request["request_id"], decision=digest(fields(request)),
                cursor=f"cursor-{revision}", rows=digest(POSES), objectives=digest(OBJECTIVES),
                ledgers=digest(ledgers), health=deepcopy(health), summary={"ready": True})


def view(ledgers, round_two=False):
    return dict(game_id=GAME, battle_round=2 if round_two else 1, public_command_point_ledgers=deepcopy(list(ledgers.values())),
                battlefield_view=dict(authoritative=dict(objectives_by_id=deepcopy(OBJECTIVES))))


def activation(actor):
    reasons = REASONS if actor == A else ["charged_this_turn", *REASONS]
    return dict(request_id="activate", result_id="chosen", player_id=actor, battle_round=1, unit_instance_id=units[actor],
                ordering_band="remaining_combats" if actor == A else "fights_first", eligibility_reasons=reasons,
                fight_type="normal", interrupt_id=None)


def fighter():
    turn = dict(TURN, active_player_id=B, player_id=A, ordering_band="remaining_combats")
    eligibility = dict(battle_round=1, player_id=A, unit_instance_id=units[A], closest_enemy_distance_inches=0.25,
                       eligibility_reasons=REASONS, ordering_band="remaining_combats", more_than_pass_distance_from_all_enemies=False)
    states = [dict(step=s, status=t) for s, t in zip(["start", "pile_in", "fight", "consolidate", "end"],
                                                   ["complete", "complete", "active", "pending", "pending"])]
    option = dict(option_id="normal", label=units[A] + " normal", payload=dict(
        turn, eligibility_context=deepcopy(eligibility), unit_instance_id=units[A], fight_type="normal",
        submission_kind=check.ACTIVATE))
    interaction = dict(interaction_kind="entity_selection", submission_kind="finite", selected_entity_ids=[],
                       required_inputs=["selected_entities"], constraints=dict(candidate_option_ids=["normal"],
                       entity_kinds=["unit"], minimum_selections=1, maximum_selections=1))
    asked = dict(actor_id=A, decision_type=check.ACTIVATE, request_id="activate", options=[option],
                 payload=dict(turn, eligible_contexts=[eligibility], eligible_pass_available=False, step_states=states),
                 is_parameterized=False, interaction=interaction)
    opened = dict(turn, request_id="activate", eligible_unit_ids=[units[A]], phase_body_status="fight_activation_required",
                  eligible_pass_available=False)
    return asked, opened


def completion(actor):
    selection = activation(actor)
    end = dict(TURN, activation_selection=selection)
    complete = dict(sequence_id="seq", attacker_player_id=actor, attacking_unit_instance_id=units[actor])
    return [
        ("attack_sequence_models_attacked", dict(TURN, sequence_id="seq", attack_phase="fight", active_player_id=B,
                                                 attacking_unit_instance_id=units[actor], model_instance_ids=[models[actor]])),
        ("attack_sequence_completed", complete),
        ("melee_attack_sequence_completed", dict(end, phase_body_status="melee_attack_sequence_completed")),
        ("fight_selection_completed", dict(end, phase_body_status="fight_selection_completed", attack_sequence_id="seq",
                                            has_fought=True)),
        ("unit_has_fought", dict(end, phase_body_status="unit_fought", attack_sequence_id="seq")),
        ("fight_activation_completed", selection)]


def payment(offer, actor, kind):
    offer["options"][0]["payload"]["catalog_record"]["definition"].update(source_id="source", handler_id="handler")
    aliases = {check.WOUND: kind, check.WOUND + ".reroll": kind + ".reroll", "tx": "tx-" + actor,
               "use": "use-" + actor, "replacement": "new-" + actor}
    if actor == A:
        aliases.update({B: A, units[B]: units[A]})
    paid = rebind(prior.payment(offer, 2), aliases)
    return list(zip(check.reroll.PREFIX, paid, strict=True)), paid[4], paid[1]["transaction"]


def setup():
    earlier, _, request = melee.history()
    dice = earlier[8:15]
    rows, state, tx = payment(request, B, check.HIT)
    for i, event in enumerate(dice):
        detail = prior.prior.transition(i, prior.prior.offer(event), "miss", 0, None)[2]["payload"]
        if i == 0:
            detail["payload"].update(roll_state=state, unmodified_roll=2, final_roll=2, successful=True)
        rows.append((check.STEP, detail))
    wound = prior.prior.die(0, 5, check.WOUND)["payload"]
    context = "seq:pool-001:attack-001"
    value = dict(original_result=wound, current_values=[5], current_total=5, rerolls=[], result_override=None)
    detail = dict(roll_state=value, weapon_profile_id="profile:strike", successful=True, critical=False, skipped=False,
                  final_roll=5, unmodified_roll=5, selected_weapon_ability_ids=[], is_psychic_attack=False)
    rows.extend([("dice_rolled", wound),
                 (check.STEP, dict(sequence_id="seq", pool_index=0, attack_index=0, attack_context_id=context,
                                   step="wound", payload=detail))])
    group = dict(group_id="only", target_unit_instance_id=units[A], model_ids=[models[A]])
    allocation = dict(forced=True, grouped_save_before_allocation=True, allocation_group=group, allocation_groups=[group],
                      allocation_context=dict(alive_model_ids=[models[A]], target_unit_instance_id=units[A]),
                      allocation_order_group_ids=["only"], attack_context_ids=[context])
    rows.append((check.STEP, dict(sequence_id="seq", pool_index=0, attack_index=0, attack_context_id="seq:pool-001:grouped",
                                  step="allocate", payload=allocation)))
    spec = dict(actor_id=A, roll_type=check.SAVE, expression=dict(quantity=1, sides=6, modifier=0),
                reason=f"invulnerable save for {models[A]} from {context}", reroll_forbidden_rule_ids=[])
    die = dict(roll_id="save", source="rng", spec=spec, values=[4], total=4)
    save = prior.save_offer(dict(event_id=f"e{101+len(rows)}", payload=die))
    paid, held, debit = payment(save, A, check.SAVE)
    rows.extend([("dice_rolled", die), ("decision_requested", fields(save))])
    first = events(rows, 100)
    option = dict(save_kind="armour", characteristic_target_number=4)
    throw = dict(roll_state=held, target_number=4, unmodified_roll=2, final_roll=2, successful=False,
                 save_kind="armour", option=option, resolution_rule="failed")
    detail = dict(throw, save_options=[option], weapon_profile_id="profile:strike", allocation_group_id="only",
                  allocated_model_id=models[A])
    step = dict(sequence_id="seq", attack_context_id=context, pool_index=0, attack_index=0, step="save", payload=detail)
    application = dict(damage_kind="normal", target_unit_instance_id=units[A], model_instance_id=models[A],
                       starting_wounds_remaining=13, final_wounds_remaining=9, requested_damage=4, excess_damage_lost=0,
                       wounds_lost=4, destroyed=False)
    outcome = dict(weapon_profile_id="profile:strike", saving_throw=throw, damage_application=application,
                   feel_no_pain=dict(ignored_wounds=0, requested_wounds=4, remaining_wounds=4, source=None, rolls=[]))
    pending, opened = fighter()
    paid.extend([(check.STEP, step), (check.STEP, dict(step, step="damage", payload=outcome)), *completion(B),
                 ("decision_requested", fields(pending)), ("fight_activation_selection_requested", opened)])
    second = events(paid, 100 + len(first))
    health = {A: [20, 13], B: [20, 11]}
    ledgers = deepcopy(prior.prior.LEDGERS)
    initial = row(request, 100, health, ledgers)
    initial.update(strike=digest(["seq", "profile:strike"]), cost=1)
    snapshots = [(initial, view(ledgers), request)]
    ledgers[B].update(command_points=0, transactions=[tx])
    snapshots.append((row(save, 100 + len(first), health, ledgers), view(ledgers), save))
    ledgers[A].update(command_points=0, transactions=[debit])
    health[A][1] = 9
    snapshots.append((row(pending, 100 + len(first) + len(second), health, ledgers), view(ledgers), pending))
    return dice, snapshots, first, second


def prepare(scenario):
    dice, snapshots, first, second = scenario
    def start(*, capture, decline_terror):
        if not decline_terror:
            raise AssertionError("Both sides should decline Terror")
        capture.update({p: deepcopy((snapshots[0][2], dice)) for p in (A, B)})
        return dict(session_id=SESSION, baseline={p: deepcopy(snapshots[0][0]) for p in (A, B)})
    with patch.object(check.hit, "prepare", side_effect=start), patch.object(check.core, "command") as sent, \
            patch.object(check.pile.multi, "viewer_events", side_effect=[first, first, second, second]), \
            patch.dict(check.prepare.__globals__, snapshot=unittest.mock.Mock(side_effect=[v for v in snapshots for _ in (A, B)])):
        return check.prepare(), sent.call_args_list


def record(asked, payload, result):
    return dict(record_id="record-" + result, request=asked, result=dict(actor_id=asked["actor_id"],
                decision_type=asked["decision_type"], request_id=asked["request_id"], result_id=result,
                selected_option_id=asked["options"][0]["option_id"], payload=payload))


def strike():
    aliases = {A: B, B: A, units[A]: units[B], units[B]: units[A], models[A]: models[B], models[B]: models[A],
               "Strike": "Great cleaver of Khorne - strike", "Sweep": "Great cleaver of Khorne - sweep"}
    earlier = melee.history()[0][:15]
    for event in earlier[8:]:
        event["payload"].update(total=1, values=[1])
    declarations = [(e["event_type"], rebind(e["payload"], aliases)) for e in earlier]
    issued = declarations[0][1]["request"]
    pending = fields(fighter()[0])
    notice = dict(TURN, activation_selection=activation(A), available_weapon_count=2, target_unit_instance_ids=[units[B]],
                  request_id="melee", phase_body_status="melee_declaration_required")
    rows = [("decision_recorded", record(pending, pending["options"][0]["payload"], "chosen")),
            ("fight_activation_selected", dict(TURN, phase_body_status="fight_activation_recorded",
                                               activation_selection=activation(A))),
            ("decision_requested", issued), ("melee_declaration_requested", notice), *declarations]
    for i, event in enumerate(earlier[8:]):
        step = prior.prior.transition(i, prior.prior.offer(event), "miss", 0, None)[2]["payload"]
        rows.append((check.STEP, rebind(step, aliases)))
    rows.extend(completion(A))
    return rows


def stage(active):
    names = ("start", "pile_in", "fight", "consolidate", "end")
    status = {3: "fight_step_completed", 4: "consolidate_step_completed", 5: "fight_phase_complete"}
    steps = [dict(step=name, status="complete" if i < active else "active" if i == active else "pending")
             for i, name in enumerate(names)]
    movement = dict(step="consolidate", completed_player_ids=[] if active == 3 else [A, B],
                    completed_unit_ids=[] if active == 3 else [units[A], units[B]], next_player_id=B)
    state = dict(current_step=names[min(active, 4)], phase_complete=active == 5, step_states=steps,
                 active_player_id=B, battle_round=1, active_activation=None, attack_sequence=None, consolidate_state=movement)
    return dict(TURN, active_player_id=B, phase_body_status=status[active], fight_phase_state=state)


def movement(actor):
    key = "move-" + actor
    scope = dict(TURN, request_id=key, proposal_kind="consolidate", unit_instance_id=units[actor])
    context = dict(eligible_unit_ids=[units[actor]], fight_movement_step="consolidate", legal_consolidation_modes=["ongoing"],
                   maximum_distance_inches=3.0, movement_mode="consolidate", objective_markers=MARKERS)
    proposal = dict(scope, actor_id=actor, decision_type=check.MOVE, placement_kinds=[], movement_phase_action="consolidate",
                    spatial_context_hash="b" * 64, context=dict(context, active_player_id=B),
                    source_decision_request_id="source-" + actor, source_decision_result_id="source-result-" + actor)
    option = dict(option_id=check.pile.SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    asked = dict(actor_id=actor, request_id=key, decision_type=check.MOVE, options=[option],
                 payload=dict(proposal_request=proposal))
    opened = dict(scope, player_id=actor, phase_body_status="fight_consolidate_required", context=context)
    answer = dict(unit_instance_id=units[actor], proposal_request_id=key, proposal_kind="consolidate",
                  movement_phase_action="consolidate", movement_mode="consolidate")
    enemy = [units[B if actor == A else A]]
    endpoint = dict(target_unit_instance_ids=[], objective_id=None, moved_model_instance_ids=[],
                    engaged_before_unit_ids=enemy, engaged_after_unit_ids=enemy)
    resolution = dict(movement_mode="consolidate", movement_phase_action="consolidate", maximum_distance_inches=3.0,
                      endpoint_witness=endpoint, path_validation_results=[], terrain_path_legality_results=[],
                      coherency_result=None, rollback_record=None)
    unit = dict(army_id=check.pile.rect.ARMIES[actor], player_id=actor, unit_instance_id=units[actor])
    model = dict(unit, model_instance_id=models[actor], pose=check.pile.pose(POSES[actor]))
    completed = dict(scope, active_player_id=B, phase_body_status="fight_movement_completed", proposal_request_id=key,
                     result_id="result-" + actor, target_authority_witness=[],
                     transition_batch=dict(displacements=[], placements=[], removals=[]), resolution=resolution,
                     movement_endpoint_placement=dict(unit, model_placements=[model]))
    return [("decision_requested", asked), ("fight_movement_requested", opened),
            ("decision_recorded", record(asked, answer, "result-" + actor)), ("fight_movement_completed", completed)]


def handoff(viewer):
    p = [{} for _ in range(18)]
    p[2], p[5] = stage(4), stage(5)
    for i in (3, 7):
        p[i] = dict(TURN, source_rule_id="rule", record_ids=[f"control-{i}"])
    for opened, closed, trigger, actor, turn, phase in (
            (4, 6, "end_phase", B, 1, "fight"), (8, 9, "end_turn", B, 1, None),
            (10, 11, "end_battle_round", A, 1, None), (14, None, "start_battle_round", A, 2, None)):
        window = dict(game_id=GAME, active_player_id=actor, battle_round=turn, phase=phase,
                      descriptor=dict(phase=phase, trigger_kind=trigger), window_id="window-" + trigger)
        p[opened] = dict(timing_window=window, resolution_order=[])
        if closed:
            p[closed] = deepcopy(p[opened])
    p[12] = dict(game_id=GAME, active_player_id=A, battle_round=2)
    p[13] = dict(p[12], next_phase="command", completed_phase="fight", phase_body_status="fight_phase_complete")
    kind = check.consolidate.NEXT
    effect = check.consolidate.BLESSINGS
    spec = dict(actor_id=A, roll_type=effect, reason="Blessings of Khorne roll", reroll_forbidden_rule_ids=[],
                expression=dict(quantity=8, sides=6, modifier=0))
    p[15] = dict(roll_id="bless", spec=spec, source="rng", values=[3] * 8, total=24)
    state = dict(original_result=p[15], current_values=[3] * 8, current_total=24, rerolls=[], result_override=None)
    common = dict(battle_round=2, dice_values=[3] * 8, hook_id="hook", effect_kind=effect, faction_id="faction",
                  source_rule_id="rule", bloodshed_points_spent=0)
    key = check.pile.rect.CHOICES[kind]
    option = dict(option_id=key, payload=dict(common, player_id=A))
    pending = dict(actor_id=A, decision_type=kind, request_id="bless", options=[option],
                   payload=dict(common, game_id=GAME, phase="command", target_unit_instance_ids=[units[A]],
                                idol_source_model_ids=[models[A]], roll_state=state),
                   interaction=dict(interaction_kind="opportunity_window", submission_kind="finite",
                                    constraints=dict(candidate_option_ids=[key])), is_parameterized=False)
    p[16] = fields(pending)
    p[17] = dict(request_id="bless", actor_id=A, game_id=GAME, battle_round=2, decision_type=kind)
    rows = list(zip(check.consolidate.KINDS, p, strict=True))[2:]
    if viewer == B:
        checkpoint = dict(scoring_player_id=B, checkpoint=dict(TURN, active_player_id=B, player_id=B),
                          objective_control_record_id=p[7]["record_ids"][0])
        rows.insert(7, (check.consolidate.CHECKPOINT, checkpoint))
    return rows, pending


def returned(saved):
    histories, snapshots = [], []
    for viewer in (A, B):
        before = saved["baseline"][viewer]
        ending, request = handoff(viewer)
        rows = [*strike(), ("fight_step_completed", stage(3)), *movement(B), *movement(A), *ending]
        histories.append(events(rows, before["revision"]))
        after = deepcopy(before)
        after.update(revision=before["revision"] + len(rows), cursor="after-" + viewer,
                     request=request["request_id"], decision=digest(fields(request)))
        snapshots.append((after, view({}, True), request))
    return histories, snapshots


def verify(saved, histories, snapshots):
    with patch.object(check.core, "command") as sent, \
            patch.object(check.pile.multi, "viewer_events", side_effect=histories), \
            patch.dict(check.verify.__globals__, snapshot=unittest.mock.Mock(side_effect=snapshots)):
        result = check.verify(saved)
        sent.assert_not_called()
        return result


class ReturnTests(unittest.TestCase):
    def setUp(self):
        self.saved, self.calls = prepare(setup())
        self.histories, self.snapshots = returned(self.saved)

    def test_two_paid_rerolls(self):
        _, snapshots, _, _ = setup()
        expected = [call(SESSION, actor, row["revision"],
                         dict(submission_kind="finite_option", option_id=request["options"][0]["option_id"]),
                         row["request"]) for actor, (row, _, request) in zip((B, A), snapshots[:2], strict=True)]
        self.assertEqual(self.calls, expected)
        self.assertEqual(self.saved["baseline"][A]["health"], {A: [20, 9], B: [20, 11]})

    def test_no_save_opportunity(self):
        dice, snapshots, first, _ = setup()
        first = first[:13]
        first[6]["payload"]["payload"]["successful"] = False
        pending, opened = fighter()
        ending = [*completion(B), ("decision_requested", fields(pending)), ("fight_activation_selection_requested", opened)]
        first.extend(events(ending, 100 + len(first)))
        row, view, _ = snapshots[1]
        row.update(request=pending["request_id"], decision=digest(fields(pending)), revision=100 + len(first))
        with self.assertRaisesRegex(SystemExit, "UNTESTED.*no save"):
            prepare((dice, [snapshots[0], (row, view, pending)], first, []))

    def test_reject_false_payment_save_and_wrong_opening(self):
        fixture = setup()
        _, snapshots, first, second = fixture
        for obj, key, bad in (
                (snapshots[0][0], "cost", 2),
                (first[1]["payload"]["transaction"], "amount", -2),
                (first[2]["payload"], "player_id", A),
                (first[5]["payload"]["reroll_result"]["payload"], "selected_indices", [1]),
                (second[1]["payload"]["transaction"], "amount", -2),
                (second[2]["payload"], "player_id", B),
                (second[3]["payload"], "values", [5]),
                (second[6]["payload"]["payload"], "allocated_model_id", models[B]),
                (second[7]["payload"]["payload"]["damage_application"], "wounds_lost", 3),
                (second[-2]["payload"]["payload"], "eligible_pass_available", True),
                (second[-2]["payload"]["payload"], "ordering_band", "fights_first"),
                (second[-1]["payload"], "player_id", B),
                (snapshots[2][2]["interaction"]["constraints"], "maximum_selections", True),
                (snapshots[2][0], "rows", digest({})),
                (snapshots[2][0]["health"], A, [20, 13])):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                prepare(fixture)

    def test_both_histories_end_on_a_command(self):
        self.assertEqual(verify(self.saved, self.histories, self.snapshots), {A: 9, B: 11})
        self.assertEqual(len(self.histories[0]) + 1, len(self.histories[1]))

    def test_reject_wrong_strike_automatic_target_or_transition(self):
        rows = [e["payload"] for e in self.histories[1]]
        record = rows[4]
        issued = rows[2]["payload"]["proposal_request"]
        for obj, key, bad in (
                (rows[0]["result"], "actor_id", B),
                (rows[1]["activation_selection"], "fight_type", "interrupt"),
                (issued, "source_decision_result_id", "stale"),
                (issued, "active_player_id", A),
                (issued["available_weapons"][0], "fixed_attacks", 18),
                (record["result"]["payload"]["declarations"][0], "weapon_profile_id", "profile:sweep"),
                (record["result"]["payload"]["declarations"][0]["target_allocations"][0], "attacks", 6),
                (rows[6]["payload"], "target_unit_instance_ids", [units[A]]),
                (rows[9]["options"][0]["payload"]["gathered_group"], "total_attacks", 6),
                (rows[12]["spec"], "actor_id", B),
                (rows[-5], "next_phase", "movement"),
                (rows[-1], "actor_id", B)):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                verify(self.saved, self.histories, self.snapshots)

    def test_both_must_stay_at_the_original_pose(self):
        completed = [e["payload"] for e in self.histories[0] if e["event_type"] == "fight_movement_completed"]
        self.assertEqual([p["unit_instance_id"] for p in completed], [units[B], units[A]])
        for movement in completed:
            model = movement["movement_endpoint_placement"]["model_placements"][0]
            for obj, key, bad in (
                    (movement, "target_authority_witness", ["moved"]),
                    (movement["transition_batch"], "placements", [model]),
                    (movement["resolution"]["endpoint_witness"], "engaged_after_unit_ids", []),
                    (model, "pose", {})):
                with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                    verify(self.saved, self.histories, self.snapshots)

    def test_reject_extra_decision_or_stale_cursor(self):
        for position in (0, 1):
            with self.subTest(position=position), self.assertRaises(SystemExit):
                histories, snapshots = deepcopy((self.histories, self.snapshots))
                log = histories[position]
                log.insert(1, deepcopy(log[0]))
                for i, e in enumerate(log, log[0]["sequence_number"]):
                    e.update(sequence_number=i, event_id=f"e{i}")
                snapshots[position][0]["revision"] += 1
                verify(self.saved, histories, snapshots)
        with patch.dict(self.saved["baseline"][B], cursor=""), self.assertRaises(SystemExit):
            verify(self.saved, self.histories, self.snapshots)

    def test_reject_changed_wounds_cp_or_board(self):
        for obj, key, bad in (("health", A, [20, 20]), ("health", B, [20, 0]),
                              (None, "rows", digest({})), (None, "ledgers", digest({})),
                              (None, "objectives", digest({}))):
            row = self.snapshots[1][0]
            with self.subTest(key=key), patch.dict(row[obj] if obj else row, {key: bad}), self.assertRaises(SystemExit):
                verify(self.saved, self.histories, self.snapshots)


if __name__ == "__main__":
    unittest.main()
