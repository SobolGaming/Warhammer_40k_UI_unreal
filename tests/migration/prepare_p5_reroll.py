"""Start after a verified declaration and stop at A's private die selection.

The two viewer streams have separate request aliases, cursors and event counts.
Only the packaged or native client spends the command point.
"""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace
from urllib.parse import urlencode

decl = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_declaration.py"))))
core, A, B, UNITS, MODELS = decl.core, decl.A, decl.B, decl.UNITS, decl.MODELS
digest = decl.digest
PICK = "select_dice_reroll"
ROLL = "number_of_attacks_roll"


def require(ok, message):
    if not ok:
        raise SystemExit(f"P5 attack count failed — {message}")


def ledger_map(view):
    ledgers = view["public_command_point_ledgers"]
    by_player = {ledger["player_id"]: ledger for ledger in ledgers}
    require(len(ledgers) == 2 and set(by_player) == {A, B}
            and all(type(v["command_points"]) is int and v["command_points"] >= 0
                    and isinstance(v["transactions"], list) for v in ledgers), "invalid public CP balances")
    return by_player


def decision_fields(request):
    return {key: request[key] for key in ("actor_id", "decision_type", "request_id", "options", "payload")}


def snapshot(session, viewer, after):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    game = session.removeprefix("session-")
    decl.context({**view, "phase": view["current_battle_phase"]}, game)
    require(meta["session_state"] == "active" and type(revision) is int and revision >= 0
            and type(meta["session_revision"]) is int and revision == meta["session_revision"]
            and meta["game_id"] == game and view["viewer_player_id"] == viewer
            and view["stage"] == "battle" and view["current_setup_step"] is None and view["pending_proposal"] is None
            and re.fullmatch(r"[a-f0-9]{64}", view["projection_state_hash"])
            and meta["projection_state_hash"] == view["projection_state_hash"], "wrong shooting projection")
    decl.rect.check_models(view)
    ledgers = ledger_map(view)
    request = view["pending_decision"]
    require(request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is False and request["request_id"].strip(), "invalid decision")
    row = {"revision": revision, "rows": digest(view["battlefield_view"]["authoritative"]["models_by_id"])}
    if after:
        return row, view, request
    require(request["decision_type"] == decl.STRATAGEM and request["actor_id"] == A
            and len(request["options"]) == 2 and ledgers[A]["command_points"] == 1, "expected A's re-roll opportunity")
    ctx = decl.stratagem(request, game, "after_dice_roll")
    source = ctx["trigger_payload"]
    roll = source["dice_roll_state"]
    values = roll["current_values"]
    option = decl.rect.flow.choose(request, (decl.REROLL,))
    action = option["payload"]["opportunity_submission"]["action"]
    require(source["roll_type"] == ROLL and source["affected_unit_instance_id"] == UNITS[A]
            and source["roll_id"] == roll["original_result"]["roll_id"] and source["roll_id"].strip()
            and source["ranged_attack_count_scope_id"].strip() and len(values) == 2
            and all(type(v) is int and 1 <= v <= 6 for v in values) and sum(values) == roll["current_total"]
            and option["payload"]["context"] == ctx and action["action_id"] == decl.REROLL
            and digest(action["cost"]) == digest([{"amount": 1, "resource": "cp"}]) and action["controller_id"] == A
            and meta["event_cursor"].strip(), "wrong dice, action or cost")
    row.update(cursor=meta["event_cursor"], decision=digest(decision_fields(request)),
               request=request["request_id"], ledgers={k: digest(v) for k, v in ledgers.items()})
    return row, view, request


def prepare():
    saved = decl.prepare()
    session = saved["session_id"]
    require(re.fullmatch(r"session-p5decl-[a-f0-9]{32}", session), "invalid new game")
    revision, view, request = decl.read(session, A, decl.DECLARE)
    expected = saved["baseline"][A]
    payload = decl.declaration(view, request)
    require(revision == expected["revision"] and request["request_id"] == expected["request"]
            and digest(payload) == expected["expected"], "declaration changed during setup")
    core.command(session, A, revision, {"submission_kind": "parameterized_payload", "payload": payload},
                 request["request_id"])
    decl.verify(saved)
    return {"session_id": session, "baseline": {v: snapshot(session, v, False)[0] for v in (A, B)}}


def check_events(viewer, events, original, request, ledgers, game):
    kinds = ["decision_recorded", "command_points_spent", "stratagem_used"]
    if viewer == A:
        kinds.extend(["decision_requested", "command_reroll_selection_requested"])
    require([e["event_type"] for e in events] == kinds and len({e["event_id"] for e in events}) == len(kinds)
            and all(e["event_id"].strip() and type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, original["revision"] + 1)), "unexpected viewer events")
    record, spend, use = (e["payload"] for e in events[:3])
    before, result = record["request"], record["result"]
    matches = [o for o in before["options"] if o["option_id"] == decl.REROLL]
    require(len(matches) == 1, "missing or duplicate Command Re-roll")
    option = matches[0]
    ctx = before["payload"]["stratagem_context"]
    decl.context(ctx, game)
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
            and use["phase"] == "shooting" and use["battle_round"] == 1 and use["active_player_id"] == A,
            "wrong spend or stratagem use")
    ledger = ledgers[A]
    old = {**ledger, "command_points": 1, "transactions": ledger["transactions"][:-1]}
    require(ledger["command_points"] == 0 and ledger["transactions"] and digest(ledger["transactions"][-1]) == digest(tx)
            and digest(old) == original["ledgers"][A] and digest(ledgers[B]) == original["ledgers"][B],
            "wrong CP balance or history")
    if viewer == B:
        require(request["decision_type"] == "hidden_decision" and request["actor_id"] is None
                and request["request_id"] == "hidden-request"
                and request["options"] == [] and request["interaction"] is None
                and digest(request["payload"]) == digest({"hidden": True, "secret": True}), "B saw private choices")
        return
    asked, pending = (e["payload"] for e in events[3:])
    choices = request["payload"]
    link = choices["command_reroll_context"]
    perm = choices["permission"]
    source = ctx["trigger_payload"]
    require(request["decision_type"] == PICK and request["actor_id"] == A and request["request_id"] != original["request"]
            and digest(asked) == digest(decision_fields(request)) == digest(pending["reroll_request"])
            and pending["player_id"] == A and pending["game_id"] == game and pending["phase"] == "shooting"
            and pending["battle_round"] == 1 and digest(link["stratagem_context"]) == digest(ctx)
            and digest(link["stratagem_use"]) == digest(use) == digest(pending["stratagem_use"])
            and digest(link["roll_state"]) == digest(source["dice_roll_state"])
            and choices["roll_id"] == source["roll_id"] and choices["roll_type"] == perm["eligible_roll_type"] == ROLL
            and digest(choices["current_values"]) == digest(source["dice_roll_state"]["current_values"])
            and perm["owning_player_id"] == A and perm["timing_window"] == use["timing_window_id"]
            and perm["component_selection_policy"] == "component_selection"
            and digest(choices["allowed_selections"]) == digest(perm["allowed_component_selections"]) == digest([[0], [1]])
            and digest([(o["option_id"], o["payload"]) for o in request["options"]])
            == digest([(f"reroll:{i}", {"selected_indices": [i]}) for i in range(2)]), "wrong private die choice")


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p5decl-[a-f0-9]{32}", session) and set(baseline) == {A, B}, "invalid session")
    game = session.removeprefix("session-")
    for viewer in (A, B):
        initial = baseline[viewer]
        require(type(initial["revision"]) is int and initial["revision"] >= 0 and initial["cursor"].strip()
                and initial["request"].strip(), "invalid receipt")
        row, view, request = snapshot(session, viewer, True)
        require(row["revision"] > initial["revision"] and row["rows"] == initial["rows"], "unchanged or moved game")
        query = urlencode({"cursor": initial["cursor"], "limit": 500})
        delta = core.request(viewer, f"/sessions/{session}/events?{query}")
        require(delta["schema_version"] == "event-delta-v6-viewer-identities" and delta["visibility_role"] == "player"
                and delta["session_id"] == session and delta["game_id"] == game and delta["supplied_cursor"] == initial["cursor"]
                and type(delta["from_revision"]) is int and delta["from_revision"] == initial["revision"]
                and type(delta["to_revision"]) is int and delta["to_revision"] == row["revision"]
                and len(delta["events"]) == row["revision"] - initial["revision"]
                and delta["projection_state_hash"] == view["projection_state_hash"]
                and delta["has_more"] is False and delta["resync_required"] is False, "incomplete viewer stream")
        check_events(viewer, delta["events"], initial, request, ledger_map(view), game)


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
    require(re.fullmatch(r"p5roll-[0-9a-f]{32}\.json", path.name) and core.LOCAL.resolve() == core.LOCAL
            and path.resolve() == core.LOCAL / path.name, "expected private attack roll receipt")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — one Command Re-roll spend, A's two die choices and B's hidden decision")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print("Prepared A's pending attack roll opportunity")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 attack count failed — {type(error).__name__}") from None
