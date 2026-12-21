"""Decline a Charge Move with two committed targets on disposable Core 49.4.0.

--prepare commits both issued targets and stops at B's optional Charge Move.
Only Unreal may decline it. --verify reads each player's public history and
leaves A's Heroic Intervention choice unanswered. Never retry a command.
"""

import http.client
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

here = Path(__file__).resolve().parent
move = SimpleNamespace(**runpy.run_path(str(here / "prepare_p4_charge_pair494.py")))
single = SimpleNamespace(**runpy.run_path(str(here / "prepare_p4_ch494.py")))
pair, core, co, ow, digest = move.pair, move.core, move.co, move.ow, move.digest
A, B = PLAYERS = pair.PLAYERS
PREFIX = "p4pairdecline494-"
ENV = "WH_P4PAIRDECLINE494_DISPOSABLE_SESSION"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 Charge pair decline failed - {reason}")


def prepare():
    # The existing route verifies both target-selection histories, including
    # the empty required-target list, before returning the Charge Move receipt.
    return move.prepare()


def after(session, viewer, before):
    frame = co.pending(co.read(session, viewer))
    view, req = frame.view, frame.request
    require(frame.revision > before["revision"] and view["stage"] == "battle" and view["current_setup_step"] is None
            and type(view["battle_round"]) is int and view["battle_round"] == 1
            and view["current_battle_phase"] == "charge" and view["active_player_id"] == B and req["actor_id"] == A
            and req["decision_type"] == "submit_stratagem_target_proposal" and req["is_parameterized"] is True
            and view["nested_interaction_requests"] == [] and view["public_stratagem_use_records"] == [],
            "wrong round, actor, next choice or spend")
    pair.capture_board(frame)
    require(all(before[k] == frame.row[k] for k in pair.SHARED), "changed models, wounds, objectives, CP or VP")
    return frame


def history(events, before, frame):
    require([event["event_type"] for event in events] == [
        "decision_recorded", "charge_move_declined", "reaction_window_opened", "decision_requested"],
        "expected a decline and an unanswered reaction")
    single.check_decline(events, before, frame)
    record = events[0]["payload"]
    proposal = record["request"]["payload"]["proposal_request"]
    context = proposal["context"]
    require(proposal["game_id"] == frame.view["game_id"] and proposal["actor_id"] == B
            and co.fight.distinct([before["request"], record["result"]["result_id"], frame.row["request"]])
            and proposal["unit_instance_id"] == context["target_selection"]["unit_instance_id"] == pair.CHARGER
            and proposal["proposal_kind"] == proposal["movement_phase_action"] == "charge_move"
            and context["movement_mode"] == "charge"
            and context["reachable_target_unit_instance_ids"] == context["target_selection"]["target_ids"] == pair.PAIR
            and digest(pair.public_summary(context, frame.points)) == before["summary"],
            "wrong recorded Charge Move, target pair or public roll")
    return check_reaction(events[2]["payload"], events[3]["payload"], frame)


def check_reaction(opened, issued, frame):
    # A has a nearby character. Core pauses Charge before any Fight step.
    request = frame.request
    payload, ui = request["payload"], request["interaction"]
    proposal = payload["proposal_request"]
    record = proposal["catalog_record"]
    rule, ctx = record["definition"], proposal["context"]
    trigger = ctx["trigger_payload"]
    window, parent = payload["reaction_window"], payload["parent"]
    timing = window["timing_window"]
    step = "charge_phase_end_reactions"
    key = request["request_id"]
    require(digest(issued) == frame.row["decision"] and proposal["request_id"] == opened["request_id"] == key
            and opened["parent_phase"] == parent["phase"] == "charge"
            and opened["parent_step"] == parent["step"] == step and digest(opened["reaction_window"]) == digest(window)
            and payload["interrupts_parent"] is True and payload["declinable"] is True
            and digest(payload["handler_payload"]) == digest(dict(declinable=True, proposal_request=proposal))
            and proposal["actor_id"] == A and proposal["decision_type"] == request["decision_type"]
            and proposal["proposal_kind"] == "stratagem_target_binding"
            and proposal["target_binding"] is None and proposal["effect_selection"] is None
            and record["disabled"] is False and rule["handler_id"] == "core:heroic-intervention"
            and type(rule["command_point_cost"]) is int and rule["command_point_cost"] == 1
            and ui["interaction_kind"] == "entity_selection" and ui["submission_kind"] == "parameterized"
            and [o["option_id"] for o in request["options"]] == [ow.SUBMIT], "wrong Heroic Intervention request")
    descriptor = timing["descriptor"]
    require(window["eligible_player_ids"] == [A] and window["blocks_parent"] is True
            and ctx["game_id"] == timing["game_id"] == frame.view["game_id"]
            and type(ctx["battle_round"]) is type(timing["battle_round"]) is int
            and ctx["battle_round"] == timing["battle_round"] == 1
            and ctx["phase"] == timing["phase"] == descriptor["phase"] == "charge" and descriptor["source_step"] == step
            and ctx["trigger_kind"] == descriptor["trigger_kind"] == "end_phase"
            and ctx["player_id"] == trigger["reacting_player_id"] == A
            and ctx["active_player_id"] == timing["active_player_id"] == trigger["active_player_id"] == B
            and trigger["trigger_window"] == "end_opponent_charge_phase" and timing["window_id"].strip()
            and ctx["timing_window_id"] == trigger["timing_window_id"] == timing["window_id"],
            "wrong end-of-Charge reaction window")
    # Catalog record IDs, like request and window IDs, are viewer aliases.
    require(record["record_id"].strip(), "missing public catalog record identity")
    return digest({k: v for k, v in record.items() if k != "record_id"})


def verify(saved):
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
    require(baseline[A]["summary"] == baseline[B]["summary"], "inconsistent public receipt")
    offers = {}
    for viewer in PLAYERS:
        before = baseline[viewer]
        frame = after(session, viewer, before)
        events = ow.multi.viewer_events(session, viewer, before, frame.row, frame.view)
        offers[viewer] = history(events, before, frame)
    require(offers[A] == offers[B], "public Heroic Intervention offers disagree")


def main():
    if single.run_cli(__doc__, PREFIX, prepare, verify):
        print("As B, decline the Charge Move against both targets once. Leave A's Heroic Intervention unanswered.")
    else:
        print("PASS - both histories confirm one decline, unchanged models, wounds, CP and VP, "
              "no Fights First grant on the decline and A's unanswered Heroic Intervention choice.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Charge pair decline failed - {type(error).__name__}") from None
