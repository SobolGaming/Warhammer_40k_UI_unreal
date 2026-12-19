"""Prepare and verify a single whole-roll Command Re-roll in Charge."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

charge = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_charge.py"))))
core, rect, A, B, UNITS = charge.core, charge.rect, charge.A, charge.B, charge.UNITS
digest, roll, decl = charge.digest, charge.roll, charge.multi.decl
ROLL = "charge_roll"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Charge re-roll failed — {reason}")


def prepare():
    saved = charge.prepare()
    session = saved["session_id"]
    original = saved["baseline"][A]
    core.command(session, A, original["revision"], {"submission_kind": "finite_option", "option_id": UNITS[A]},
                 original["request"])
    sources = charge.verify(saved)
    for viewer in (A, B):
        row, view, request = charge.snapshot(session, viewer, decl.STRATAGEM)
        trigger = request["payload"]["stratagem_context"]["trigger_payload"]
        require(roll.ledger_map(view)[A]["command_points"] == 1, "unexpected opening CP")
        row["source"] = sources[viewer]
        row["faces"] = trigger["dice_roll_state"]["current_values"]
        saved["baseline"][viewer] = row
    return saved


def check_ledger(events, ledgers, baseline, spent):
    gains = [e["payload"]["transaction"] for e in events if e["event_type"] == "command_points_gained"]
    expected = [] if events[7]["event_type"] == "charge_move_required" else [A, B]
    require(sorted(tx["player_id"] for tx in gains) == sorted(expected)
            and all(tx["source_kind"] == "command_phase_start" and type(tx["amount"]) is int
                    and tx["amount"] == 1 for tx in gains),
            "invalid CP gain")
    previous = {}
    for player in (A, B):
        ledger = ledgers[player]
        added = ([spent] if player == A else []) + [tx for tx in gains if tx["player_id"] == player]
        cut = len(ledger["transactions"]) - len(added)
        require(cut >= 0 and digest(ledger["transactions"][cut:]) == digest(added), "wrong CP entries")
        previous[player] = {**ledger, "transactions": ledger["transactions"][:cut],
                            "command_points": ledger["command_points"] - sum(tx["amount"] for tx in added)}
    require(digest(previous) == baseline and previous[A]["command_points"] == 1, "CP history mismatch")


def check_dice(initial, replacement, state):
    old = initial["original_result"]
    values = replacement["values"]
    spec = replacement["spec"]
    require(digest(old) == digest(state["original_result"]) and old["roll_id"].strip()
            and replacement["roll_id"].strip() and old["roll_id"] != replacement["roll_id"]
            and spec["actor_id"] == A and spec["roll_type"] == ROLL + ".reroll"
            and digest(spec["expression"]) == digest({"quantity": 2, "sides": 6, "modifier": 0})
            and spec["reroll_forbidden_rule_ids"] == [] and len(values) == 2
            and all(type(v) is int and 1 <= v <= 6 for v in values)
            and all(type(v) is int and v == sum(values) for v in (replacement["total"], state["current_total"]))
            and digest(state["current_values"]) == digest(values) and state["result_override"] is None
            and len(state["rerolls"]) == 1, "invalid full-roll replacement")
    entry = state["rerolls"][0]
    require(digest(entry["selected_indices"]) == digest([0, 1]) and digest(entry["replacement_result"]) == digest(replacement),
            "both dice must be replaced together")
    return entry


def check_events(events, game, original, request, ledgers):
    kinds = [e["event_type"] for e in events]
    prefix = ["decision_recorded", "command_points_spent", "stratagem_used", "dice_rolled", "dice_reroll_resolved",
              "command_reroll_resolved", "charge_roll_resolved"]
    require(kinds[:len(prefix)] == prefix and len(kinds) > len(prefix) and all(kinds.count(k) == 1 for k in prefix)
            and kinds[len(prefix)] in ("charge_move_required", "charge_no_move_possible")
            and kinds.count("decision_requested") == 1 and kinds[-1] == "decision_requested"
            and "command_reroll_selection_requested" not in kinds
            and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() and type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, original["revision"] + 1))
            and digest(events[-1]["payload"]) == digest(roll.decision_fields(request))
            and request["request_id"] != original["request"] and request["decision_type"] != roll.PICK,
            "unexpected event order or next decision")
    record, spend, use, replacement, state, command, resolved = (e["payload"] for e in events[:len(prefix)])
    before, result = record["request"], record["result"]
    option = charge.recorded_option(before, decl.REROLL)
    ctx = before["payload"]["stratagem_context"]
    trigger = ctx["trigger_payload"]
    initial = trigger["dice_roll_state"]
    require(ctx["game_id"] == game and ctx["phase"] == "charge" and ctx["player_id"] == A
            and trigger["roll_type"] == ROLL and trigger["affected_unit_instance_id"] == UNITS[A]
            and digest(initial["current_values"]) == digest(original["faces"]), "wrong prepared roll")
    require(digest(before) == original["decision"] and before["actor_id"] == result["actor_id"] == A
            and before["decision_type"] == result["decision_type"] == decl.STRATAGEM
            and original["request"] == before["request_id"] == result["request_id"] == use["request_id"]
            and result["result_id"] == use["result_id"] and result["result_id"].strip()
            and result["selected_option_id"] == use["selected_option_id"] == decl.REROLL
            and digest(result["payload"]) == digest(option["payload"]), "wrong recorded stratagem")
    tx = spend["transaction"]
    require(all(type(amount) is int for amount in (
        spend["requested_amount"], spend["applied_amount"], tx["amount"], use["command_point_cost"],
        ledgers[A]["command_points"])), "invalid CP value")
    require(spend["status"] == "applied" and spend["requested_amount"] == spend["applied_amount"] == 1
            and tx["amount"] == -1 and tx["player_id"] == spend["player_id"] == use["player_id"] == A
            and tx["source_kind"] == spend["source_kind"] == "stratagem_spend"
            and tx["transaction_id"].strip() and tx["transaction_id"] == use["command_point_transaction_id"]
            and tx["source_id"] == spend["source_id"] == use["use_id"] and use["use_id"].strip()
            and use["stratagem_id"] == "command-reroll" and use["command_point_cost"] == 1
            and use["affected_unit_instance_ids"] == [UNITS[A]] and use["timing_window_id"] == ctx["timing_window_id"]
            and use["phase"] == "charge" and use["battle_round"] == 1 and use["active_player_id"] == A,
            "wrong spend or stratagem use")
    check_ledger(events, ledgers, original["ledgers"], tx)
    entry = check_dice(initial, replacement, state)
    require(command["game_id"] == game and command["phase"] == "charge" and command["battle_round"] == 1
            and command["player_id"] == A and digest(command["stratagem_use"]) == digest(use)
            and digest(command["updated_roll_state"]) == digest(state), "wrong re-roll use")
    # The nested selection is recorded by Core. It is never sent as a second client command.
    issued, selected = command["reroll_request"], command["reroll_result"]
    details = issued["payload"]
    require(issued["actor_id"] == selected["actor_id"] == A
            and issued["decision_type"] == selected["decision_type"] == roll.PICK
            and issued["request_id"] == selected["request_id"] == entry["request_id"] and issued["request_id"].strip()
            and selected["result_id"] == entry["decision_id"] and selected["result_id"].strip()
            and details["roll_id"] == trigger["roll_id"] and details["roll_type"] == ROLL
            and digest(details["current_values"]) == digest(original["faces"])
            and digest(details["allowed_selections"]) == digest([[0, 1]])
            and digest(selected["payload"]) == digest({"selected_indices": [0, 1]})
            and digest(charge.recorded_option(issued, selected["selected_option_id"])["payload"]) == digest(selected["payload"]),
            "wrong automatic die selection")
    settled = resolved["roll_result"]
    source = settled["request"]
    available = kinds[len(prefix)] == "charge_move_required"
    expected_actor, expected_type = (A, "select_charge_targets") if available else (B, "select_movement_unit")
    require(request["actor_id"] == expected_actor and request["decision_type"] == expected_type,
            "wrong continuation for the two vehicles")
    require(resolved["phase"] == "charge" and resolved["unit_instance_id"] == source["unit_instance_id"] == UNITS[A]
            and source["player_id"] == A and source["game_id"] == game and source["battle_round"] == 1
            and digest(source["spec"]) == digest(initial["original_result"]["spec"])
            and resolved["charge_roll_modifiers"] == [] and digest(settled["roll_state"]) == digest(state)
            and type(settled["value"]) is int and settled["value"] == state["current_total"] == resolved["maximum_distance_inches"]
            and resolved["charge_move_available"] is settled["move_available"] is available
            and digest(resolved) == digest(events[len(prefix)]["payload"]), "inconsistent Charge resolution")


def verify(saved):
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[a-f0-9]{32}", session) and set(before) == {A, B}, "invalid session")
    for viewer in (A, B):
        original = before[viewer]
        require(type(original["revision"]) is int and original["revision"] >= 0 and original["cursor"].strip()
                and original["request"].strip(), "invalid receipt")
        revision, view = core.projection(session, viewer)
        meta = core.request(viewer, f"/sessions/{session}")
        core.check_metadata(meta, session, viewer)
        require(meta["session_state"] == "active" and meta["game_id"] == view["game_id"] == session.removeprefix("session-")
                and view["viewer_player_id"] == viewer and meta["session_revision"] == revision
                and meta["projection_state_hash"] == view["projection_state_hash"] and view["stage"] == "battle",
                "unexpected session state")
        rect.POSES[A] = charge.END
        rect.check_models(view)
        events = charge.multi.viewer_events(session, viewer, original, {"revision": revision}, view)
        check_events(events, view["game_id"], original, view["pending_decision"], roll.ledger_map(view))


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
    require(re.fullmatch(r"p5chroll-[0-9a-f]{32}\.json", path.name) and core.LOCAL.resolve() == core.LOCAL
            and path.resolve() == core.LOCAL / path.name, "expected private Charge roll receipt")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — both histories, both replacement dice and CP spend verified")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print("Prepared A's pending Charge Command Re-roll")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Charge failed — {type(error).__name__}") from None
