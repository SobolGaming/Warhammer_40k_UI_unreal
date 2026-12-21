"""Prepare one ordinary vehicle Advance on dedicated Core 49.3.0 at 127.0.0.1:19159.

--prepare stops at A's settled path. Only the client submits it. --verify reads
both player histories through B's first Movement choice. Use a fresh game per
shape, keep receipts private and never retry a command.
"""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

helpers = Path(__file__).resolve().parent
oval = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_oval_move.py")))
miss = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p5_charge_miss.py")))
move = oval.move
A, B, digest = move.A, move.B, move.digest
ADVANCE, UNIT, ACTION = "advance", "select_movement_unit", "select_movement_action"
PREFIX = {"rectangle": "p4rectadv-", "oval": "p4ovaladv-"}
ROUTES = {"rectangle": move.RECTANGLE, "oval": oval.ROUTE}


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 vehicle Advance failed - {reason}")


def check_session(shape, session):
    require(re.fullmatch("session-" + PREFIX[shape] + r"[0-9a-f]{32}", session), "wrong vehicle session")


def configure(payload, shape):
    route = ROUTES[shape]
    if shape == "oval":
        oval.configure(payload)
    config = payload["config"]
    require(re.fullmatch(route.session_pattern, "session-" + config["game_id"]), "wrong vehicle fixture")
    config["game_id"] = PREFIX[shape] + config["game_id"].rsplit("-", 1)[1]


def die(state, unit):
    original = state["original_result"]
    face, key = original["total"], original["roll_id"]
    spec = dict(actor_id=unit, roll_type="advance_roll", expression=dict(quantity=1, sides=6, modifier=0),
                reason=original["spec"]["reason"], reroll_forbidden_rule_ids=[])
    expected = dict(roll_id=key, spec=spec, source="rng", values=[face], total=face)
    require(type(face) is int and 1 <= face <= 6 and key.strip() and spec["reason"].strip()
            and digest(state) == digest(dict(original_result=expected, current_total=face, current_values=[face],
                                             rerolls=[], result_override=None)), "wrong original Advance die")
    return key, face, spec


def check_roll(view, unit):
    request = view["pending_decision"]
    proposal = view["pending_proposal"]
    roll = proposal["context"]["advance_roll"]
    state = roll["roll_state"]
    key, face, spec = die(state, unit)
    source = dict(request_id=roll["request"]["request_id"], game_id=view["game_id"], battle_round=1, player_id=A,
                  unit_instance_id=unit, spec=spec, roll_modifiers=[], reroll_permission=None)
    raw = dict(roll_id=key, roll_type="advance_roll", component_values=[face], value=face, result_override=None)
    trace = dict(unmodified=raw, intrinsic_offset=0, modifiers=[], unbounded_value=face,
                 modified_value=face, final_value=face, applied_modifier_ids=[])
    require(source["request_id"].strip()
            and digest(roll) == digest(dict(request=source, roll_state=state, value=face, modified_roll=trace)),
            "wrong settled Advance roll")
    move.check_offer(view, request, unit, advance_roll=roll)
    return face


def snapshot(route, session, player, revision, view, kind):
    meta = route.fixture.metadata(session, player, revision, view)
    status, request = meta["lifecycle_status"], view["pending_decision"]
    roster = route.fixture.rect
    actor = B if kind == UNIT else A
    require(meta["session_state"] == "active" and meta["terminal_reason"] is None
            and status["status_kind"] == "waiting_for_decision" and status["stage"] == view["stage"] == "battle"
            and status["actor_id"] == request["actor_id"] == view["active_player_id"] == actor
            and status["decision_type"] == request["decision_type"] == kind
            and status["pending_request_id"] == request["request_id"] and request["request_id"].strip()
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is (kind == move.MOVE) and view["nested_interaction_requests"] == []
            and (view["pending_proposal"] is not None) is (kind == move.MOVE)
            and view["current_setup_step"] is None and view["current_battle_phase"] == "movement"
            and type(view["battle_round"]) is int and view["battle_round"] == 1, "wrong Movement snapshot")
    roster.POSES[A] = route.end if actor == B else route.start
    route.check_models(view)
    rows = view["battlefield_view"]["authoritative"]["models_by_id"].copy()
    model = roster.MODELS[A]
    rows[model] = {key: value for key, value in rows[model].items() if key != "pose"}
    ledgers = move.roll.ledger_map(view)
    require(all(item["command_points"] == (2 if actor == B else 1) for item in ledgers.values()), "wrong CP balance")
    return dict(revision=revision, cursor=meta["event_cursor"], request=request["request_id"],
                decision=digest(move.roll.decision_fields(request)), rows=digest(rows), ledgers=digest(ledgers))


def prepare(shape):
    route = ROUTES[shape]
    roster, core = route.fixture.rect, route.fixture.core
    unit = roster.UNITS[A]

    def create():
        session = roster.create(equipment=lambda payload: configure(payload, shape))
        check_session(shape, session)
        return session

    source = SimpleNamespace(**vars(roster))
    source.create = create
    session, revision, view = move.charge.start(source, route.start, route.end, stop_at_action=True)
    first = snapshot(route, session, A, revision, view, ACTION)
    request = view["pending_decision"]
    option = roster.flow.choose(request, (ADVANCE,))
    context = request["payload"]
    require(context["game_id"] == view["game_id"] and context["active_player_id"] == A
            and context["phase"] == "movement" and type(context["battle_round"]) is int and context["battle_round"] == 1
            and option["payload"] == dict(unit_instance_id=unit, movement_mode=ADVANCE, movement_phase_action=ADVANCE),
            "wrong Advance action")
    core.command(session, A, revision, dict(submission_kind="finite_option", option_id=option["option_id"]),
                 first["request"])
    revision, view = core.projection(session, A)
    require(view["pending_decision"]["decision_type"] == move.MOVE, "expected an immediate Advance path")
    row = snapshot(route, session, A, revision, view, move.MOVE)
    require(revision > first["revision"] and row["request"] != first["request"] and row["rows"] == first["rows"]
            and row["ledgers"] == first["ledgers"], "stale or changed Advance setup")
    require(view["pending_proposal"]["source_decision_request_id"] == first["request"], "wrong source action")
    face = check_roll(view, unit)
    other_revision, other = core.projection(session, B)
    second = snapshot(route, session, B, other_revision, other, move.MOVE)
    require(check_roll(other, unit) == face, "different public Advance values")
    return dict(session_id=session, baseline={A: row, B: second})


def check_events(route, events, original, view):
    kinds = [event["event_type"] for event in events]
    prefix = ["decision_recorded", "movement_activation_completed", "move_units_completed"]
    tracked = ("decision_", "movement_", "advance_", "stratagem_", "dice_", "command_reroll_", "command_points_")
    phases = ["shooting_phase_completed", "charge_phase_completed", "fight_phase_completed"]
    tail = ["movement_phase_entered", "decision_requested"]
    require(kinds[:3] == prefix and kinds[-2:] == tail
            and [k for k in kinds if k.startswith(tracked) or k in phases + ["move_units_completed", "command_step_started"]]
            == [*prefix, *phases, "command_points_gained", "command_points_gained", "command_step_started", *tail]
            and len({e["event_id"] for e in events}) == len(events) and all(e["event_id"].strip() for e in events),
            "unexpected Advance history")
    record, activation, done = (event["payload"] for event in events[:3])
    turn = dict(game_id=view["game_id"], battle_round=1, active_player_id=A)
    move.check_move(record, activation, original, turn, route, advance=True)
    roll = record["request"]["payload"]["proposal_request"]["context"]["advance_roll"]
    step = dict(turn, phase="movement", step="move_units", phase_body_status="move_units_complete",
                unarrived_reserve_count=0)
    require(digest(done) == digest(step) and digest(activation["advance_roll"]) == digest(roll)
            and activation["advance_eligibility_grants"] == activation["advance_move_grants"] == [],
            "wrong movement completion, roll or grants")
    for phase in ("shooting", "charge", "fight"):
        completed = events[kinds.index(phase + "_phase_completed")]["payload"]
        expected = dict(turn, phase=phase, phase_body_status=phase + "_phase_complete")
        if phase != "fight":
            expected["skipped_unit_ids"] = []
        require(digest({k: completed[k] for k in expected}) == digest(expected), "wrong phase completion")
    index = kinds.index("command_step_started")
    require(kinds[index - 2:index] == ["command_points_gained"] * 2, "misplaced CP gains")
    miss.check_gains([e["payload"] for e in events[index - 2:index]], events[index]["payload"],
                     view["game_id"], move.roll.ledger_map(view), original["ledgers"])
    movement = dict(turn, phase="movement", active_player_id=B)
    require(digest(events[-2]["payload"]) == digest(movement), "wrong Movement phase entry")
    request = view["pending_decision"]
    roster = route.fixture.rect
    unit = roster.UNITS[B]
    option = move.charge.recorded_option(request, unit)
    context = request["payload"]
    require(digest(events[-1]["payload"]) == digest(move.roll.decision_fields(request))
            and request["request_id"] != original["request"] and context["game_id"] == view["game_id"]
            and type(context["battle_round"]) is int and context["battle_round"] == 1
            and context["active_player_id"] == B and context["phase"] == "movement" and len(request["options"]) == 1
            and option["payload"] == dict(unit_location="battlefield", unit_instance_id=unit,
                                          component_unit_instance_ids=[unit], model_instance_ids=[roster.MODELS[B]]),
            "wrong next Movement choice")


def verify(shape, saved):
    route = ROUTES[shape]
    session, baseline = saved["session_id"], saved["baseline"]
    check_session(shape, session)
    require(set(saved) == {"session_id", "baseline"} and set(baseline) == {A, B} and all(
        set(row) == {"revision", "cursor", "request", "decision", "rows", "ledgers"}
        and type(row["revision"]) is int and row["revision"] > 0 and row["cursor"].strip() and row["request"].strip()
        and all(re.fullmatch(move.complete.SHA, row[k]) for k in ("rows", "ledgers", "decision"))
        for row in baseline.values()), "invalid receipt")
    for player in (A, B):
        original = baseline[player]
        revision, view = route.fixture.core.projection(session, player)
        row = snapshot(route, session, player, revision, view, UNIT)
        require(revision > original["revision"] and row["rows"] == original["rows"], "stale or changed models")
        events = route.fixture.multi.viewer_events(session, player, original, row, view)
        check_events(route, events, original, view)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--shape", choices=tuple(ROUTES), required=True)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    core = ROUTES[args.shape].fixture.core
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(PREFIX[args.shape] + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected private receipt")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(args.shape), stream, allow_nan=False)
        print("Prepared A's pending vehicle Advance.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(args.shape, json.loads(path.read_bytes()))
        print("PASS - both histories confirm A's Advance, B unchanged and B's first Movement choice pending.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 vehicle Advance failed - {type(error).__name__}") from None
