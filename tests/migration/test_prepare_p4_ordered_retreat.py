"""Synthetic checks for the return Fight handoff and A's Ordered Retreat. No host or Core install."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).parent
helper = here / "prepare_p4_ordered_retreat.py"
check = SimpleNamespace(**runpy.run_path(str(helper)))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_return_fight.py")))
rect = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p3_rect.py")))
A, B, SESSION, GAME = prior.A, prior.B, prior.SESSION, prior.GAME
models, units, fields, digest = prior.models, prior.units, prior.fields, prior.digest
TURN = dict(game_id=GAME, battle_round=2, active_player_id=A)
MOVEMENT = dict(TURN, phase="movement")
RULE = "gw-11e-core-rules:movement-phase:move-units-step"
NONE = "world_eaters:blessings:none"
RETREAT = "fall_back:ordered_retreat"
ESCAPE = "fall_back:desperate_escape"
WOUNDS = {A: 17, B: 16}
DECLINE = "decline_stratagem_window"
CHOICES = (NONE, NONE, units[A], DECLINE, RETREAT)


def decision(actor, kind, key, data, options, interaction, inputs, entities=(), kinds=()):
    path = kind == "submit_movement_proposal"
    limits = dict(candidate_option_ids=[o["option_id"] for o in options], entity_kinds=list(kinds))
    if path:
        limits.update(must_preserve_coherency=True, may_enter_engagement_range=False,
                      proposal_schema_ref="proposal-payload.schema.json#/$defs/movement",
                      submission_schema_ref="parameterized-submission.schema.json")
    ui = dict(schema_version="interaction-descriptor-v2-variants", interaction_kind=interaction,
              submission_kind="parameterized" if path else "finite", proposal_kind="fall_back" if path else None,
              selected_entity_ids=list(entities), required_inputs=inputs, constraints=limits)
    return dict(actor_id=actor, decision_type=kind, request_id=key, payload=data, options=options,
                schema_version=rect.SCHEMA, is_parameterized=path, interaction=ui)


def blessing(viewer, actor):
    values = [1, 2, 3, 4, 5, 6, 1, 2, 3]
    kind = "world_eaters_blessings_of_khorne"
    spec = dict(actor_id=actor, roll_type=kind, reason="Blessings of Khorne roll", reroll_forbidden_rule_ids=[],
                expression=dict(quantity=9, sides=6, modifier=0))
    die = dict(roll_id="roll-" + actor + viewer, source="rng", values=values, total=sum(values), spec=spec)
    state = dict(original_result=die, current_total=sum(values), current_values=values, rerolls=[], result_override=None)
    common = dict(battle_round=2, hook_id="hook", faction_id="army", effect_kind=kind, source_rule_id="rule",
                  dice_values=values, bloodshed_points_spent=0, rules_update_sources=["update"])
    payload = dict(common, game_id=GAME, phase="command", base_dice_count=8, roll_state=state,
                   target_unit_instance_ids=[units[actor]], idol_source_model_ids=[models[actor]])
    option = dict(option_id=NONE, label="No Blessing", payload=dict(
        common, player_id=actor, submission_kind="select_world_eaters_blessings",
        selected_blessing_ids=[], selected_blessing_labels=[], consumed_dice_by_blessing_id={}))
    return decision(actor, "select_faction_rule_battle_round_option", "round-" + actor + viewer, payload, [option],
                    "opportunity_window", ["selected_option"])


def trail_offer(viewer, unit):
    trigger = dict(selected_to_move_unit_instance_id=units[A], selection_request_id=unit["request_id"],
                   selection_result_id="chosen-" + unit["request_id"])
    timing = dict(phase="movement", timing_window_id=None, trigger_kind="just_after_friendly_unit_selected_to_move")
    context = dict(MOVEMENT, player_id=A, timing_window_id="window-" + viewer,
                   trigger_kind=timing["trigger_kind"], trigger_payload=trigger)
    definition = dict(name="Trail of Destruction", stratagem_id="trail-of-destruction", command_point_cost=1,
                      timing=timing, source_id="gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:trail-of-destruction",
                      target_spec=dict(target_policy_id="selected_to_move_unit"))
    binding = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=units[A])
    choice = dict(submission_kind="use_stratagem", context=deepcopy(context), effect_selection=None,
                  target_binding=binding, catalog_record=dict(disabled=False, definition=definition))
    options = [dict(option_id=DECLINE, label="Decline Stratagem Window", payload=dict(submission_kind=DECLINE)),
               dict(option_id="use-stratagem:trail-of-destruction:target:" + units[A], label=definition["name"], payload=choice)]
    return decision(A, "use_stratagem", "trail-" + viewer, dict(finite=True, stratagem_context=context), options,
                    "opportunity_window", ["selected_option"])


def movement(viewer):
    selected = dict(unit_instance_id=units[A], component_unit_instance_ids=[units[A]],
                    model_instance_ids=[models[A]], unit_location="battlefield")
    data = dict(MOVEMENT, source_rule_id=RULE)
    option = dict(option_id=units[A], label="One unit", payload=selected)
    unit = decision(A, "select_movement_unit", "unit-" + viewer, data, [option],
                    "entity_selection", ["selected_entities"], kinds=["unit"])
    shared = dict(unit_instance_id=units[A], movement_phase_action="fall_back", movement_mode="fall_back")
    options = [dict(option_id=ESCAPE, label="Fall Back - Desperate Escape", payload=dict(shared, fall_back_mode="desperate_escape")),
               dict(option_id=RETREAT, label="Fall Back - Ordered Retreat", payload=dict(shared, fall_back_mode="ordered_retreat")),
               dict(option_id="remain_stationary", label="Remain Stationary", payload=dict(
                   unit_instance_id=units[A], movement_phase_action="remain_stationary", movement_inches=0,
                   model_movements=[], witness=None))]
    action = decision(A, "select_movement_action", "action-" + viewer, dict(data, unit_instance_id=units[A]),
                      options, "finite_option_list", ["selected_option"], [units[A]])
    common = dict(game_id=GAME, battle_round=2, phase="movement", request_id="path-" + viewer,
                  movement_phase_action="fall_back", unit_instance_id=units[A], proposal_kind="fall_back",
                  source_decision_request_id=action["request_id"], source_decision_result_id="chosen-" + action["request_id"])
    proposal = dict(common, actor_id=A, decision_type="submit_movement_proposal", placement_kinds=[],
                    spatial_context_hash="d" * 64, context=dict(source_selected_option_id=RETREAT,
                    movement_mode="fall_back", fall_back_mode="ordered_retreat"))
    fixed = dict(option_id="submit_parameterized_payload", label="Submit Parameterized Payload",
                 payload=dict(submission_kind="parameterized"))
    pending = decision(A, "submit_movement_proposal", common["request_id"], dict(proposal_request=proposal), [fixed],
                       "path_editor", ["model_paths", "final_poses"], [units[A]], ["unit", "model"])
    return unit, action, pending, dict(common, active_player_id=A, phase_body_status="movement_proposal_required")


def gains():
    source = "gw-11e-core-rules:command-phase:gain-core-cp:round-02:active-player-a"
    items = []
    for p in (A, B):
        data = dict(player_id=p, battle_round=2, source_kind="command_phase_start", source_id=source)
        transaction = dict(data, amount=1, cap_exempt=True, transaction_id="credit-" + p)
        items.append(dict(data, transaction=transaction, status="applied", capped_reason=None, requested_amount=1,
                          applied_amount=1))
    return items


def history(viewer):
    one, two = (blessing(viewer, p) for p in (A, B))
    unit, action, move, notice = movement(viewer)
    trail = trail_offer(viewer, unit)
    decisions = [one, two, unit, trail, action, move]
    selected = dict(game_id=GAME, phase="command", battle_round=2, source_rule_id="rule", hook_id="hook",
                    selected_blessing_ids=[], bloodshed_points_spent=0)
    selections = "world_eaters_blessings_of_khorne_selected"
    credits = gains()
    results = [
        [(selections, dict(selected, player_id=A)), ("dice_rolled", two["payload"]["roll_state"]["original_result"]),
         ("decision_requested", fields(two)), ("battle_round_start_faction_rule_requested", dict(
             game_id=GAME, battle_round=2, actor_id=B, decision_type=two["decision_type"], request_id=two["request_id"]))],
        [(selections, dict(selected, player_id=B)), *[("command_points_gained", g) for g in credits],
         ("command_step_started", dict(TURN, phase="command", command_point_gains=credits)),
         ("battle_phase_completed", dict(TURN, completed_phase="command", next_phase="movement",
                                         phase_body_status="command_phase_complete")),
         ("decision_requested", fields(unit))],
        [("movement_unit_selected", dict(MOVEMENT, unit_instance_id=units[A], unit_location="battlefield",
                                         source_rule_id=RULE, request_id=unit["request_id"], phase_body_status="unit_selected",
                                         result_id="chosen-" + unit["request_id"])), ("decision_requested", fields(trail))],
        [("stratagem_window_declined", dict(MOVEMENT, player_id=A, decision_type="use_stratagem",
                                          trigger_kind="just_after_friendly_unit_selected_to_move",
                                          timing_window_id="window-" + viewer, request_id=trail["request_id"],
                                          result_id="chosen-" + trail["request_id"])), ("decision_requested", fields(action))],
        [("decision_requested", fields(move)), ("movement_proposal_requested", notice)],
    ]
    logs, revisions = [], [101 if viewer == A else 74]
    for i, key in enumerate(CHOICES):
        req = decisions[i]
        answer, = (o["payload"] for o in req["options"] if o["option_id"] == key)
        record = prior.record(fields(req), answer, "chosen-" + req["request_id"])
        record["result"]["selected_option_id"] = key
        logs.append(prior.events([("decision_recorded", record), *results[i]], revisions[-1]))
        revisions.append(revisions[-1] + len(logs[-1]))
    return decisions, logs, revisions


def projection(viewer, request, step):
    view = rect.shooting(viewer)
    board = view["battlefield_view"]["authoritative"]
    board["objectives_by_id"] = deepcopy(prior.OBJECTIVES)
    displays, ledgers = {}, []
    for p, credit in zip((A, B), gains(), strict=True):
        x, y, facing = prior.POSES[p]
        board["models_by_id"][models[p]]["pose"] = dict(position=dict(x_inches=x, y_inches=y, z_inches=0),
                                                        facing_degrees=facing)
        displays[models[p]] = dict(model_instance_id=models[p], unit_instance_id=units[p], visible_status="visible",
                                   starting_wounds=24, wounds_remaining=WOUNDS[p])
        ledgers.append(dict(player_id=p, command_points=int(step >= 2),
                            transactions=[credit["transaction"]] if step >= 2 else []))
    view.update(TURN, pending_decision=request, pending_proposal=deepcopy(request["payload"].get("proposal_request")),
                current_battle_phase="command" if step < 2 else "movement",
                public_command_point_ledgers=ledgers, model_display_by_id=displays)
    return view


class OrderedRetreatTests(unittest.TestCase):
    def setUp(self):
        self.step = 0
        self.logs, self.views, self.revisions = {}, {}, {}
        for p in (A, B):
            requests, self.logs[p], self.revisions[p] = history(p)
            self.views[p] = [projection(p, request, i) for i, request in enumerate(requests)]
        self.enterContext(patch.dict(check.rect.POSES))
        self.enterContext(patch.object(check.core, "projection", side_effect=self.read))
        self.enterContext(patch.object(check.core, "request", side_effect=self.metadata))
        self.enterContext(patch.object(check.pile.multi, "viewer_events", side_effect=self.events))
        self.sent = self.enterContext(patch.object(check.core, "command", side_effect=self.advance))
        self.initial = {p: check.fight.snapshot(SESSION, p)[0] for p in (A, B)}
        self.enterContext(patch.object(check.sweep, "prepare_rows", return_value=(SESSION, self.initial)))

    def read(self, session, viewer):
        self.assertEqual(session, SESSION)
        return self.revisions[viewer][self.step], deepcopy(self.views[viewer][self.step])

    def metadata(self, viewer, route):
        self.assertEqual(route, f"/sessions/{SESSION}")
        revision, view = self.read(SESSION, viewer)
        return dict(session_id=SESSION, game_id=GAME, session_state="active", session_revision=revision,
                    projection_state_hash=view["projection_state_hash"], event_cursor=viewer + str(revision),
                    engine_build_id=check.core.BUILD, server_contract_version="49.3.0", schema_version="session-metadata-v47-contract",
                    visibility=dict(role="player", player_id=viewer))

    def events(self, session, viewer, before, after, view):
        self.assertEqual(session, SESSION)
        self.assertEqual(view["viewer_player_id"], viewer)
        self.assertEqual(before["cursor"], viewer + str(self.revisions[viewer][self.step - 1]))
        self.assertEqual(after["revision"], self.revisions[viewer][self.step])
        return deepcopy(self.logs[viewer][self.step - 1])

    def advance(self, *_):
        self.assertLess(self.step, 5, "The movement proposal must remain unanswered")
        self.step += 1

    def expected(self, actor, i):
        return call(SESSION, actor, self.revisions[actor][i], dict(submission_kind="finite_option", option_id=CHOICES[i]),
                    self.views[actor][i]["pending_decision"]["request_id"])

    def test_prepare_uses_only_the_current_actor_and_stops_at_action(self):
        saved = check.prepare()
        self.assertEqual(self.sent.call_args_list, [self.expected(A, 0), self.expected(B, 1), self.expected(A, 2), self.expected(A, 3)])
        for p in (A, B):
            row = saved["baseline"][p]
            self.assertEqual(row["revision"], self.revisions[p][4])
            self.assertEqual(row["request"], "action-" + p)

    def test_ordered_retreat_once_and_read_only_recheck(self):
        saved = check.prepare()
        self.sent.reset_mock()
        snapshots = check.select_retreat(saved)
        self.assertEqual(check.verify_selection(saved), snapshots)
        self.assertEqual(self.sent.call_args_list, [self.expected(A, 4)])
        for p in (A, B):
            self.assertEqual(snapshots[p][2]["request_id"], "path-" + p)

    def test_compare_both_sweep_receipts_before_any_submission(self):
        for viewer in (A, B):
            for key, bad in (("revision", 3), ("cursor", "old"), ("request", "stale"), ("decision", "old"),
                             ("rows", "moved"), ("ledgers", "paid"), ("objectives", "missing")):
                with self.subTest(viewer=viewer, key=key), patch.dict(self.initial[viewer], {key: bad}), self.assertRaises(SystemExit):
                    check.prepare()
        self.sent.assert_not_called()

    def test_both_vehicles_must_be_above_half_strength(self):
        for actor in (A, B):
            for viewer in (A, B):
                self.views[viewer][0]["model_display_by_id"][models[actor]]["wounds_remaining"] = 12
                self.initial[viewer]["health"][actor][1] = 12
            with self.subTest(actor=actor), self.assertRaisesRegex(SystemExit, "UNTESTED"):
                check.prepare()
            for viewer in (A, B):
                self.views[viewer][0]["model_display_by_id"][models[actor]]["wounds_remaining"] = WOUNDS[actor]
                self.initial[viewer]["health"][actor][1] = WOUNDS[actor]
        self.sent.assert_not_called()

    def test_decline_only_the_bound_selected_to_move_offer(self):
        for p in (A, B):
            offer = self.views[p][3]["pending_decision"]
            choice = offer["options"][1]["payload"]
            decline = offer["options"][0]
            for obj, key, bad in (
                    (offer, "actor_id", B), (offer, "decision_type", "select_movement_action"),
                    (decline, "option_id", "pass"), (decline["payload"], "submission_kind", "use_stratagem"),
                    (choice["catalog_record"]["definition"], "command_point_cost", True),
                    (choice["catalog_record"]["definition"], "stratagem_id", "another"),
                    (choice["target_binding"], "target_unit_instance_id", units[B]),
                    (choice["context"], "timing_window_id", "wrong"),
                    (offer["interaction"], "required_inputs", [])):
                with self.subTest(viewer=p, key=key), patch.dict(obj, {key: bad}):
                    self.step = 0
                    with self.assertRaises(SystemExit):
                        check.prepare()
                    self.assertEqual(self.step, 3)
            for key in ("selection_request_id", "selection_result_id"):
                with self.subTest(viewer=p, key=key):
                    self.step = 0
                    altered = deepcopy(offer)
                    altered["payload"]["stratagem_context"]["trigger_payload"][key] = "stale"
                    altered["options"][1]["payload"]["context"]["trigger_payload"][key] = "stale"
                    with (patch.dict(self.views[p][3], pending_decision=altered),
                          patch.dict(self.logs[p][2][-1], payload=fields(altered)),
                          self.assertRaisesRegex(SystemExit, "another unit")):
                        check.prepare()
                    self.assertEqual(self.step, 3)

    def test_no_command_on_invalid_round_start_or_missing_unit(self):
        one = self.views[A][0]["pending_decision"]
        two = self.views[B][1]["pending_decision"]
        unit = self.views[A][2]["pending_decision"]
        for step, obj, key, bad in (
                (0, one, "actor_id", B), (0, one["payload"], "idol_source_model_ids", [models[B]]),
                (0, one["options"][0]["payload"], "selected_blessing_ids", ["other"]),
                (1, two, "actor_id", A), (1, two["payload"], "target_unit_instance_ids", [units[A]]),
                (2, unit["payload"], "active_player_id", B),
                (2, unit["options"][0]["payload"], "component_unit_instance_ids", [units[B]]),
                (2, unit["options"][0]["payload"], "model_instance_ids", [models[B]]),
                (2, unit["options"][0]["payload"], "unit_location", "strategic_reserves")):
            with self.subTest(key=key), patch.dict(obj, {key: bad}):
                self.step = 0
                with self.assertRaises(SystemExit):
                    check.prepare()
                self.assertEqual(self.step, step)

    def test_verify_round_transition_cp_and_selected_unit_per_viewer(self):
        for p in (A, B):
            first, second, unit, trail, _ = self.logs[p]
            for step, obj, key, bad in (
                    (1, first[1]["payload"], "player_id", B),
                    (1, first[-1]["payload"], "actor_id", A),
                    (2, second[2]["payload"]["transaction"], "amount", 2),
                    (2, second[-2]["payload"], "next_phase", "shooting"),
                    (2, self.views[p][2]["public_command_point_ledgers"][1], "command_points", 2),
                    (3, unit[1]["payload"], "unit_instance_id", units[B]),
                    (3, unit[1]["payload"], "request_id", "old"),
                    (3, unit[-1]["payload"], "actor_id", B),
                    (4, trail[1]["payload"], "timing_window_id", "other"),
                    (4, trail[1]["payload"], "player_id", B),
                    (4, trail[0]["payload"]["result"], "result_id", "stale"),
                    (4, trail[1], "event_type", "stratagem_used"),
                    (4, self.views[p][4]["public_command_point_ledgers"][0], "command_points", 0)):
                with self.subTest(viewer=p, key=key), patch.dict(obj, {key: bad}):
                    self.step = 0
                    with self.assertRaises(SystemExit):
                        check.prepare()
                    self.assertEqual(self.step, step)

    def test_bad_action_or_stale_receipt_stops_before_selection(self):
        saved = check.prepare()
        self.sent.reset_mock()
        view = self.views[A][4]
        req = view["pending_decision"]
        option = req["options"][1]
        for obj, key, bad in (
                (saved["baseline"][A], "request", "old"), (saved["baseline"][A], "revision", 1),
                (view, "viewer_player_id", B), (view, "active_player_id", B), (view, "battle_round", True),
                (view["model_display_by_id"][models[A]], "wounds_remaining", 12),
                (req["payload"], "unit_instance_id", units[B]), (option, "label", "Desperate Escape"),
                (option["payload"], "movement_mode", "normal_move"), (option["payload"], "fall_back_mode", "desperate_escape"),
                (req["interaction"], "selected_entity_ids", [units[B]]),
                (req["interaction"]["constraints"], "candidate_option_ids", [RETREAT])):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                check.select_retreat(saved)
        self.sent.assert_not_called()

    def test_reject_unbound_results_mixed_viewers_or_extra_proposal_fields(self):
        saved = check.prepare()
        self.step = 5
        self.sent.reset_mock()
        for p in (A, B):
            events = self.logs[p][4]
            record, asked, notice = [e["payload"] for e in events]
            proposal = asked["payload"]["proposal_request"]
            view = self.views[p][5]
            for obj, key, bad in (
                    (events[1], "sequence_number", 9), (events[2], "event_id", events[0]["event_id"]),
                    (record["request"], "actor_id", B), (record["result"], "actor_id", B),
                    (record["result"], "selected_option_id", ESCAPE), (record["result"], "result_id", "wrong"),
                    (record["result"]["payload"], "fall_back_mode", "desperate_escape"),
                    (asked, "actor_id", B), (asked, "request_id", "old"),
                    (proposal, "unit_instance_id", units[B]), (proposal, "spatial_context_hash", "invalid"),
                    (proposal, "placement_kinds", ["deployment"]), (proposal, "battle_round", True),
                    (proposal, "source_decision_request_id", "other"), (proposal, "source_decision_result_id", "other"),
                    (proposal["context"], "source_selected_option_id", ESCAPE), (proposal["context"], "movement_mode", "normal_move"),
                    (proposal["context"], "fall_back_mode", "desperate_escape"),
                    (proposal["context"], "forced_desperate_escape_sources", []),
                    (notice, "request_id", "wrong"), (notice, "phase_body_status", "accepted"),
                    (view["pending_proposal"], "unit_instance_id", units[B]),
                    (view["pending_decision"]["interaction"], "proposal_kind", "advance"),
                    (view["model_display_by_id"][models[B]], "wounds_remaining", 8),
                    (view["public_command_point_ledgers"][0], "command_points", 0)):
                with self.subTest(viewer=p, key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                    check.verify_selection(saved)
            for invalid in (events[:-1], events + [events[0]], self.logs[B if p == A else A][4]):
                with self.subTest(viewer=p), self.assertRaises(SystemExit):
                    check.check_selection(invalid, saved["baseline"][p], GAME)
        self.sent.assert_not_called()



def after_retreat(viewer):
    """Synthetic single retreat followed by automatic phases up to B's unit menu."""
    requests, logs, revisions = history(viewer)
    proposal = requests[-1]
    key = proposal["request_id"]
    source = proposal["payload"]["proposal_request"]
    witness = check.retreat_witness()
    start, end = witness["model_paths"][0]["poses"]
    path = dict(model_instance_id=models[A], start_pose=start, end_pose=end)
    displaced = dict(path, displacement_kind="fall_back", source_phase="movement", source_step="move_units",
                     path_witness=witness)
    action = dict(movement_mode="fall_back", movement_phase_action="fall_back", proposal_kind="fall_back",
                  unit_instance_id=units[A], fall_back_mode="ordered_retreat", proposal_request_id=key, witness=witness)
    done = dict(MOVEMENT, request_id=source["source_decision_request_id"], result_id=source["source_decision_result_id"],
                component_unit_instance_ids=[units[A]], unit_instance_id=units[A], displacement_kind="fall_back",
                movement_phase_action="fall_back", movement_mode="fall_back", fall_back_mode="ordered_retreat",
                phase_body_status="activation_complete", witness=witness, destroyed_model_ids=[],
                battle_shocked_after_move=False, fall_back_eligibility_grants=[], desperate_escape_rolls=[],
                start_engaged_enemy_unit_instance_ids=[units[B]], model_movements=[dict(path, movement_mode="fall_back")],
                transition_batch=dict(placements=[], removals=[], displacements=[displaced]))
    rows = [("decision_recorded", prior.record(fields(proposal), action, "walk-" + viewer)),
            ("movement_activation_completed", done),
            ("move_units_completed", dict(MOVEMENT, phase_body_status="move_units_complete",
                                          step="move_units", unarrived_reserve_count=0))]
    next_turn = dict(TURN, active_player_id=B)
    selection = dict(unit_instance_id=units[B], component_unit_instance_ids=[units[B]],
                     model_instance_ids=[models[B]], unit_location="battlefield")
    new_phase = dict(next_turn, phase="movement")
    pending = decision(B, "select_movement_unit", "next-" + viewer, dict(new_phase, source_rule_id=RULE),
                       [dict(option_id=units[B], label="Survivor", payload=selection)],
                       "entity_selection", ["selected_entities"], kinds=["unit"])
    view = projection(viewer, pending, 5)
    view["active_player_id"] = B
    view["battlefield_view"]["authoritative"]["models_by_id"][models[A]]["pose"]["position"]["x_inches"] = 19.5
    credits = gains()
    for gain, ledger in zip(credits, view["public_command_point_ledgers"], strict=True):
        gain["source_id"] = gain["transaction"]["source_id"] = gain["source_id"].replace("player-a", "player-b")
        gain["transaction"]["transaction_id"] += "-next"
        ledger["transactions"].append(deepcopy(gain["transaction"]))
        ledger["command_points"] += 1

    for old, new in [("movement", "shooting"), ("shooting", "charge"), ("charge", "fight"),
                     ("fight", "command"), ("command", "movement")]:
        if old == "command":
            rows.extend(("command_points_gained", gain) for gain in credits)
            rows.append(("command_step_started", dict(next_turn, phase="command", command_point_gains=credits)))
        if old == ("fight" if viewer == A else "command"):
            scope = dict(TURN, active_player_id=viewer, phase=old)
            rows.extend([("end_boundary_objective_control_determined", dict(scope, record_ids=["turn"])),
                         (check.consolidate.CHECKPOINT, dict(scoring_player_id=viewer, scoring_boundary_kind="ordinary",
                          objective_control_record_id="turn", checkpoint=dict(scope, player_id=viewer,
                          boundary_kind="primary_scoring_commit")))])
        status = "move_units_complete" if old == "movement" else old + "_phase_complete"
        rows.append(("battle_phase_completed", dict(next_turn if old in ("fight", "command") else TURN,
                     completed_phase=old, next_phase=new, phase_body_status=status)))
    rows.extend([("movement_phase_entered", new_phase), ("decision_requested", fields(pending))])
    return view, logs[-1] + prior.events(rows, revisions[-1])


class SubmittedRetreatTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch.dict(check.rect.POSES))
        self.views, self.events, self.rows = {}, {}, {}
        for p in (A, B):
            requests, _, revisions = history(p)
            req = requests[-2]
            view = projection(p, req, 4)
            board = view["battlefield_view"]["authoritative"]
            self.rows[p] = dict(request=req["request_id"], revision=revisions[-2], cursor="start-" + p,
                                decision=digest(fields(req)), rows=digest(board["models_by_id"]),
                                objectives=digest(board["objectives_by_id"]), health=check.fight.damage.display(view),
                                ledgers=digest(check.roll.ledger_map(view)))
            self.views[p], self.events[p] = after_retreat(p)
        self.saved = dict(session_id=SESSION, baseline=self.rows)
        self.enterContext(patch.object(check.core, "projection", side_effect=self.read))
        self.enterContext(patch.object(check.core, "request", side_effect=self.metadata))
        self.enterContext(patch.object(check.pile.multi, "viewer_events",
            side_effect=lambda session, p, *_: deepcopy(self.events[p])))
        self.command = self.enterContext(patch.object(check.core, "command", side_effect=AssertionError("verify sent")))

    def read(self, session, p):
        return self.rows[p]["revision"] + len(self.events[p]), deepcopy(self.views[p])

    def metadata(self, p, route):
        revision, view = self.read(SESSION, p)
        return dict(session_id=SESSION, game_id=GAME, session_state="active", session_revision=revision,
                    projection_state_hash=view["projection_state_hash"], event_cursor="end-" + p,
                    engine_build_id=check.core.BUILD, server_contract_version="49.3.0", schema_version="session-metadata-v47-contract",
                    visibility=dict(role="player", player_id=p))

    def test_one_path_then_b_unit_selection(self):
        result = check.verify(self.saved)
        self.assertEqual((result["actor"], result["phase"], result["decision"]), (B, "movement", "select_movement_unit"))
        self.command.assert_not_called()

    def test_cp_credits_must_precede_step_and_command_completion_for_each_viewer(self):
        for viewer in (A, B):
            events = self.events[viewer]
            second = [e for e in events if e["event_type"] == "command_points_gained"][-1]
            step = next(e for e in events if e["event_type"] == "command_step_started")
            end = [e for e in events if e["event_type"] == "battle_phase_completed"][-1]
            for left, right in ((second, step), (second, end), (step, end)):
                with self.subTest(viewer=viewer, swap=(left["event_type"], right["event_type"])):
                    fields = ("event_type", "payload")
                    first = {k: left[k] for k in fields}
                    last = {k: right[k] for k in fields}
                    with patch.dict(left, last), patch.dict(right, first), self.assertRaises(SystemExit):
                        check.verify(self.saved)
        self.command.assert_not_called()

    def test_stale_edited_or_unbound_path(self):
        for viewer in (A, B):
            events = self.events[viewer]
            record = events[3]["payload"]
            done = events[4]["payload"]
            for item, key, bad in [
                    (record["result"]["payload"], "fall_back_mode", "desperate_escape"),
                    (record["result"]["payload"]["witness"]["model_paths"][0]["poses"][1]["position"], "x", 20.5),
                    (done, "request_id", "different"), (done, "desperate_escape_rolls", [1]),
                    (done["model_movements"][0], "model_instance_id", models[B]),
                    (done["transition_batch"]["displacements"][0], "source_phase", "charge"),
                    (done, "start_engaged_enemy_unit_instance_ids", []), (done, "battle_shocked_after_move", True)]:
                with self.subTest(p=viewer, key=key), patch.dict(item, {key: bad}), self.assertRaises(SystemExit):
                    check.verify(self.saved)

    def test_changed_ledger_board_or_next_turn(self):
        for viewer in (A, B):
            view = self.views[viewer]
            pose = view["battlefield_view"]["authoritative"]["models_by_id"][models[B]]["pose"]
            for item, key, bad in [
                    (pose["position"], "x_inches", 22.0), (view["model_display_by_id"][models[A]], "wounds_remaining", 1),
                    (view["public_command_point_ledgers"][0], "command_points", 0),
                    (view["pending_decision"], "actor_id", A), (view, "active_player_id", A),
                    (self.events[viewer][6]["payload"], "next_phase", "command"),
                    (self.events[viewer][-1]["payload"], "request_id", "stale")]:
                with self.subTest(p=viewer, key=key), patch.dict(item, {key: bad}), self.assertRaises(SystemExit):
                    check.verify(self.saved)


if __name__ == "__main__":
    unittest.main()
