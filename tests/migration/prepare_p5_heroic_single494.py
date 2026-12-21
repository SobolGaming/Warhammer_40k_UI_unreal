"""One interrupted Charge by Khârn on a disposable Core 49.4.0 host at 127.0.0.1:19159.

--prepare spends A's 2 CP on Into the Fray and stops before choosing Khârn.
Only Unreal selects the charging unit. --verify reads both player histories
through Core's automatic roll and the first unanswered choice. Never retry a command.
"""

import http.client
import importlib.util
import re
from copy import copy
from pathlib import Path

root = next(p for p in Path(__file__).resolve().parents if (p / "WarhammerClient.uproject").is_file())
spec = importlib.util.spec_from_file_location("heroic_paid494", root / "tests/migration/prepare_p5_heroic_paid494.py")
paid = importlib.util.module_from_spec(spec)
spec.loader.exec_module(paid)
hi, pair, co, ow, fight, digest = paid.hi, paid.pair, paid.co, paid.ow, paid.fight, paid.digest
A, B = PLAYERS = paid.PLAYERS
HERO, ENEMY = paid.HERO, paid.CHARGER
PREFIX = "p5herosingle494-"
# Only this private module instance reads the new scenario's session guard.
ENV = paid.ENV = "WH_P5HEROSINGLE494_DISPOSABLE_SESSION"
ROLL = ["decision_recorded", "charging_unit_selected", "dice_rolled", "charge_roll_started", "charge_roll_resolved"]
REACHED = ["charge_move_required", "decision_requested", "reaction_window_continued"]
MISSED = ["charge_no_move_possible", "reaction_window_resolved", "reaction_parent_resumed",
          "interrupted_charge_completed"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 interrupted Charge 49.4 failed - {reason}")


def spend(session, before):
    # Only use A's current copy of the paid request. B owns the turn.
    frame = co.pending(co.read(session, A))
    req, view = frame.request, frame.view
    require(frame.revision == before["revision"] and frame.meta["event_cursor"] == before["cursor"]
            and req["request_id"] == before["request"] and digest(frame.issued) == before["decision"]
            and view["stage"] == "battle" and view["current_setup_step"] is None
            and type(view["battle_round"]) is int and view["battle_round"] == 1
            and view["current_battle_phase"] == "charge" and view["active_player_id"] == B
            and view["nested_interaction_requests"] == [] and view["public_stratagem_use_records"] == [],
            "stale or changed reaction")
    hi.check_offer(frame.issued, view["game_id"])
    hi.check_descriptor(req["interaction"])
    paid.check_modes(frame.issued)
    pair.capture_board(frame)
    require(all(frame.row[k] == before[k] for k in pair.SHARED), "changed board or points before payment")
    offered = view["pending_proposal"]
    proposal = dict(proposal_kind=offered["proposal_kind"], context=offered["context"],
                    catalog_record=offered["catalog_record"], effect_selection=dict(mode=paid.MODE),
                    target_binding=dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=HERO))
    ow.command(session, A, frame.revision, pair.parameterized(dict(proposal=proposal)), req["request_id"], prefix=PREFIX)


def pending(session, viewer, before, *kinds):
    frame = co.pending(co.read(session, viewer))
    view, req = frame.view, frame.request
    kind = req["decision_type"]
    turn = (2, A, "command") if kind == hi.single.NEXT else (1, B, "charge")
    require(frame.revision > before["revision"] and view["stage"] == "battle" and view["current_setup_step"] is None
            and type(view["battle_round"]) is int
            and (view["battle_round"], view["active_player_id"], view["current_battle_phase"]) == turn
            and req["actor_id"] == A and kind in kinds and req["is_parameterized"] is False
            and view["pending_proposal"] is None and view["nested_interaction_requests"] == [],
            "wrong turn, actor or pending decision")
    frame.row = dict(revision=frame.revision, request=req["request_id"], decision=digest(frame.issued))
    events = ow.multi.viewer_events(session, viewer, before, frame.row, view)
    return frame, events


def prepare():
    saved = paid.prepare()
    paid.check_receipt(saved)
    session = saved["session_id"]
    spend(session, saved["baseline"][A])
    # Keep the pre-payment cursors so verification sees both the use and the
    # declaration. Bind each viewer's checked history without saving payloads.
    payments, summaries = {}, {}
    for viewer in PLAYERS:
        before = saved["baseline"][viewer]
        frame, events = pending(session, viewer, before, pair.CHOOSE)
        summaries[viewer] = paid.history(events, before, frame)
        payments[viewer] = digest(events)
    require(summaries[A] == summaries[B], "public charging-unit offers disagree")
    return dict(saved, payments=payments)


def check_roll(events, offered, source, next_key):
    record, selected, dice, started, resolved, outcome = (e["payload"] for e in events[:6])
    issued, result = record["request"], record["result"]
    require(digest(issued) == digest(offered) and issued["actor_id"] == A
            and issued["decision_type"] == pair.CHOOSE and len(issued["options"]) == 1,
            "wrong interrupted Charge request")
    option = issued["options"][0]
    payload = option["payload"]
    require(option["option_id"] == payload["unit_instance_id"] == HERO, "wrong charging unit")
    fight.choose(record, A, HERO, payload)
    origin = dict(source_decision_request_id=issued["request_id"], source_decision_result_id=result["result_id"])
    require(digest(selected) == digest(dict(issued["payload"], **origin, unit_instance_id=HERO)),
            "wrong selection authority")
    key = started["charge_roll_request"]["request_id"]
    prior = source["suspended_phase"]["distance_states"][0]["roll_result"]
    faces = dice["values"]
    require(fight.distinct([key, next_key, *origin.values(), source["source_request_id"], source["source_result_id"],
                            prior["request"]["request_id"], *(prior["request"][k] for k in pair.ORIGIN),
                            prior["roll_state"]["original_result"]["roll_id"], dice["roll_id"]])
            and type(faces) is list and len(faces) == 2 and all(type(v) is int and 1 <= v <= 6 for v in faces),
            "stale identities or invalid dice")
    spec = dict(actor_id=A, roll_type="charge_roll", expression=dict(quantity=2, sides=6, modifier=0),
                reason="Charge distance for " + HERO, reroll_forbidden_rule_ids=[])
    total = sum(faces)
    require(digest(dice) == digest(dict(roll_id=dice["roll_id"], spec=spec, values=faces, total=total, source="rng")),
            "wrong original dice or actor")
    request = dict(origin, request_id=key, game_id=issued["payload"]["game_id"], battle_round=1, player_id=A,
                   unit_instance_id=HERO, spec=spec, take_to_the_skies=False, roll_modifiers=[])
    state = fight.roll_state(events[2])
    require(digest(started) == digest(dict(charge_roll_request=request, charge_roll_state=state)),
            "roll not bound to this selection")
    # This particular board has no modifiers. Core reports the uncapped trace
    # separately from the source-limited value and the movement budget.
    raw = dict(roll_id=dice["roll_id"], roll_type="charge_roll", component_values=faces, value=total, result_override=None)
    modified = dict(unmodified=raw, intrinsic_offset=0, modifiers=[], applied_modifier_ids=[],
                    unbounded_value=total, modified_value=total, final_value=total)
    value = min(total, 6)
    budget = dict(modified_roll=modified, distance_modifiers=[], roll_limit=source["roll_limit"],
                  maximum_distance_inches=float(value))
    candidate, = payload["eligibility_context"]["target_candidates"]
    available = resolved["charge_move_available"]
    require(available is (value >= 4) and candidate["target_unit_instance_id"] == ENEMY,
            "unexpected outcome at the prepared distance")
    gaps = {ENEMY: candidate["closest_distance_inches"]} if available else {}
    status = "move_pending" if available else "no_move_possible"
    roll = dict(request=request, roll_state=state, value=value, modified_roll=modified, movement_budget=budget,
                reachable_target_distances_inches=gaps, move_available=available, status=status)
    expected = dict(phase="charge", unit_instance_id=HERO, maximum_distance_inches=float(value), charge_roll_modifiers=[],
                    reachable_target_unit_instance_ids=list(gaps), reachable_target_distances_inches=gaps,
                    charge_move_available=available, roll_result=roll, phase_body_status=status)
    require(digest(resolved) == digest(outcome) == digest(expected), "wrong Charge result, cap or reachable targets")
    return roll


def check_targets(frame, events, continuation, roll):
    asked, continued = (e["payload"] for e in events[-2:])
    action = asked["payload"]["action_id"]
    context = dict(game_id=frame.view["game_id"], phase="charge", battle_round=1, unit_instance_id=HERO,
                   source_rule_id="gw-11e-core-charge:modified-charge-targets-faq", action_id=action, charge_roll=roll,
                   movement_budget=roll["movement_budget"],
                   reachable_target_distances_inches=roll["reachable_target_distances_inches"])
    options = [dict(option_id="charge-targets:0000", label=ENEMY, payload=dict(context=context, target_ids=[ENEMY])),
               dict(option_id=pair.DECLINE, label="Do not make a Charge move", payload=dict(context=context, target_ids=None))]
    key = frame.row["request"]
    expected = dict(request_id=key, actor_id=A, decision_type=pair.TARGETS, payload=context, options=options)
    # The action and its nested roll request use different identity families.
    require(action.strip() and digest(asked) == frame.row["decision"] == digest(expected)
            and digest(continued) == digest(dict(continuation, next_request_id=key)), "wrong target offer or reaction")
    ui = frame.request["interaction"]
    limits, variants = ui["constraints"], ui["submission_variants"]
    require(ui["schema_version"] == "interaction-descriptor-v2-variants" and ui["submission_kind"] == "finite"
            and ui["proposal_kind"] is None and ui["selected_entity_ids"] == [HERO]
            and len(variants) == 1 and variants[0]["variant_id"] == "finite_option"
            and ui["interaction_kind"] == variants[0]["interaction_kind"] == "finite_option_list"
            and ui["required_inputs"] == variants[0]["required_inputs"] == ["selected_option"]
            and limits["proposal_schema_ref"] is variants[0]["proposal_schema_ref"] is None
            and limits["submission_schema_ref"] == "finite-submission.schema.json"
            and limits["candidate_option_ids"] == [o["option_id"] for o in options] and limits["entity_kinds"] == []
            and all(type(limits[k]) is int and limits[k] == 1 for k in ("minimum_selections", "maximum_selections")),
            "wrong target interaction")


def check_miss(frame, events, continuation, roll, source):
    resolved, resumed, completed = (e["payload"] for e in events[6:9])
    distance = dict(roll_result=roll, **{k: roll["request"][k] for k in pair.ORIGIN})
    phase = dict(battle_round=1, active_player_id=A, phase_complete=False, interruption=source,
                 selected_unit_ids=[HERO], active_selection=None, target_selection=None,
                 distance_states=[distance], declared_target_unit_instance_ids_by_unit={})
    require(digest(resolved) == digest(resumed) == digest(continuation)
            and digest(completed) == digest(dict(source=source, resolved_charge_phase=phase)),
            "wrong restoration after missed Charge")
    turn = dict(game_id=frame.view["game_id"], battle_round=1, active_player_id=B)
    offer = hi.single.check_charge_end(events[9:], turn, frame, pair.PAIR)
    hi.check_blessings(events[-3]["payload"], events[-2]["payload"])
    hi.check_award(events[9:], frame)
    return offer


def history(events, before, payment, frame):
    split = len(paid.EVENTS)
    setup, tail = events[:split], events[split:]
    reached = frame.request["decision_type"] == pair.TARGETS
    ending = REACHED if reached else MISSED + hi.single.charge_end_events(frame.viewer)
    require([e["event_type"] for e in events] == paid.EVENTS + ROLL + ending and digest(setup) == payment,
            "changed payment or unexpected decision, roll or continuation")
    fight.history(events, before, frame.row)
    record, accepted, spend, use, started, offered, _, _ = (e["payload"] for e in setup)
    game = frame.view["game_id"]
    reaction, catalog = paid.check_use(record, accepted, use, game)
    previous = paid.check_interruption(started, use, game)
    source = started["source"]
    roll = check_roll(tail, offered, source, frame.row["request"])
    require(roll["move_available"] is reached, "Charge result disagrees with the next decision")
    continuation = dict(parent_phase="charge", parent_step=hi.STEP, reaction_window=reaction,
                        decision_record=tail[0]["payload"])
    prior, offer = copy(frame), None
    if reached:
        check_targets(frame, tail, continuation, roll)
    else:
        offer = check_miss(frame, tail, continuation, roll, source)
        # Remove only the verified Outmaneuver award in a copy before comparing
        # the paid setup against the original viewer's board and point ledgers.
        vp = frame.view["public_victory_point_ledgers"]
        require(len(vp) == 2 and all(type(row["victory_points"]) is int for row in vp), "invalid VP ledgers")
        prior.view = dict(frame.view, public_victory_point_ledgers=[
            dict(row, victory_points=0, transactions=[]) if row["player_id"] == B else row for row in vp])
    paid.check_payment(prior, before, catalog, spend, use)
    return dict(previous=previous, faces=roll["roll_state"]["current_values"], value=roll["value"],
                targets=roll["reachable_target_distances_inches"], blessings=offer)


def verify(saved):
    paid.check_receipt({k: v for k, v in saved.items() if k != "payments"})
    payments = saved.get("payments")
    require(type(payments) is dict and set(payments) == set(PLAYERS)
            and all(type(value) is str and re.fullmatch(ow.SHA, value) for value in payments.values()),
            "wrong payment receipt")
    summaries = {}
    for viewer in PLAYERS:
        before = saved["baseline"][viewer]
        session = saved["session_id"]
        frame, events = pending(session, viewer, before, pair.TARGETS, hi.single.NEXT)
        summaries[viewer] = history(events, before, payments[viewer], frame)
    require(digest(summaries[A]) == digest(summaries[B]), "public Charge results disagree")
    summary = summaries[A]
    left, right = summary["faces"]
    result = ("B still owns Charge. Both have 0 VP. A's choice to target B's Khorne Lord of Skulls or decline is unanswered."
              if summary["targets"] else
              "No move possible. B scored 4 VP and A has 0 VP. A's round-two Blessings are unanswered.")
    print(f"PASS - both histories confirm one use of Into the Fray for 2 CP and one selection of Khârn. "
          f"Core rolled {left} + {right} for a Charge budget of {summary['value']} inches. "
          f"All three models are unchanged. A has 0 CP and B has 2 CP. {result}")


def main():
    if hi.single.run_cli(__doc__, PREFIX, prepare, verify):
        print("As A, choose Khârn the Betrayer once. Leave the next choice unanswered.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 interrupted Charge 49.4 failed - {type(error).__name__}") from None
