"""Prepare a short natural Charge. Verify A's decline and stop at B's Movement."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

initial = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_charge_roll.py"))))
charge, roll, decl, digest = initial.charge, initial.roll, initial.decl, initial.digest
core, rect, A, B, UNITS = initial.core, initial.rect, initial.A, initial.B, initial.UNITS
GAIN_SOURCE = "gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-b"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Charge miss failed — {reason}")


def check_faces(baseline):
    faces = baseline[A]["faces"]
    require(isinstance(faces, list) and len(faces) == 2 and all(type(v) is int and 1 <= v <= 6 for v in faces)
            and digest(faces) == digest(baseline[B]["faces"]), "inconsistent initial Charge dice")
    # The setup checks the 11-inch distance. Only Core determines the outcome.
    require(sum(faces) < 11, "natural 11 or 12. Stop this game and prepare a fresh one")


def prepare():
    saved = initial.prepare()
    check_faces(saved["baseline"])
    return saved


def check_decline(record, declined, game, original):
    issued, result = record["request"], record["result"]
    option = charge.recorded_option(issued, decl.DECLINE)
    require(digest(issued) == original["decision"] and issued["actor_id"] == result["actor_id"] == A
            and issued["decision_type"] == result["decision_type"] == decl.STRATAGEM
            and issued["request_id"] == result["request_id"] == original["request"] and result["result_id"].strip()
            and result["selected_option_id"] == option["payload"]["submission_kind"] == decl.DECLINE
            and digest(result["payload"]) == digest(option["payload"]), "wrong recorded decline")
    payload = issued["payload"]
    ctx = payload["stratagem_context"]
    window = payload["opportunity_window"]
    timing = window["timing_window"]
    submission = option["payload"]["opportunity_submission"]
    action = submission["action"]
    require(ctx["timing_window_id"].strip() and ctx["timing_window_id"] == payload["opportunity_window_id"]
            == timing["window_id"] == window["window_id"] == submission["window_id"]
            and window["default_action_id"] == action["action_id"] == decl.DECLINE
            and action["action_kind"] == "pass" and action["cost"] == []
            and window["acting_player_id"] == ctx["player_id"] == A and ctx["trigger_kind"] == "after_dice_roll"
            and all(c["game_id"] == game and c["active_player_id"] == A and c["phase"] == "charge"
                    and type(c["battle_round"]) is int and c["battle_round"] == 1 for c in (ctx, timing)),
            "wrong Charge timing window")
    expected = {k: ctx[k] for k in ("game_id", "battle_round", "phase", "active_player_id", "player_id",
                                    "trigger_kind", "timing_window_id")}
    expected.update({k: result[k] for k in ("request_id", "result_id", "decision_type")})
    require(digest(declined) == digest(expected), "decline does not match the recorded result and window")
    return ctx["trigger_payload"]


def check_resolution(resolved, trigger, game, original):
    settled = resolved["roll_result"]
    source, state = settled["request"], settled["roll_state"]
    dice = state["original_result"]
    faces = original["faces"]
    total = sum(faces)
    # The action alias and roll request alias use separate identity families.
    # Compare the request with its own charge_roll_started event from setup.
    require(digest(source) == original["source"] and source["game_id"] == game and source["player_id"] == A
            and type(source["battle_round"]) is int and source["battle_round"] == 1
            and source["unit_instance_id"] == trigger["affected_unit_instance_id"] == resolved["unit_instance_id"] == UNITS[A]
            and source["take_to_the_skies"] is False and source["roll_modifiers"] == resolved["charge_roll_modifiers"] == []
            and trigger["charge_action_id"].strip() and trigger["source_phase"] == resolved["phase"] == "charge"
            and trigger["roll_type"] == dice["spec"]["roll_type"] == initial.ROLL
            and digest(source["spec"]) == digest(dice["spec"]) and trigger["roll_id"] == dice["roll_id"]
            and digest(trigger["dice_roll_state"]) == digest(state), "wrong Charge source or settled roll")
    require(dice["source"] == "rng" and state["rerolls"] == [] and state["result_override"] is None
            and digest(faces) == digest(state["current_values"]) == digest(dice["values"])
            and all(type(v) is int and v == total for v in (dice["total"], state["current_total"], settled["value"])),
            "expected both original dice unchanged")
    modified = settled["modified_roll"]
    budget = settled["movement_budget"]
    raw = dict(roll_id=dice["roll_id"], roll_type=initial.ROLL, component_values=faces, value=total, result_override=None)
    require(digest(modified) == digest(dict(unmodified=raw, modifiers=[], applied_modifier_ids=[], intrinsic_offset=0,
                                           unbounded_value=total, modified_value=total, final_value=total))
            and digest(budget["modified_roll"]) == digest(modified) and budget["distance_modifiers"] == []
            and budget["roll_limit"] is None and budget["maximum_distance_inches"] == resolved["maximum_distance_inches"] == total
            and resolved["phase_body_status"] == settled["status"] == "no_move_possible"
            and resolved["charge_move_available"] is settled["move_available"] is False
            and resolved["reachable_target_unit_instance_ids"] == []
            and resolved["reachable_target_distances_inches"] == settled["reachable_target_distances_inches"] == {},
            "expected unmodified Charge and no reachable targets")


def check_gains(gains, step, game, ledgers, baseline):
    require(step["game_id"] == game and step["active_player_id"] == B and step["phase"] == "command"
            and type(step["battle_round"]) is int and step["battle_round"] == 1
            and digest(step["command_point_gains"]) == digest(gains)
            and {g["player_id"] for g in gains} == {A, B}, "wrong Command step gains")
    previous = {}
    for gain in gains:
        player, tx = gain["player_id"], gain["transaction"]
        ledger = ledgers[player]
        require(gain["status"] == "applied" and gain["capped_reason"] is None and tx["player_id"] == player
                and gain["source_kind"] == tx["source_kind"] == "command_phase_start"
                and gain["source_id"] == tx["source_id"] == GAIN_SOURCE and tx["cap_exempt"] is True
                and all(type(n) is int and n == 1 for n in (gain["requested_amount"], gain["applied_amount"],
                                                           tx["amount"], gain["battle_round"], tx["battle_round"]))
                and ledger["command_points"] == 2 and ledger["transactions"]
                and digest(ledger["transactions"][-1]) == digest(tx), "wrong CP gain or balance")
        previous[player] = {**ledger, "command_points": 1, "transactions": ledger["transactions"][:-1]}
    ids = [tx["transaction_id"] for ledger in ledgers.values() for tx in ledger["transactions"]]
    require(all(key.strip() for key in ids) and len(set(ids)) == len(ids) and digest(previous) == baseline,
            "invalid transaction IDs or changed CP history")


def check_events(events, game, original, request, ledgers):
    kinds = [e["event_type"] for e in events]
    prefix = ["decision_recorded", "stratagem_window_declined", "charge_roll_resolved", "charge_no_move_possible"]
    tracked = ("decision_", "stratagem_", "charge_", "charging_", "dice_", "command_reroll_", "command_points_")
    require(kinds[:4] == prefix and kinds[-1] == "decision_requested"
            and [k for k in kinds if k.startswith(tracked) or k == "command_step_started"] == [
                *prefix, "charge_phase_completed", "command_points_gained", "command_points_gained",
                "command_step_started", "decision_requested"]
            and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() and type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, original["revision"] + 1)), "unexpected Charge history")
    record, declined, resolved, missed = (e["payload"] for e in events[:4])
    require(kinds[4] == "charge_phase_completed"
            and digest(events[4]["payload"]) == digest(dict(game_id=game, battle_round=1, active_player_id=A,
                phase="charge", phase_body_status="charge_phase_complete", skipped_unit_ids=[])), "wrong Charge completion")
    trigger = check_decline(record, declined, game, original)
    require(digest(resolved) == digest(missed), "inconsistent Charge result events")
    check_resolution(resolved, trigger, game, original)
    index = kinds.index("command_step_started")
    require(kinds[index - 2:index] == ["command_points_gained"] * 2, "misplaced CP gains")
    check_gains([e["payload"] for e in events[index - 2:index]], events[index]["payload"],
                game, ledgers, original["ledgers"])
    context = request["payload"]
    unit = charge.recorded_option(request, UNITS[B])["payload"]
    require(digest(events[-1]["payload"]) == digest(roll.decision_fields(request))
            and request["request_id"].strip() and request["request_id"] != original["request"]
            and request["decision_type"] == "select_movement_unit" and request["actor_id"] == B
            and context["active_player_id"] == B and context["phase"] == "movement" and context["game_id"] == game
            and type(context["battle_round"]) is int and context["battle_round"] == 1
            and len(request["options"]) == 1 and unit["unit_location"] == "battlefield"
            and unit["unit_instance_id"] == UNITS[B] and unit["model_instance_ids"] == [rect.MODELS[B]]
            and unit["component_unit_instance_ids"] == [UNITS[B]], "wrong next Movement request")


def verify(saved):
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[a-f0-9]{32}", session) and set(before) == {A, B}, "invalid session")
    check_faces(before)
    for viewer in (A, B):
        original = before[viewer]
        require(type(original["revision"]) is int and original["revision"] >= 0 and original["cursor"].strip()
                and original["request"].strip(), "invalid receipt")
        revision, view = core.projection(session, viewer)
        meta = core.request(viewer, f"/sessions/{session}")
        core.check_metadata(meta, session, viewer)
        request = view["pending_decision"]
        require(meta["session_state"] == "active" and meta["game_id"] == view["game_id"] == session.removeprefix("session-")
                and type(revision) is int and revision > original["revision"] and type(meta["session_revision"]) is int
                and revision == meta["session_revision"] and meta["event_cursor"].strip()
                and re.fullmatch(r"[a-f0-9]{64}", view["projection_state_hash"])
                and meta["projection_state_hash"] == view["projection_state_hash"] and view["viewer_player_id"] == viewer
                and view["stage"] == "battle" and view["current_setup_step"] is None and view["pending_proposal"] is None
                and view["current_battle_phase"] == "movement" and type(view["battle_round"]) is int
                and view["battle_round"] == 1 and view["active_player_id"] == B
                and request["schema_version"] == "decision-request-view-v6-viewer-identities"
                and request["is_parameterized"] is False, "wrong Movement projection")
        rect.POSES[A] = charge.END
        rect.check_models(view)
        require(digest(view["battlefield_view"]["authoritative"]["models_by_id"]) == original["rows"],
                "unexpected model change")
        events = charge.multi.viewer_events(session, viewer, original, {"revision": revision}, view)
        check_events(events, view["game_id"], original, request, roll.ledger_map(view))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    path = args.verify or args.prepare
    require(re.fullmatch(r"p5miss-[0-9a-f]{32}\.json", path.name) and core.LOCAL.resolve() == core.LOCAL
            and path.resolve() == core.LOCAL / path.name, "expected private Charge miss receipt")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — both histories, original Charge dice, no move, CP gains and B's Movement verified")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print("Prepared A's pending Charge Command Re-roll on a short natural roll")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Charge miss failed — {type(error).__name__}") from None
