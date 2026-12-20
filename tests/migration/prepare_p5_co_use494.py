"""Paid Counteroffensive on the dedicated 49.4.0 development host at 127.0.0.1:19159.

--prepare stops at A's existing optional response to B's Sweep. Only the client
chooses a target. --verify reads both player histories through A's unanswered
melee declaration. Never resume preparation or retry a mutation.
"""

import argparse
import http.client
import importlib.util
import json
import os
import re
from pathlib import Path

spec = importlib.util.spec_from_file_location("prepare_p5_co494", Path(__file__).with_name("prepare_p5_co494.py"))
co = importlib.util.module_from_spec(spec)
spec.loader.exec_module(co)
A, B = PLAYERS = co.PLAYERS
core, ow, fight, units, digest = co.core, co.ow, co.fight, co.units, co.digest
PREFIX = "p5couse494-"
ENV = "WH_P5COUSE494_DISPOSABLE_SESSION"
EVENTS = ["decision_recorded", "stratagem_target_proposal_accepted", "command_points_spent", "stratagem_used",
          "counteroffensive_activation_selected", "decision_requested", "melee_declaration_requested",
          "reaction_window_continued"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 paid Counteroffensive failed - {reason}")


def prepare():
    # Same two Lords, public Sweep, unpaid offer and independent viewer cursors as the decline check.
    return co.prepare()


def check_receipt(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(co.SESSION, session)
            and os.environ.get(ENV, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong receipt or session")
    for viewer in PLAYERS:
        row = baseline[viewer]
        require(set(row) == {"viewer", "revision", "cursor", "request", "decision", *co.SHARED}
                and row["viewer"] == viewer and type(row["revision"]) is int and row["revision"] > 0
                and row["cursor"].strip() and len(row["cursor"]) <= 2048 and row["request"].strip()
                and all(re.fullmatch(ow.SHA, row[k]) for k in ("decision", "models", "ledgers", "objectives"))
                and set(row["health"]) == set(PLAYERS)
                and all(type(top) is int and type(left) is int and 0 < left <= top
                        for top, left in row["health"].values()), "invalid viewer receipt")
    require(all(digest(baseline[A][k]) == digest(baseline[B][k]) for k in co.SHARED), "inconsistent public receipt")


def check_payment(before, view, spend, use):
    tx = dict(transaction_id=use["command_point_transaction_id"], player_id=A, amount=-2, battle_round=1,
              cap_exempt=False, source_id=use["use_id"], source_kind="stratagem_spend")
    expected = dict(player_id=A, battle_round=1, applied_amount=2, requested_amount=2, status="applied",
                    transaction=tx, insufficient_reason=None, source_kind=tx["source_kind"], source_id=tx["source_id"])
    require(digest(spend) == digest(expected) and digest(view["public_stratagem_use_records"]) == digest([use]),
            "wrong 2 CP debit or public use record")
    ledgers = co.roll.ledger_map(view)
    transactions = ledgers[A]["transactions"]
    require(ledgers[A]["command_points"] == 0 and ledgers[B]["command_points"] == 2
            and transactions and digest(transactions[-1]) == digest(tx)
            and all(t["transaction_id"] != tx["transaction_id"] for t in transactions[:-1]),
            "missing, repeated or incorrect debit")
    # Remove only this debit. Everything else must reproduce this viewer's original two ledgers.
    earlier = dict(ledgers[A], command_points=2, transactions=transactions[:-1])
    require(digest({A: earlier, B: ledgers[B]}) == before["ledgers"], "other CP changes")
    return digest(ledgers)


def check_use(record, accepted, use, game):
    request, result = record["request"], record["result"]
    offered = request["payload"]["proposal_request"]
    context = offered["context"]
    definition = co.counter.check_definition(offered["catalog_record"])
    require(request["decision_type"] == ow.REACTION and offered["proposal_kind"] == ow.KIND
            and offered["target_binding"] is None and offered["effect_selection"] is None
            and context["game_id"] == game and context["player_id"] == A
            and context["trigger_payload"]["eligible_unit_instance_ids"] == [units[A]],
            "different reaction or eligible fighter")
    binding = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=units[A])
    proposal = dict(proposal_kind=ow.KIND, context=context, catalog_record=offered["catalog_record"],
                    target_binding=binding, effect_selection=None)
    fight.choose(record, A, ow.SUBMIT, dict(proposal=proposal))
    ids = dict(request_id=request["request_id"], result_id=result["result_id"])
    require(digest(accepted) == digest(dict(ids, proposal=proposal))
            and fight.distinct([use["use_id"], use["command_point_transaction_id"]]), "wrong accepted proposal")
    expected = dict(ids, use_id=use["use_id"], player_id=A, active_player_id=B, battle_round=1, phase="fight",
                    timing_window_id=context["timing_window_id"], selected_option_id=ow.SUBMIT,
                    stratagem_id="counteroffensive", source_id=definition["source_id"], handler_id=co.counter.HANDLER,
                    target_binding=binding, targeted_unit_instance_ids=[units[A]], affected_unit_instance_ids=[units[A]],
                    command_point_transaction_id=use["command_point_transaction_id"], command_point_cost=2,
                    command_point_modifier_ids=[], command_point_modifier_source_ids=[], effects_resolved=True,
                    effect_selection=None, effect_payload=definition["effect_payload"], unresolved_reason=None)
    require(digest(use) == digest(expected), "wrong Counteroffensive use or target")


def check_activation(game, use, selected):
    source, key = use["source_id"], use["use_id"]
    effect = dict(effect_id=key + ":counteroffensive:fights-first", owner_player_id=A, source_rule_id=source,
                  target_unit_instance_ids=[units[A]], started_battle_round=1, started_phase="fight",
                  expiration=dict(expiration_kind="end_phase", player_id=B, battle_round=1, phase="fight"),
                  effect_payload=dict(effect_kind="fights_first", source_rule_id=source, stratagem_use_id=key))
    # A interrupts in the current band. Core selected its only Fight type on the same request.
    activation = dict(fight.activation(A, use["request_id"], use["result_id"]),
                      ordering_band="fights_first", interrupt_id="counteroffensive:" + key)
    expected = dict(game_id=game, player_id=A, battle_round=1, phase="fight", stratagem_use=use,
                    persisting_effect=effect, activation_selection=activation)
    require(digest(selected) == digest(expected), "wrong fighter, interrupt or Fights First effect")
    return activation


def check_declaration(frame, asked, opened, selection):
    game, req = frame.view["game_id"], frame.request
    require(digest(asked) == digest(frame.issued), "melee request differs from projection")
    # Reuse the two-profile declaration validator without submitting its return value.
    fight.declaration(asked, game, selection)
    expected = dict(game_id=game, battle_round=1, phase="fight", phase_body_status="melee_declaration_required",
                    activation_selection=selection, request_id=req["request_id"], target_unit_instance_ids=[units[B]],
                    available_weapon_count=2)
    ui = req["interaction"]
    limits, variants = ui["constraints"], ui["submission_variants"]
    require(digest(opened) == digest(expected) and ui["schema_version"] == "interaction-descriptor-v2-variants"
            and ui["submission_kind"] == "parameterized" and ui["selected_entity_ids"] == [units[A]]
            and len(variants) == 1 and ui["proposal_kind"] == variants[0]["variant_id"] == "melee_declaration"
            and ui["interaction_kind"] == variants[0]["interaction_kind"] == "weapon_allocation_matrix"
            and ui["required_inputs"] == variants[0]["required_inputs"] == ["weapon_allocations", "target_allocations"]
            and limits["proposal_schema_ref"] == variants[0]["proposal_schema_ref"]
            == "proposal-payload.schema.json#/$defs/melee_declaration"
            and limits["submission_schema_ref"] == "parameterized-submission.schema.json"
            and limits["candidate_option_ids"] == [ow.SUBMIT] and limits["entity_kinds"] == ["attacking_model", "target_unit"],
            "wrong melee opening or interaction")


def check_history(events, before, frame):
    require([event["event_type"] for event in events] == EVENTS, "unexpected Counteroffensive or continuation history")
    after = dict(revision=frame.revision, request=frame.request["request_id"])
    tail = fight.history(events, before, after)
    record, accepted, spend, use, selected, asked, opened, continued = (event["payload"] for event in tail)
    game = frame.view["game_id"]
    check_use(record, accepted, use, game)
    balance = check_payment(before, frame.view, spend, use)
    selection = check_activation(game, use, selected)
    check_declaration(frame, asked, opened, selection)
    reaction = record["request"]["payload"]["reaction_window"]
    expected = dict(parent_phase="fight", parent_step="fight", reaction_window=reaction,
                    decision_record=record, next_request_id=after["request"])
    require(digest(continued) == digest(expected), "wrong reaction continuation")
    return balance


def verify(saved):
    check_receipt(saved)
    session, balances = saved["session_id"], {}
    for viewer in PLAYERS:
        before = saved["baseline"][viewer]
        frame = co.pending(co.read(session, viewer))
        view, req = frame.view, frame.request
        co.pile.impact.check_phase(dict(view, phase=view["current_battle_phase"]), view["game_id"], "fight")
        board = view["battlefield_view"]["authoritative"]
        require(frame.revision > before["revision"] and view["stage"] == "battle" and view["current_setup_step"] is None
                and view["nested_interaction_requests"] == [] and req["is_parameterized"] is True
                and req["actor_id"] == A and req["decision_type"] == fight.MELEE
                and digest(board["models_by_id"]) == before["models"]
                and digest(board["objectives_by_id"]) == before["objectives"]
                and digest(fight.damage.display(view)) == digest(before["health"]),
                "stale request, wrong next choice or changed board or wounds")
        events = ow.multi.viewer_events(session, viewer, before, dict(revision=frame.revision), view)
        balances[viewer] = check_history(events, before, frame)
    require(balances[A] == balances[B], "public CP ledgers disagree")


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(PREFIX + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected a private receipt")
    for actor in (PLAYERS if args.verify else (core.ADMIN, *PLAYERS)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            private = json.dumps(prepare(), allow_nan=False)
            require(len(private.encode()) <= 8192, "oversized receipt")
            stream.write(private)
        print("Use Counteroffensive once as A on the sole eligible Lord. Leave A's melee declaration unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both histories confirm one 2 CP use, unchanged vehicles and A's pending melee declaration.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 paid Counteroffensive failed - {type(error).__name__}") from None
