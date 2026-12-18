"""Prepare one private attack die choice and check the resulting two viewer streams."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace
from urllib.parse import urlencode

offer = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_reroll.py"))))
core, A, B = offer.core, offer.A, offer.B
digest, ledger_map = offer.digest, offer.ledger_map
PICK, ROLL = offer.PICK, offer.ROLL
# This exact fixture puts the target within the Skullhurler’s Rapid Fire 3 range.
# This is an acceptance oracle only. The Game does not calculate attack bonuses.
RAPID_FIRE = 3


def require(ok, message):
    if not ok:
        raise SystemExit(f"P5 attack die failed — {message}")


def snapshot(session, viewer):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    require(meta["session_state"] == "active" and type(revision) is int and revision >= 0
            and type(meta["session_revision"]) is int and revision == meta["session_revision"]
            and meta["game_id"] == session.removeprefix("session-") and view["viewer_player_id"] == viewer
            and view["stage"] == "battle" and view["current_setup_step"] is None and view["pending_proposal"] is None
            and re.fullmatch(r"[a-f0-9]{64}", view["projection_state_hash"]) and meta["event_cursor"].strip()
            and meta["projection_state_hash"] == view["projection_state_hash"], "invalid projection")
    return revision, view, meta["event_cursor"]


def prepare():
    saved = offer.prepare()
    session = saved["session_id"]
    initial = saved["baseline"][A]
    core.command(session, A, initial["revision"],
                 {"submission_kind": "finite_option", "option_id": offer.decl.REROLL}, initial["request"])
    offer.verify(saved)
    baseline = {}
    for viewer in (A, B):
        revision, view, cursor = snapshot(session, viewer)
        req = view["pending_decision"]
        require(revision == saved["baseline"][viewer]["revision"] + (5 if viewer == A else 3)
                and req["decision_type"] == (PICK if viewer == A else "hidden_decision"), "stale preparation")
        row = {"revision": revision, "cursor": cursor,
               "ledgers": {p: digest(v) for p, v in ledger_map(view).items()}}
        if viewer == A:
            data = req["payload"]
            row.update(request=req["request_id"], decision=digest(offer.decision_fields(req)),
                       original=digest(data["command_reroll_context"]["roll_state"]["original_result"]),
                       use=digest(data["command_reroll_context"]["stratagem_use"]),
                       values=data["current_values"])
        baseline[viewer] = row
    return {"session_id": session, "baseline": baseline}


def check_roll(roll, replacement, counts, faces):
    old, values = roll["original_result"], roll["current_values"]
    require(len(faces) == 2 and all(type(v) is int and 1 <= v <= 6 for v in faces)
            and old["roll_id"].strip() and digest(old["values"]) == digest(faces)
            and old["spec"]["roll_type"] == ROLL and old["spec"]["actor_id"] == A
            and old["total"] == sum(faces) and roll["result_override"] is None
            and len(roll["rerolls"]) == 1, "invalid initial roll or extra re-roll")
    entry = roll["rerolls"][0]
    new = replacement["values"]
    spec = replacement.get("spec") or {}
    require(spec.get("actor_id") == A and spec.get("roll_type") == ROLL + ".reroll"
            and spec.get("reroll_forbidden_rule_ids") == []
            and digest(spec.get("expression")) == digest({"quantity": 1, "sides": 6, "modifier": 0}),
            "wrong replacement roll specification")
    require(digest(entry["selected_indices"]) == digest([1]) and digest(entry["replacement_result"]) == digest(replacement)
            and replacement["roll_id"].strip() and replacement["roll_id"] != old["roll_id"]
            and len(new) == 1 and type(new[0]) is int and 1 <= new[0] <= 6 and new[0] == replacement["total"]
            and digest(values) == digest([faces[0], new[0]]) and type(roll["current_total"]) is int
            and roll["current_total"] == sum(values), "wrong die or inconsistent replacement")
    require(counts["sequence_id"].strip() and counts["group_id"].strip()
            and digest(counts["counts"]) == digest([{"pool_index": 0, "roll_id": old["roll_id"],
                                                     "attacks": sum(values) + RAPID_FIRE}]), "wrong gathered count")
    return entry


def check_ledger(events, ledgers, baseline):
    gains = [e["payload"]["transaction"] for e in events if e["event_type"] == "command_points_gained"]
    for player in (A, B):
        ledger = ledgers[player]
        added = [tx for tx in gains if tx["player_id"] == player]
        require(all(type(tx["amount"]) is int and tx["amount"] > 0 for tx in added), "unexpected CP transaction")
        before = ledger["transactions"][:len(ledger["transactions"]) - len(added)]
        prior = {**ledger, "transactions": before,
                 "command_points": ledger["command_points"] - sum(tx["amount"] for tx in added)}
        require(digest(prior) == baseline[player] and digest(before + added) == digest(ledger["transactions"]),
                "unexpected CP history change")


def check_events(viewer, events, baseline, request, ledgers, game):
    start = baseline[viewer]
    own = viewer == A
    kinds = [e["event_type"] for e in events]
    prefix = (["decision_recorded"] if own else []) + [
        "dice_rolled", "dice_reroll_resolved", "command_reroll_resolved", "ranged_attack_counts_gathered"]
    require(kinds[:len(prefix)] == prefix and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() and type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, start["revision"] + 1))
            and kinds.count("decision_recorded") == int(own) and "command_points_spent" not in kinds
            and "stratagem_used" not in kinds and all(kinds.count(k) == 1 for k in prefix[-3:])
            and kinds.count("decision_requested") == 1 and kinds[-1] == "decision_requested"
            and digest(events[-1]["payload"]) == digest(offer.decision_fields(request))
            and request["decision_type"] != PICK, "unexpected viewer history or next decision")
    replacement, roll, command, counts = (e["payload"] for e in events[int(own):len(prefix)])
    entry = check_roll(roll, replacement, counts, baseline[A]["values"])
    use = command["stratagem_use"]
    require(command["game_id"] == game and command["player_id"] == A and command["phase"] == "shooting"
            and command["battle_round"] == 1 and use["stratagem_id"] == "command-reroll"
            and use["player_id"] == A and use["affected_unit_instance_ids"] == [offer.UNITS[A]]
            and digest(command["updated_roll_state"]) == digest(roll), "wrong command resolution")
    check_ledger(events, ledgers, start["ledgers"])
    if own:
        record = events[0]["payload"]
        result = record["result"]
        require(digest(record["request"]) == start["decision"] == digest(command["reroll_request"])
                and digest(result) == digest(command["reroll_result"]) and result["actor_id"] == A
                and result["decision_type"] == PICK and result["selected_option_id"] == "reroll:1"
                and digest(result["payload"]) == digest({"selected_indices": [1]})
                and start["request"] == entry["request_id"] == result["request_id"]
                and result["result_id"].strip() and result["result_id"] == entry["decision_id"]
                and start["original"] == digest(roll["original_result"]) and start["use"] == digest(use),
                "wrong private submission")
    else:
        require("reroll_request" not in command and "reroll_result" not in command, "exposed private selection")
    return digest([roll["current_values"], counts["counts"][0]["attacks"]])


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p5decl-[a-f0-9]{32}", session) and set(baseline) == {A, B}, "invalid session")
    game = session.removeprefix("session-")
    results = []
    for viewer in (A, B):
        initial = baseline[viewer]
        revision, view, _ = snapshot(session, viewer)
        request = view["pending_decision"]
        require(type(initial["revision"]) is int and revision > initial["revision"] >= 0 and initial["cursor"].strip()
                and request["request_id"].strip(), "invalid receipt or missing next decision")
        query = urlencode({"cursor": initial["cursor"], "limit": 500})
        delta = core.request(viewer, f"/sessions/{session}/events?{query}")
        require(delta["schema_version"] == "event-delta-v6-viewer-identities" and delta["visibility_role"] == "player"
                and delta["session_id"] == session and delta["game_id"] == game and delta["supplied_cursor"] == initial["cursor"]
                and type(delta["from_revision"]) is int and delta["from_revision"] == initial["revision"]
                and type(delta["to_revision"]) is int and delta["to_revision"] == revision
                and len(delta["events"]) == revision - initial["revision"]
                and delta["projection_state_hash"] == view["projection_state_hash"]
                and delta["has_more"] is False and delta["resync_required"] is False, "incomplete viewer stream")
        results.append(check_events(viewer, delta["events"], baseline, request, ledger_map(view), game))
    require(results[0] == results[1], "different public outcomes")
    # Only after both player streams agree, return four small numbers for
    # private comparison with the screen. Never print raw event histories.
    faces = delta["events"][1]["payload"]["current_values"]
    attacks = delta["events"][3]["payload"]["counts"][0]["attacks"]
    return [baseline[A]["values"][1], faces[1], sum(faces), attacks]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    parser.add_argument("--save-result", action="store_true",
                        help="Write the verified die 2 before, after, roll total and attacks beside the private receipt.")
    args = parser.parse_args()
    require(not args.save_result or args.verify, "saving a result requires verification")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    path = args.verify or args.prepare
    require(re.fullmatch(r"p5die-[0-9a-f]{32}\.json", path.name) and core.LOCAL.resolve() == core.LOCAL
            and path.resolve() == core.LOCAL / path.name, "expected private attack die receipt")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        outcome = verify(json.loads(path.read_bytes()))
        if args.save_result:
            with path.with_suffix(".result.json").open("x", encoding="utf-8") as stream:
                json.dump(outcome, stream)
        print("PASS — second die replaced, attack count and both histories verified")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print("Prepared A's private die choice")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 attack die failed — {type(error).__name__}") from None
