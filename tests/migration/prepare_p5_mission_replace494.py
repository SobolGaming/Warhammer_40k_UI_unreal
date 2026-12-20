"""Keep A's two Tactical missions on disposable Core 49.4.0 at 127.0.0.1:19159.

--prepare resolves the random draw and declines New Orders. Decline the
separate end-of-Command replacement once in Unreal. Leave Movement unanswered.
--verify reads only player projections and events. Never retry a mutation.
Keep .local/p5replace494-<32 lowercase hex>.json private.
"""

import http.client
import json
import os
import re
import runpy
import sys
from pathlib import Path
from types import SimpleNamespace

orders = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_new_orders494.py"))))
ow, core, digest = orders.ow, orders.core, orders.digest
A, B = PLAYERS = orders.PLAYERS
PREFIX = "p5replace494-"
VARIABLE = "WH_P5REPLACE494_DISPOSABLE_SESSION"
NEXT = "select_movement_unit"
MOVE_SOURCE = "gw-11e-core-rules:movement-phase:move-units-step"
CONTROL_SOURCE = "gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first"
SCORING = "primary_scoring_commit_checkpoint_recorded"
COMMAND_END = ["decision_recorded", "tactical_secondary_replacement_declined",
               "end_boundary_objective_control_determined", "timing_window_opened", "timing_window_resolved"]
MOVEMENT = ["battle_phase_completed", "timing_window_opened", "timing_window_resolved",
            "movement_phase_entered", "decision_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 mission replacement failed - {reason}")


def prepare():
    saved = orders.prepare()
    session, before = saved["session_id"], saved["baseline"]
    pending = before[A]
    require(saved["version"] == ow.VERSION and saved["build"] == ow.BUILD and re.fullmatch(ow.SESSION, session)
            and pending["viewer"] == A, "wrong New Orders session")
    ow.command(session, A, pending["revision"], dict(submission_kind="finite_option", option_id=orders.DECLINE),
               pending["request"], prefix=PREFIX)
    baseline, hands = {}, {}
    for viewer in PLAYERS:
        old = before[viewer]
        row, view, hands[viewer] = orders.checkpoint(session, viewer, True)
        # Preserve only the shuffle proven from B's original public draw.
        # Its projected result alias can move again after either decline.
        if "shuffle" in old:
            require(viewer == B and old["shuffle"] in orders.draw.TITLES, "invalid projected shuffle")
            row["shuffle"] = old["shuffle"]
        row["cards"] = orders.card_inventory(view, viewer, old.get("shuffle", ""))
        require(row["revision"] > old["revision"] and row["cards"] == old["cards"]
                and row["unchanged"] == old["unchanged"], "unexpected New Orders outcome")
        events = ow.multi.viewer_events(session, viewer, old, row, view)
        orders.check_history(events, old, view)
        # The next check starts at this viewer's replacement offer. Keep
        # enough identity to reject reuse of the preceding stratagem answer.
        previous = events[0]["payload"]
        baseline[viewer] = dict(row, previous_request=old["request"], previous_record=previous["record_id"],
                                previous_result=previous["result"]["result_id"])
    require(hands[A] == hands[B], "different public cards after New Orders")
    return dict(saved, baseline=baseline)


def movement(view):
    request = view["pending_decision"]
    options = orders.finite(view, A, "entity_selection")
    context = dict(orders.turn(view), phase="movement", source_rule_id=MOVE_SOURCE)
    require(view["current_battle_phase"] == "movement" and request["decision_type"] == NEXT
            and digest(request["payload"]) == digest(context), "wrong Movement context")
    deep, vehicle = ow.p4.normal.RESERVES
    expected = {ow.p4.setup.UNITS[A]: (5, None), deep: (3, "deep_strike"), vehicle: (1, "strategic_reserves")}
    require(set(options) == set(expected), "wrong Movement units")
    models = view["battlefield_view"]["authoritative"]["models_by_id"]
    for unit, (count, reserve) in expected.items():
        ids = sorted(key for key, model in models.items() if model["unit_instance_id"] == unit)
        # Core uses the same selection location for both reserve types.
        payload = dict(unit_instance_id=unit, component_unit_instance_ids=[unit], model_instance_ids=ids,
                       unit_location="strategic_reserves" if reserve else "battlefield")
        require(len(ids) == count and all(models[k]["owner_player_id"] == A and models[k]["model_instance_id"] == k
                and models[k]["state"] == ("reserves" if reserve else "placed")
                and models[k]["state_context"]["reserve_kind"] == reserve for k in ids)
                and digest(options[unit]["payload"]) == digest(payload), "wrong Movement model binding")


def unchanged(view, old):
    viewer = old["viewer"]
    fixed, active = orders.draw.public_cards(view, viewer)
    models = view["battlefield_view"]["authoritative"]["models_by_id"]
    cp, vp = view["public_command_point_ledgers"], view["public_victory_point_ledgers"]
    require(view["viewer_player_id"] == viewer and len(active) == 2 and view["public_stratagem_use_records"] == []
            and orders.card_inventory(view, viewer, old.get("shuffle", "")) == old["cards"]
            and digest([models, cp, vp, fixed]) == old["unchanged"], "changed cards, board or points")
    for key, model in models.items():
        if model["state"] == "placed":
            shown = view["model_display_by_id"][key]
            require(shown["model_instance_id"] == key and shown["visible_status"] == "visible"
                    and shown["unit_instance_id"] == model["unit_instance_id"]
                    and all(type(shown[k]) is int and shown[k] == 2 for k in ("starting_wounds", "wounds_remaining")),
                    "changed Scout identity or wounds")
    return sorted(active)


def check_window(opened, closed, turn, phase, trigger, order):
    window = opened["timing_window"]
    key, descriptor = window["window_id"], window["descriptor"]["descriptor_id"]
    details = dict(descriptor_id=descriptor, phase=phase, trigger_kind=trigger,
                   source_rule_id="core-rules-lifecycle-timing", source_step=phase, metadata=None)
    expected = dict(turn, phase=phase, window_id=key, descriptor=details, trigger_event_id=None)
    require(key.strip() and descriptor.strip()
            and digest(opened) == digest(closed) == digest(dict(timing_window=expected, resolution_order=order)),
            "wrong phase timing window")
    return key


def check_scoring(event, record, turn, cards):
    # Core emits the scoring checkpoint only for A. Its public form omits
    # internal secondary state and retains the current mission IDs.
    checkpoint = event["checkpoint"]
    require(event["scoring_boundary_kind"] == "ordinary" and event["scoring_player_id"] == A
            and event["objective_control_record_id"] == record
            and checkpoint["schema_version"] == "primary-mission-boundary-checkpoint-v1"
            and checkpoint["boundary_kind"] == "primary_scoring_commit" and checkpoint["player_id"] == A
            and digest({key: checkpoint[key] for key in turn}) == digest(turn)
            and sorted(checkpoint["active_secondary_mission_ids"]) == cards
            and "active_secondary_mission_card_jsons" not in checkpoint, "wrong primary scoring checkpoint")


def check_history(events, old, view, cards):
    expected = COMMAND_END + ([SCORING] if old["viewer"] == A else []) + MOVEMENT
    require([e["event_type"] for e in events] == expected and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() for e in events), "expected one free decline and Movement")
    record, declined, control, opening, closing = (e["payload"] for e in events[:5])
    transition, start, ready, entered, asked = (e["payload"] for e in events[-5:])
    issued, result = record["request"], record["result"]
    turn = orders.turn(view)
    decline = dict(turn, player_id=A, timing="end_of_command_phase", source_id=orders.SOURCE)
    common = dict(turn, player_id=A, timing="end_of_command_phase", replacement_source_id=orders.SOURCE,
                  replacement_cost_cp=1, replacement_discard_count=1, replacement_draw_count=1)
    answer = dict(actor_id=A, decision_type=orders.REPLACE, request_id=old["request"], result_id=result["result_id"],
                  selected_option_id=orders.KEEP, payload=common)
    require(record["record_id"].strip() and record["record_id"] != old["previous_record"]
            and result["result_id"].strip() and result["result_id"] != old["previous_result"]
            and issued["decision_type"] == orders.REPLACE and issued["request_id"] == old["request"]
            and issued["actor_id"] == A and digest(issued) == old["decision"]
            and digest(record) == digest(dict(request=issued, result=answer, record_id=record["record_id"]))
            and digest(declined) == digest(decline), "wrong replacement decline")
    require(isinstance(control["record_ids"], list) and len(control["record_ids"]) == 1
            and control["record_ids"][0].strip() and digest(control) == digest(dict(
                game_id=view["game_id"], battle_round=1, phase="command", source_rule_id=CONTROL_SOURCE,
                record_ids=control["record_ids"])), "wrong objective control boundary")
    if old["viewer"] == A:
        check_scoring(events[5]["payload"], control["record_ids"][0], turn, cards)
    scope = dict(game_id=view["game_id"], battle_round=1, active_player_id=A)
    end_key = check_window(opening, closing, scope, "command", "end_phase", ["non_mission_rules", "mission_rules"])
    start_key = check_window(start, ready, scope, "movement", "start_phase", [])
    phase = dict(scope, completed_phase="command", next_phase="movement", phase_body_status="command_phase_complete")
    require(end_key != start_key and digest(transition) == digest(phase) and digest(entered) == digest(dict(scope, phase="movement"))
            and asked["request_id"] not in (old["request"], old["previous_request"])
            and digest(asked) == digest(ow.decision(view["pending_decision"])), "wrong phase transition or next request")


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(ow.SESSION, session)
            and os.environ.get(VARIABLE, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong session or receipt")
    ids = ("cursor", "request", "previous_request", "previous_record", "previous_result")
    hashes = ("decision", "unchanged", "cards")
    for viewer in PLAYERS:
        old = baseline[viewer]
        extra = {"shuffle"} if viewer == B and old.get("shuffle") in orders.draw.TITLES else set()
        require(set(old) == {"viewer", "revision", *ids, *hashes} | extra and old["viewer"] == viewer
                and type(old["revision"]) is int and old["revision"] > 0 and old["request"] != old["previous_request"]
                and all(old[k].strip() and len(old[k]) <= 2048 for k in ids)
                and all(re.fullmatch(ow.SHA, old[k]) for k in hashes), "invalid viewer receipt")
    hands = {}
    for viewer in PLAYERS:
        old = baseline[viewer]
        row, view = ow.snapshot(session, viewer)
        require(row["revision"] > old["revision"], "stale Movement projection")
        hands[viewer] = unchanged(view, old)
        movement(view)
        check_history(ow.multi.viewer_events(session, viewer, old, row, view), old, view, hands[viewer])
    require(hands[A] == hands[B], "different public cards")


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    require(len(args) == 2 and args[0] in ("--prepare", "--verify"), "expected a mode and a path")
    preparing = args[0] == "--prepare"
    path = Path(args[1])
    require(path.is_absolute() and re.fullmatch(PREFIX + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected private receipt")
    actors = (core.ADMIN, *PLAYERS) if preparing else PLAYERS
    tokens = [os.environ.get(core.TOKENS[p], "") for p in actors]
    require(len(set(tokens)) == len(actors) and all(re.fullmatch(r"[!-~]{1,256}", t) for t in tokens), "invalid credentials")
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Decline Tactical replacement once as A. Leave Movement unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both histories confirm one free Tactical replacement decline, unchanged models, cards, 1 CP and 0 VP each, and A's pending Movement choice.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 mission replacement failed - {type(error).__name__}") from None
