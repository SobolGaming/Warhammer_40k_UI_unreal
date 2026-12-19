"""Synthetic public histories for a one-vehicle Desperate Escape. No server or Core install."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p4_desperate_escape.py")))
base = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_ordered_retreat.py")))
A, B, GAME, SESSION = base.A, base.B, base.GAME, base.SESSION
models, units, digest = base.models, base.units, base.digest
MODE = "desperate_escape"
FALL = "gw-11e-core-rules:movement-phase:fall-back-move"
SELECT = "gw-11e-core-rules:movement-phase:selecting-modes"


def dice(viewer, kind, actor, reason, faces):
    spec = dict(actor_id=actor, roll_type=kind, reason=f"{reason} for {actor}", reroll_forbidden_rule_ids=[],
                expression=dict(quantity=len(faces), sides=6, modifier=0))
    result = dict(roll_id=kind + "-" + viewer, source="rng", values=faces, total=sum(faces), spec=spec)
    return dict(original_result=result, current_total=sum(faces), current_values=faces, rerolls=[], result_override=None)


def shock(viewer, applied, action, event_id, passed):
    state = dice(viewer, "battle_shock_roll", units[A], "Battle-shock test", [3, 5] if passed else [2, 1])
    total = state["current_total"]
    result = state["original_result"]
    health = dict(player_id=A, unit_instance_id=units[A], current_model_count=1, starting_model_count=1,
                  is_at_half_strength=False, is_below_half_strength=False, is_below_starting_strength=True,
                  single_model_starting_wounds=24, single_model_wounds_remaining=base.WOUNDS[A])
    request = dict(request_id="shock-" + viewer, game_id=GAME, battle_round=2, unit_instance_id=units[A], player_id=A,
                   reason=MODE, spec=result["spec"], leadership_target=6, below_half_strength_context=health)
    unmodified = dict(roll_id=result["roll_id"], roll_type="battle_shock_roll", component_values=result["values"],
                      value=total, result_override=None)
    modified = dict(unmodified=unmodified, applied_modifier_ids=[], modifiers=[], intrinsic_offset=0,
                    modified_value=total, unbounded_value=total, final_value=total)
    outcome = dict(request=request, result_id="resolved-" + viewer, leadership_target=6, total=total,
                   modified_roll=modified, roll_state=state, passed=passed)
    source = {k: v for k, v in applied.items()
              if k not in ("destroyed_model_ids", "request_id", "result_id", "movement_phase_action")}
    source.update(action_result=action, fall_back_applied_event_id=event_id, source_kind="desperate_escape_battle_shock")
    asked = dict(source, battle_shock_test_request=request)
    modifiers = dict(asked, battle_shock_modifier_applications=[], phase_start_battle_shocked_unit_ids=[])
    resolved = dict(source, battle_shock_result=outcome, auto_passed=False,
                    cleared_battle_shocked_unit_ids=[], state_update="not_required" if passed else "recorded_battle_shocked")
    return [("battle_shock_test_requested", asked), ("dice_rolled", result),
            ("battle_shock_modifier_applications_recorded", modifiers), ("battle_shock_test_resolved", resolved),
            ("desperate_escape_battle_shock_resolved", resolved)]


def after_escape(viewer, revision, passed=True):
    """Reuse the shared starting positions and automatic turn handoff, replacing only the selected mode and outcome."""
    view, events = base.after_retreat(viewer)
    selected, asked, _, submitted, done = (e["payload"] for e in events[:5])
    choice, = (o for o in selected["request"]["options"] if o["option_id"] == base.ESCAPE)
    selected["result"].update(selected_option_id=base.ESCAPE, payload=choice["payload"])
    for request in (asked, submitted["request"]):
        request["payload"]["proposal_request"]["context"].update(
            fall_back_mode=MODE, source_selected_option_id=base.ESCAPE)
    submitted["result"]["payload"]["fall_back_mode"] = MODE
    done["fall_back_mode"] = MODE

    state = dice(viewer, "desperate_escape_roll", models[A], "Desperate Escape roll", [4])
    subject = dict(base.MOVEMENT, model_instance_id=models[A], unit_instance_id=units[A])
    requirement = dict(player_id=A, model_instance_id=models[A], unit_instance_id=units[A], battle_round=2,
                       requirement_id="selected-vehicle", reasons=["selected_mode"], enemy_model_ids=[])
    hazard = dict(requirement=requirement, value=4, roll_state=state, roll_modifiers=[])
    event_id = "applied-" + viewer
    movement = dict(component_unit_instance_ids=[units[A]], movement_mode="fall_back", fall_back_mode=MODE,
                    selecting_modes_source_rule_id=SELECT, fall_back_source_rule_id=FALL, movement_inches=12.0,
                    desperate_escape_requirements=[requirement], desperate_escape_rolls=[hazard],
                    desperate_escape_auto_pass_model_ids=[], model_movements=done["model_movements"])
    fall = dict(unit_instance_id=units[A], witness=done["witness"], movement_payload=movement,
                desperate_escape_requirements=[requirement], desperate_escape_rolls=[hazard])
    expanded = dict(movement, battle_shocked_after_move=False, fall_back_eligibility_grants=[],
                    destroyed_model_ids=[], start_engaged_enemy_unit_instance_ids=[units[B]])
    done.update(expanded, fall_back_applied_event_id=event_id)
    applied = dict(base.MOVEMENT, unit_instance_id=units[A], source_rule_id=FALL, movement_phase_action="fall_back",
                   request_id=done["request_id"], result_id=done["result_id"], movement_proposal_request_id=asked["request_id"],
                   movement_payload=expanded, fall_back_result=fall, transition_batch=done["transition_batch"],
                   destroyed_model_ids=[])
    action = dict(selected["result"], payload=dict(movement, unit_instance_id=units[A], witness=done["witness"],
                                                  movement_phase_action="fall_back"))
    rows = [(e["event_type"], e["payload"]) for e in events]
    rows[4:4] = [("desperate_escape_roll_requested", dict(subject, desperate_escape_requirement=requirement)),
                 ("dice_rolled", state["original_result"]),
                 ("desperate_escape_roll_resolved", dict(subject, desperate_escape_roll=hazard)),
                 ("fall_back_move_applied", applied), *shock(viewer, applied, action, event_id, passed)]
    history = base.prior.events(rows, revision)
    history[7]["event_id"] = event_id
    return view, history


class EscapeTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch.dict(check.retreat.rect.POSES))
        self.views, self.events, self.rows = {}, {}, {}
        for viewer in (A, B):
            requests, _, revisions = base.history(viewer)
            req = requests[-2]
            view = base.projection(viewer, req, 4)
            board = view["battlefield_view"]["authoritative"]
            self.rows[viewer] = dict(request=req["request_id"], revision=revisions[-2], cursor="before-" + viewer,
                                     decision=digest(base.fields(req)), rows=digest(board["models_by_id"]),
                                     objectives=digest(board["objectives_by_id"]), health=check.fight.damage.display(view),
                                     ledgers=digest(check.roll.ledger_map(view)))
            self.views[viewer], self.events[viewer] = after_escape(viewer, revisions[-2])
        self.saved = dict(session_id=SESSION, baseline=self.rows)
        self.enterContext(patch.object(check.core, "projection", side_effect=self.read))
        self.enterContext(patch.object(check.core, "request", side_effect=self.metadata))
        self.enterContext(patch.object(check.pile.multi, "viewer_events", side_effect=self.history))
        self.command = self.enterContext(patch.object(check.core, "command", side_effect=AssertionError("verify sent")))

    def read(self, session, viewer):
        self.assertEqual(session, SESSION)
        return self.rows[viewer]["revision"] + len(self.events[viewer]), deepcopy(self.views[viewer])

    def metadata(self, viewer, route):
        self.assertEqual(route, f"/sessions/{SESSION}")
        revision, view = self.read(SESSION, viewer)
        return dict(session_id=SESSION, game_id=GAME, session_state="active", session_revision=revision,
                    projection_state_hash=view["projection_state_hash"], event_cursor="end-" + viewer,
                    engine_build_id=check.core.BUILD, server_contract_version="49.3.0",
                    schema_version="session-metadata-v47-contract", visibility=dict(role="player", player_id=viewer))

    def history(self, session, viewer, before, after, view):
        self.assertEqual((session, view["viewer_player_id"], before["cursor"]), (SESSION, viewer, "before-" + viewer))
        self.assertEqual(after["revision"], before["revision"] + len(self.events[viewer]))
        return deepcopy(self.events[viewer])

    def test_escape_once_then_b_unit_choice(self):
        result = check.verify(self.saved)
        self.assertEqual((result["actor"], result["decision"], result["phase"]), (B, "select_movement_unit", "movement"))
        self.assertEqual((result["hazard"], result["lost"]), (4, 0))
        self.assertIs(result["passed"], True)
        self.command.assert_not_called()

    def test_failed_battle_shock_requires_the_actual_update_in_both_views(self):
        for viewer in (A, B):
            self.views[viewer], self.events[viewer] = after_escape(viewer, self.rows[viewer]["revision"], False)
        result = check.verify(self.saved)
        self.assertIs(result["passed"], False)
        self.assertEqual(result["shock"], [2, 1])
        for viewer in (A, B):
            resolved, repeated = [e["payload"] for e in self.events[viewer][11:13]]
            with patch.dict(resolved, state_update="not_required"), patch.dict(repeated, state_update="not_required"):
                with self.assertRaises(SystemExit):
                    check.verify(self.saved)
        self.command.assert_not_called()

    def test_wrong_action_proposal_or_path(self):
        for viewer in (A, B):
            data = [e["payload"] for e in self.events[viewer]]
            for obj, key, bad in [
                    (data[0]["result"], "selected_option_id", base.RETREAT),
                    (data[1]["payload"]["proposal_request"]["context"], "fall_back_mode", "ordered_retreat"),
                    (data[3]["result"]["payload"], "fall_back_mode", "ordered_retreat"),
                    (data[3]["result"]["payload"]["witness"]["model_paths"][0], "model_id", models[B]),
                    (data[7], "movement_proposal_request_id", "different"),
                    (data[13]["transition_batch"]["displacements"][0], "model_instance_id", models[B])]:
                with self.subTest(viewer=viewer, key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                    check.verify(self.saved)

    def test_wrong_hazard_subject_roll_or_wounds(self):
        for viewer in (A, B):
            data = [e["payload"] for e in self.events[viewer]]
            for obj, key, bad in [
                    (data[4], "model_instance_id", models[B]),
                    (data[4]["desperate_escape_requirement"], "reasons", ["enemy_model_overflight"]),
                    (data[5], "values", [5]),
                    (data[6]["desperate_escape_roll"], "value", 3),
                    (data[7]["movement_payload"], "desperate_escape_rolls", []),
                    (self.views[viewer]["model_display_by_id"][models[A]], "wounds_remaining", base.WOUNDS[A] - 3),
                    (self.views[viewer]["model_display_by_id"][models[B]], "wounds_remaining", base.WOUNDS[B] - 1)]:
                with self.subTest(viewer=viewer, key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                    check.verify(self.saved)

    def test_shock_and_completion_bound_to_applied_move(self):
        for viewer in (A, B):
            data = [e["payload"] for e in self.events[viewer]]
            for obj, key, bad in [
                    (data[8]["battle_shock_test_request"], "reason", "command_phase"),
                    (data[9], "total", 1),
                    (data[11]["battle_shock_result"], "passed", False),
                    (data[12], "fall_back_applied_event_id", "different"),
                    (data[13], "fall_back_applied_event_id", "different"),
                    (data[13], "fall_back_mode", "ordered_retreat"),
                    (self.events[viewer][13], "event_type", "fall_back_move_applied"),
                    (self.views[viewer]["pending_decision"], "actor_id", A)]:
                with self.subTest(viewer=viewer, key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                    check.verify(self.saved)

    def test_hazard_loss_requires_three_consecutive_wounds_on_the_same_vehicle(self):
        roll = dict(value=2, roll_modifiers=[], requirement=dict(model_instance_id=models[A]))
        move = dict(desperate_escape_rolls=[roll], fall_back_mode="desperate_escape")
        source = dict(application_id="packet", movement_proposal_request_id="proposal",
                      source_kind="desperate_escape_hazard_mortals", phase="movement", unit_instance_id=units[A],
                      source_rule_id="gw-11e-core-rules:movement-phase:fall-back-move",
                      action_result=dict(actor_id=A, decision_type="select_movement_action",
                                         selected_option_id="fall_back:desperate_escape",
                                         payload=dict(move, unit_instance_id=units[A])),
                      fall_back_result=dict(move, movement_payload=move, unit_instance_id=units[A]))
        hits = [dict(target_unit_instance_id=units[A], model_instance_id=models[A], damage_kind="mortal",
                     requested_damage=1, wounds_lost=1, excess_damage_lost=0, starting_wounds_remaining=n,
                     final_wounds_remaining=n - 1, destroyed=False) for n in (20, 19, 18)]
        declined = dict(source=None, requested_wounds=1, ignored_wounds=0, remaining_wounds=1, rolls=[])
        harm = dict(target_unit_instance_id=units[A], mortal_wounds=3, spill_over=True, applications=hits,
                    feel_no_pain_resolutions=[declined] * 3, ignored_mortal_wounds=0, remaining_mortal_wounds_lost=0)
        resumed = dict(application_id="packet", movement_proposal_request_id="proposal")
        events = [dict(event_type="desperate_escape_hazard_mortals_started", payload=source),
                  dict(event_type="desperate_escape_hazard_mortals_resolved",
                       payload=dict(source, mortal_application=harm)),
                  dict(event_type="desperate_escape_hazard_movement_continued", payload=resumed)]
        self.assertEqual(check.check_damage(events, GAME, roll, 3), ("packet", "proposal", 20))
        for target, field, bad in [
                (hits[1], "model_instance_id", models[B]), (hits[1], "starting_wounds_remaining", 20),
                (hits[1], "wounds_lost", True), (harm, "applications", hits[:2]),
                (harm, "ignored_mortal_wounds", 1), (resumed, "application_id", "stale"),
                (source, "movement_proposal_request_id", "other"), (move, "desperate_escape_rolls", [])]:
            with self.subTest(field=field), patch.dict(target, {field: bad}), self.assertRaises(SystemExit):
                check.check_damage(events, GAME, roll, 3)
        with self.assertRaises(SystemExit):
            check.check_damage(events, GAME, roll, 2)
        with self.assertRaises(SystemExit):
            check.check_damage(events[::-1], GAME, roll, 3)


if __name__ == "__main__":
    unittest.main()
