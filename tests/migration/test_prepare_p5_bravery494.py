"""Synthetic tests, offline. No server, body or private receipt needed."""

import json
import runpy
import sys
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from io import StringIO
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch


def offline(event, args):
    if event.startswith("socket.") or event.startswith("subprocess."):
        raise AssertionError("offline checks cannot call the network or start processes")


if __name__ == "__main__":
    sys.addaudithook(offline)
p = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_bravery494.py"))))
A, B = p.PLAYERS
GAME = p.PREFIX + "a" * 32
SESSION = "session-" + GAME


def alias(viewer, family, index):
    # Generated examples have distinct viewer domains. No real game IDs or aliases are used.
    return f"view-{family}-" + p.digest([viewer, family, index])


def parameter(kind, actor, proposal):
    return dict(schema_version="decision-request-view-v6-viewer-identities",
                decision_type=kind, actor_id=actor, is_parameterized=True, request_id=proposal["request_id"],
                payload=dict(proposal_request=proposal),
                options=[dict(option_id=p.ow.SUBMIT, payload=dict(submission_kind="parameterized"))])


def command(viewer=B):
    ctx = dict(game_id=GAME, active_player_id=B, player_id=B, phase="command", trigger_kind="start_phase",
               battle_round=1, timing_window_id=alias(viewer, "window", "command"))
    definition = dict(stratagem_id="insane-bravery", handler_id="core:insane-bravery", command_point_cost=1,
                      timing=dict(phase="command", trigger_kind="start_phase", timing_window_id=None),
                      restriction_policy=dict(once_per_battle=True, allow_battle_shocked_targets=False),
                      target_spec=dict(enumerable=False, target_kind="friendly_unit", target_policy_id="battle_shock_test_unit"))
    proposal = dict(request_id=alias(viewer, "request", "offer"), actor_id=B, decision_type=p.ow.REACTION, proposal_kind=p.ow.KIND,
                    catalog_record=dict(definition=definition, disabled=False, availability_kind="core"), context=ctx,
                    target_binding=None, effect_selection=None)
    req = parameter(p.ow.REACTION, B, proposal)
    req["payload"]["declinable"] = True
    variant = dict(variant_id=p.ow.KIND, interaction_kind="entity_selection", required_inputs=["selected_entities"],
                   proposal_schema_ref=p.ow.SCHEMA)
    req["interaction"] = dict(submission_variants=[variant], schema_version="interaction-descriptor-v2-variants",
                              submission_kind="parameterized", proposal_kind=p.ow.KIND, interaction_kind="entity_selection",
                              required_inputs=["selected_entities"], selected_entity_ids=[],
                              constraints=dict(proposal_schema_ref=p.ow.SCHEMA, minimum_selections=1, maximum_selections=1,
                              submission_schema_ref="parameterized-submission.schema.json",
                              candidate_option_ids=[p.ow.SUBMIT], entity_kinds=["target"]))
    return req


def shot_view(viewer=A):
    weapon = dict(model_instance_id=p.MODEL[A], weapon_instance_id="weapon", wargear_id="core-heavy-cannon",
                  weapon_profile_id=p.PROFILE, weapon_profile=dict(profile_id=p.PROFILE,
                  attack_profile=dict(fixed_attacks=2), damage_profile=dict(fixed_damage=3)))
    target = dict(observer_model_id=p.MODEL[A], weapon_instance_id="weapon", weapon_profile_id=p.PROFILE,
                  attacker_unit_instance_id=p.UNIT[A], target_unit_instance_id=p.UNIT[B], visibility_cache_key="cache",
                  target_visible_model_ids=[p.MODEL[B]], target_in_range_model_ids=[p.MODEL[B]],
                  is_legal=True, violation_code=None, shooting_types=["normal"], required_weapon_ability_selections=[])
    proposal = dict(available_weapons=[weapon], target_candidates=[target], active_player_id=A, actor_id=A, battle_round=1,
                    unit_instance_id=p.UNIT[A], request_id=alias(viewer, "request", "shot"), phase="shooting", decision_type=p.DECLARE,
                    game_id=GAME, proposal_kind="shooting_declaration", selected_shooting_type="normal", firing_deck_value=None,
                    shooting_weapon_selection_limits=[], visibility_cache_key="cache", source_decision_request_id="source",
                    source_decision_result_id="selected")
    return dict(pending_decision=parameter(p.DECLARE, A, proposal), pending_proposal=proposal, active_player_id=A,
                battle_round=1, stage="battle", game_id=GAME, current_setup_step=None, viewer_player_id=viewer,
                viewer_role="player", projection_schema="game-view-v14-viewer-identities",
                current_battle_phase="shooting", nested_interaction_requests=[])


def history_case(status, viewer=B):
    v = shot_view(viewer)
    req = p.ow.decision(v["pending_decision"])
    shot = p.declaration(v)
    original = dict(request=req["request_id"], state="active", decision=p.digest(req), shot=p.digest(shot),
                    revision=31 if viewer == A else 47, viewer=viewer, cursor=f"synthetic-{viewer}-before")
    events = []

    def append(kind, payload):
        events.append(dict(event_type=kind, payload=deepcopy(payload), event_id=alias(viewer, "event", len(events)),
                           sequence_number=original["revision"] + len(events) + 1))
        return events[-1]["event_id"]

    identity, result_id = req["request_id"], alias(viewer, "result", "shot")
    append("decision_recorded", dict(request=req, result=dict(request_id=identity, result_id=result_id, actor_id=A,
           decision_type=p.DECLARE, selected_option_id=p.ow.SUBMIT, payload=shot)))
    append("shooting_declaration_accepted", dict(request_id=identity, proposal_request_id=identity, result_id=result_id,
           game_id=GAME, unit_instance_id=p.UNIT[A], phase_body_status="declaration_accepted", attack_pools=shot["declarations"]))
    for kind in ("select_resolve_target_unit", "select_attack_weapon_group"):
        pick = dict(option_id=kind, payload=dict(target_unit_instance_id=p.UNIT[B], submission_kind=kind))
        automatic = dict(request_id=alias(viewer, "request", kind), decision_type=kind, actor_id=A, options=[pick], payload={})
        evidence = dict(request_id=automatic["request_id"], result_id=alias(viewer, "result", kind),
                        selected_option_id=kind, decision_type=kind)
        append("decision_requested", automatic)
        append("decision_recorded", dict(request=automatic, result=dict(evidence, actor_id=A, payload=pick["payload"])))
        append("attack_sequence_auto_selection_recorded", evidence)
    count = {"no_damage": 0, "leader_destroyed": 2, "offer": 1, "declined": 1}[status]
    for i, roll in enumerate(["hit"] * 2 + ["wound"] * count + ["save.armour"] * count):
        actor = B if roll == "save.armour" else A
        face = 1 if actor == B or (roll == "hit" and i >= count) else 5
        identity, kind = alias(viewer, "roll", i), "attack_sequence." + roll
        die = dict(roll_id=identity, spec=dict(roll_type=kind, actor_id=actor), values=[face], total=face, source="rng")
        append("dice_rolled", die)
        trigger = dict(roll_type=kind, roll_id=identity, affected_unit_instance_id=p.UNIT[actor], source_phase="shooting",
                       dice_roll_state=dict(original_result=die))
        window = alias(viewer, "window", i)
        scope = dict(phase="shooting", game_id=GAME, trigger_kind="after_dice_roll", timing_window_id=window,
                     battle_round=1, active_player_id=A, player_id=actor)
        ctx = dict(scope, trigger_payload=trigger)
        action = dict(action_id=p.DECLINE, action_kind="pass", cost=[])
        skip = dict(submission_kind=p.DECLINE, opportunity_submission=dict(action=action, window_id=window))
        ids = dict(request_id=alias(viewer, "request", i), result_id=alias(viewer, "result", i), decision_type=p.REROLL)
        choice = dict(decision_type=p.REROLL, actor_id=actor, request_id=ids["request_id"],
                      payload=dict(stratagem_context=ctx, opportunity_window_id=window),
                      options=[dict(option_id=p.DECLINE, payload=skip)])
        append("decision_requested", choice)
        append("decision_recorded", dict(request=choice, result=dict(ids, selected_option_id=p.DECLINE, actor_id=actor,
               payload=skip)))
        append("stratagem_window_declined", dict(scope, **ids))
    left = 5
    for _ in range(count):
        remaining = max(0, left - 3)
        damage = dict(model_instance_id=p.MODEL[B], target_unit_instance_id=p.UNIT[B], requested_damage=3,
                      damage_kind="normal", starting_wounds_remaining=left, final_wounds_remaining=remaining,
                      wounds_lost=left - remaining, excess_damage_lost=3 - left + remaining, destroyed=not remaining)
        key = append("attack_sequence_step", dict(step="damage", payload=dict(weapon_profile_id=p.PROFILE,
                     damage_application=damage)))
        left = remaining
        if not left:
            append("model_destroyed", dict(damage_event_id=key, attacking_unit_instance_id=p.UNIT[A],
                   model_instance_id=p.MODEL[B], target_unit_instance_id=p.UNIT[B]))
    board, models = {}, {}
    for actor, start, now in ((A, 12, 12), (B, 5, left)):
        model, unit = p.MODEL[actor], p.UNIT[actor]
        x, y, f = p.POSE[actor]
        pos = dict(position=dict(x_inches=x, y_inches=y, z_inches=0), facing_degrees=f)
        board[model] = dict(owner_player_id=actor, model_instance_id=model, unit_instance_id=unit,
                            rules_unit_instance_id=unit, state="placed" if now else "destroyed", pose=pos if now else None)
        models[model] = dict(model_instance_id=model, unit_instance_id=unit, visible_status="visible",
                             starting_wounds=start, wounds_remaining=now)
    v.update(active_player_id=B, battlefield_view=dict(authoritative=dict(models_by_id=board)), model_display_by_id=models,
             public_command_point_ledgers=[dict(player_id=actor, command_points=2) for actor in (A, B)],
             public_stratagem_use_records=[], pending_decision=None, pending_proposal=None)
    if left == 2:
        pending = command(viewer)
        proposal = pending["payload"]["proposal_request"]
        v.update(current_battle_phase="command", pending_decision=pending, pending_proposal=proposal)
        asked = p.ow.decision(pending)
        append("decision_requested", asked)
        if status == "declined":
            result = dict(request_id=asked["request_id"], result_id=alias(viewer, "result", "offer"),
                          decision_type=p.ow.REACTION, actor_id=B,
                          selected_option_id=p.ow.SUBMIT, payload=dict(submission_kind=p.DECLINE))
            append("decision_recorded", dict(request=asked, result=result))
            append("stratagem_window_declined", dict(proposal["context"], request_id=asked["request_id"], result_id=result["result_id"],
                   decision_type=p.ow.REACTION))
            scope = dict(game_id=GAME, active_player_id=B, battle_round=1, phase="command", source_kind="command_battle_shock")
            spec = dict(actor_id=p.UNIT[B], roll_type="battle_shock_roll", expression=dict(quantity=2, sides=6, modifier=0))
            test = dict(unit_instance_id=p.UNIT[B], player_id=B, game_id=GAME, battle_round=1, leadership_target=5, spec=spec,
                        reason="command_phase_required", below_half_strength_context=dict(
                        single_model_starting_wounds=5, single_model_wounds_remaining=2))
            append("battle_shock_test_requested", dict(scope, battle_shock_test_request=test))
            die = dict(source="rng", spec=spec, values=[3, 1], total=4, roll_id=alias(viewer, "roll", "test"))
            append("dice_rolled", die)
            shock = dict(request=test, total=4, passed=False, leadership_target=5,
                         modified_roll=dict(final_value=4, unmodified=dict(roll_id=die["roll_id"], roll_type="battle_shock_roll",
                         value=4, component_values=[3, 1], result_override=None)),
                         roll_state=dict(original_result=die, current_values=[3, 1], current_total=4, rerolls=[], result_override=None))
            append("battle_shock_test_resolved", dict(scope, auto_passed=False, battle_shock_result=shock))
    if status in ("no_damage", "declined"):
        movement = dict(decision_type=p.MOVE, request_id=alias(viewer, "request", "move"), actor_id=B, is_parameterized=False,
                        schema_version="decision-request-view-v6-viewer-identities", options=[dict(option_id=p.UNIT[B])], payload={})
        v.update(current_battle_phase="movement", pending_decision=movement, pending_proposal=None)
        append("decision_requested", p.ow.decision(movement))
    v["projection_state_hash"] = p.digest(v)
    return events, original, json.loads(json.dumps(v))


def paid_case(viewer, answered):
    events, before, view = history_case("offer", viewer)
    asked = events.pop()["payload"]
    source = "gw-11e-core-stratagems:core:insane-bravery"
    for item in (asked["payload"]["proposal_request"], view["pending_proposal"],
                 view["pending_decision"]["payload"]["proposal_request"]):
        item["catalog_record"]["definition"].update(source_id=source, effect_payload=None)

    def append(kind, data):
        events.append(dict(event_type=kind, event_id=alias(viewer, "event", len(events)), payload=deepcopy(data),
                           sequence_number=before["revision"] + len(events) + 1))

    view["public_victory_point_ledgers"] = [dict(player_id=v, victory_points=0, transactions=[]) for v in (A, B)]
    for ledger in view["public_command_point_ledgers"]:
        player = ledger["player_id"]
        credits = ledger["transactions"] = []
        for actor in (A, B):
            gain = dict(player_id=player, battle_round=1, source_kind="command_phase_start",
                        source_id="gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-" + actor)
            credits.append(dict(gain, transaction_id=f"credit-{player}-{actor}", amount=1, cap_exempt=True))
        append("command_points_gained", dict(gain, transaction=credits[-1], status="applied",
               requested_amount=1, applied_amount=1, capped_reason=None))
    append("decision_requested", asked)
    oc = dict(characteristic="objective_control", final=1, redaction=dict(hidden=False))
    view["model_display_by_id"][p.MODEL[B]]["current_characteristics"] = dict(OC=oc)
    if not answered:
        view["projection_state_hash"] = p.digest(view)
        return events, before, view

    unit = p.UNIT[B]
    proposal = deepcopy(asked["payload"]["proposal_request"])
    for field in ("actor_id", "request_id", "decision_type"):
        del proposal[field]
    binding = dict(target_kind="friendly_unit", target_unit_instance_id=unit, target_player_id=B)
    proposal["target_binding"] = binding
    ids = dict(request_id=asked["request_id"], result_id=alias(viewer, "result", "use"))
    answer = dict(ids, actor_id=B, decision_type=p.ow.REACTION, selected_option_id=p.ow.SUBMIT,
                  payload=dict(proposal=proposal))
    append("decision_recorded", dict(record_id=alias(viewer, "record", "paid"), request=asked, result=answer))
    append("stratagem_target_proposal_accepted", dict(ids, proposal=proposal))
    debit = dict(player_id=B, battle_round=1, source_id="paid-use", source_kind="stratagem_spend")
    tx = dict(debit, transaction_id="spent", amount=-1, cap_exempt=False)
    append("command_points_spent", dict(debit, status="applied", requested_amount=1, applied_amount=1,
           insufficient_reason=None, transaction=tx))
    view["public_command_point_ledgers"][1]["transactions"].append(tx)
    view["public_command_point_ledgers"][1]["command_points"] = 1
    use = dict(ids, player_id=B, active_player_id=B, battle_round=1, phase="command", use_id="paid-use",
               source_id=source, stratagem_id="insane-bravery", timing_window_id=proposal["context"]["timing_window_id"],
               selected_option_id=p.ow.SUBMIT, target_binding=binding, targeted_unit_instance_ids=[unit],
               affected_unit_instance_ids=[unit], handler_id="core:insane-bravery", command_point_cost=1,
               command_point_modifier_ids=[], command_point_modifier_source_ids=[], command_point_transaction_id="spent",
               effects_resolved=True, unresolved_reason=None, effect_selection=None, effect_payload=None)
    append("stratagem_used", use)
    view["public_stratagem_use_records"] = [use]
    effect = dict(effect_id="test-effect", source_rule_id=source, owner_player_id=B, target_unit_instance_ids=[unit],
                  started_battle_round=1, started_phase="command",
                  expiration=dict(expiration_kind="end_phase", phase="command", player_id=B, battle_round=1),
                  effect_payload=dict(effect_kind="battle_shock_auto_pass", stratagem_use_id="paid-use"))
    append("insane_bravery_auto_pass_registered", dict(game_id=GAME, player_id=B, battle_round=1, phase="command",
           stratagem_use=use, persisting_effect=effect))
    turn = dict(game_id=GAME, active_player_id=B, battle_round=1)
    command = dict(turn, phase="command")
    strength = dict(player_id=B, unit_instance_id=unit, starting_model_count=1, current_model_count=1,
                    single_model_starting_wounds=5, single_model_wounds_remaining=2, is_below_starting_strength=True,
                    is_at_half_strength=False, is_below_half_strength=True)
    candidate = dict(unit_instance_id=unit, component_unit_instance_ids=[unit], is_battle_shocked=False,
                     eligibility_reasons=["at_or_below_half_strength"], forced_test_applications=[],
                     below_half_strength_context=strength)
    append("battle_shock_step_snapshot_created", dict(command, battle_shock_phase_start_unit_ids=[],
           battle_shock_candidate_inventory=[candidate]))
    ctx = dict(command, source_kind="command_battle_shock")
    spec = dict(actor_id=unit, roll_type="battle_shock_roll", expression=dict(quantity=2, sides=6, modifier=0),
                reason="Battle-shock test for " + unit, reroll_forbidden_rule_ids=[])
    test = dict(request_id=alias(viewer, "request", "shock"), unit_instance_id=unit, player_id=B, game_id=GAME,
                battle_round=1, leadership_target=5, spec=spec, reason="command_phase_required",
                below_half_strength_context=strength)
    append("battle_shock_test_requested", dict(ctx, battle_shock_test_request=test))
    die = dict(roll_id=alias(viewer, "roll", "fixed"), spec=spec, values=[6, 6], total=12, source="fixed")
    append("dice_rolled", die)
    append("battle_shock_test_auto_passed", dict(command, unit_instance_id=unit, persisting_effect=effect))
    append("battle_shock_modifier_applications_recorded", dict(ctx, battle_shock_test_request=test,
           phase_start_battle_shocked_unit_ids=[], battle_shock_modifier_applications=[]))
    raw = dict(roll_id=die["roll_id"], roll_type="battle_shock_roll", value=12, component_values=[6, 6], result_override=None)
    modified = dict(unmodified=raw, intrinsic_offset=0, modifiers=[], unbounded_value=12,
                    modified_value=12, final_value=12, applied_modifier_ids=[])
    shock = dict(result_id=alias(viewer, "result", "shock"), request=test, total=12, leadership_target=5, passed=True,
                 modified_roll=modified, roll_state=dict(original_result=die, current_values=[6, 6], current_total=12,
                                                       rerolls=[], result_override=None))
    append("battle_shock_test_resolved", dict(ctx, auto_passed=True, state_update="not_required",
           cleared_battle_shocked_unit_ids=[], battle_shock_result=shock))
    append("battle_shock_step_completed", dict(command, battle_shock_test_count=1, battle_shock_results=[shock],
           completed_battle_shock_test_request_ids=[test["request_id"]]))
    if viewer == B:
        append("primary_scoring_commit_checkpoint_recorded", dict(scoring_player_id=B,
               checkpoint=dict(command, player_id=B, battle_shocked_unit_instance_ids=[])))
    append("battle_phase_completed", dict(turn, completed_phase="command", next_phase="movement",
           phase_body_status="command_phase_complete"))
    append("movement_phase_entered", dict(turn, phase="movement"))
    selected = dict(unit_instance_id=unit, component_unit_instance_ids=[unit],
                    model_instance_ids=[p.MODEL[B]], unit_location="battlefield")
    movement = dict(decision_type=p.MOVE, request_id=alias(viewer, "request", "next"), actor_id=B,
                    schema_version="decision-request-view-v6-viewer-identities", is_parameterized=False,
                    options=[dict(option_id=unit, payload=selected)],
                    payload=dict(turn, phase="movement", source_rule_id="gw-11e-core-rules:movement-phase:move-units-step"))
    append("decision_requested", p.ow.decision(movement))
    view.update(current_battle_phase="movement", pending_decision=movement, pending_proposal=None)
    view["projection_state_hash"] = p.digest(view)
    return events, before, view


class SyntheticHost:
    """Supply detached public GET responses directly to the shared reader."""

    def __init__(self, status="offer"):
        self.calls = []
        self.baseline, self.meta, self.views, self.delta = {}, {}, {}, {}
        for viewer in (A, B):
            if status in ("paid_offer", "paid"):
                events, before, view = paid_case(viewer, status == "paid")
            else:
                events, before, view = history_case(status, viewer)
            self.baseline[viewer] = before
            revision = before["revision"] + len(events)
            common = dict(session_id=SESSION, game_id=GAME, session_revision=revision,
                          event_cursor=f"synthetic-{viewer}-{revision}", projection_state_hash=view["projection_state_hash"])
            pending = view["pending_decision"]
            lifecycle = None if not pending else dict(status_kind="waiting_for_decision", stage="battle",
                         actor_id=B, decision_type=pending["decision_type"], pending_request_id=pending["request_id"])
            self.meta[viewer] = dict(common, schema_version="session-metadata-v47-contract",
                session_state="active" if pending else "terminal", server_contract_version=p.ow.VERSION,
                engine_build_id=p.ow.BUILD, visibility=dict(role="player", player_id=viewer),
                lifecycle_status=lifecycle, terminal_reason=None if pending else dict(code="game_complete"))
            self.views[viewer] = dict(common, schema_version="session-projection-v10-viewer-identities",
                                     visibility_role="player", projection=view)
            self.delta[viewer] = dict(schema_version="event-delta-v6-viewer-identities", visibility_role="player",
                session_id=SESSION, game_id=GAME, supplied_cursor=before["cursor"], from_revision=before["revision"],
                to_revision=revision, events=events, projection_state_hash=view["projection_state_hash"],
                has_more=False, resync_required=False)

    def get(self, viewer, path):
        self.calls.append((viewer, path))
        before = self.baseline[viewer]
        root = "/sessions/" + SESSION
        choices = {root: self.meta[viewer], root + "/projection": self.views[viewer],
                   root + "/events?cursor=" + before["cursor"] + "&limit=500": self.delta[viewer]}
        return deepcopy(choices[path])

    def receipt(self):
        with patch.object(p.core, "request", self.get):
            facts, stop = p.observe(SESSION, self.baseline)
        self.calls.clear()
        return dict(session_id=SESSION, version=p.ow.VERSION, build=p.ow.BUILD, baseline=deepcopy(self.baseline),
                    status=facts["status"], stop=stop)

    def check(self, receipt, unanswered=True):
        with patch.object(p.core, "request", self.get):
            return p.verify(receipt, unanswered=unanswered)


class PaidOffline(unittest.TestCase):
    def setUp(self):
        self.saved = SyntheticHost("paid_offer").receipt()

    def verify(self, host):
        with patch.object(p.core, "request", host.get), patch.object(p.ow, "command", side_effect=AssertionError):
            return p.verify_paid(self.saved)

    def test_paid_cli_reads_players_only(self):
        host = SyntheticHost("paid")
        stub = SimpleNamespace(environ={p.core.TOKENS[player]: "synthetic" for player in (A, B)})
        data = json.dumps(self.saved).encode()
        with TemporaryDirectory(dir=Path(__file__).resolve().parent) as directory:
            path = Path(directory) / (p.PREFIX + "c" * 32 + ".json")
            path.write_bytes(data)
            with patch.dict(p.main.__globals__, os=stub), patch.object(p.core, "LOCAL", path.parent), \
                    patch.object(p.core, "request", host.get), patch.object(p.ow, "command") as submit, \
                    redirect_stdout(StringIO()) as output:
                p.main(["--verify-paid", str(path)])
            submit.assert_not_called()
            self.assertEqual(data, path.read_bytes())
        self.assertEqual([v for v, _ in host.calls], [A] * 3 + [B] * 3)
        self.assertEqual(json.loads(output.getvalue()), dict(status="paid", wounds=2, objective_control=1,
                         auto_passed=True, cp_spent=1, cp=[2, 1], vp=[0, 0], pending=p.MOVE,
                         rolls=[["attack_sequence.hit", 5], ["attack_sequence.hit", 1],
                                ["attack_sequence.wound", 5], ["attack_sequence.save.armour", 1]]))

    def test_paid_is_separate_from_both_free_checks(self):
        self.assertEqual(SyntheticHost("paid_offer").check(self.saved)["status"], "offer")
        for unanswered in (True, False):
            self.assertRaises(SystemExit, SyntheticHost("paid").check, self.saved, unanswered)
        for status in ("paid_offer", "declined"):
            self.assertRaises(SystemExit, self.verify, SyntheticHost(status))
        for status in ("leader_destroyed", "no_damage"):
            self.saved = SyntheticHost(status).receipt()
            host = SyntheticHost("paid")
            self.assertRaises(SystemExit, self.verify, host)
            self.assertFalse(host.calls)

    def test_paid_requires_original_offer_and_build(self):
        for field in ("history", "revision", "build", "sequence", "truncated"):
            with self.subTest(field=field):
                host = SyntheticHost("paid")
                if field == "history":
                    host.delta[B]["events"][0]["event_id"] = alias(B, "event", "changed")
                elif field == "revision":
                    self.saved["stop"][A]["revision"] += 1
                elif field == "build":
                    host.meta[B]["engine_build_id"] = "wrong"
                elif field == "sequence":
                    host.delta[A]["events"][-1]["sequence_number"] += 1
                else:
                    host.delta[B]["has_more"] = True
                self.assertRaises(SystemExit, self.verify, host)
                self.saved = SyntheticHost("paid_offer").receipt()

    def test_paid_event_drift_in_either_history(self):
        bad = (
            ("decision_recorded", ("result", "actor_id"), A),
            ("decision_recorded", ("result", "payload", "proposal", "context", "timing_window_id"), "wrong"),
            ("decision_recorded", ("result", "payload", "proposal", "target_binding", "target_player_id"), A),
            ("stratagem_target_proposal_accepted", ("proposal", "target_binding", "target_unit_instance_id"), p.UNIT[A]),
            ("stratagem_target_proposal_accepted", ("result_id",), alias(A, "result", "other")),
            ("command_points_spent", ("transaction", "amount"), 1),
            ("command_points_spent", ("applied_amount",), True),
            ("stratagem_used", ("effects_resolved",), False),
            ("stratagem_used", ("command_point_cost",), 0),
            ("stratagem_used", ("affected_unit_instance_ids",), [p.UNIT[A]]),
            ("insane_bravery_auto_pass_registered", ("persisting_effect", "effect_payload", "stratagem_use_id"), "other"),
            ("battle_shock_step_snapshot_created", ("battle_shock_candidate_inventory", 0, "is_battle_shocked"), True),
            ("battle_shock_test_requested", ("battle_shock_test_request", "unit_instance_id"), p.UNIT[A]),
            ("dice_rolled", ("source",), "rng"),
            ("dice_rolled", ("values",), [5, 6]),
            ("battle_shock_test_auto_passed", ("persisting_effect", "effect_id"), "other"),
            ("battle_shock_modifier_applications_recorded", ("phase_start_battle_shocked_unit_ids",), [p.UNIT[B]]),
            ("battle_shock_test_resolved", ("auto_passed",), False),
            ("battle_shock_test_resolved", ("state_update",), "battle_shocked"),
            ("battle_shock_test_resolved", ("battle_shock_result", "passed"), False),
            ("battle_shock_test_resolved", ("battle_shock_result", "roll_state", "current_total"), 10),
            ("battle_shock_step_completed", ("battle_shock_test_count",), 0),
            ("battle_phase_completed", ("next_phase",), "shooting"),
            ("movement_phase_entered", ("active_player_id",), A),
            ("decision_requested", ("options", 0, "option_id"), p.UNIT[A]),
        )
        for viewer in (A, B):
            for event, path, value in bad:
                with self.subTest(viewer=viewer, event=event, field=path):
                    host = SyntheticHost("paid")
                    data = p.payloads(host.delta[viewer]["events"], event)[-1]
                    for key in path[:-1]:
                        data = data[key]
                    data[path[-1]] = value
                    self.assertRaises(SystemExit, self.verify, host)

    def test_reject_duplicate_reordered_or_extra_action(self):
        events, original, view = paid_case(B, True)
        index = self.saved["stop"][B]["revision"] - original["revision"]
        extra = dict(events[index], event_id=alias(B, "event", "extra"))
        for changed in (events[:index] + [extra] + events[index:], events + [extra],
                        events[:index] + events[index + 1:], events[:index] + events[index:index + 2][::-1] + events[index + 2:]):
            self.assertRaises(SystemExit, p.paid_history, changed, original, self.saved["stop"][B], view)

    def test_own_scoring_checkpoint_cannot_contradict_the_pass(self):
        for key, value in (("player_id", A), ("battle_shocked_unit_instance_ids", [p.UNIT[B]])):
            host = SyntheticHost("paid")
            commit, = p.payloads(host.delta[B]["events"], "primary_scoring_commit_checkpoint_recorded")
            commit["checkpoint"][key] = value
            self.assertRaisesRegex(SystemExit, "checkpoint owner or Battle-shock", self.verify, host)

    def test_wrong_projected_balances_leader_or_movement(self):
        for path, value in (
            (("public_command_point_ledgers", 0, "command_points"), 1),
            (("public_command_point_ledgers", 1, "command_points"), 2),
            (("public_command_point_ledgers", 1, "transactions", 2, "transaction_id"), "other"),
            (("public_victory_point_ledgers", 0, "victory_points"), 1),
            (("public_stratagem_use_records", 0, "result_id"), "other"),
            (("model_display_by_id", p.MODEL[B], "wounds_remaining"), 5),
            (("model_display_by_id", p.MODEL[B], "current_characteristics", "OC", "final"), 0),
            (("pending_decision", "options", 0, "payload", "model_instance_ids"), [p.MODEL[A]]),
            (("pending_proposal",), {}),
        ):
            with self.subTest(path=path):
                host = SyntheticHost("paid")
                data = host.views[B]["projection"]
                for key in path[:-1]:
                    data = data[key]
                data[path[-1]] = value
                self.assertRaises(SystemExit, self.verify, host)


class Offline(unittest.TestCase):
    def test_template(self):
        first, second = p.creation_payload()["config"], p.creation_payload()["config"]
        self.assertTrue(first["private_rng_seed"] != second["private_rng_seed"] and len(first["private_rng_seed"]) == 64)
        self.assertTrue(first["game_id"] != second["game_id"])
        canonical = json.loads((p.ROOT / "Content/RuntimeData/Core" / p.core.PIN / "session-create.json").read_bytes())["config"]
        self.assertEqual({k for k in canonical if canonical[k] != first[k]},
                         {"game_id", "private_rng_seed", "army_muster_requests", "reserve_unit_points"})
        for idx, name in enumerate(("core-vehicle-monster", "core-character-leader")):
            entry, = first["army_muster_requests"][idx]["unit_selections"]
            self.assertEqual(entry["datasheet_id"], name)
            self.assertEqual(entry["model_profile_selections"], [dict(model_count=1, model_profile_id=name)])
        self.assertEqual(first["reserve_unit_points"], [])

    def test_issued_placement(self):
        for actor in (A, B):
            proposal = dict(request_id="deploy", player_id=actor, game_id=GAME, proposal_kind="deployment_placement",
                            ruleset_descriptor_hash="hash", setup_step="deploy_armies", context={}, placement_kind="deployment",
                            unit_instance_id=p.UNIT[actor], model_instance_ids=[p.MODEL[actor]])
            v = dict(game_id=GAME, pending_proposal=proposal, pending_decision=parameter(p.DEPLOY, actor, proposal))
            row, = p.deployment(v, actor)["payload"]["model_placements"]
            self.assertEqual(row["model_instance_id"], proposal["model_instance_ids"][0])
            self.assertEqual(row["pose"]["position"]["x"], p.POSE[actor][0])
            proposal["model_instance_ids"] = ["other"]
            self.assertRaises(SystemExit, p.deployment, v, actor)

    def test_history(self):
        for status in ("no_damage", "leader_destroyed", "offer", "declined"):
            with self.subTest(status=status):
                result = p.history(*history_case(status))
                self.assertEqual(result["status"], status)
                if status == "declined":
                    self.assertIs(result["shock"]["passed"], False)

    def test_fixed_opening_stops_before_firing(self):
        steps = []

        def enqueue(actor, stage, req, phase=None):
            req["request_id"] = str(len(steps))
            req["actor_id"] = actor
            row = dict(viewer=actor, state="active", revision=3 + len(steps) * 2)
            view = dict(pending_decision=req, viewer_player_id=actor, stage=stage, active_player_id=A,
                        battle_round=1, current_battle_phase=phase, game_id=GAME,
                        pending_proposal=req.get("payload", {}).get("proposal_request"))
            steps.append((row, view))

        def choice(actor, kind, key, phase=None):
            req = dict(decision_type=kind, is_parameterized=False, options=[dict(option_id=key)])
            enqueue(actor, "battle" if phase else "setup", req, phase)

        for actor in (A, B):
            choice(actor, "select_secondary_missions", p.core.FIXED)
        choice(A, "select_reserve_declaration", "complete_reserve_declarations")
        for actor in (B, A):
            choice(actor, "select_deployment_unit", "deploy:" + p.UNIT[actor])
            placement = dict(request_id=str(len(steps)), player_id=actor, unit_instance_id=p.UNIT[actor],
                             model_instance_ids=[p.MODEL[actor]], game_id=GAME, proposal_kind="deployment_placement",
                             ruleset_descriptor_hash="hash", setup_step="deploy_armies", placement_kind="deployment", context={})
            enqueue(actor, "setup", parameter(p.DEPLOY, actor, placement))
        choice(A, p.MOVE, p.UNIT[A], "movement")
        choice(A, "select_movement_action", "remain_stationary", "movement")
        choice(A, "select_shooting_unit", p.UNIT[A], "shooting")
        choice(A, "select_shooting_type", "normal", "shooting")
        enqueue(A, "battle", dict(decision_type=p.DECLARE), "shooting")
        expected = [(row["viewer"], row["revision"], view["pending_decision"]["request_id"]) for row, view in steps[:-1]]
        with patch.dict(p.reach_declaration.__globals__, current=lambda *_: steps.pop(0)), patch.object(p.ow, "command") as send:
            p.reach_declaration("synthetic", set())
            self.assertEqual([(call.args[1], call.args[2], call.args[4]) for call in send.call_args_list], expected)
            self.assertFalse(steps)

    def test_no_invented_targets_or_choices(self):
        view = shot_view()
        view["pending_proposal"]["target_candidates"][0]["is_legal"] = False
        self.assertRaises(SystemExit, p.declaration, view)
        _, _, view = history_case("offer")
        for path, value in ((("actor_id",), A), (("payload", "declinable"), False),
                            (("payload", "proposal_request", "target_binding"), {}),
                            (("payload", "proposal_request", "catalog_record", "definition", "command_point_cost"), 2)):
            clone = deepcopy(view)
            part = clone["pending_decision"]
            for key in path[:-1]:
                part = part[key]
            part[path[-1]] = value
            self.assertRaises(SystemExit, p.offer, clone)

    def test_reject_damage_drift(self):
        case = history_case("offer")
        p.payloads(case[0], "attack_sequence_step")[0]["payload"]["damage_application"]["requested_damage"] = 2
        self.assertRaises(SystemExit, p.history, *case)

    def test_reject_paid_or_auto_pass(self):
        for field in ("command_points_spent", "insane_bravery_auto_pass_registered", "battle_shock_test_auto_passed"):
            case = history_case("declined")
            case[0].insert(-1, dict(event_type=field, event_id="paid", payload={}))
            self.assertRaises(SystemExit, p.history, *case)

    def test_no_repeated_submission(self):
        req = dict(request_id="issued", actor_id=A)
        view = dict(viewer_player_id=A, pending_decision=req)
        args = ("synthetic", dict(viewer=A, state="active", revision=19), view, {}, set())
        with patch.object(p.ow, "command", side_effect=TimeoutError) as submit:
            self.assertRaises(TimeoutError, p.send, *args)
            self.assertRaises(SystemExit, p.send, *args)
            submit.assert_called_once()

    def test_disagreeing_histories(self):
        host, after = SyntheticHost(), SyntheticHost("declined")
        saved = host.receipt()
        for key in ("meta", "views", "delta"):
            getattr(host, key)[A] = getattr(after, key)[A]
        self.assertRaisesRegex(SystemExit, "different outcomes", host.check, saved)

    def test_distinct_viewer_windows_and_revisions(self):
        host = SyntheticHost()
        saved = host.receipt()
        windows = [host.views[v]["projection"]["pending_proposal"]["context"]["timing_window_id"] for v in (A, B)]
        self.assertNotEqual(*windows)
        self.assertNotEqual(saved["stop"][A]["revision"], saved["stop"][B]["revision"])
        self.assertEqual(host.check(saved)["status"], "offer")
        after = SyntheticHost("declined")
        self.assertEqual(after.check(saved, False)["status"], "declined")

    def test_preparation_and_control_use_exact_issued_requests(self):
        for control, change in ((False, False), (True, False), (True, True)):
            with self.subTest(control=control, change=change):
                pending, declined = SyntheticHost(), SyntheticHost("declined")
                saved = pending.receipt()
                reads, issued = [], []
                for viewer in (A, B, A):
                    view = history_case("no_damage", viewer)[2]
                    view.update(shot_view(viewer))
                    for row in view["public_command_point_ledgers"]:
                        row["command_points"] = 1
                    before = pending.baseline[viewer]
                    reads.append((dict(viewer=viewer, state="active", revision=before["revision"], cursor=before["cursor"]), view))
                for viewer in (A, B):
                    events = pending.delta[viewer]["events"]
                    for event in events:
                        req = event["payload"]
                        if event["event_type"] == "decision_requested" and req["decision_type"] == p.REROLL and req["actor_id"] == viewer:
                            issued.append((dict(viewer=viewer, state="active", revision=event["sequence_number"]),
                                           dict(viewer_player_id=viewer, game_id=GAME, battle_round=1, active_player_id=A,
                                                current_battle_phase="shooting", pending_decision=dict(req, is_parameterized=False))))
                with patch.object(p.core, "request", pending.get):
                    first = [p.read(SESSION, v) for v in (A, B)]
                    last = p.read(SESSION, B)
                issued.append(first[1])
                reads.extend(first)
                if control:
                    if change:
                        last[0]["cursor"] = "changed"
                    reads.append(last)
                    if not change:
                        with patch.object(p.core, "request", declined.get):
                            reads.extend(p.read(SESSION, v) for v in (A, B))

                def read(session, viewer):
                    row, view = reads.pop(0)
                    self.assertEqual((session, viewer), (SESSION, row["viewer"]))
                    return row, view

                history_hosts = iter((pending, pending, declined, declined))

                def get(viewer, path):
                    return next(history_hosts).get(viewer, path)

                changes = dict(begin=lambda: SESSION, reach_declaration=lambda *_: None,
                               current=lambda *_: issued.pop(0), read=read)
                with patch.dict(p.prepare.__globals__, changes), patch.object(p.core, "request", get), \
                        patch.object(p.ow, "command") as submit:
                    if change:
                        self.assertRaisesRegex(SystemExit, "offer changed", p.prepare, control)
                    else:
                        receipt, facts = p.prepare(control)
                        self.assertEqual(facts["status"], "declined" if control else "offer")
                        self.assertEqual(receipt, saved)
                self.assertFalse(issued or reads)
                calls = [call.args for call in submit.call_args_list]
                self.assertEqual(len(calls), 6 if control and not change else 5)
                self.assertEqual(calls[0][3], p.parameterized(p.declaration(shot_view(A))))
                self.assertEqual([call[3] for call in calls[1:5]], [dict(submission_kind="finite_option", option_id=p.DECLINE)] * 4)
                if control and not change:
                    self.assertEqual(calls[-1], (SESSION, B, saved["stop"][B]["revision"],
                                     p.parameterized(dict(submission_kind=p.DECLINE)), command(B)["request_id"]))

    def test_internal_or_malformed_aliases(self):
        for value in ("insane-bravery-battle-shock-round-1-player-player-b", None, False, 7,
                      "view-request-" + "a" * 64, "view-window-" + "b" * 63, "view-window-" + "a" * 65,
                      "view-window-" + "F" * 64, "view-window-" + "z" * 64, "view-window-" + "c" * 64 + "\n"):
            with self.subTest(value=value):
                req = command()
                req["payload"]["proposal_request"]["context"]["timing_window_id"] = value
                self.assertRaisesRegex(SystemExit, "viewer timing window", p.bravery_request, req, GAME)

    def test_inconsistent_aliases_within_a_viewer(self):
        for location in ("proposal", "pending", "issued", "record", "decline", "reroll"):
            with self.subTest(location=location):
                case = history_case("offer" if location in ("proposal", "pending", "issued") else "declined")
                events, _, view = case
                if location == "proposal":
                    ctx = view["pending_proposal"]["context"]
                elif location == "pending":
                    ctx = view["pending_decision"]["payload"]["proposal_request"]["context"]
                elif location == "issued":
                    ctx = events[-1]["payload"]["payload"]["proposal_request"]["context"]
                elif location == "record":
                    ctx = p.payloads(events, "decision_recorded")[-1]["request"]["payload"]["proposal_request"]["context"]
                else:
                    ctx = p.payloads(events, "stratagem_window_declined")[-1 if location == "decline" else 0]
                ctx["timing_window_id"] = alias(A, "window", "command")
                self.assertRaises(SystemExit, p.history, *case)

    def test_offer_requires_an_unchanged_checkpoint(self):
        for field in ("event_cursor", "projection_state_hash", "interaction", "history", "revision", "swap"):
            with self.subTest(field=field):
                host = SyntheticHost()
                receipt = host.receipt()
                if field in ("event_cursor", "projection_state_hash"):
                    value = "f" * 64
                    host.meta[B][field] = host.views[B][field] = value
                    if field == "projection_state_hash":
                        host.views[B]["projection"][field] = host.delta[B][field] = value
                elif field == "interaction":
                    host.views[A]["projection"]["pending_decision"]["interaction"]["display_hints"] = {}
                elif field == "history":
                    host.delta[A]["events"][1]["event_id"] = alias(A, "event", "changed")
                elif field == "revision":
                    receipt["stop"][B]["revision"] += 1
                else:
                    receipt["stop"][A], receipt["stop"][B] = receipt["stop"][B], receipt["stop"][A]
                self.assertRaises(SystemExit, host.check, receipt)

    def test_offer_and_verify_are_distinct(self):
        host = SyntheticHost()
        saved = host.receipt()
        self.assertRaisesRegex(SystemExit, "confirmed decline", host.check, saved, False)
        self.assertRaisesRegex(SystemExit, "unanswered offer", SyntheticHost("declined").check, saved)
        for status in ("no_damage", "leader_destroyed"):
            control = SyntheticHost(status)
            saved = control.receipt()
            self.assertRaisesRegex(SystemExit, "no offer", control.check, saved)
            self.assertFalse(control.calls)
            self.assertEqual(control.check(saved, False)["status"], status)

    def test_decline_must_extend_saved_alias(self):
        saved = SyntheticHost().receipt()
        after = SyntheticHost("declined")
        changed = alias(A, "window", "different")
        events = after.delta[A]["events"]
        req = next(e for e in p.payloads(events, "decision_requested") if e["decision_type"] == p.ow.REACTION)
        recorded = p.payloads(events, "decision_recorded")[-1]["request"]
        for item in (req, recorded):
            item["payload"]["proposal_request"]["context"]["timing_window_id"] = changed
        p.payloads(events, "stratagem_window_declined")[-1]["timing_window_id"] = changed
        self.assertRaisesRegex(SystemExit, "saved offer", after.check, saved, False)

    def test_reject_incomplete_receipts_before_reading(self):
        for field in ("build", "stop", "baseline", "session_id"):
            with self.subTest(field=field):
                host = SyntheticHost()
                saved = host.receipt()
                if field == "stop":
                    del saved[field][B]
                elif field == "baseline":
                    saved[field][B]["viewer"] = A
                else:
                    saved[field] = "wrong"
                self.assertRaises(SystemExit, host.check, saved)
                self.assertFalse(host.calls)

    def test_cli_reads_only_and_preserves_receipt(self):
        before = SyntheticHost()
        saved = before.receipt()
        data = json.dumps(saved).encode()
        stub = SimpleNamespace(environ={p.core.TOKENS[actor]: "synthetic" for actor in (A, B)})
        with TemporaryDirectory(dir=Path(__file__).resolve().parent) as directory:
            path = Path(directory) / (p.PREFIX + "b" * 32 + ".json")
            path.write_bytes(data)
            for mode, host, status in (("--offer", before, "offer"), ("--verify", SyntheticHost("declined"), "declined")):
                with patch.dict(p.main.__globals__, os=stub), patch.object(p.core, "LOCAL", path.parent), \
                        patch.object(p.core, "request", host.get), patch.object(p.ow, "command") as submit, \
                        redirect_stdout(StringIO()) as output:
                    p.main([mode, str(path)])
                self.assertEqual(json.loads(output.getvalue())["status"], status)
                self.assertNotIn(SESSION, output.getvalue())
                self.assertNotIn("view-", output.getvalue())
                self.assertEqual(path.read_bytes(), data)
                self.assertEqual([viewer for viewer, _ in host.calls], [A] * 3 + [B] * 3)
                submit.assert_not_called()

    def test_reject_wrong_build_viewer_or_delta(self):
        for area, key, value in (("meta", "engine_build_id", "wrong"),
                                 ("meta", "visibility", dict(role="player", player_id=A)),
                                 ("delta", "has_more", True), ("delta", "supplied_cursor", "wrong"),
                                 ("delta", "to_revision", 0), ("views", "session_id", "other")):
            with self.subTest(area=area, key=key):
                host = SyntheticHost()
                saved = host.receipt()
                getattr(host, area)[B][key] = value
                self.assertRaises(SystemExit, host.check, saved)

    def test_no_wrong_automatic_selection_or_shock_actor(self):
        for kind, key, value in (("attack_sequence_auto_selection_recorded", "selected_option_id", "other"),
                                 ("battle_shock_test_requested", "active_player_id", A),
                                 ("battle_shock_test_resolved", "auto_passed", True)):
            with self.subTest(kind=kind):
                case = history_case("declined")
                p.payloads(case[0], kind)[0][key] = value
                self.assertRaises(SystemExit, p.history, *case)


if __name__ == "__main__":
    unittest.main()
