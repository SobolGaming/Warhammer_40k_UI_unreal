"""Offline controls for a single Strike declaration. All histories are synthetic."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_melee_declaration.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_selected_fighter.py")))
A, B, units, models = prior.A, prior.B, prior.units, prior.rect.MODELS
GAME, SESSION = prior.GAME, prior.rect.SESSION
DECLINE, USE = "decline_stratagem_window", "use_stratagem"
REROLL = "use-stratagem:command-reroll:target:" + units[B]
HIT = "attack_sequence.hit"
TURN = dict(game_id=GAME, battle_round=1, phase="fight")
WEAPON = dict(attacker_model_instance_id=models[B], weapon_instance_id="weapon", wargear_id="gear",
              weapon_profile_id="profile:strike")


def offer(hit):
    state = dict(original_result=deepcopy(hit), current_values=hit["values"][:], current_total=hit["total"],
                 result_override=None, rerolls=[])
    target = dict(affected_unit_instance_id=units[B], roll_id="die-1", roll_type=HIT)
    ctx = dict(TURN, player_id=B, active_player_id=B, trigger_kind="after_dice_roll", timing_window_id="window",
               trigger_payload=dict(target, source_phase="fight", dice_roll_state=state))
    timing = dict(TURN, active_player_id=B, window_id="window", trigger_event_id="event-8",
                  descriptor=dict(phase="fight", trigger_kind="after_dice_roll", metadata=deepcopy(target)))
    skip = dict(action_id=DECLINE, action_kind="pass", label="Decline Command Re-roll", cost=[], payload={"pass": True},
                controller_id=None)
    use = dict(action_id=REROLL, action_kind="reroll", label="Command Re-roll", source_id="core:command-reroll",
               cost=[dict(resource="cp", amount=1)], controller_id=B,
               payload=dict(option_id=REROLL, roll_state=deepcopy(state), stratagem_id="command-reroll"),
               target_ids=[units[B]], target_spec=target)
    authority = dict(window_id="window", state_hash="a" * 64, revision=1, sequence_number=44)
    window = dict(authority, anchor_event_ids=["event-8"], timing_window=timing, acting_player_id=B,
                  priority_order=[B], eligible_player_ids=[B], default_action_id=DECLINE, legal_actions=[skip, use],
                  metadata=dict(roll_id="die-1", roll_type=HIT, phase="fight"))
    submission = dict(authority, legal_action_fingerprint="b" * 64, submission_kind="opportunity_action")
    definition = dict(name="Command Re-roll", stratagem_id="command-reroll", command_point_cost=1,
                      timing=dict(phase=None, timing_window_id=None, trigger_kind="after_dice_roll"))
    binding = dict(target_kind="friendly_unit", target_player_id=B, target_unit_instance_id=units[B])
    choice = dict(submission_kind=USE, context=deepcopy(ctx), effect_selection=None, target_binding=binding,
                  catalog_record=dict(disabled=False, definition=definition),
                  opportunity_submission=dict(submission, action=deepcopy(use)))
    decline = dict(submission_kind=DECLINE, opportunity_submission=dict(submission, action=deepcopy(skip)))
    options = [dict(option_id=REROLL, label="Command Re-roll", payload=choice),
               dict(option_id=DECLINE, label="Decline Stratagem Window", payload=decline)]
    payload = dict(finite=True, legal_action_fingerprint="b" * 64, opportunity_window_id="window",
                   opportunity_window=window, stratagem_context=ctx)
    return dict(request_id="reroll", decision_type=USE, actor_id=B, options=options, payload=payload)


def automatic(kind):
    scope = dict(TURN, sequence_id="seq", submission_kind=kind, attacker_player_id=B, attacking_unit_instance_id=units[B])
    payload = dict(submission_kind=kind, sequence_id="seq", target_unit_instance_id=units[A])
    if kind == "select_resolve_target_unit":
        name = "target"
        scope.update(target_unit_instance_ids=[units[A]])
    else:
        name = "group"
        scope.update(target_unit_instance_id=units[A], group_ids=[name])
        member = dict(WEAPON, pool_index=0, attacks=7, target_unit_instance_id=units[A],
                      firing_deck_source_model_instance_id=None, firing_deck_source_unit_instance_id=None)
        signature = dict(attacker_model_instance_id=models[B], targeting_rule_ids=["fight_phase_melee"],
                         target_in_range_model_ids=[models[A]], target_visible_model_ids=[models[A]])
        payload.update(gathered_group=dict(group_id=name, pool_indices=[0], total_attacks=7, signature=signature,
                                          contributions=[member], target_unit_instance_id=units[A]))
    option = dict(option_id=name, payload=payload)
    asked = dict(request_id=name + "-request", actor_id=B, decision_type=kind, options=[option], payload=scope)
    auto = dict(request_id=asked["request_id"], decision_type=kind, selected_option_id=name, result_id=name + "-result")
    record = dict(record_id=name + "-record", request=deepcopy(asked), result=dict(auto, actor_id=B, payload=deepcopy(payload)))
    return [("decision_requested", asked), ("decision_recorded", record), ("attack_sequence_auto_selection_recorded", auto)]


def history():
    _, _, request, proposal = prior.history()
    for weapon, name, base, count in zip(proposal["available_weapons"], ["Sweep", "Strike"], [18, 6], [19, 7]):
        key = "profile:" + name.lower()
        weapon.update(weapon_profile_id=key, fixed_attacks=count, maximum_declared_targets=count)
        context = weapon["weapon_ability_selection_context"]
        context["source_request_id"] = "selection-context"
        target = context["target_profiles"][0]["weapon_profile"]
        for detail in (weapon["weapon_profile"], target):
            detail.update(name=name, profile_id=key, abilities=[], keywords=[],
                          range_profile=dict(kind="melee", distance_inches=None))
        weapon["weapon_profile"]["attack_profile"] = dict(fixed_attacks=base, dice_expression=None)
        target["attack_profile"] = dict(fixed_attacks=count, source_fixed_value=base, dice_expression=None)
    issued = check.roll.decision_fields(request)
    issued["payload"]["proposal_request"] = proposal
    row = dict(WEAPON, selected_weapon_ability_ids=[], target_allocations=[dict(target_unit_instance_id=units[A], attacks=7)])
    answer = dict(player_id=B, battle_round=1, unit_instance_id=units[B], proposal_kind="melee_declaration",
                  proposal_request_id="melee", source_decision_request_id="activate", source_decision_result_id="chosen",
                  declarations=[row])
    result = dict(actor_id=B, decision_type="submit_melee_declaration", selected_option_id="submit_parameterized_payload",
                  request_id="melee", result_id="declared", payload=answer)
    record = dict(record_id="record", request=issued, result=result)
    accepted = dict(TURN, phase_body_status="melee_declaration_accepted", request_id="melee", result_id="declared",
                    attack_sequence_id="seq", one_shot_weapon_use_records=[], proposal=deepcopy(answer),
                    proposal_request=deepcopy(proposal))
    rows = [("decision_recorded", record), ("melee_declaration_accepted", accepted),
            *automatic("select_resolve_target_unit"), *automatic("select_attack_weapon_group")]
    for i, value in enumerate([1, 1, 6, 3, 2, 4, 5], 1):
        spec = dict(actor_id=B, expression=dict(quantity=1, sides=6, modifier=0), roll_type=HIT, reroll_forbidden_rule_ids=[],
                    reason=f"Hit roll for profile:strike attack seq:pool-001:attack-{i:03d}")
        rows.append(("dice_rolled", dict(roll_id=f"die-{i}", source="rng", values=[value], total=value, spec=spec)))
    asked = offer(rows[8][1])
    rows.append(("decision_requested", asked))
    events = [dict(event_type=kind, event_id=f"event-{i}", sequence_number=i + 30, payload=payload)
              for i, (kind, payload) in enumerate(rows)]
    original = dict(revision=29, request="melee", decision=check.digest(issued), expected=check.digest(answer))
    interaction = dict(interaction_kind="opportunity_window", submission_kind="finite",
                       constraints=dict(candidate_option_ids=[REROLL, DECLINE]))
    return events, original, dict(deepcopy(asked), is_parameterized=False, interaction=interaction)


def defender_history():
    events, original, _ = history()
    turn = dict(TURN, active_player_id=B, player_id=A)
    trigger = dict(attacking_player_id=B, attack_sequence_id="seq", attacking_unit_instance_id=units[B],
                   selected_target_unit_instance_ids=[units[A]])
    ctx = dict(turn, trigger_kind="after_unit_selected_as_target", trigger_payload=trigger, timing_window_id="react")
    opened = dict(turn, **trigger, stratagem_context=deepcopy(ctx), request_id="defend",
                  phase_body_status="unit_selected_as_target_stratagem_pending")
    use = "use-stratagem:000008431004:target:" + units[A]
    timing = dict(phase="fight", timing_window_id=None, trigger_kind=ctx["trigger_kind"])
    rule = dict(name="Frenzied Resilience", stratagem_id="000008431004", command_point_cost=2, timing=timing)
    binding = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=units[A])
    choice = dict(submission_kind=USE, effect_selection=None, context=deepcopy(ctx), target_binding=binding,
                  catalog_record=dict(disabled=False, definition=rule))
    options = [dict(option_id=DECLINE, label="Decline Stratagem Window", payload=dict(submission_kind=DECLINE)),
               dict(option_id=use, label="Frenzied Resilience", payload=choice)]
    asked = dict(actor_id=A, request_id="defend", decision_type=USE, options=options,
                 payload=dict(finite=True, stratagem_context=ctx))
    ui = dict(submission_kind="finite", interaction_kind="opportunity_window",
              constraints=dict(candidate_option_ids=[DECLINE, use]))
    after = events[:2] + [dict(events[2], payload=asked),
                          dict(events[3], event_type="unit_selected_as_target_stratagem_window_opened", payload=opened)]
    return after, original, dict(deepcopy(asked), is_parameterized=False, interaction=ui)


class MeleeDeclarationTests(unittest.TestCase):
    def setUp(self):
        self.events, self.original, self.request = history()
        self.parts = [e["payload"] for e in self.events]
        self.record, self.accepted = self.parts[:2]
        self.answer = self.record["result"]["payload"]
        self.issued = self.record["request"]
        self.asked = self.parts[-1]
        self.payload = self.asked["payload"]
        self.window = self.payload["opportunity_window"]
        self.use = self.asked["options"][0]["payload"]

    def reject(self, *changes, pending=False):
        for obj, key, value in changes:
            with self.subTest(field=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                current = {**self.request, **self.asked} if pending else self.request
                check.check_events(self.events, GAME, self.original, current)

    def test_strike_after_sweep_and_repeated_faces(self):
        check.check_events(self.events, GAME, self.original, self.request)

    def test_only_the_complete_history_from_this_cursor(self):
        self.reject((self.original, "decision", "stale"), (self.original, "expected", "stale"),
                    (self.original, "request", "other"), (self.original, "revision", 28),
                    (self.events[1], "event_id", "event-0"), (self.events[8], "sequence_number", True),
                    (self.events[9], "event_type", "command_points_spent"))
        for events in (self.events[:-1], self.events + [dict(self.events[0], event_id="extra", sequence_number=46)]):
            with self.assertRaises(SystemExit):
                check.check_events(events, GAME, self.original, self.request)

    def test_issued_profile_model_target_and_effective_count(self):
        p = self.issued["payload"]["proposal_request"]
        strike = p["available_weapons"][1]
        target = strike["weapon_ability_selection_context"]["target_profiles"][0]
        for obj, key, value in ((p, "active_player_id", A), (p, "battle_round", True), (p, "actor_id", A),
                                (p, "source_decision_result_id", ""), (p, "target_unit_instance_ids", [units[B]]),
                                (strike["weapon_ability_selection_context"], "source_request_id", "other"),
                                (strike["weapon_profile"]["attack_profile"], "dice_expression", "D6"),
                                (strike, "model_instance_id", models[A]), (strike, "fixed_attacks", 6),
                                (strike, "is_extra_attacks", 0), (strike["weapon_profile"], "name", "Sweep"),
                                (target["weapon_profile"]["attack_profile"], "fixed_attacks", 6)):
            with self.subTest(field=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                check.declaration(self.issued, GAME)

    def test_exact_answer_and_prior_activation(self):
        row = self.answer["declarations"][0]
        self.reject((self.record["result"], "actor_id", A), (self.record["result"], "selected_option_id", "other"),
                    (self.answer, "source_decision_request_id", "clarity"), (self.answer, "source_decision_result_id", "stale"),
                    (row, "weapon_instance_id", "other"), (row, "weapon_profile_id", "profile:sweep"),
                    (row, "selected_weapon_ability_ids", ["other"]), (row["target_allocations"][0], "attacks", 6),
                    (row["target_allocations"][0], "target_unit_instance_id", units[B]), (self.answer, "battle_round", True))

    def test_acceptance_and_automatic_decisions(self):
        self.reject((self.accepted, "attack_sequence_id", "other"), (self.accepted, "battle_round", True),
                    (self.accepted["proposal_request"], "unit_instance_id", units[A]),
                    (self.accepted["proposal"], "player_id", A), (self.parts[2], "actor_id", A),
                    (self.parts[3]["result"], "selected_option_id", "stale"), (self.parts[4], "result_id", "other"),
                    (self.parts[6], "record_id", "record"), (self.parts[7], "decision_type", "other"))

    def test_consistent_but_wrong_gathered_group(self):
        group = self.parts[5]["options"][0]["payload"]["gathered_group"]
        member = group["contributions"][0]
        for obj, key, value in ((group, "total_attacks", 6), (member, "pool_index", False), (member, "attacks", 6),
                                (member, "weapon_profile_id", "profile:sweep"), (member, "target_unit_instance_id", units[B]),
                                (group["signature"], "target_in_range_model_ids", [models[B]])):
            with self.subTest(field=key), patch.dict(obj, {key: value}):
                record = dict(self.parts[6], request=self.parts[5], result=dict(self.parts[6]["result"],
                              payload=self.parts[5]["options"][0]["payload"]))
                with self.assertRaises(SystemExit):
                    check.check_automatic(self.parts[5], record, self.parts[7], GAME, "seq", check.GROUP, WEAPON)

    def test_exact_seven_hit_dice(self):
        die = self.parts[9]
        self.reject((die, "roll_id", "die-1"), (die, "total", True), (die, "values", [True]),
                    (die["spec"], "actor_id", A), (die["spec"], "roll_type", "attack_sequence.wound"),
                    (die["spec"], "reason", self.parts[8]["spec"]["reason"]), (die["spec"]["expression"], "quantity", True))

    def test_current_offer_uses_the_first_hit(self):
        trigger = self.payload["stratagem_context"]["trigger_payload"]
        self.reject((self.request, "request_id", "stale"), (self.request, "is_parameterized", 0))
        self.reject((self.asked, "actor_id", A), (self.asked, "request_id", "melee"), (self.payload, "finite", 1),
                    (self.window, "anchor_event_ids", ["event-9"]),
                    (self.window["timing_window"], "trigger_event_id", "event-9"),
                    (trigger, "roll_id", "die-2"), (trigger, "source_phase", "shooting"),
                    (trigger["dice_roll_state"], "current_values", [True]), pending=True)

    def test_only_the_issued_reroll_and_pass(self):
        action = self.window["legal_actions"][1]
        self.reject((self.use, "submission_kind", DECLINE), (self.use["target_binding"], "target_player_id", A),
                    (self.use["opportunity_submission"], "state_hash", "f" * 64), (action, "controller_id", A),
                    (self.use["catalog_record"]["definition"], "command_point_cost", True),
                    (self.window, "default_action_id", REROLL), (self.window, "revision", True), pending=True)
        with patch.dict(action, cost=[dict(amount=True, resource="cp")]), \
                patch.dict(self.use["opportunity_submission"], action=action):
            with self.assertRaises(SystemExit):
                check.check_events(self.events, GAME, self.original, {**self.request, **self.asked})

    def test_prepare_only_declines_the_current_offer(self):
        events, original, pending, _ = prior.history()
        offer = events[0]["payload"]["request"]
        pending.update(deepcopy(self.issued))
        events[2]["payload"] = self.issued
        ledgers = {p: dict(player_id=p, command_points=1, transactions=[]) for p in (A, B)}
        saved = dict(session_id=SESSION, baseline={p: dict(original, summary={"viewer": p}, rows=check.digest(models),
                     ledgers=check.digest(ledgers)) for p in (A, B)})
        row = saved["baseline"][B]

        def projection(session, viewer):
            return 29, dict(game_id=GAME, active_player_id=B, current_battle_phase="fight", stage="battle", battle_round=1,
                            current_setup_step=None, viewer_player_id=viewer, projection_state_hash="a" * 64,
                            pending_decision=pending, pending_proposal=pending["payload"]["proposal_request"],
                            battlefield_view=dict(authoritative=dict(models_by_id=models)),
                            public_command_point_ledgers=list(ledgers.values()))

        def metadata(viewer, path):
            return dict(session_state="active", game_id=GAME, event_cursor=viewer,
                        session_revision=29, projection_state_hash="a" * 64)

        with patch.object(check.clarity, "prepare", return_value=saved), patch.object(check.core, "command") as command, \
                patch.object(check.clarity, "verify") as verify, patch.object(check.pile, "snapshot") as snapshot, \
                patch.object(check.core, "projection", side_effect=projection), patch.object(check.core, "check_metadata"), \
                patch.object(check.core, "request", side_effect=metadata), \
                patch.object(check.pile.multi, "viewer_events", return_value=events):
            snapshot.return_value = (dict(row, revision=99), {}, {})
            with self.assertRaises(SystemExit):
                check.prepare()
            command.assert_not_called()
            snapshot.return_value = (row, dict(game_id=GAME), offer)
            prepared = check.prepare()
            for viewer in (A, B):
                current = prepared["baseline"][viewer]
                self.assertEqual(current["cursor"], viewer)
                self.assertEqual(current["summary"], saved["baseline"][viewer]["summary"])
                self.assertEqual(current["expected"], self.original["expected"])
            verify.assert_called_once_with(saved)
            command.assert_called_once_with(SESSION, B, row["revision"],
                                            dict(submission_kind="finite_option", option_id=DECLINE), row["request"])

    def test_defender_can_intervene_before_dice(self):
        events, original, request = defender_history()
        check.check_events(events, GAME, original, request)
        opened = events[-1]["payload"]
        use = events[2]["payload"]["options"][1]["payload"]
        for field, key, value in [(opened, "player_id", B), (opened, "attack_sequence_id", "stale"),
                                  (opened, "selected_target_unit_instance_ids", [units[B]]),
                                  (request, "actor_id", B), (request, "is_parameterized", True),
                                  (events[1]["payload"]["proposal"]["declarations"][0], "weapon_profile_id", "sweep")]:
            with patch.dict(field, {key: value}), self.assertRaises(SystemExit):
                check.check_events(events, GAME, original, request)
        for obj, key, value in [(use["target_binding"], "target_player_id", B),
                                (use["catalog_record"]["definition"], "command_point_cost", 1),
                                (use["context"], "timing_window_id", "old")]:
            with patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                check.check_events(events, GAME, original, {**request, **events[2]["payload"]})

    def test_both_viewer_cursors_boards_and_ledgers(self):
        row = dict(rows="a" * 64, ledgers="b" * 64)
        before = {p: dict(self.original, **row, cursor=p, revision=rev) for p, rev in ((A, 90), (B, 29))}
        saved = dict(session_id=SESSION, baseline=before)
        view = dict(game_id=GAME)

        def events(session, viewer, original, snapshot, projection):
            return [dict(e, sequence_number=i) for i, e in enumerate(self.events, original["revision"] + 1)]

        with patch.object(check.pile, "snapshot", return_value=(row, view, self.request)), \
                patch.object(check.pile.multi, "viewer_events", side_effect=events) as read, \
                patch.object(check.core, "command") as cmd:
            check.verify(saved)
            self.assertEqual(read.call_args_list, [call(SESSION, p, before[p], row, view) for p in (A, B)])
            for viewer in (A, B):
                for key in ("rows", "ledgers"):
                    with patch.dict(before[viewer], {key: "f" * 64}), self.assertRaises(SystemExit):
                        check.verify(saved)
            cmd.assert_not_called()


if __name__ == "__main__":
    unittest.main()
