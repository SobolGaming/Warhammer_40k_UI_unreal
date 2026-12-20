"""One paid Overwatch armour re-roll on dedicated Core 49.4.0 at 127.0.0.1:19159.

--prepare stops before A's first single armour die decision in at most ten games.
In Unreal pay once as A. Leave the five Scout choices unanswered.
--verify reads only the two player views and histories. Never retry a command.
Use an absolute .local/p5reroll494-<32 lowercase hex>.json private receipt.
"""

import http.client
import json
import os
import re
import runpy
import sys
from pathlib import Path
from types import SimpleNamespace

allocation = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_snap_allocate494.py"))))
keep, armour, order = allocation.keep, allocation.armour, allocation.order
snap, ow, core, digest = keep.snap, keep.ow, keep.core, keep.digest
A, B = PLAYERS = keep.PLAYERS
PREFIX, VARIABLE = "p5reroll494-", "WH_P5REROLL494_DISPOSABLE_SESSION"
SUFFIX = ["decision_recorded", "command_points_spent", "stratagem_used", "dice_rolled",
          "dice_reroll_resolved", "command_reroll_resolved", "reaction_window_resolved",
          "reaction_parent_resumed", "decision_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Overwatch re-roll failed - {reason}")


def check_receipt(saved):
    require(os.environ.get(VARIABLE, saved["session_id"]) == saved["session_id"], "wrong disposable session")
    keep.check_receipt(saved)


def single_save(pair):
    checked = order.verify(pair, count=2, capture=True)
    offers, outcomes = {}, {}
    for viewer in PLAYERS:
        row, view, events = checked[viewer]
        armour.check_payment(view)
        allocation.scouts(view)
        if view["pending_decision"]["decision_type"] != order.REROLL:
            outcomes[viewer] = None
            continue
        outcomes[viewer] = armour.check_offer(view, events)
        offers[viewer] = dict(revision=row["revision"], events=digest(events))
    require(outcomes[A] == outcomes[B], "different public armour offers")
    if outcomes[A] is None:
        return None  # Both histories agreed on another decision in order.verify.
    face, count, automatic = outcomes[A]
    if count != 1:
        return None
    saved = keep.receipt(dict(pair, groups=pair["baseline"], baseline=offers))
    check_receipt(saved)
    source = "automatic second rifle" if automatic else "selected rifle"
    return saved, f"Armour die {face} ({source}). A has 1 CP, B has 0."


def prepare():
    seen = set()
    for number in range(1, armour.LIMIT + 1):
        pair = order.prepare(count=2)
        session = pair["session_id"]
        require(session not in seen, "duplicate disposable session")
        seen.add(session)
        armour.choose(pair)
        ready = single_save(pair)
        if ready is not None:
            return ready
        print(f"Other verified outcome in game {number} of {armour.LIMIT}.", flush=True)
    raise SystemExit("P5 Overwatch re-roll stopped after ten games without a single save.")


def distinct(keys):
    return all(isinstance(k, str) and k.strip() for k in keys) and len(set(keys)) == len(keys)


def payment(view, old, row, issued, record, spend, use):
    pick, = (o for o in issued["options"] if o["payload"]["submission_kind"] == order.REROLL)
    context = issued["payload"]["stratagem_context"]
    payload = pick["payload"]
    result = dict(actor_id=A, decision_type=order.REROLL, request_id=issued["request_id"],
                  result_id=record["result"]["result_id"], selected_option_id=pick["option_id"], payload=payload)
    require(digest(record) == digest(dict(record_id=record["record_id"], request=issued, result=result)),
            "wrong actor, request or paid choice")
    source = payload["catalog_record"]["definition"]["source_id"]
    tx = dict(transaction_id=use["command_point_transaction_id"], player_id=A, battle_round=1, amount=-1,
              source_id=use["use_id"], source_kind="stratagem_spend", cap_exempt=False)
    debit = dict(player_id=A, battle_round=1, requested_amount=1, applied_amount=1, status="applied",
                 source_id=tx["source_id"], source_kind=tx["source_kind"], transaction=tx, insufficient_reason=None)
    paid = dict(player_id=A, active_player_id=A, battle_round=1, phase="movement", use_id=use["use_id"],
                request_id=issued["request_id"], result_id=result["result_id"], selected_option_id=pick["option_id"],
                timing_window_id=context["timing_window_id"], stratagem_id="command-reroll", source_id=source,
                handler_id=armour.RULE, target_binding=payload["target_binding"], targeted_unit_instance_ids=[snap.TARGET],
                affected_unit_instance_ids=[snap.TARGET], command_point_cost=1, command_point_modifier_ids=[],
                command_point_modifier_source_ids=[], command_point_transaction_id=tx["transaction_id"],
                effects_resolved=True, effect_selection=None, effect_payload=None, unresolved_reason=None)
    require(source.strip() and digest(spend) == digest(debit) and digest(use) == digest(paid), "wrong debit or use")
    # Core sorts uses by ID. Remove A's exact use and last transaction, then
    # compare the complete earlier public records to this viewer's checkpoint.
    uses = view["public_stratagem_use_records"]
    earlier = [u for u in uses if u["player_id"] == B]
    ledgers = list(view["public_command_point_ledgers"])
    require(len(uses) == len(ledgers) == 2 and len(earlier) == 1 and distinct([u["use_id"] for u in uses])
            and distinct([u["timing_window_id"] for u in uses])
            and sum(digest(u) == digest(use) for u in uses) == 1
            and distinct([t["transaction_id"] for l in ledgers for t in l["transactions"]])
            and all(digest(l["command_points"]) == digest(0) for l in ledgers), "wrong public payments")
    i, = (i for i, ledger in enumerate(ledgers) if ledger["player_id"] == A)
    history = ledgers[i]["transactions"]
    require(history and digest(history[-1]) == digest(tx), "missing A debit")
    ledgers[i] = dict(ledgers[i], transactions=history[:-1], command_points=1)
    order.unchanged(dict(row, cp=digest(ledgers), uses=digest(earlier)), old, view)
    return context


def replacement(prefix, context, use, die, state, resolved):
    initial = context["trigger_payload"]["dice_roll_state"]
    original = initial["original_result"]
    spec = dict(original["spec"], roll_type=armour.ROLL + ".reroll",
                reason="Reroll selected dice for " + original["spec"]["reason"])
    face = die["total"]
    require(die["roll_id"].strip() and all(e["payload"]["roll_id"] != die["roll_id"] for e in prefix
            if e["event_type"] == "dice_rolled") and type(face) is int and 1 <= face <= 6
            and digest(die) == digest(dict(spec=spec, source="rng", roll_id=die["roll_id"], values=[face], total=face)),
            "wrong replacement roll or reused identity")
    nested, result = resolved["reroll_request"], resolved["reroll_result"]
    ids = dict(actor_id=A, decision_type="select_dice_reroll", request_id=nested["request_id"])
    permission = dict(owning_player_id=A, eligible_roll_type=armour.ROLL, source_id=use["source_id"],
                      timing_window=context["timing_window_id"], component_selection_policy="whole_roll",
                      allowed_component_selections=None)
    body = dict(roll_id=original["roll_id"], roll_type=armour.ROLL, current_values=original["values"],
                allowed_selections=[[0]], permission=permission,
                command_reroll_context=dict(stratagem_context=context, stratagem_use=use, roll_state=initial))
    options = nested["options"]
    require(len(options) == 2 and distinct([o["option_id"] for o in options])
            and sorted(digest(o["payload"]) for o in options) ==
            sorted(digest(dict(selected_indices=indices)) for indices in ([], [0]))
            and any(o["option_id"] == result["selected_option_id"] and o["payload"]["selected_indices"] == [0]
                    for o in options), "wrong automatic die selection")
    picked = dict(ids, result_id=result["result_id"], selected_option_id=result["selected_option_id"],
                  payload=dict(selected_indices=[0]))
    entry = dict(request_id=ids["request_id"], decision_id=picked["result_id"], selected_indices=[0], replacement_result=die)
    updated = dict(initial, current_total=face, current_values=[face], rerolls=[entry])
    expected = dict(game_id=context["game_id"], player_id=A, battle_round=1, phase="movement", stratagem_use=use,
                    reroll_request=dict(ids, payload=body, options=options), reroll_result=picked, updated_roll_state=updated)
    require(digest(state) == digest(updated) and digest(resolved) == digest(expected), "inconsistent re-roll resolution")


def check_history(events, old, row, view):
    cut = old["offered_revision"] - old["revision"]
    prefix, suffix = events[:cut], events[cut:]
    require(len(prefix) == cut and digest(prefix) == old["events"] and [e["event_type"] for e in suffix] == SUFFIX,
            "changed offer history or expected exactly one paid choice")
    issued, continued = (e["payload"] for e in prefix[-2:])
    record, spend, use, die, state, resolved, closed, resumed, asked = (e["payload"] for e in suffix)
    context = payment(view, old, row, issued, record, spend, use)
    replacement(prefix, context, use, die, state, resolved)
    records = [e["payload"] for e in events if e["event_type"] == "decision_recorded"]
    overwatch, = (u for u in view["public_stratagem_use_records"] if u["player_id"] == B)
    pending = view["pending_decision"]
    require(records[0]["request"]["request_id"] == old["request"] and distinct([r["record_id"] for r in records])
            and distinct([r["request"]["request_id"] for r in records] +
                         [overwatch["request_id"], resolved["reroll_request"]["request_id"], pending["request_id"]])
            and distinct([r["result"]["result_id"] for r in records] +
                         [overwatch["result_id"], resolved["reroll_result"]["result_id"]]),
            "missing or reused decision identity")
    snap.check_reaction(closed, old, record)
    expected = dict(reaction_window=continued["reaction_window"], parent_phase="movement",
                    parent_step=ow.STEP, decision_record=record)
    require(digest(closed) == digest(resumed) == digest(expected) and digest(asked) == digest(ow.decision(pending)),
            "wrong reaction or next request")
    # The earlier model verifier joins the original wound, attack and allocation
    # group. Bind the offered die to Core's resolved replacement state.
    shot, = records[-2]["result"]["payload"]["gathered_group"]["contributions"]
    facts = keep.check_models(view, prefix, suffix[-1], dict(trigger_payload=dict(dice_roll_state=state)), shot)
    allocation.scouts(view)
    limits = pending["interaction"]["constraints"]
    require(len(pending["options"]) == 5 and all(o["label"] == o["option_id"] for o in pending["options"])
            and digest([limits["minimum_selections"], limits["maximum_selections"]]) == digest([1, 1])
            and limits["submission_schema_ref"] == "finite-submission.schema.json", "expected five Scout choices")
    return state["original_result"]["total"], state["current_total"], facts


def verify(saved):
    check_receipt(saved)
    results = {}
    for viewer in PLAYERS:
        old = saved["baseline"][viewer]
        row, view, events = snap.read_view(saved["session_id"], viewer, old)
        results[viewer] = check_history(events, old, row, view)
    require(results[A] == results[B], "players disagree on the public result")
    original, current, _ = results[A]
    return f"Armour die {original} re-rolled to {current}. Both players have 0 CP. A's five Scout choices are unanswered."


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    require(len(args) == 2 and args[0] in ("--prepare", "--verify"), "expected --prepare or --verify and a path")
    preparing = args[0] == "--prepare"
    path = Path(args[1])
    require(path.is_absolute() and re.fullmatch(PREFIX + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected private receipt")
    for actor in ((core.ADMIN, *PLAYERS) if preparing else PLAYERS):
        require(re.fullmatch(r"[!-~]{1,256}", os.environ.get(core.TOKENS[actor], "")), "invalid credentials")
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            saved, summary = prepare()
            json.dump(saved, stream, allow_nan=False)
        print(f"Prepared - {summary} Pay once as A. Leave model selection unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        print(f"PASS - both histories confirm one payment by A. {verify(json.loads(path.read_bytes()))}")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RuntimeError, RecursionError) as error:
        raise SystemExit(f"P5 Overwatch re-roll failed - {type(error).__name__}") from None
