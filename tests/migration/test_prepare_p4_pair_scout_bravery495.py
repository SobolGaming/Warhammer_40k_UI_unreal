"""Synthetic public player histories after declining Insane Bravery on Core 49.5.0."""

import io
import json
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_scout_coherency495.py"))))
first, probe, A, B, end = prior.first, prior.probe, prior.A, prior.B, prior.end
TARGET, MODELS = prior.TARGET, prior.MODELS
ORDERS = ((False, "--verify-pair-scout-bravery-scout-first"), (True, "--verify-pair-scout-bravery-deep-first"))
ORDINARY = dict(characteristic="objective_control", label="OC", value_kind="numeric", raw=2, base=2, final=2,
                display_value="2", applied_modifier_ids=[], redaction=dict(hidden=False, reason=None))


def decline_page(viewer, deep, previous, faces):
    meta, data, delta = deepcopy(previous)
    view = data["projection"]
    alive = [model for model in MODELS if view["model_display_by_id"][model]["wounds_remaining"]]
    events = []

    def alias(family, i=0):
        return f"view-{family}-{first.BASE[viewer] + 710000 + i:064x}"

    def add(kind, body):
        events.append(dict(event_type=kind, event_id=alias("event", len(events)), payload=deepcopy(body)))

    offer = delta["events"][-1]["payload"]
    context = offer["payload"]["proposal_request"]["context"]
    result = dict(request_id=offer["request_id"], result_id=alias("result"), decision_type=end.BRAVERY)
    response = dict(result, actor_id=B, selected_option_id="submit_parameterized_payload",
                    payload=dict(submission_kind="decline_stratagem_window"))
    add("decision_recorded", dict(record_id=alias("record"), result=response, request=offer))
    add("stratagem_window_declined", dict(context, **result))
    phase = dict(game_id=first.GAME, active_player_id=B, battle_round=1, phase="command")
    strength = dict(player_id=B, unit_instance_id=TARGET, starting_model_count=5, current_model_count=len(alive),
                    single_model_starting_wounds=None, single_model_wounds_remaining=None,
                    is_below_starting_strength=True, is_at_half_strength=False, is_below_half_strength=True)
    candidate = dict(unit_instance_id=TARGET, component_unit_instance_ids=[TARGET], is_battle_shocked=False,
                     eligibility_reasons=["at_or_below_half_strength"], forced_test_applications=[],
                     below_half_strength_context=strength)
    add("battle_shock_step_snapshot_created", dict(phase, battle_shock_phase_start_unit_ids=[],
                                                   battle_shock_candidate_inventory=[candidate]))
    spec = dict(actor_id=TARGET, roll_type="battle_shock_roll", expression=dict(quantity=2, sides=6, modifier=0),
                reason="Battle-shock test for " + TARGET, reroll_forbidden_rule_ids=[])
    test = dict(request_id=alias("request"), game_id=first.GAME, battle_round=1, player_id=B,
                unit_instance_id=TARGET, reason="command_phase_required", leadership_target=6,
                below_half_strength_context=strength, spec=spec)
    scope = dict(phase, source_kind="command_battle_shock")
    add("battle_shock_test_requested", dict(scope, battle_shock_test_request=test))
    total = sum(faces)
    die = dict(roll_id=alias("roll"), source="rng", spec=spec, values=list(faces), total=total)
    add("dice_rolled", die)
    add("battle_shock_modifier_applications_recorded", dict(scope, battle_shock_test_request=test,
        phase_start_battle_shocked_unit_ids=[], battle_shock_modifier_applications=[]))
    state = dict(original_result=die, current_values=list(faces), current_total=total, rerolls=[], result_override=None)
    raw = dict(roll_id=alias("roll"), roll_type="battle_shock_roll", value=total, component_values=list(faces),
               result_override=None)
    modified = dict(unmodified=raw, intrinsic_offset=0, modifiers=[], unbounded_value=total, modified_value=total,
                    final_value=total, applied_modifier_ids=[])
    shock = dict(result_id=alias("result", 1), request=test, roll_state=state, modified_roll=modified,
                 passed=total >= 6, total=total, leadership_target=6)
    update = "not_required" if shock["passed"] else "recorded_battle_shocked"
    add("battle_shock_test_resolved", dict(scope, battle_shock_result=shock, auto_passed=False, state_update=update,
                                          cleared_battle_shocked_unit_ids=[]))
    add("battle_shock_step_completed", dict(phase, battle_shock_test_count=1, battle_shock_results=[shock],
                                           completed_battle_shock_test_request_ids=[test["request_id"]]))
    if not shock["passed"]:
        for model in MODELS:
            card = view["model_display_by_id"][model]
            card["current_characteristics"]["OC"].update(value_kind="replacement_dash", raw=0, base=0, final=0,
                                                         display_value="-", applied_modifier_ids=["battle_shock"])
            target = dict(target_kind="model_characteristic", model_instance_id=model,
                          characteristic="objective_control", characteristic_label="OC")
            card["visible_modifiers"].append(dict(
                modifier_id="battle_shock", source_kind="engine_resolved_characteristic", source_id="battle_shock",
                target=target, applies_status="applied", public_label="battle_shock",
                operation_text="Engine-resolved modifier battle_shock applies to OC."))

    # Use the established B Command-to-Movement boundary but keep this
    # game's wounded survivors, prior CP transactions and issued aliases.
    other, template, source = deepcopy(end.pages(viewer, deep, end.volley(0))[-1])
    index = next(i for i, e in enumerate(source["events"]) if e["event_type"] == "battle_shock_step_completed")
    for event in source["events"][index + 1:-1]:
        add(event["event_type"], event["payload"])
    pending = template["projection"]["pending_decision"]
    pending["options"][0]["payload"]["model_instance_ids"] = alive
    view.update(pending_decision=pending, pending_proposal=None, current_battle_phase="movement")
    view["battlefield_view"]["interaction"] = template["projection"]["battlefield_view"]["interaction"]
    meta["lifecycle_status"] = other["lifecycle_status"]
    add("decision_requested", probe.fresh.decision(pending))
    delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=events)
    return end.finish(meta, data, delta)


class PairScoutBravery495(unittest.TestCase):
    get = prior.PairScoutRepeat495.get
    setUp = prior.PairScoutRepeat495.setUp
    advance = prior.PairScoutRepeat495.advance

    def stage(self, deep=False, specs=prior.WOUNDED, removals=(0, 1, 3), faces=(3, 3)):
        prior.PairScoutRepeat495.stage(self, deep, specs, removals)
        for viewer, history in self.pages.items():
            for _, data, _ in history:
                for model in MODELS:
                    data["projection"]["model_display_by_id"][model].update(
                        base_characteristics=dict(OC=deepcopy(ORDINARY)),
                        current_characteristics=dict(OC=deepcopy(ORDINARY)), visible_modifiers=[])
            if history[-1][0]["lifecycle_status"]["decision_type"] == end.BRAVERY:
                history.append(decline_page(viewer, deep, history[-1], faces))

    def verify(self, mode=ORDERS[0][1]):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_scout_bravery(self.saved, mode)
        self.assertEqual(len(shots), 5)
        self.assertEqual((self.index, self.calls), (len(self.pages[A]) - 1, prior.READS * len(self.pages[A])))
        return stop

    def test_decline_and_automatic_test_after_zero_one_or_repeated_removals(self):
        for deep, mode in ORDERS:
            for specs, removed, survivors, faces, passed in (
                (prior.WOUNDED, (0, 1, 3), 1, (3, 3), True),
                (end.volley(3), (3,), 1, (1, 4), False),
                (end.volley(3), (), 2, (6, 6), True),
                (end.volley(4), (), 1, (1, 1), False),
            ):
                with self.subTest(deep=deep, removed=removed, faces=faces):
                    self.stage(deep, specs, removed, faces)
                    before = end.loop.clone_history((self.saved, self.pages))
                    stop = self.verify(mode)
                    self.assertEqual(stop, dict(owner=B, actor=B, kind=end.UNIT, phase="movement", battle_round=1,
                                                cp=2, survivors=survivors, coherency_answers=len(removed),
                                                shock=dict(dice=list(faces), passed=passed, total=sum(faces))))
                    self.assertEqual(self.index, 7 + len(removed))
                    self.assertEqual((self.saved, self.pages), before)

    def reject(self, mutations):
        for row, change in mutations:
            with self.subTest(field=next(iter(change))), patch.dict(row, change), self.assertRaises(SystemExit):
                self.verify()

    def test_only_the_issued_offer_can_prompt_for_a_response(self):
        self.stage()
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(ORDERS[1][1])
        with patch.dict(self.saved, profile=probe.PAIR_RANGE), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        for viewer in (A, B):
            meta, data, delta = self.pages[viewer][-2]
            proposal = data["projection"]["pending_proposal"]
            self.reject([(meta["lifecycle_status"], dict(actor_id=A)),
                         (proposal["catalog_record"]["definition"], dict(command_point_cost=0)),
                         (proposal["context"], dict(phase="movement")),
                         (delta["events"][-1]["payload"], dict(options=[]))])
            self.assertEqual(self.index, 9)
        self.stage(specs=end.volley(5), removals=())
        with self.assertRaisesRegex(SystemExit, "P5-SCOUT-BRAVERY495 incomplete.*untested"):
            self.verify()
        self.assertEqual(self.index, 6)

    def test_exact_decline_record_timing_and_player_aliases(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            events = self.pages[viewer][-1][2]["events"]
            record, decline = (event["payload"] for event in events[:2])
            result = record["result"]
            previous = self.pages[viewer][-2][2]["events"][0]["payload"]
            foreign = self.pages[other][-1][2]["events"]
            self.reject([(record, dict(request=foreign[0]["payload"]["request"])),
                         (record, dict(record_id=previous["record_id"])),
                         (result, dict(actor_id=A)), (result, dict(selected_option_id="decline")),
                         (result, dict(result_id=previous["result"]["result_id"])),
                         (result, dict(request_id=previous["request"]["request_id"])),
                         (result["payload"], dict(proposal={})),
                         (result["payload"], dict(submission_kind="parameterized")),
                         (decline, dict(timing_window_id=foreign[1]["payload"]["timing_window_id"])),
                         (decline, dict(result_id=previous["result"]["result_id"])),
                         (decline, dict(active_player_id=A)), (decline, dict(battle_round=2))])

    def test_one_rng_roll_and_consistent_test_completion(self):
        self.stage(faces=(1, 3))
        for viewer in (A, B):
            events = self.pages[viewer][-1][2]["events"]
            snapshot, requested, die, mods, resolved, done = (e["payload"] for e in events[2:8])
            candidate, = snapshot["battle_shock_candidate_inventory"]
            req = requested["battle_shock_test_request"]
            shock = resolved["battle_shock_result"]
            self.reject([(candidate["below_half_strength_context"], dict(current_model_count=2)),
                         (candidate, dict(is_battle_shocked=True)),
                         (req, dict(unit_instance_id=probe.SCOUT[A])), (req, dict(leadership_target=5)),
                         (requested, dict(source_kind="other")),
                         (die, dict(source="fixed")), (die, dict(values=[True, 3])), (die, dict(total=5)),
                         (mods, dict(battle_shock_modifier_applications=[{}])),
                         (resolved, dict(state_update="not_required")), (resolved, dict(auto_passed=True)),
                         (shock, dict(passed=True)), (shock["roll_state"], dict(rerolls=[{}])),
                         (shock["modified_roll"], dict(final_value=6)),
                         (done, dict(completed_battle_shock_test_request_ids=[])),
                         (done["battle_shock_results"][0], dict(total=5))])

    def test_no_spend_extra_event_or_follow_up_answer(self):
        self.stage()
        for viewer in (A, B):
            history = self.pages[viewer]
            meta, data, delta = history[-1]
            events = delta["events"]
            spend = dict(event_type="command_points_spent", event_id="view-event-" + "a" * 64, payload={})
            for changed in (events[1:], events[:1] + [spend] + events[2:], events[:2] + [spend] + events[2:],
                            events[:4] + events[5:], events + [events[0]]):
                altered = end.finish(*deepcopy((meta, data, dict(delta, events=changed))))
                with patch.dict(self.pages, {viewer: [*history[:-1], altered]}), self.assertRaises(SystemExit):
                    self.verify()
            self.reject([(delta, dict(supplied_cursor=history[-3][2]["next_cursor"])),
                         (events[4], dict(event_id=history[-2][2]["events"][0]["event_id"])),
                         (events[-1]["payload"], dict(actor_id=A))])

    def test_public_survivors_wounds_cards_board_and_movement_offer(self):
        self.stage(faces=(2, 2))
        for viewer in (A, B):
            _, data, _ = self.pages[viewer][-1]
            view = data["projection"]
            pending = view["pending_decision"]
            cards = view["model_display_by_id"]
            pieces = view["battlefield_view"]["authoritative"]["models_by_id"]
            reserve, = [model for model in pieces if pieces[model]["state"] == "reserves"]
            self.reject([(view, dict(current_battle_phase="command")), (pending, dict(actor_id=A)),
                         (pending["options"][0]["payload"], dict(model_instance_ids=MODELS)),
                         (view["public_command_point_ledgers"][1], dict(command_points=1)),
                         (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                         (view["public_secondary_mission_card_states"][2], dict(status="inactive")),
                         (cards[MODELS[2]], dict(wounds_remaining=1)),
                         (cards[MODELS[2]]["current_characteristics"], dict(OC=ORDINARY)),
                         (cards[MODELS[2]]["visible_modifiers"][0]["target"], dict(model_instance_id=MODELS[0])),
                         (cards[MODELS[1]], dict(visible_modifiers=[])),
                         (pieces[reserve], dict(state="placed")), (pieces[MODELS[1]], dict(state="placed")),
                         (pieces[MODELS[2]]["pose"]["position"], dict(y_inches=13.4))])

    def test_individually_valid_histories_must_agree_on_public_dice(self):
        self.stage()
        self.pages[B][-1] = decline_page(B, False, self.pages[B][-2], (2, 4))
        with self.assertRaisesRegex(SystemExit, "players disagree after declining Insane Bravery"):
            self.verify()

    def test_every_card_must_show_the_recorded_battle_shock_result(self):
        self.stage()
        for viewer in (A, B):
            _, failed, _ = decline_page(viewer, False, self.pages[viewer][-2], (1, 1))
            actual = self.pages[viewer][-1][1]["projection"]
            with patch.dict(actual, model_display_by_id=failed["projection"]["model_display_by_id"]), \
                    self.assertRaisesRegex(SystemExit, "wrong Scout Battle-shock outcome"):
                self.verify()

    def test_cli_reports_only_observed_actions_and_preserves_receipt(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root, player_credentials=lambda: None))
        path = root / ("p4rd495-" + "c" * 32 + ".json")
        original = json.dumps(self.saved).encode()
        path.write_bytes(original)
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, mode in ORDERS:
            for specs, removed, faces, expected in (
                (prior.WOUNDED, (0, 1, 3), (4, 4), "passed on 8"),
                (end.volley(4), (), (1, 3), "failed on 4"),
                (end.volley(0), (), None, "Core issued no Insane Bravery offer. Decline untested."),
            ):
                self.stage(deep, specs, removed, faces)
                with redirect_stdout(io.StringIO()) as output:
                    probe.run([mode, str(path)])
                report = output.getvalue()
                self.assertEqual(report.count("PASS - both histories"), 1)
                self.assertEqual(report.count("As B decline Insane Bravery for free"), int(bool(faces)))
                self.assertEqual(report.count("B declined Insane Bravery once for free"), int(bool(faces)))
                self.assertEqual(self.index, 6 + len(removed) + int(bool(faces)))
                self.assertIn(expected, report)
                self.assertIn("B's first Movement choice unanswered.", report)
                self.assertIn("Four Fixed cards, 2 CP and 0 VP each.", report)
                self.assertEqual(path.read_bytes(), original)
                for private in ("view-", first.SESSION, TARGET, str(root), "weapon-instance:", "los:"):
                    self.assertNotIn(private, report)
