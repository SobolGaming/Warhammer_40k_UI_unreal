"""Paid Heroic Intervention on a disposable Core 49.4.0 host at 127.0.0.1:19159.

--prepare stops after B declines the two-target Charge Move. Only Unreal
submits A's Into the Fray proposal. --verify reads both player histories
through the unanswered charging-unit choice. Never retry a mutation.
"""

import http.client
import importlib.util
import math
import os
import re
from copy import copy
from pathlib import Path

spec = importlib.util.spec_from_file_location("heroic494", Path(__file__).with_name("prepare_p5_heroic494.py"))
hi = importlib.util.module_from_spec(spec)
spec.loader.exec_module(hi)
pair, co, ow, fight, digest = hi.pair, hi.co, hi.ow, hi.fight, hi.digest
A, B = PLAYERS = hi.PLAYERS
HERO, CHARGER = pair.HERO, pair.CHARGER
PREFIX = "p5heroicpaid494-"
ENV = "WH_P5HEROICPAID494_DISPOSABLE_SESSION"
MODE = "into_the_fray"
EVENTS = ["decision_recorded", "stratagem_target_proposal_accepted", "command_points_spent", "stratagem_used",
          "interrupted_charge_started", "decision_requested", "charging_unit_selection_requested",
          "reaction_window_continued"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 paid Heroic Intervention 49.4 failed - {reason}")


def check_modes(issued):
    rule = issued["payload"]["proposal_request"]["catalog_record"]["definition"]
    modes = [dict(mode="leap_to_defend", additional_command_point_cost=0),
             dict(mode=MODE, additional_command_point_cost=1)]
    require(digest(rule.get("effect_payload")) == digest(dict(modes=modes)), "wrong Heroic Intervention mode or cost")
    return rule


def prepare():
    saved = hi.prepare()
    # The free setup checks the entire reaction but only needs the base cost.
    # Recheck both current offers before directing the tester to spend another CP.
    for viewer in PLAYERS:
        before = saved["baseline"][viewer]
        frame = co.pending(co.read(saved["session_id"], viewer))
        require(frame.revision == before["revision"] and digest(frame.issued) == before["decision"],
                "reaction changed during preparation")
        hi.check_descriptor(frame.request["interaction"])
        check_modes(frame.issued)
    return saved


def check_receipt(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(pair.SESSION, session)
            and os.environ.get(ENV, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong receipt or session")
    hashes = ("decision", "summary", *pair.SHARED)
    for viewer in PLAYERS:
        row = baseline[viewer]
        require(set(row) == {"viewer", "revision", "cursor", "request", *hashes}
                and row["viewer"] == viewer and type(row["revision"]) is int and row["revision"] > 0
                and row["cursor"].strip() and len(row["cursor"]) <= 2048 and row["request"].strip()
                and all(re.fullmatch(ow.SHA, row[k]) for k in hashes), "invalid viewer receipt")
    require(baseline[A]["summary"] == baseline[B]["summary"], "public summaries disagree")


def check_use(record, accepted, use, game):
    issued, result = record["request"], record["result"]
    reaction = hi.check_offer(issued, game)
    rule = check_modes(issued)
    offered = issued["payload"]["proposal_request"]
    catalog, context = offered["catalog_record"], offered["context"]
    binding = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=HERO)
    selection = dict(mode=MODE)
    proposal = dict(proposal_kind=ow.KIND, context=context, catalog_record=catalog,
                    target_binding=binding, effect_selection=selection)
    fight.choose(record, A, ow.SUBMIT, dict(proposal=proposal))
    ids = dict(request_id=issued["request_id"], result_id=result["result_id"])
    require(digest(accepted) == digest(dict(ids, proposal=proposal))
            and fight.distinct([use["use_id"], use["command_point_transaction_id"]]), "wrong accepted proposal")
    expected = dict(ids, use_id=use["use_id"], player_id=A, active_player_id=B, battle_round=1, phase="charge",
                    timing_window_id=context["timing_window_id"], selected_option_id=ow.SUBMIT,
                    stratagem_id=rule["stratagem_id"], source_id=rule["source_id"], handler_id=hi.HANDLER,
                    target_binding=binding, targeted_unit_instance_ids=[HERO], affected_unit_instance_ids=[HERO],
                    command_point_transaction_id=use["command_point_transaction_id"], command_point_cost=2,
                    command_point_modifier_ids=[], command_point_modifier_source_ids=[], effects_resolved=True,
                    effect_selection=selection, effect_payload=rule["effect_payload"], unresolved_reason=None)
    require(digest(use) == digest(expected), "wrong Heroic Intervention use or target")
    return reaction, digest({k: v for k, v in catalog.items() if k != "record_id"})


def check_payment(frame, before, catalog, spend, use):
    tx = dict(transaction_id=use["command_point_transaction_id"], player_id=A, amount=-2, battle_round=1,
              cap_exempt=False, source_id=use["use_id"], source_kind="stratagem_spend")
    expected = dict(player_id=A, battle_round=1, applied_amount=2, requested_amount=2, status="applied",
                    transaction=tx, insufficient_reason=None, source_kind=tx["source_kind"], source_id=tx["source_id"])
    require(digest(spend) == digest(expected) and digest(frame.view["public_stratagem_use_records"]) == digest([use]),
            "wrong 2 CP debit or public use record")
    ledgers = co.roll.ledger_map(frame.view)
    transactions = ledgers[A]["transactions"]
    require(ledgers[A]["command_points"] == 0 and ledgers[B]["command_points"] == 2
            and transactions and digest(transactions[-1]) == digest(tx)
            and all(t.get("transaction_id") != tx["transaction_id"] for t in transactions[:-1]),
            "missing, repeated or incorrect debit")
    # Undo only this transaction in a copy, then compare every original board and
    # ledger digest against this viewer's receipt. No cross-viewer alias comparison.
    earlier = dict(ledgers[A], command_points=2, transactions=transactions[:-1])
    prior = copy(frame)
    prior.view = dict(frame.view, public_command_point_ledgers=[earlier, ledgers[B]])
    pair.capture_board(prior)
    require(all(prior.row[k] == before[k] for k in pair.SHARED)
            and digest([catalog, prior.points]) == before["summary"], "changed board, ledgers or original offer")


def check_interruption(started, use, game):
    source = started["source"]
    parent = source["suspended_phase"]
    states = parent["distance_states"]
    require(len(states) == 1, "wrong number of suspended Charges")
    # The suspended state carries B's previous roll. A has not rolled.
    roll = states[0]["roll_result"]
    request, budget, modified = roll["request"], roll["movement_budget"], roll["modified_roll"]
    total = pair.roll_state(roll["roll_state"])
    gaps = roll["reachable_target_distances_inches"]
    pair.distances(gaps)
    distance = dict(roll_result=roll, **{k: request[k] for k in pair.ORIGIN})
    suspended = dict(battle_round=1, active_player_id=B, phase_complete=True, interruption=None,
                     selected_unit_ids=[CHARGER], active_selection=None, target_selection=None,
                     distance_states=[distance], declared_target_unit_instance_ids_by_unit={CHARGER: []})
    expected = dict(source_id=use["source_id"], source_request_id=use["request_id"], source_result_id=use["result_id"],
                    unit_instance_id=HERO, allowed_target_ids=None, target_range_inches=6.0,
                    roll_limit=dict(source_id=use["source_id"], maximum=6), suspended_phase=suspended)
    require(digest(started) == digest(dict(player_id=A, source=expected))
            and request["game_id"] == game and request["player_id"] == B and request["unit_instance_id"] == CHARGER
            and type(request["battle_round"]) is int and request["battle_round"] == 1
            and request["take_to_the_skies"] is False and request["roll_modifiers"] == []
            and digest(request["spec"]) == digest(roll["roll_state"]["original_result"]["spec"])
            and fight.distinct([request["request_id"], *(request[k] for k in pair.ORIGIN),
                                use["request_id"], use["result_id"]])
            and roll["status"] == "move_pending" and roll["move_available"] is True
            and total >= 4 and all(type(v) is int and v == total for v in (roll["value"], modified["final_value"]))
            and modified["modifiers"] == budget["distance_modifiers"] == [] and budget["roll_limit"] is None
            and digest(modified) == digest(budget["modified_roll"]) and budget["maximum_distance_inches"] == total,
            "wrong source, limit or suspended Charge")
    return [roll["roll_state"]["current_values"], gaps]


def check_choice(frame, asked, notice):
    # B owns the turn. The interrupted Charge has A's own active-player scope.
    scope = dict(game_id=frame.view["game_id"], phase="charge", battle_round=1, active_player_id=A)
    key = frame.request["request_id"]
    require(digest(asked) == digest(frame.issued) and digest(asked["payload"]) == digest(scope)
            and digest(notice) == digest(dict(scope, request_id=key, legal_unit_count=1))
            and len(asked["options"]) == 1, "wrong charging-unit request or notice")
    option = asked["options"][0]
    candidates = option["payload"]["eligibility_context"]["target_candidates"]
    require(len(candidates) == 1, "wrong enemy count")
    gap = candidates[0]["closest_distance_inches"]
    candidate = dict(target_unit_instance_id=CHARGER, closest_distance_inches=gap, is_legal=True, violation_code=None)
    eligible = dict(player_id=A, battle_round=1, unit_instance_id=HERO, ineligible_reason=None, target_candidates=[candidate])
    payload = dict(scope, submission_kind=pair.CHOOSE, unit_instance_id=HERO, eligibility_context=eligible,
                   take_to_the_skies=False, flying_model_instance_ids=[], flight_penalty_inches=0.0)
    require(type(gap) in (int, float) and math.isclose(gap, pair.GAPS[HERO], abs_tol=0.01)
            and option["option_id"] == HERO and option["label"] == "Khârn The Betrayer"
            and digest(option["payload"]) == digest(payload), "wrong charging unit or target")
    ui = frame.request["interaction"]
    limits, variants = ui["constraints"], ui["submission_variants"]
    require(ui["schema_version"] == "interaction-descriptor-v2-variants" and ui["submission_kind"] == "finite"
            and ui["proposal_kind"] is None and ui["selected_entity_ids"] == []
            and len(variants) == 1 and variants[0]["variant_id"] == "finite_option"
            and ui["interaction_kind"] == variants[0]["interaction_kind"] == "entity_selection"
            and ui["required_inputs"] == variants[0]["required_inputs"] == ["selected_entities"]
            and limits["proposal_schema_ref"] is variants[0]["proposal_schema_ref"] is None
            and limits["submission_schema_ref"] == "finite-submission.schema.json"
            and limits["candidate_option_ids"] == [HERO] and limits["entity_kinds"] == ["unit"]
            and all(type(limits[k]) is int and limits[k] == 1 for k in ("minimum_selections", "maximum_selections")),
            "wrong charging-unit interaction")


def history(events, before, frame):
    require([e["event_type"] for e in events] == EVENTS, "expected exactly one use and an unanswered Charge")
    key = frame.request["request_id"]
    fight.history(events, before, dict(revision=frame.revision, request=key))
    record, accepted, spend, use, started, asked, notice, continued = (e["payload"] for e in events)
    game = frame.view["game_id"]
    reaction, catalog = check_use(record, accepted, use, game)
    check_payment(frame, before, catalog, spend, use)
    previous = check_interruption(started, use, game)
    check_choice(frame, asked, notice)
    expected = dict(parent_phase="charge", parent_step=hi.STEP, reaction_window=reaction,
                    decision_record=record, next_request_id=key)
    require(fight.distinct([before["request"], use["result_id"], key]) and digest(continued) == digest(expected),
            "wrong Charge continuation")
    return digest([previous, asked["options"]])


def verify(saved):
    check_receipt(saved)
    session, summaries = saved["session_id"], {}
    for viewer in PLAYERS:
        before = saved["baseline"][viewer]
        frame = co.pending(co.read(session, viewer))
        view, req = frame.view, frame.request
        require(frame.revision > before["revision"] and view["stage"] == "battle" and view["current_setup_step"] is None
                and type(view["battle_round"]) is int and view["battle_round"] == 1
                and view["current_battle_phase"] == "charge" and view["active_player_id"] == B
                and req["actor_id"] == A and req["decision_type"] == pair.CHOOSE and req["is_parameterized"] is False
                and view["pending_proposal"] is None and view["nested_interaction_requests"] == [],
                "stale request, wrong turn or wrong pending choice")
        events = ow.multi.viewer_events(session, viewer, before, dict(revision=frame.revision), view)
        summaries[viewer] = history(events, before, frame)
    require(summaries[A] == summaries[B], "public Charge details disagree")


def main():
    if hi.single.run_cli(__doc__, PREFIX, prepare, verify):
        print("As A, use Heroic Intervention once on Khârn the Betrayer with Into the Fray for 2 CP. "
              "Leave A's charging-unit choice unanswered.")
    else:
        print("PASS - both histories confirm one Into the Fray use on Khârn, A at 0 CP, B at 2 CP, "
              "unchanged models and VP and A's unanswered charging-unit choice before rolling.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 paid Heroic Intervention 49.4 failed - {type(error).__name__}") from None
