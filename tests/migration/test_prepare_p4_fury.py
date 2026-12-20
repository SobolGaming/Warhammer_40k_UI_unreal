"""Synthetic Goaded to Fury controls. No Core process, credentials or private receipts."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).resolve().parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p4_fury.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_rifle.py")))
A, B = prior.A, prior.B
GAME = "p4fury-" + "a" * 32
SESSION = "session-" + GAME
REVS = {A: 123, B: 108}
SHOOTER, TARGET = prior.UNIT, prior.ENEMY
MODEL = prior.FORGE
SOURCE = "gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:goaded-to-fury"
STEP = "just_after_enemy_unit_has_shot"
USE = "use-stratagem:goaded-to-fury:target:" + TARGET
DECLINE = "decline_stratagem_window"
SURGE = "surge:" + TARGET + ":target:" + SHOOTER
ROLL = "generic_rule_ir_triggered_normal_move"
BINDING = dict(target_kind="friendly_unit", target_player_id=B, target_unit_instance_id=TARGET)
KINDS = ("decision_recorded", "command_points_spent", "stratagem_used", "rule_execution_effect_applied",
         "dice_rolled", "decision_requested", "generic_stratagem_triggered_normal_move_requested")


def shot(player):
    with patch.dict(prior.fixture.__globals__, GAME=GAME, CTX=dict(prior.CTX, game_id=GAME)):
        frame = prior.fixture(player)
    offer = frame.offered["options"][0]["payload"]
    offer.update(context=deepcopy(frame.offered["payload"]["stratagem_context"]),
                 catalog_record=dict(definition=dict(stratagem_id="command-reroll")))
    frame.events[-1].update(payload=deepcopy(check.rifle.ranger.decision(frame.offered)))
    return frame


def scene(player):
    view = prior.shooting(player)
    view.update(game_id=GAME)
    models = view["battlefield_view"]["authoritative"]["models_by_id"]
    view["unit_display_by_id"] = {SHOOTER: dict(datasheet_id="000000592"), TARGET: dict(datasheet_id="000002638")}
    view["model_display_by_id"] = {
        m: dict(model_instance_id=m, unit_instance_id=r["unit_instance_id"], visible_status="visible",
                datasheet_id="000002638" if m == MODEL else "000000592",
                starting_wounds=12 if m == MODEL else 1, wounds_remaining=10 if m == MODEL else 1)
        for m, r in models.items()
    }
    view["public_command_point_ledgers"] = [dict(player_id=p, command_points=1, transactions=[]) for p in (A, B)]
    view["public_victory_point_ledgers"] = [dict(player_id=p, victory_points=0) for p in (A, B)]
    return view


def order(actor, key):
    view = scene(actor)
    turn = dict(prior.CTX, game_id=GAME)
    ctx = dict(conflict_id="order", game_id=GAME, active_player_id=A, timing_window=turn)
    option = dict(option_id="next:" + key, payload=dict(sequencing_conflict_id="order",
                  deciding_player_id=actor, selected_participant_id=key, timing_window=deepcopy(turn)))
    request = view["pending_decision"]
    request.update(decision_type="resolve_sequencing_order", request_id="sequence-" + key,
                   actor_id=actor, payload=dict(sequencing_conflict=ctx), options=[option])
    return view


def rule_ir():
    params = dict(ability="triggered_normal_move", movement_kind="surge", roll_sides=6, source_step=STEP, one_per_phase=True)
    effect = dict(kind="grant_ability", parameters=[dict(key=k, value=v) for k, v in params.items()])
    return dict(source_id=SOURCE, rule_id=SOURCE + ":rule", ir_hash="52593b25af76583a164c5a647cd57bc0324457d9eb3c435612e3dd54410188aa",
                diagnostics=[], clauses=[dict(clause_id="targeted-vehicle-surge", effects=[effect], diagnostics=[],
                                               unsupported_reason=None, trigger=None, duration=None, conditions=[],
                                               template_id="phase17c:grant-ability", target=dict(kind="friendly_unit", parameters=[]))])


def opportunity(options):
    return dict(interaction_kind="opportunity_window", submission_kind="finite",
                constraints=dict(candidate_option_ids=[o["option_id"] for o in options]))


def offer(player):
    view = scene(player)
    trigger = dict(shot_unit_instance_id=SHOOTER, targeted_unit_instance_ids=[TARGET], shooting_player_id=A,
                   hit_target_unit_instance_ids=[TARGET], attack_sequence_id="attack-sequence",
                   destroyed_target_unit_instance_ids=[], destroyed_enemy_unit_instance_ids=[])
    context = dict(game_id=GAME, player_id=B, active_player_id=A, phase="shooting", battle_round=1, trigger_kind=STEP,
                   timing_window_id="window-" + player, trigger_payload=trigger)
    definition = dict(name="Goaded to Fury", handler_id="generic:rule-ir", stratagem_id="goaded-to-fury",
                      source_id=SOURCE, command_point_cost=1, timing=dict(trigger_kind=STEP, phase="shooting"),
                      effect_payload=dict(rule_ir=rule_ir(), requires_opponent_turn=True, target_requires_surge_eligibility=True,
                                          target_required_trigger_context_list_key="targeted_unit_instance_ids"))
    record = dict(definition=definition, disabled=False, detachment_id="brazen-engines", availability_kind="detachment")
    pay = dict(submission_kind="use_stratagem", catalog_record=record, context=deepcopy(context),
               target_binding=deepcopy(BINDING), effect_selection=None)
    options = [dict(option_id=USE, label="Goaded to Fury", payload=pay),
               dict(option_id=DECLINE, label="Decline Stratagem Window", payload=dict(submission_kind=DECLINE))]
    view["pending_decision"].update(actor_id=B, decision_type="use_stratagem", request_id="pay-" + player, options=options,
                                    payload=dict(finite=True, stratagem_context=context), interaction=opportunity(options))
    return view


def history(player, face=4):
    view = offer(player)
    old = deepcopy(check.rifle.ranger.decision(view["pending_decision"]))
    body = old["options"][0]["payload"]
    ctx = body["context"]
    result = dict(request_id=old["request_id"], decision_type="use_stratagem", actor_id=B,
                  result_id="paid-" + player, selected_option_id=USE, payload=deepcopy(body))
    record = dict(request=old, result=result)
    tx = dict(transaction_id="tx-" + player, player_id=B, amount=-1, battle_round=1, cap_exempt=False,
              source_id="use-" + player, source_kind="stratagem_spend")
    view["public_command_point_ledgers"][1].update(command_points=0, transactions=[deepcopy(tx)])
    spend = dict(transaction=tx, player_id=B, battle_round=1, source_id=tx["source_id"], source_kind=tx["source_kind"],
                 applied_amount=1, requested_amount=1, insufficient_reason=None, status="applied")
    use = dict(use_id=tx["source_id"], player_id=B, active_player_id=A, phase="shooting", battle_round=1,
               request_id=old["request_id"], result_id=result["result_id"], selected_option_id=USE,
               source_id=SOURCE, stratagem_id="goaded-to-fury", handler_id="generic:rule-ir",
               timing_window_id=ctx["timing_window_id"], command_point_transaction_id=tx["transaction_id"],
               command_point_cost=1, target_binding=deepcopy(BINDING), effects_resolved=True,
               targeted_unit_instance_ids=[TARGET], affected_unit_instance_ids=[TARGET],
               effect_payload=deepcopy(body["catalog_record"]["definition"]["effect_payload"]))
    effect = dict(source_id=SOURCE, clause_id="targeted-vehicle-surge", target_unit_instance_ids=[TARGET],
                  rule_ir_hash=rule_ir()["ir_hash"], effect=rule_ir()["clauses"][0]["effects"][0],
                  context=dict(target_player_id=B, player_id=B, source_unit_instance_id=TARGET, target_unit_instance_ids=[TARGET],
                               game_id=GAME, active_player_id=A, phase="shooting", battle_round=1, timing_window_id=ctx["timing_window_id"],
                               trigger_payload=dict(deepcopy(ctx["trigger_payload"]), stratagem_id="goaded-to-fury",
                                                    stratagem_use_id=use["use_id"], effect_selection=None,
                                                    stratagem_context=deepcopy(ctx))))
    die = dict(roll_id="die-" + player, spec=dict(actor_id=B, roll_type=ROLL, expression=dict(quantity=1, sides=6, modifier=0)),
               values=[face], total=face, source="rng")
    roll = dict(original_result=deepcopy(die), current_values=[face], current_total=face, rerolls=[], result_override=None)
    replay = dict(effect_kind=ROLL, stratagem_use_id=use["use_id"], distance_roll=roll, generic_rule_effect=deepcopy(effect))
    unit = dict(unit_instance_id=TARGET, source_id=SOURCE, hook_id="generic:rule-ir",
                replay_payload=replay, distance_reroll_permission=None)
    timing = dict(phase="shooting", source_step=STEP, window_kind="rule_trigger", source_event_id="event-" + player)
    desc = dict(movement_kind="surge", movement_mode="normal", max_distance_inches=float(face), source_rule_id=SOURCE,
                trigger_timing=timing, one_per_phase=True, optional=True)
    both = dict(triggered_movement_kind="surge", descriptor=deepcopy(desc), displacement_kind="surge_move",
                source_rule_id=SOURCE, trigger_timing=deepcopy(timing))
    skip = dict(both, declined=True, movement_phase_action=None, requires_movement_proposal=False)
    take = dict(deepcopy(both), movement_phase_action="surge_move", unit_instance_id=TARGET, surge_target_unit_instance_id=SHOOTER, take_to_the_skies=False,
                requires_movement_proposal=True, closest_target_unit_instance_ids=[SHOOTER], eligible_unit=deepcopy(unit))
    options = [dict(option_id="decline_triggered_movement", payload=skip), dict(option_id=SURGE, payload=take)]
    data = dict(game_id=GAME, battle_round=1, player_id=B, active_player_id=A, current_phase="shooting",
                descriptor=desc, triggered_movement_kind="surge", source_rule_id=SOURCE, trigger_timing=deepcopy(timing),
                requires_movement_proposal=True, movement_phase_action="surge_move", eligible_units=[unit])
    next_request = view["pending_decision"]
    next_request.update(decision_type="select_triggered_movement", request_id="surge-" + player, options=options,
                        payload=data, interaction=opportunity(options))
    grant = dict(game_id=GAME, player_id=B, phase="shooting", battle_round=1, stratagem_use=deepcopy(use),
                 unit_instance_id=TARGET, max_distance_inches=face, distance_roll=deepcopy(roll),
                 request_id=next_request["request_id"], generic_rule_effect=deepcopy(effect))
    payloads = (record, spend, use, effect, die, deepcopy(check.rifle.ranger.decision(next_request)), grant)
    events = [dict(event_type=k, payload=p, sequence_number=REVS[player] + i, event_id=f"{player}-{i}")
              for i, (k, p) in enumerate(zip(KINDS, payloads, strict=True), 1)]
    delta = dict(schema_version="event-delta-v6-viewer-identities", visibility_role="player", session_id=SESSION,
                 game_id=GAME, supplied_cursor="cursor-" + player, from_revision=REVS[player],
                 to_revision=REVS[player] + len(events), has_more=False, resync_required=False,
                 projection_state_hash=view["projection_state_hash"], events=events)
    return view, delta


def metadata(view, revision):
    meta = prior.prior.metadata(view, revision)
    request = view["pending_decision"]
    status = dict(stage="battle", status_kind="waiting_for_decision", actor_id=request["actor_id"],
                  pending_request_id=request["request_id"], decision_type=request["decision_type"])
    meta.update(game_id=GAME, session_id=SESSION, terminal_reason=None, lifecycle_status=status)
    return meta


def returned(actor, revision, view):
    return actor, revision, view, view["pending_decision"]


class PaidSurge(unittest.TestCase):
    def setUp(self):
        self.command = self.enterContext(patch.object(check.core, "command"))
        self.read = self.enterContext(patch.object(check.core, "projection"))
        self.get = self.enterContext(patch.object(check.core, "request"))
        self.setup = self.enterContext(patch.object(check.rifle, "prepare"))
        self.current = self.enterContext(patch.object(check.rect.flow, "current"))
        self.initial = {p: offer(p) for p in (A, B)}
        self.after = {p: history(p) for p in (A, B)}
        self.frames = {p: shot(p) for p in (A, B)}
        self.recheck = deepcopy(self.frames[A].before)
        self.reroll = deepcopy(self.frames[A].after)
        self.payment = offer(B)
        self.sequence = [returned(A, 105, self.reroll), returned(A, 108, order(A, "one")),
                         returned(B, 95, order(B, "two")), returned(B, REVS[B], self.payment)]
        baseline = {}
        for viewer, frame in self.frames.items():
            req = frame.before["pending_decision"]
            record = frame.events[0]["payload"]
            baseline[viewer] = dict(viewer=viewer, revision=prior.REVS[viewer], request=req["request_id"],
                                    cursor="cursor-" + viewer, rows=check.focus.board(frame.before, points=prior.rifle.MOVED),
                                    ledgers=check.digest(frame.before["public_command_point_ledgers"]),
                                    decision=check.digest(record["request"]), expected=check.digest(record["result"]["payload"]))
        self.setup.return_value = dict(session_id=SESSION, baseline=baseline)

    def prepare(self):
        self.current.side_effect = self.sequence
        reads = [(prior.REVS[A], self.recheck)]
        replies = [metadata(self.recheck, prior.REVS[A])]
        for viewer, frame in self.frames.items():
            before = prior.REVS[viewer]
            revision = before + len(frame.events)
            for i, event in enumerate(frame.events, 1):
                event.update(sequence_number=before + i)
            delta = dict(schema_version="event-delta-v6-viewer-identities", visibility_role="player", session_id=SESSION,
                         game_id=GAME, supplied_cursor="cursor-" + viewer, from_revision=before, to_revision=revision,
                         has_more=False, resync_required=False,
                         projection_state_hash=frame.after["projection_state_hash"], events=frame.events)
            reads.append((revision, frame.after))
            replies.extend([metadata(frame.after, revision), delta])
        for viewer, initial in self.initial.items():
            reads.append((REVS[viewer], initial))
            replies.append(metadata(initial, REVS[viewer]))
        self.read.side_effect, self.get.side_effect = reads, replies
        return json.loads(json.dumps(check.prepare()))

    def verify(self, saved):
        reads, replies = [], []
        for p in (A, B):
            view, delta = self.after[p]
            rev = delta["to_revision"]
            reads.append((rev, view))
            replies.extend([metadata(view, rev), delta])
        self.read.side_effect, self.get.side_effect = reads, replies
        return check.verify(saved)

    def test_fire_one_rifle_decline_reroll_sequence_and_stop_before_payment(self):
        saved = self.prepare()
        self.setup.assert_called_once_with(prefix="p4fury-")
        self.assertEqual(saved["session_id"], SESSION)
        shot, decline, first, second = self.command.call_args_list
        self.assertEqual(shot.args[:3], (SESSION, A, prior.REVS[A]))
        self.assertEqual(shot.args[4], "declare-" + A)
        weapon, = shot.args[3]["payload"]["declarations"]
        self.assertEqual(weapon, self.frames[A].shot)
        self.assertEqual(decline, call(SESSION, A, 105, dict(submission_kind="finite_option", option_id=DECLINE), "after-" + A))
        self.assertEqual(first, call(SESSION, A, 108, dict(submission_kind="finite_option", option_id="next:one"), "sequence-one"))
        self.assertEqual(second, call(SESSION, B, 95, dict(submission_kind="finite_option", option_id="next:two"), "sequence-two"))
        self.assertLess(len(json.dumps(saved)), 8192)

    def test_decline_casting_back_the_veil_only_for_this_shooter_and_hit(self):
        self.check_after_shooting("aeldari:path-of-the-outcast:casting-back-the-veil")

    def test_decline_eldritch_suppression_only_for_this_shooter_and_hit(self):
        self.check_after_shooting("aeldari:path-of-the-outcast:eldritch-suppression")

    def test_nomads_has_no_effect_target_and_does_not_require_a_hit(self):
        self.check_after_shooting("aeldari:path-of-the-outcast:nomads-of-the-hidden-way", nomads=True)

    def check_after_shooting(self, name, nomads=False):
        veil = deepcopy(self.reroll)
        req = veil["pending_decision"]
        req.update(request_id="veil")
        ctx = req["payload"]["stratagem_context"]
        ctx.update(trigger_kind="just_after_friendly_unit_has_shot", timing_window_id="after-shot",
                   trigger_payload=dict(shot_unit_instance_id=SHOOTER, hit_target_unit_instance_ids=[TARGET],
                                        attack_sequence_id="attack-sequence", destroyed_target_unit_instance_ids=[],
                                        destroyed_enemy_unit_instance_ids=[]))
        action = req["options"][0]
        action.update(option_id=f"use-stratagem:{name}:target:{SHOOTER}:effect:hit_enemy_unit:{TARGET}")
        use = action["payload"]
        use.update(context=deepcopy(ctx), catalog_record=dict(definition=dict(stratagem_id=name)),
                   target_binding=dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=SHOOTER),
                   effect_selection=dict(effect_selection_kind="hit_enemy_unit", hit_enemy_unit_instance_id=TARGET))
        if nomads:
            action.update(option_id=f"use-stratagem:{name}:target:{SHOOTER}")
            use.update(effect_selection=None)
            self.assertEqual(check.decline_after_shooting(req, GAME), DECLINE)
            ctx["trigger_payload"].update(hit_target_unit_instance_ids=[])
            use.update(context=deepcopy(ctx))
        self.sequence.insert(2, returned(A, 110, veil))
        self.prepare()
        self.assertEqual(self.command.call_args_list[3],
                         call(SESSION, A, 110, dict(submission_kind="finite_option", option_id=DECLINE), "veil"))
        for row, drift in ((action, dict(option_id=USE)), (ctx, dict(player_id=B)),
                           (use["catalog_record"]["definition"], dict(stratagem_id="unknown")),
                           (ctx["trigger_payload"], dict(hit_target_unit_instance_ids=[SHOOTER])),
                           (use, dict(effect_selection=dict(effect_selection_kind="hit_enemy_unit", hit_enemy_unit_instance_id=SHOOTER))),
                           (use["target_binding"], dict(target_player_id=B))):
            self.command.reset_mock()
            with self.subTest(drift=drift), patch.dict(row, drift), self.assertRaises(SystemExit):
                self.prepare()
            self.assertEqual(self.command.call_count, 3)

    def test_no_hit_still_has_a_target_and_can_receive_the_offer(self):
        for view in (*self.initial.values(), self.payment):
            req = view["pending_decision"]
            for ctx in (req["payload"]["stratagem_context"], req["options"][0]["payload"]["context"]):
                ctx["trigger_payload"].update(hit_target_unit_instance_ids=[])
            view["model_display_by_id"][MODEL].update(wounds_remaining=12)
        self.assertIn("health", self.prepare()["baseline"][B])

    def test_refuse_stale_sequence_wrong_actor_or_missing_option(self):
        actor, revision, view, request = self.sequence[2]
        data = request["options"][0]["payload"]
        for row, drift in ((request, dict(request_id="")), (request, dict(actor_id=A)), (request, dict(options=[])),
                           (data, dict(deciding_player_id=A)), (data, dict(sequencing_conflict_id="other")),
                           (view, dict(viewer_player_id=A))):
            self.command.reset_mock()
            with self.subTest(drift=drift), patch.dict(row, drift), self.assertRaises(SystemExit):
                self.prepare()
            self.assertEqual(self.command.call_count, 3)
        self.sequence[2] = returned(actor, prior.REVS[B], view)
        with self.assertRaises(SystemExit):
            self.prepare()

    def test_decline_defender_save_and_reject_mistimed_or_unknown_stratagem(self):
        save = deepcopy(self.reroll)
        save.update(viewer_player_id=B)
        request = save["pending_decision"]
        request.update(actor_id=B, request_id="defend")
        ctx = request["payload"]["stratagem_context"]
        ctx.update(player_id=B)
        ctx["trigger_payload"].update(affected_unit_instance_id=TARGET, roll_type="attack_sequence.save.armour")
        option = request["options"][0]
        option.update(option_id="use-stratagem:command-reroll:target:" + TARGET)
        option["payload"].update(context=deepcopy(ctx))
        self.sequence.insert(1, returned(B, 83, save))
        self.prepare()
        self.assertEqual(self.command.call_args_list[2],
                         call(SESSION, B, 83, dict(submission_kind="finite_option", option_id=DECLINE), "defend"))
        for row, drift in ((ctx, dict(player_id=A)), (ctx, dict(trigger_kind="other")),
                           (option["payload"]["catalog_record"]["definition"], dict(stratagem_id="goaded-to-fury"))):
            self.command.reset_mock()
            with self.subTest(drift=drift), patch.dict(row, drift), self.assertRaises(SystemExit):
                self.prepare()
            self.assertEqual(self.command.call_count, 2)

    def test_verify_declaration_for_both_before_declining(self):
        for p, frame in self.frames.items():
            self.command.reset_mock()
            with self.subTest(player=p), patch.dict(frame.shot, attacker_model_instance_id="ranger-3"), self.assertRaises(SystemExit):
                self.prepare()
            self.assertEqual(self.command.call_count, 1)
            self.current.assert_not_called()

    def test_verify_is_read_only_for_all_faces_and_distinct_viewer_histories(self):
        saved = self.prepare()
        for face in range(1, 7):
            self.after = {p: history(p, face) for p in (A, B)}
            for mock in (self.command, self.read, self.get):
                mock.reset_mock()
            self.assertEqual(self.verify(saved), face)
            self.assertEqual(self.read.call_args_list, [call(SESSION, p) for p in (A, B)])
            self.assertEqual(self.get.call_args_list, [call(p, f"/sessions/{SESSION}" + suffix) for p in (A, B)
                             for suffix in ("", f"/events?cursor=cursor-{p}&limit=500")])
            self.command.assert_not_called()

    def test_no_retry_of_uncertain_rifle_submission_or_changed_declaration(self):
        with patch.dict(self.recheck["pending_decision"]["options"][0], label="changed"), self.assertRaises(SystemExit):
            self.prepare()
        self.command.assert_not_called()
        self.command.reset_mock()
        self.command.side_effect = [TimeoutError()]
        with self.assertRaises(TimeoutError):
            self.prepare()
        self.assertEqual(self.command.call_count, 1)
        self.current.assert_not_called()

    def test_no_payment_or_decline_when_source_or_current_request_changes(self):
        req = self.initial[B]["pending_decision"]
        body = req["options"][0]["payload"]
        effect = body["catalog_record"]["definition"]["effect_payload"]
        for row, drift in ((body["catalog_record"]["definition"], dict(command_point_cost=True)),
                           (effect, dict(runtime_clause_id="unknown")), (effect["rule_ir"], dict(diagnostics=[{}])),
                           (effect["rule_ir"]["clauses"][0], dict(diagnostics=[{}])),
                           (self.initial[B]["model_display_by_id"][MODEL], dict(datasheet_id="000000592")),
                           (body["target_binding"], dict(target_unit_instance_id=SHOOTER)),
                           (req["payload"]["stratagem_context"]["trigger_payload"], dict(targeted_unit_instance_ids=[])),
                           (req["payload"]["stratagem_context"]["trigger_payload"], dict(attack_sequence_completed_event_id="wrong")),
                           (req["payload"]["stratagem_context"]["trigger_payload"], dict(destroyed_target_unit_instance_ids=[TARGET])),
                           (req, dict(request_id="replaced")), (req, dict(actor_id=A))):
            self.command.reset_mock()
            with self.subTest(drift=drift), patch.dict(row, drift), self.assertRaises(SystemExit):
                self.prepare()
            self.assertEqual(self.command.call_count, 4)
        changed = self.reroll["pending_decision"]["options"][0]["payload"]["catalog_record"]["definition"]
        self.command.reset_mock()
        with patch.dict(changed, stratagem_id="goaded-to-fury"), self.assertRaises(SystemExit):
            self.prepare()
        self.assertEqual(self.command.call_count, 1)

    def test_reject_different_attack_even_when_context_copies_match(self):
        for viewer in (A, B):
            req = self.initial[viewer]["pending_decision"]
            ctx = req["payload"]["stratagem_context"]
            other = deepcopy(ctx)
            other["trigger_payload"].update(attack_sequence_id="unrelated")
            body = req["options"][0]["payload"]
            self.command.reset_mock()
            with self.subTest(viewer=viewer), patch.dict(ctx, other), patch.dict(body, context=other), self.assertRaises(SystemExit):
                self.prepare()
            self.assertEqual(self.command.call_count, 4)

    def test_block_foreign_session_and_stale_or_repeated_attack_choice(self):
        saved = self.prepare()
        self.read.reset_mock()
        with self.assertRaises(SystemExit):
            self.verify(dict(saved, session_id=prior.SESSION))
        self.read.assert_not_called()
        self.command.reset_mock()
        with patch.dict(self.reroll["pending_decision"], request_id="declare-" + A), self.assertRaises(SystemExit):
            self.prepare()
        self.assertEqual(self.command.call_count, 1)

    def test_reject_changed_poses_wounds_points_and_mixed_histories_in_each_view(self):
        saved = self.prepare()
        self.command.reset_mock()
        for player in (A, B):
            view, delta = self.after[player]
            models = view["battlefield_view"]["authoritative"]["models_by_id"]
            for row, drift in ((models[MODEL]["pose"]["position"], dict(x_inches=39)), (models["ranger-0"], dict(state="removed")),
                               (view["model_display_by_id"][MODEL], dict(wounds_remaining=8)),
                               (view["public_command_point_ledgers"][1], dict(command_points=1)),
                               (view["public_command_point_ledgers"][0], dict(transactions=[{}])),
                               (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                               (delta, dict(supplied_cursor="other")), (delta, dict(has_more=True)),
                               (delta, dict(events=delta["events"] + [delta["events"][0]])),
                               (view, dict(viewer_player_id=B if player == A else A))):
                with self.subTest(player=player, drift=drift), patch.dict(row, drift), self.assertRaises(SystemExit):
                    self.verify(saved)
        self.command.assert_not_called()

    def test_reject_wrong_payment_roll_target_or_second_answer(self):
        saved = self.prepare()
        self.command.reset_mock()
        for player in (A, B):
            events = self.after[player][1]["events"]
            record, spend, use, effect, die, _, grant = (e["payload"] for e in events)
            for row, drift in ((events[0], dict(event_type="decision_requested")), (events[-1], dict(event_type="decision_recorded")),
                               (record["result"], dict(selected_option_id=DECLINE)), (spend["transaction"], dict(amount=-2)),
                               (use, dict(command_point_cost=True)), (use, dict(player_id=A)), (use, dict(result_id="wrong")),
                               (effect["context"], dict(target_player_id=A)), (effect["context"], dict(target_unit_instance_ids=[SHOOTER])),
                               (effect["context"]["trigger_payload"], dict(attack_sequence_id="other")),
                               (effect, dict(target_unit_instance_ids=[SHOOTER])), (die, dict(total=True)),
                               (die["spec"]["expression"], dict(sides=3)), (grant, dict(max_distance_inches=1)),
                               (grant, dict(request_id="old")), (grant["stratagem_use"], dict(use_id="wrong"))):
                with self.subTest(player=player, drift=drift), patch.dict(row, drift), self.assertRaises(SystemExit):
                    self.verify(saved)
        self.command.assert_not_called()

    def test_reject_mismatched_surge_even_when_reissued_in_the_history(self):
        saved = self.prepare()
        self.command.reset_mock()
        view, delta = self.after[B]
        req = view["pending_decision"]
        p = req["payload"]
        take = req["options"][1]["payload"]
        for row, drift in ((p["descriptor"], dict(movement_kind="triggered")), (p["descriptor"], dict(max_distance_inches=True)),
                           (p["trigger_timing"], dict(source_step="after_enemy_unit_ends_move")),
                           (p["eligible_units"][0]["replay_payload"], dict(stratagem_use_id="wrong")),
                           (take, dict(closest_target_unit_instance_ids=[])), (take, dict(surge_target_unit_instance_id=TARGET)),
                           (take, dict(take_to_the_skies=True))):
            with self.subTest(drift=drift), patch.dict(row, drift), patch.dict(
                    delta["events"][-2], payload=check.rifle.ranger.decision(req)), self.assertRaises(SystemExit):
                self.verify(saved)
        self.after[B] = history(B, 5)
        with self.assertRaisesRegex(SystemExit, "different public"):
            self.verify(saved)
        self.command.assert_not_called()


if __name__ == "__main__":
    unittest.main()
