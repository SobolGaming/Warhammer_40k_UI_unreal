"""Prepare A's Frenzied Resilience offer. Verify a paid answer through B's first unanswered Sweep hit."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

here = Path(__file__).parent
sweep = SimpleNamespace(**runpy.run_path(str(here / "prepare_engaged_sweep.py")))
scores = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_score_order.py")))
fight, melee, roll, core = sweep.fight, sweep.melee, sweep.roll, sweep.core
A, B, digest, same, units = sweep.A, sweep.B, sweep.digest, sweep.same, sweep.units
SOURCE = "40k.app:world-eaters:berzerker-warband:frenzied-resilience"
KINDS = ["decision_recorded", "command_points_spent", "stratagem_used", "rule_execution_effect_applied",
         *melee.AUTO, *melee.AUTO, *(["dice_rolled"] * 19), "decision_requested"]
BOARD = ("health", "objectives", "rows", "vp", "totals")


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Frenzied Resilience failed — {reason}")


def check_rule(option):
    definition = option["payload"]["catalog_record"]["definition"]
    rule = definition["effect_payload"]["rule_ir"]
    clause, = rule["clauses"]
    effect, = clause["effects"]
    duration = clause["duration"]
    require(definition["handler_id"] == "generic:rule-ir" and definition["source_id"] == rule["source_id"] == SOURCE
            and rule["rule_id"] == SOURCE + ":rule" and re.fullmatch(r"[a-f0-9]{64}", rule["ir_hash"])
            and clause["clause_id"] == "incoming-attack-damage" and clause["target"]["kind"] == "this_unit"
            and effect["kind"] == "modify_characteristic" and duration["kind"] == "until_timing_endpoint",
            "unexpected defensive effect")
    for part, values in ((effect, dict(attack_role="target", characteristic="damage", delta=-1,
                                       apply_on_attack_allocation=True)), (duration, dict(endpoint="phase", boundary="end"))):
        params = part["parameters"]
        require(len(params) == len(values), "missing or duplicate parameter")
        same({p["key"]: p["value"] for p in params}, values, "wrong modifier or duration")
    return definition


def prepare():
    # The fixture answers B's declaration. Only the client can answer A's offer.
    saved = melee.prepare(decline_terror=True)
    defense, declarations = sweep.open_defense(saved["session_id"], saved["baseline"])
    baseline = {}
    for viewer, frame in defense.items():
        check_rule(sweep.use_option(frame))
        _, weapon = declarations[viewer]
        points = scores.score_baseline(frame.view)
        require(points["command"][B] >= 1, "expected B to have a Command Re-roll available")
        baseline[viewer] = dict(frame.row, weapon=weapon, **points)
    same(baseline[A]["totals"], baseline[B]["totals"], "different public VP")
    return dict(session_id=saved["session_id"], baseline=baseline)


def check_use(game, option, use, effect):
    definition = check_rule(option)
    context = option["payload"]["context"]
    rule = definition["effect_payload"]["rule_ir"]
    clause, = rule["clauses"]
    same(use, dict(active_player_id=B, player_id=A, battle_round=1, phase="fight", use_id=use["use_id"],
                   request_id=use["request_id"], result_id=use["result_id"], selected_option_id=option["option_id"],
                   timing_window_id=context["timing_window_id"], stratagem_id=sweep.RESILIENCE, source_id=SOURCE,
                   handler_id=definition["handler_id"], target_binding=option["payload"]["target_binding"],
                   targeted_unit_instance_ids=[units[A]], affected_unit_instance_ids=[units[A]],
                   command_point_transaction_id=use["command_point_transaction_id"], command_point_cost=2,
                   command_point_modifier_ids=[], command_point_modifier_source_ids=[], effects_resolved=True,
                   unresolved_reason=None, effect_selection=None, effect_payload=definition["effect_payload"]),
         "wrong stratagem timing, effect or target")
    trigger = dict(context["trigger_payload"], stratagem_id=sweep.RESILIENCE, stratagem_use_id=use["use_id"],
                   effect_selection=None, stratagem_context=context)
    scope = dict(game_id=game, player_id=A, active_player_id=B, battle_round=1, phase="fight", target_player_id=A,
                 source_unit_instance_id=units[A], source_model_instance_id=None, source_keywords=[],
                 timing_window_id=context["timing_window_id"], target_unit_instance_ids=[units[A]],
                 trigger_payload=trigger, record_persisting_effects=True)
    same(effect, dict(effect_kind="generic_rule_execution", rule_id=rule["rule_id"], source_id=SOURCE,
                      rule_ir_hash=rule["ir_hash"], clause_id=clause["clause_id"], effect_index=0,
                      source_span=clause["source_span"], target=clause["target"], target_unit_instance_ids=[units[A]],
                      duration=clause["duration"], effect=clause["effects"][0], context=scope),
         "the recorded modifier does not match this attack")
    return context["trigger_payload"]["attack_sequence_id"]


def check_events(events, game, before, row, view, request):
    require([e["event_type"] for e in events] == KINDS, "expected one payment, two automatic choices and 19 hit dice")
    tail = fight.history(events, before, row)
    recorded = tail[0]["payload"]["request"]
    # Restore the previous public balances only for comparison with the receipt.
    # check_resilience checks the full new transaction, spend, use and decision.
    ledgers = roll.ledger_map(view)
    current = ledgers[A]
    ledgers[A] = dict(current, command_points=current["command_points"] + 2, transactions=current["transactions"][:-1])
    require(digest(ledgers) == before["ledgers"], "earlier CP changed")
    same({p: ledger["command_points"] for p, ledger in ledgers.items()}, before["command"], "wrong opening CP")
    defense = SimpleNamespace(request=recorded, row=before, view=dict(public_command_point_ledgers=list(ledgers.values())))
    dice = sweep.check_resilience(defense, SimpleNamespace(events=tail, view=view))
    sequence = check_use(game, sweep.use_option(defense), tail[2]["payload"], tail[3]["payload"])
    weapon = before["weapon"]
    require(weapon["weapon_profile_id"].endswith(":sweep")
            and weapon["target_allocations"] == [dict(target_unit_instance_id=units[A], attacks=19)],
            "wrong Sweep declaration")
    for start, kind in ((4, melee.TARGET), (7, melee.GROUP)):
        melee.check_automatic(*(e["payload"] for e in tail[start:start + 3]), game, sequence, kind, weapon, attacks=19)
    hits = fight.batch(dice, fight.HIT, B, sequence, weapon["weapon_profile_id"], range(19), set())
    require(not dice and row["decision"] == digest(tail[-1]["payload"]), "unexpected rolls or stale first hit")
    melee.check_offer(tail[-1]["payload"], game, request, hits[0][1])
    return [event["payload"]["total"] for _, event in hits]


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[0-9a-f]{32}", session) and set(baseline) == {A, B}, "invalid session")
    final, hits = {}, {}
    for viewer in (A, B):
        before = baseline[viewer]
        require(type(before["revision"]) is int and before["revision"] >= 0 and before["cursor"].strip()
                and before["request"].strip() and all(re.fullmatch(r"[a-f0-9]{64}", before[k])
                for k in ("objectives", "rows", "decision", "ledgers", "vp")), "invalid receipt")
        row, view, request = fight.snapshot(session, viewer)
        require(view["battle_round"] == 1 and request["actor_id"] == B and request["decision_type"] == melee.USE
                and row["revision"] > before["revision"] and row["request"] != before["request"],
                "expected B's new hit request in Fight")
        current = dict(row, **scores.score_baseline(view))
        for field in BOARD:
            same(current[field], before[field], "board, wounds or VP changed")
        events = sweep.pile.multi.viewer_events(session, viewer, before, row, view)
        hits[viewer] = check_events(events, view["game_id"], before, row, view, request)
        final[viewer] = current
    fight.compare_views(final, hits)
    same(final[A]["totals"], final[B]["totals"], "different final VP")
    return dict(baseline=final), hits[B][0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    require(path.is_absolute() and re.fullmatch(r"p5resilience-[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected an absolute private Resilience receipt path")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        result, first = verify(json.loads(path.read_bytes()))
        print(f"PASS — {scores.public_points(result)}. Both histories confirm one 2 CP spend for Frenzied Resilience. "
              f"B's first Sweep hit die is {first}. Command Re-roll remains unanswered.")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    private = json.dumps(saved)
    require(len(private.encode("utf-8")) <= 8192, "oversized receipt")
    with path.open("x", encoding="utf-8") as stream:
        stream.write(private)
    print(f"Public scores before Frenzied Resilience — {scores.public_points(saved)}.")
    print("Prepared A's offer. Use Frenzied Resilience once and leave B's first Command Re-roll unanswered.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Frenzied Resilience failed — {type(error).__name__}") from None
