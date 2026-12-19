"""Prepare an engaged vehicle and verify a direct Desperate Escape to B's first movement choice."""

import http.client
import runpy
from pathlib import Path
from types import SimpleNamespace

retreat = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_ordered_retreat.py"))))
A, B, units, models = retreat.A, retreat.B, retreat.units, retreat.models
core, pile, roll, fight = retreat.core, retreat.pile, retreat.roll, retreat.fight
MODE = "desperate_escape"
SOURCE = "gw-11e-core-rules:movement-phase:fall-back-move"
MODES = "gw-11e-core-rules:movement-phase:selecting-modes"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 Desperate Escape failed — {reason}")


def same(actual, expected, reason):
    require(retreat.digest(actual) == retreat.digest(expected), reason)


def check_roll(dice, state, actor, kind, count):
    spec = dice["spec"]
    values = dice["values"]
    require(dice["roll_id"].strip() and dice["source"] == "rng" and spec["actor_id"] == actor
            and spec["roll_type"] == kind and isinstance(values, list) and len(values) == count
            and all(type(face) is int and 1 <= face <= 6 for face in values)
            and type(dice["total"]) is int and dice["total"] == sum(values), "wrong public roll")
    same(spec["expression"], dict(modifier=0, quantity=count, sides=6), "unexpected dice specification")
    same(state, dict(current_total=dice["total"], current_values=values, original_result=dice,
                     rerolls=[], result_override=None), "roll state disagrees with the issued dice")


def check_hazard(events, game):
    asked, dice, resolved = [e["payload"] for e in events]
    scope = dict(retreat.movement_scope(game), unit_instance_id=units[A], model_instance_id=models[A])
    req = asked["desperate_escape_requirement"]
    require(req["requirement_id"].strip(), "missing hazard identity")
    same(req, dict(requirement_id=req["requirement_id"], battle_round=2, player_id=A, unit_instance_id=units[A],
                   model_instance_id=models[A], enemy_model_ids=[], reasons=["selected_mode"]), "wrong hazard reason")
    same(asked, dict(scope, desperate_escape_requirement=req), "wrong hazard request")
    hazard = resolved["desperate_escape_roll"]
    same(resolved, dict(scope, desperate_escape_roll=hazard), "wrong hazard resolution")
    check_roll(dice, hazard["roll_state"], models[A], "desperate_escape_roll", 1)
    same(hazard, dict(requirement=req, roll_modifiers=[], roll_state=hazard["roll_state"], value=dice["total"]),
         "wrong hazard die or mover")
    return hazard


def check_shock(events, applied, selection, left):
    asked, dice, modifiers, resolved, repeated = [e["payload"] for e in events]
    move = applied["payload"]
    game = move["game_id"]
    source = {k: move[k] for k in ("unit_instance_id", "source_rule_id", "fall_back_result",
                                    "movement_proposal_request_id", "movement_payload", "transition_batch")}
    action = dict(selection, payload=dict(move["fall_back_result"]["movement_payload"],
                  movement_phase_action="fall_back", unit_instance_id=units[A], witness=move["fall_back_result"]["witness"]))
    source.update(retreat.movement_scope(game), action_result=action, source_kind="desperate_escape_battle_shock",
                  fall_back_applied_event_id=applied["event_id"])
    request = asked["battle_shock_test_request"]
    same(asked, dict(source, battle_shock_test_request=request), "Battle-shock is not bound to this move")
    require(request["request_id"].strip() and request["player_id"] == A and request["game_id"] == game
            and request["unit_instance_id"] == units[A] and request["reason"] == MODE
            and type(request["battle_round"]) is int and request["battle_round"] == 2
            and type(request["leadership_target"]) is int and request["leadership_target"] == 6,
            "unexpected Battle-shock test")
    current = request["below_half_strength_context"]
    require(current["player_id"] == A and current["unit_instance_id"] == units[A]
            and current["single_model_starting_wounds"] == 24 and type(current["single_model_wounds_remaining"]) is int
            and current["single_model_wounds_remaining"] == left, "wrong wounds at Battle-shock")
    same(request["spec"], dice["spec"], "unrelated Battle-shock roll")
    same(modifiers, dict(asked, battle_shock_modifier_applications=[], phase_start_battle_shocked_unit_ids=[]),
         "unexpected Battle-shock modifiers")
    outcome = resolved["battle_shock_result"]
    check_roll(dice, outcome["roll_state"], units[A], "battle_shock_roll", 2)
    same(outcome["request"], request, "unrelated Battle-shock result")
    passed = outcome["passed"]
    total = dice["total"]
    original = dict(roll_id=dice["roll_id"], roll_type="battle_shock_roll", component_values=dice["values"],
                    value=total, result_override=None)
    same(outcome["modified_roll"], dict(unmodified=original, applied_modifier_ids=[], modifiers=[],
         intrinsic_offset=0, modified_value=total, unbounded_value=total, final_value=total),
         "unexpected adjustment to the Battle-shock roll")
    require(type(passed) is bool and outcome["result_id"].strip() and type(outcome["total"]) is int
            and outcome["total"] == total and outcome["leadership_target"] == request["leadership_target"]
            and passed == (total >= request["leadership_target"]), "Battle-shock result disagrees with unmodified roll")
    same(resolved, dict(source, battle_shock_result=outcome, auto_passed=False, cleared_battle_shocked_unit_ids=[],
                        state_update="not_required" if passed else "recorded_battle_shocked"), "wrong shock consequence")
    same(repeated, resolved, "escape and Battle-shock results disagree")
    return dict(passed=passed, shock=dice["values"])


def check_damage(events, game, roll, lost):
    """Verify the unopposed three-wound packet between a failed roll and movement."""
    same([e["event_type"] for e in events], [
        "desperate_escape_hazard_mortals_started", "desperate_escape_hazard_mortals_resolved",
        "desperate_escape_hazard_movement_continued"], "wrong hazard damage sequence")
    started, resolved, resumed = (e["payload"] for e in events)
    packet, proposal = started["application_id"], started["movement_proposal_request_id"]
    action, result = started["action_result"], started["fall_back_result"]
    require(type(roll["value"]) is int and roll["value"] in (1, 2) and type(lost) is int and lost == 3
            and packet.strip() and proposal.strip() and packet != proposal
            and started["source_kind"] == "desperate_escape_hazard_mortals"
            and started["source_rule_id"] == "gw-11e-core-rules:movement-phase:fall-back-move"
            and started["phase"] == "movement" and started["unit_instance_id"] == units[A]
            and all(p["game_id"] == game for p in (started, resolved, resumed) if "game_id" in p)
            and action["actor_id"] == A and action["decision_type"] == "select_movement_action"
            and action["selected_option_id"] == "fall_back:desperate_escape"
            and action["payload"]["unit_instance_id"] == result["unit_instance_id"] == units[A],
            "wrong damage source, vehicle or loss")
    for body in (result, result["movement_payload"], action["payload"]):
        same(body["desperate_escape_rolls"], [roll], "hazard damage uses another roll")
    # Core hides internal allocation and destruction bookkeeping from both players.
    # The public resolution adds the complete damage application to the start payload.
    applied = resolved["mortal_application"]
    same(resolved, dict(started, mortal_application=applied), "hazard damage source changed")
    same(resumed, dict(application_id=packet, movement_proposal_request_id=proposal),
         "wrong hazard continuation")
    hits = applied["applications"]
    declined = dict(source=None, requested_wounds=1, ignored_wounds=0, remaining_wounds=1, rolls=[])
    same(applied, dict(target_unit_instance_id=units[A], mortal_wounds=3, spill_over=True, applications=hits,
                       feel_no_pain_resolutions=[declined] * 3, ignored_mortal_wounds=0,
                       remaining_mortal_wounds_lost=0), "unexpected mortal wound packet")
    require(isinstance(hits, list) and len(hits) == 3, "missing or extra mortal wounds")
    initial = remaining = hits[0]["starting_wounds_remaining"]
    for hit in hits:
        remaining = fight.damage.check_damage(hit, A, remaining, "mortal")
        require(hit["requested_damage"] == hit["wounds_lost"] == 1, "expected one wound per application")
    require(12 < initial <= 24 and initial - remaining == lost, "hazard wounds disagree with the board")
    return packet, proposal, initial


def check_move(applied, done, game, issued, hazard, application):
    move = applied["payload"]
    source = issued["payload"]["proposal_request"]
    witness = retreat.retreat_witness()
    shared = dict(retreat.movement_scope(game), movement_phase_action="fall_back", unit_instance_id=units[A],
                  request_id=source["source_decision_request_id"], result_id=source["source_decision_result_id"],
                  transition_batch=move["transition_batch"])
    result = move["fall_back_result"]
    motion = result["movement_payload"]
    expected = dict(component_unit_instance_ids=[units[A]], desperate_escape_requirements=[hazard["requirement"]],
                    desperate_escape_rolls=[hazard], desperate_escape_auto_pass_model_ids=[], fall_back_mode=MODE,
                    fall_back_source_rule_id=SOURCE, selecting_modes_source_rule_id=MODES, movement_mode="fall_back")
    same({k: motion[k] for k in expected}, expected, "wrong mode, unit or hazard during movement")
    require(("desperate_escape_mortal_application_id" in motion) == (application is not None)
            and motion.get("desperate_escape_mortal_application_id") == application and applied["event_id"].strip(),
            "damage is not linked to this movement")
    require(result["unit_instance_id"] == units[A] and retreat.path_matches(result["witness"], witness),
            "wrong Fall Back result")
    for key in ("desperate_escape_requirements", "desperate_escape_rolls"):
        same(result[key], motion[key], "hazard result changed")
    payload = dict(motion, battle_shocked_after_move=False, destroyed_model_ids=[],
                   start_engaged_enemy_unit_instance_ids=[units[B]], fall_back_eligibility_grants=[])
    same(move, dict(shared, source_rule_id=SOURCE, movement_proposal_request_id=issued["request_id"],
                    movement_payload=payload, fall_back_result=result, destroyed_model_ids=[]),
         "wrong movement application")
    expected = dict(shared, **payload, fall_back_applied_event_id=applied["event_id"], witness=result["witness"],
                    displacement_kind="fall_back", phase_body_status="activation_complete")
    same(done, expected, "completed movement does not match applied movement")
    retreat.check_displacement(done, witness)


def check_outcome(events, before, view, request):
    game = view["game_id"]
    issued = retreat.check_selection(events[:3], before, game, MODE)
    kinds = [e["event_type"] for e in events]
    opening = ["decision_recorded", "desperate_escape_roll_requested", "dice_rolled", "desperate_escape_roll_resolved"]
    continuation = ["fall_back_move_applied", "battle_shock_test_requested", "dice_rolled",
                    "battle_shock_modifier_applications_recorded", "battle_shock_test_resolved",
                    "desperate_escape_battle_shock_resolved", "movement_activation_completed"]
    require(kinds[3:7] == opening and all(kinds.count(k) == 1 for k in opening[1:] + continuation if k != "dice_rolled")
            and kinds.count("dice_rolled") == 2, "wrong hazard, movement or Battle-shock history")
    index = kinds.index("fall_back_move_applied")
    require(kinds[index:index+7] == continuation, "wrong movement or Battle-shock sequence")
    retreat.check_submission(issued, events[3]["payload"], MODE)
    hazard = check_hazard(events[4:7], game)
    health = fight.damage.display(view)
    left = health[A][1]
    lost = before["health"][A][1] - left
    require(health[A][0] == 24 and health[B] == before["health"][B], "unexpected vehicle health")
    application = None
    require(not any(k.startswith("desperate_escape_hazard_") for k in kinds[index:]),
            "unexpected late hazard events")
    if hazard["value"] <= 2:
        application, proposal, start = check_damage(events[7:index], game, hazard, lost)
        require(proposal == issued["request_id"] and start == before["health"][A][1], "wrong damage source or wounds")
        packet = events[7]["payload"]
        original = events[index]["payload"]["fall_back_result"]
        earlier = {k: v for k, v in original["movement_payload"].items() if k != "desperate_escape_mortal_application_id"}
        same(packet["fall_back_result"], dict(original, movement_payload=earlier), "mortal wounds on a different path")
        action = events[0]["payload"]["result"]
        same(packet["action_result"], dict(action, payload=dict(earlier, unit_instance_id=units[A],
             movement_phase_action="fall_back", witness=original["witness"])), "mortal wounds on a different selection")
    else:
        require(index == 7 and lost == 0, "unexpected damage after a successful Hazard Roll")
    applied = events[index]
    check_move(applied, events[index+6]["payload"], game, issued, hazard, application)
    result = check_shock(events[index+1:index+6], applied, events[0]["payload"]["result"], left)
    return dict(result, hazard=hazard["value"], lost=lost)


def verify(saved):
    return retreat.verify_fall_back(saved, check_outcome)


if __name__ == "__main__":
    try:
        summary = retreat.run_cli(__doc__, "p4escape", verify)
        if summary:
            print(f"PASS — A moved from X 21.5 to 19.5. B stayed at X 29.25. Next B Movement. "
                  f"Hazard {summary['hazard']}, wounds lost {summary['lost']}, Battle-shock dice {summary['shock']}, "
                  f"passed {summary['passed']}.")
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Desperate Escape failed — {type(error).__name__}") from None
