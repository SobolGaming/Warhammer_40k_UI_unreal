"""Synthetic New Orders histories. No host, private games or credentials."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).resolve().parent
orders = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_new_orders494.py")))
draw = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_tactical_draw494.py")))
A, B, SESSION = draw.A, draw.B, draw.SESSION
TURN = dict(draw.TURN, active_player_id=A)
SOURCE = "gw-11e-warhammer-event-companion-v1-1-2026-07:secondary:tactical-procedure"


def request(viewer, actor, kind, interaction, payload, options):
    unit = interaction == "entity_selection"
    limits = dict(candidate_option_ids=[o["option_id"] for o in options], entity_kinds=["unit"] if unit else [],
                  minimum_selections=1, maximum_selections=1, proposal_schema_ref=None,
                  submission_schema_ref="finite-submission.schema.json")
    fields = dict(interaction_kind=interaction, required_inputs=["selected_entities"] if unit else ["selected_option"])
    ui = dict(fields, schema_version="interaction-descriptor-v2-variants", submission_kind="finite",
              selected_entity_ids=[], proposal_kind=None, constraints=limits,
              submission_variants=[dict(fields, variant_id="finite_option", proposal_schema_ref=None)])
    return dict(request_id=f"{viewer}-{kind}", actor_id=actor, decision_type=kind, payload=payload, options=options,
                is_parameterized=False, interaction=ui, schema_version="decision-request-view-v6-viewer-identities")


def fixture(viewer, keys=("outflank", "beacon")):
    start = draw.fixture(viewer)[0]
    models = start["battlefield_view"]["authoritative"]["models_by_id"]
    start["model_display_by_id"] = {
        key: dict(model_instance_id=key, unit_instance_id=row["unit_instance_id"], visible_status="visible",
                  starting_wounds=2, wounds_remaining=2)
        for key, row in models.items() if row["state"] == "placed"
    }
    cards = start["public_secondary_mission_card_states"]
    for key in keys:
        card = dict(draw.card(key, viewer + "-drawn"), hidden=False)
        if viewer == A:
            card["selection_payload"] = dict(when_drawn_resolved=True)
        cards.append(card)
    context = dict(TURN, player_id=A, trigger_kind="start_phase", timing_window_id=viewer + "-window")
    target = dict(target_kind="tactical_secondary_card", enumerable=True, target_policy_id="active_tactical_secondary_card")
    definition = dict(name="New Orders", stratagem_id="new-orders", handler_id="core:new-orders", command_point_cost=1,
                      timing=dict(phase="command", trigger_kind="start_phase", timing_window_id=None), target_spec=target,
                      restriction_policy=dict(once_per_battle=True))
    catalog = dict(disabled=False, availability_kind="core", detachment_id=None, definition=definition,
                   record_id=viewer + "-record")
    common = dict(TURN, player_id=A, timing="end_of_command_phase", replacement_source_id=SOURCE,
                  replacement_cost_cp=1, replacement_discard_count=1, replacement_draw_count=1)
    uses, replacements = [], []
    for key in sorted(keys):
        binding = dict(target_kind="tactical_secondary_card", target_player_id=A, target_unit_instance_id=None,
                       target_secondary_mission_id=key)
        action = dict(submission_kind="use_stratagem", target_binding=binding, context=deepcopy(context),
                      catalog_record=deepcopy(catalog), effect_selection=None)
        uses.append(dict(option_id="use-stratagem:new-orders:target:" + key, label="New Orders", payload=action))
        replacements.append(dict(option_id="replace:" + key, label="Replace " + key,
                                 payload=dict(common, secondary_mission_id=key)))
    decline = dict(submission_kind="decline_stratagem_window")
    uses.append(dict(option_id="decline_stratagem_window", label="Decline Stratagem Window", payload=decline))
    replacements.append(dict(option_id="decline_tactical_secondary_replacement",
                             label="Decline tactical secondary replacement", payload=common))
    offer = request(viewer, A, "use_stratagem", "opportunity_window", dict(stratagem_context=context, finite=True), uses)
    start["pending_decision"] = offer
    replacement = request(viewer, A, "replace_tactical_secondary_mission", "confirmation",
                          dict(common, replacement_used=False, legal_secondary_mission_ids=sorted(keys)), replacements)
    end = dict(deepcopy(start), pending_decision=replacement, projection_state_hash="c" * 64)
    ids = dict(decision_type="use_stratagem", request_id=offer["request_id"], result_id=viewer + "-result")
    result = dict(ids, actor_id=A, selected_option_id="decline_stratagem_window", payload=deepcopy(decline))
    record = dict(record_id=viewer + "-choice", request=orders.ow.decision(offer), result=result)
    inventory = []
    for unit, count, wounds in (("army-alpha:deep-strike-unit", 3, None), ("army-alpha:scout-redeploy-unit", 5, None),
                                ("army-alpha:strategic-reserve-unit", 1, 12)):
        strength = dict(player_id=A, unit_instance_id=unit, starting_model_count=count, current_model_count=count,
                        single_model_starting_wounds=wounds, single_model_wounds_remaining=wounds,
                        is_below_starting_strength=False, is_at_half_strength=False, is_below_half_strength=False)
        inventory.append(dict(unit_instance_id=unit, component_unit_instance_ids=[unit], is_battle_shocked=False,
                              eligibility_reasons=[], forced_test_applications=[], below_half_strength_context=strength))
    snapshot = dict(TURN, battle_shock_phase_start_unit_ids=[], battle_shock_candidate_inventory=inventory)
    completed = dict(TURN, battle_shock_test_count=0, battle_shock_results=[], completed_battle_shock_test_request_ids=[])
    descriptor = dict(descriptor_id="abilities", phase="command", trigger_kind="during_phase",
                      source_step="command_abilities", source_rule_id="rule:08:08.04:1", metadata=None)
    window = dict(TURN, descriptor=descriptor, window_id=viewer + "-abilities", trigger_event_id=None)
    opened = dict(timing_window=window, resolution_order=[])
    rows = [("decision_recorded", record), ("stratagem_window_declined", dict(context, **ids)),
            ("battle_shock_step_snapshot_created", snapshot), ("battle_shock_step_completed", completed),
            ("timing_window_opened", opened), ("timing_window_resolved", opened),
            ("decision_requested", orders.ow.decision(replacement))]
    events = [dict(event_type=kind, event_id=f"{viewer}-{i}", payload=deepcopy(body))
              for i, (kind, body) in enumerate(rows)]
    return start, end, events


class NewOrdersTests(unittest.TestCase):
    projection = draw.prior.OverwatchTests.projection
    read = draw.prior.OverwatchTests.read

    def setUp(self):
        self.revisions = {A: 101, B: 62}
        self.index = 0
        self.views = {p: fixture(p) for p in (A, B)}
        self.enterContext(patch.object(orders.os, "environ", {orders.VARIABLE: SESSION}))
        self.projections = self.enterContext(patch.object(orders.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(orders.core, "request", side_effect=self.read))
        self.commands = self.enterContext(patch.object(orders.ow, "command"))
        initial = {p: dict(orders.draw.snapshot(SESSION, p)[0], revision=12, request=p + "-draw") for p in (A, B)}
        setup = dict(session_id=SESSION, version="49.4.0", build=orders.ow.BUILD, baseline=initial)
        self.enterContext(patch.object(orders.draw, "prepare", return_value=setup))
        self.enterContext(patch.object(orders.draw, "verify"))
        self.saved = json.loads(json.dumps(orders.prepare()))
        self.commands.assert_called_once_with(SESSION, A, 12, dict(submission_kind="finite_option", option_id="draw"),
                                              A + "-draw", prefix=orders.PREFIX)
        self.projections.reset_mock()
        self.reads.reset_mock()
        self.commands.reset_mock()
        self.index = 1

    def test_one_free_decline_both_histories_and_no_verify_command(self):
        orders.verify(self.saved)
        self.assertEqual([call.args[0] for call in self.reads.call_args_list], [A, A, B, B])
        self.commands.assert_not_called()
        self.assertNotIn("selection_payload", json.dumps(self.saved))

    def test_only_hidden_shuffle_can_change_its_projected_result_alias(self):
        self.index = 0
        for viewer in (A, B):
            for index in (0, 1):
                card = self.views[viewer][index]["public_secondary_mission_card_states"][-1]
                card["source_result_id"] = "view-result-" + ("d" if viewer == B and index else "e") * 64
        original = [draw.card(k, B + "-drawn") for k in ("outflank", "defend-stronghold")]
        event = dict(event_type="tactical_secondary_missions_drawn", payload=dict(secondary_mission_card_states=original))
        with patch.object(orders.ow.multi, "viewer_events", return_value=[event]):
            saved = orders.prepare()
            with patch.dict(original[-1], secondary_mission_id="cleanse"), self.assertRaises(SystemExit):
                orders.prepare()
        self.assertEqual(saved["baseline"][B]["shuffle"], "beacon")
        self.index = 1
        orders.verify(saved)
        for viewer, pos in ((A, -1), (B, -2)):
            card = self.views[viewer][1]["public_secondary_mission_card_states"][pos]
            with patch.dict(card, source_result_id="view-result-" + "a" * 64), self.assertRaises(SystemExit):
                orders.verify(saved)
        card = self.views[B][1]["public_secondary_mission_card_states"][-1]
        for change in (dict(source_result_id="other"), dict(secondary_mission_id="cleanse"), dict(hidden=True)):
            with patch.dict(card, **change), self.assertRaises(SystemExit):
                orders.verify(saved)

    def test_other_draw_and_owner_secret_selection(self):
        self.index = 0
        self.views = {p: fixture(p, ("bring-it-down", "cleanse")) for p in (A, B)}
        saved = orders.prepare()
        self.index = 1
        orders.verify(saved)
        for p in (A, B):
            card = self.views[p][1]["public_secondary_mission_card_states"][-1]
            with patch.dict(card, selection_payload=dict(when_drawn_resolved=False)), self.assertRaises(SystemExit):
                orders.verify(saved)

    def test_source_order_and_presented_order_differ(self):
        card = "burden-of-trust"
        unit = orders.ow.p4.setup.UNITS[A]
        keys = ["skip:obj", "guard:obj:" + unit]
        payload = dict(draw.TURN, player_id=A, secondary_mission_id=card, secret=True,
                       legal_option_ids=keys, objective_id="obj")
        options = [dict(option_id=keys[1], payload=dict(payload, skip=False, unit_instance_id=unit)),
                   dict(option_id=keys[0], payload=dict(payload, skip=True))]
        pending = request(A, A, orders.BURDEN, "finite_option_list", payload, options)
        view = dict(self.views[A][0], pending_decision=pending)
        self.assertEqual(orders.prerequisite(view, {card}), keys[0])
        for bad in (keys[:1], [keys[0]] * 2, [keys[0], "other"]):
            with patch.dict(pending["payload"], legal_option_ids=bad), self.assertRaises(SystemExit):
                orders.prerequisite(view, {card})

    def test_prerequisites_use_only_actor_offers(self):
        unit = "army-alpha:scout-redeploy-unit"
        cases = [(A, orders.WHEN, "behind-enemy-lines", dict(active_player_id=A), "keep:behind-enemy-lines",
                  dict(action="keep")), (A, orders.BEACON, "beacon", {}, "beacon:" + unit, dict(unit_instance_id=unit)),
                 (A, orders.BURDEN, "burden-of-trust", dict(objective_id="obj"), "skip:obj", dict(skip=True)),
                 (B, orders.TEMPT, "a-tempting-target", dict(actor_player_id=B), "tempting:obj", dict(objective_id="obj"))]
        for actor, kind, card, extra, key, choice in cases:
            with self.subTest(kind=kind):
                payload = dict(draw.TURN, player_id=A, secondary_mission_id=card, secret=actor == A,
                               legal_option_ids=[key], **extra)
                options = [dict(option_id=key, payload=dict(payload, **choice))]
                action = "entity_selection" if kind == orders.BEACON else "finite_option_list"
                pending = request(actor, actor, kind, action, payload, options)
                view = dict(self.views[actor][0], pending_decision=pending)
                self.assertEqual(orders.prerequisite(view, {card}), key)
                with patch.dict(view, viewer_player_id=B if actor == A else A), self.assertRaises(SystemExit):
                    orders.prerequisite(view, {card})
                with patch.dict(options[0]["payload"], player_id=B), self.assertRaises(SystemExit):
                    orders.prerequisite(view, {card})
                with self.assertRaises(SystemExit):
                    orders.prerequisite(view, {"outflank"})

    def test_opponent_choice_uses_b_revision_and_issued_request_then_stops(self):
        self.index = 0
        self.views = {p: fixture(p, ("a-tempting-target", "cleanse")) for p in (A, B)}
        payload = dict(draw.TURN, player_id=A, secondary_mission_id="a-tempting-target", actor_player_id=B,
                       secret=False, legal_option_ids=["tempting:obj"])
        option = dict(option_id="tempting:obj", payload=dict(payload, objective_id="obj"))
        original = orders.draw.snapshot

        def phase(session, viewer):
            row, view, cards = original(session, viewer)
            if self.commands.call_count == 1:
                pending = request(viewer, B, orders.TEMPT, "finite_option_list", payload, [option])
                return dict(row, revision=self.revisions[viewer] - 1, request=pending["request_id"]), dict(
                    view, pending_decision=pending), cards
            return row, view, cards

        with patch.object(orders.draw, "snapshot", side_effect=phase):
            orders.prepare()
        self.assertEqual(self.commands.call_count, 2)
        self.commands.assert_called_with(SESSION, B, 61, dict(submission_kind="finite_option", option_id="tempting:obj"),
                                         B + "-" + orders.TEMPT, prefix=orders.PREFIX)

    def test_offer_requires_two_distinct_active_card_bindings_one_catalog_and_pass(self):
        view = self.views[A][0]
        req = view["pending_decision"]
        first, second, decline = req["options"]
        use = first["payload"]
        definition = use["catalog_record"]["definition"]
        for obj, change in ((req, dict(actor_id=B)), (req, dict(is_parameterized=True)),
                            (req["interaction"]["constraints"], dict(minimum_selections=True)),
                            (req["payload"], dict(finite=False)), (use["context"], dict(timing_window_id="other")),
                            (use["target_binding"], dict(target_secondary_mission_id="outflank")),
                            (use["target_binding"], dict(target_player_id=B)), (use, dict(effect_selection={})),
                            (definition, dict(command_point_cost=True)), (definition, dict(handler_id="core:other")),
                            (second["payload"]["catalog_record"], dict(record_id="unrelated")),
                            (decline, dict(payload={})), (first, dict(option_id=second["option_id"]))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                orders.new_orders(view, {"beacon", "outflank"})

    def test_no_extra_answer_or_mismatched_decline(self):
        events = self.views[B][2]
        record, decline, snapshot, completed, opened, closed, asked = (event["payload"] for event in events)
        for obj, change in ((record["request"], dict(request_id="other")), (record["result"], dict(actor_id=B)),
                            (record["result"], dict(selected_option_id="other")), (record["result"], dict(payload={})),
                            (decline, dict(result_id="stale")), (decline, dict(timing_window_id=A + "-window")),
                            (snapshot, dict(battle_shock_candidate_inventory=[{}])),
                            (completed, dict(battle_shock_test_count=False)), (opened, dict(resolution_order=["other"])),
                            (closed["timing_window"], dict(phase="movement")), (asked, dict(request_id="stale")),
                            (events[2], dict(event_id=events[0]["event_id"]))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                orders.verify(self.saved)
        events.append(dict(events[0], event_id="another"))
        with self.assertRaises(SystemExit):
            orders.verify(self.saved)

    def test_battle_shock_inventory_includes_ineligible_units_and_zero_tests(self):
        snapshot, completed = (e["payload"] for e in self.views[B][2][2:4])
        deep, scouts, vehicle = snapshot["battle_shock_candidate_inventory"]
        for obj, change in ((snapshot, dict(battle_shock_candidate_inventory=[])),
                            (snapshot, dict(battle_shock_candidate_inventory=[deep, scouts, scouts])),
                            (scouts, dict(component_unit_instance_ids=[vehicle["unit_instance_id"]])),
                            (deep, dict(eligibility_reasons=["currently_battle_shocked"])),
                            (scouts, dict(forced_test_applications=[{}])), (vehicle, dict(is_battle_shocked=True)),
                            (deep["below_half_strength_context"], dict(player_id=B)),
                            (scouts["below_half_strength_context"], dict(current_model_count=4)),
                            (vehicle["below_half_strength_context"], dict(single_model_wounds_remaining=11)),
                            (completed, dict(battle_shock_test_count=1))):
            with self.subTest(change=change), patch.dict(obj, change), self.assertRaisesRegex(SystemExit, "Battle-shock"):
                orders.verify(self.saved)

    def test_matching_windows_still_require_the_command_abilities_descriptor(self):
        opened, closed = (e["payload"]["timing_window"]["descriptor"] for e in self.views[A][2][4:6])
        for change in (dict(metadata={}), dict(source_rule_id="other"), dict(trigger_kind="start_phase")):
            with self.subTest(change=change), patch.dict(opened, change), patch.dict(closed, change), self.assertRaisesRegex(
                    SystemExit, "wrong abilities"):
                orders.verify(self.saved)

    def test_changed_models_points_cards_or_replacement_rejected(self):
        view = self.views[A][1]
        pending = view["pending_decision"]
        pose = view["battlefield_view"]["authoritative"]["models_by_id"][draw.prior.SCOUTS[A][0]]["pose"]
        for obj, change in ((pose, dict(facing_degrees=180)), (view["public_command_point_ledgers"][0], dict(command_points=0)),
                            (view["model_display_by_id"][draw.prior.SCOUTS[B][0]], dict(wounds_remaining=1)),
                            (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                            (view, dict(public_stratagem_use_records=[{}])),
                            (view["public_secondary_mission_card_states"][-1], dict(source_result_id="other")),
                            (pending, dict(decision_type="select_movement_unit")),
                            (pending["payload"], dict(replacement_used=True)),
                            (pending["payload"], dict(replacement_source_id="other")),
                            (pending["payload"], dict(replacement_cost_cp=True)),
                            (pending["options"][0]["payload"], dict(secondary_mission_id="outflank"))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                orders.verify(self.saved)

    def test_reject_cross_session_build_or_viewer_before_reads(self):
        before = self.saved["baseline"]
        for change in (dict(version="49.3.0"), dict(build="other"), dict(session_id="session-p5ow494-" + "f" * 32),
                       dict(baseline={A: before[B], B: before[A]})):
            with self.subTest(keys=list(change)), self.assertRaises(SystemExit):
                orders.verify(dict(self.saved, **change))
        self.reads.assert_not_called()
        self.projections.assert_not_called()
        self.commands.assert_not_called()
