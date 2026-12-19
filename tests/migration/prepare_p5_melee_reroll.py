"""Prepare the first Wound offer. Check one B Command Re-roll up to A's first invulnerable save offer."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

wound = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_fight_wound.py"))))
A, B, core, melee = wound.A, wound.B, wound.core, wound.melee
pile, roll, digest = wound.pile, wound.roll, wound.digest
WOUND, STEP = wound.WOUND, wound.STEP
SAVE = "attack_sequence.save.invulnerable"
PREFIX = ["decision_recorded", "command_points_spent", "stratagem_used", "dice_rolled",
          "dice_reroll_resolved", "command_reroll_resolved"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 melee re-roll failed — {reason}")


def prepare(*, decline_terror=False):
    saved = wound.prepare(need_defense=True, decline_terror=decline_terror)
    session, baseline = saved["session_id"], saved["baseline"]
    game = session.removeprefix("session-")
    if all(baseline[p]["defender_offered"] is False for p in (A, B)):
        raise SystemExit("UNTESTED — no prior A defensive opportunity, stopping before the last hit")
    require(all(baseline[p]["defender_offered"] is True for p in (A, B)), "inconsistent defender availability")
    current, _, request = pile.snapshot(session, B, True)
    require(all(digest(current[k]) == digest(baseline[B][k]) for k in (
        "revision", "request", "decision", "rows", "ledgers")), "stale seventh hit")
    decline, = (o for o in request["options"] if o["option_id"] == melee.DECLINE)
    choice = dict(submission_kind="finite_option", option_id=decline["option_id"])
    core.command(session, B, current["revision"], choice, current["request"])
    if not baseline[B]["successes"]:
        wound.verify(saved)  # Classify the exceptional all-miss continuation before expecting a Wound.
    outcomes = {}
    for viewer in (A, B):
        before = baseline[viewer]
        row, view, request = pile.snapshot(session, viewer, True)
        require(row["rows"] == before["rows"] and row["ledgers"] == before["ledgers"], "board or CP changed")
        events = pile.multi.viewer_events(session, viewer, before, row, view)
        outcome = wound.check_events(events, game, before, request)
        require(outcome is not None, "missing Wound opportunity")
        indices = before["successes"].copy()
        if events[2]["payload"]["payload"]["successful"]:
            indices.append(6)
        dice = [e["payload"] for e in events if e["event_type"] == "dice_rolled"]
        row.update(summary=before["summary"], strike=before["strike"], indices=indices,
                   wounds=[digest(die) for die in dice], face=outcome["face"], cost=outcome["cost"])
        baseline[viewer] = row
        outcomes[viewer] = (outcome, before["strike"], indices, [d["total"] for d in dice])
    require(outcomes[A] == outcomes[B], "players disagree on the Wound batch")
    return saved


def check_spend(record, spend, use, game, before, ledgers):
    issued, result = record["request"], record["result"]
    ctx = issued["payload"]["stratagem_context"]
    pile.impact.check_phase(ctx, game, "fight")
    pick, = (o for o in issued["options"] if o["payload"]["submission_kind"] == melee.USE)
    expected = dict(request_id=before["request"], result_id=result["result_id"], actor_id=B, decision_type=melee.USE,
                    selected_option_id=pick["option_id"], payload=pick["payload"])
    require(issued["actor_id"] == ctx["player_id"] == B and issued["decision_type"] == melee.USE
            and record["record_id"].strip() and result["result_id"].strip()
            and digest(result) == digest(expected), "wrong recorded Wound choice")
    definition = pick["payload"]["catalog_record"]["definition"]
    tx = dict(transaction_id=use["command_point_transaction_id"], player_id=B, amount=-1, battle_round=1,
              cap_exempt=False, source_id=use["use_id"], source_kind="stratagem_spend")
    paid = dict(player_id=B, battle_round=1, applied_amount=1, requested_amount=1, status="applied", transaction=tx,
                insufficient_reason=None, source_kind=tx["source_kind"], source_id=tx["source_id"])
    expected_use = dict(active_player_id=B, player_id=B, battle_round=1, phase="fight", use_id=use["use_id"],
                        request_id=result["request_id"], result_id=result["result_id"],
                        timing_window_id=ctx["timing_window_id"], selected_option_id=pick["option_id"],
                        stratagem_id="command-reroll", source_id=definition["source_id"],
                        handler_id=definition["handler_id"], target_binding=pick["payload"]["target_binding"],
                        targeted_unit_instance_ids=[melee.units[B]], affected_unit_instance_ids=[melee.units[B]],
                        command_point_transaction_id=tx["transaction_id"], command_point_cost=1,
                        command_point_modifier_ids=[], command_point_modifier_source_ids=[], effects_resolved=True,
                        effect_selection=None, effect_payload=None, unresolved_reason=None)
    require(use["use_id"].strip() and tx["transaction_id"].strip() and digest(use) == digest(expected_use)
            and digest(spend) == digest(paid), "wrong CP spend, window or effect")
    b = ledgers[B]
    earlier = dict(b, command_points=b["command_points"] + 1, transactions=b["transactions"][:-1])
    require(type(b["command_points"]) is int and b["command_points"] >= 0 and b["transactions"]
            and digest(b["transactions"][-1]) == digest(tx) and tx["transaction_id"] not in {
                t["transaction_id"] for t in earlier["transactions"]}
            and digest({A: ledgers[A], B: earlier}) == before["ledgers"], "expected one new B debit and unchanged A")
    return ctx


def check_replacement(ctx, use, replacement, state, command, game, before):
    trigger = ctx["trigger_payload"]
    initial = trigger["dice_roll_state"]
    old = initial["original_result"]
    face = replacement["total"]
    spec = dict(old["spec"], roll_type=WOUND + ".reroll", reason="Reroll selected dice for " + old["spec"]["reason"])
    require(trigger["roll_type"] == WOUND and trigger["roll_id"] == old["roll_id"]
            and digest(old) == before["wounds"][0] and digest(initial["current_total"]) == digest(before["face"])
            and replacement["roll_id"].strip() and replacement["source"] == "rng"
            and type(face) is int and 1 <= face <= 6 and digest(replacement["values"]) == digest([face])
            and digest(replacement["spec"]) == digest(spec), "wrong original or replacement Wound die")
    require(command["game_id"] == game and command["phase"] == "fight"
            and type(command["battle_round"]) is int and command["battle_round"] == 1
            and command["player_id"] == B and digest(command["stratagem_use"]) == digest(use)
            and digest(command["updated_roll_state"]) == digest(state), "wrong Command Re-roll resolution")
    # Core supplies the single-die selection inside the resolution, with no second client command.
    issued, result = command["reroll_request"], command["reroll_result"]
    details = issued["payload"]
    nested = dict(stratagem_context=ctx, stratagem_use=use, roll_state=initial)
    picked, = (o for o in issued["options"] if o["option_id"] == result["selected_option_id"])
    permission = dict(owning_player_id=B, eligible_roll_type=WOUND, source_id=use["source_id"],
                      timing_window=ctx["timing_window_id"], component_selection_policy="whole_roll",
                      allowed_component_selections=None)
    require(issued["actor_id"] == result["actor_id"] == B and digest(details["permission"]) == digest(permission)
            and issued["decision_type"] == result["decision_type"] == roll.PICK
            and issued["request_id"].strip() and issued["request_id"] == result["request_id"] != before["request"]
            and result["result_id"].strip() and result["result_id"] != use["result_id"]
            and details["roll_type"] == WOUND and details["roll_id"] == old["roll_id"]
            and digest(details["command_reroll_context"]) == digest(nested)
            and digest(details["current_values"]) == digest([before["face"]])
            and digest(details["allowed_selections"]) == digest([[0]])
            and digest(result["payload"]) == digest(picked["payload"]) == digest(dict(selected_indices=[0])),
            "wrong nested die selection")
    entry = dict(request_id=issued["request_id"], decision_id=result["result_id"],
                 selected_indices=[0], replacement_result=replacement)
    updated = dict(initial, current_total=face, current_values=[face], rerolls=[entry])
    require(digest(state) == digest(updated), "inconsistent replacement state")


def check_steps(tail, before, state, seen):
    # Bind each step to the ordered original batch. Only the first die acquired a replacement.
    summaries, successful = [], []
    for position, index in enumerate(before["indices"]):
        require(tail and tail[0]["event_type"] == STEP, "missing Wound step")
        step = tail.pop(0)["payload"]
        sequence, detail = step["sequence_id"], step["payload"]
        context = f"{sequence}:pool-001:attack-{index + 1:03d}"
        current = detail["roll_state"]
        old = current["original_result"]
        require(digest(old) == before["wounds"][position] and old["roll_id"] not in seen,
                "stale or reordered Wound die")
        seen.add(old["roll_id"])
        expected = state if not position else dict(original_result=old, current_total=old["total"],
                                                   current_values=old["values"], rerolls=[], result_override=None)
        face = expected["current_total"]
        require(step["step"] == "wound" and digest([sequence, detail["weapon_profile_id"]]) == before["strike"]
                and step["attack_context_id"] == context and type(step["pool_index"]) is int and step["pool_index"] == 0
                and type(step["attack_index"]) is int and step["attack_index"] == index
                and digest(current) == digest(expected) and detail["skipped"] is False
                and detail["is_psychic_attack"] is False and detail["selected_weapon_ability_ids"] == []
                and all(type(detail[k]) is int and detail[k] == face for k in ("unmodified_roll", "final_roll"))
                and all(type(detail[k]) is int and detail[k] == 0 for k in ("modifier", "capped_modifier"))
                and all(type(detail[k]) is int for k in (
                    "strength", "toughness", "target_number", "critical_threshold"))
                and all(type(detail[k]) is bool for k in ("successful", "critical", "critical_is_threshold")),
                "invalid Wound result")
        if detail["critical"]:
            require(detail["successful"] and tail and tail[0]["event_type"] == STEP
                    and digest(tail.pop(0)["payload"]) == digest(dict(step, step="critical_wound")),
                    "wrong critical Wound confirmation")
        if detail["successful"]:
            successful.append(context)
        summaries.append(dict(detail, original_face=old["total"], roll_state=None))
    return sequence, successful, summaries


def check_saves(tail, sequence, contexts, seen, game, request, ctx, command):
    require([e["event_type"] for e in tail] == [STEP, *(["dice_rolled"] * len(contexts)), "decision_requested"],
            "unexpected events before A's save")
    allocation = tail[0]["payload"]
    detail = allocation["payload"]
    group, scope = detail["allocation_group"], detail["allocation_context"]
    model = pile.rect.MODELS[A]
    require(all(type(allocation[k]) is int and allocation[k] == 0 for k in ("pool_index", "attack_index"))
            and allocation["step"] == "allocate" and allocation["sequence_id"] == sequence
            and allocation["attack_context_id"] == sequence + ":pool-001:grouped"
            and detail["forced"] is True and detail["grouped_save_before_allocation"] is True
            and detail["attack_context_ids"] == contexts and digest(detail["allocation_groups"]) == digest([group])
            and detail["allocation_order_group_ids"] == [group["group_id"]]
            and group["target_unit_instance_id"] == scope["target_unit_instance_id"] == melee.units[A]
            and scope["alive_model_ids"] == group["model_ids"] == [model], "wrong save allocation")
    faces = []
    for event, context in zip(tail[1:-1], contexts, strict=True):
        die = event["payload"]
        spec = dict(actor_id=A, roll_type=SAVE, expression=dict(quantity=1, sides=6, modifier=0),
                    reason=f"invulnerable save for {model} from {context}", reroll_forbidden_rule_ids=[])
        require(die["roll_id"].strip() and die["roll_id"] not in seen and die["source"] == "rng"
                and digest(die["spec"]) == digest(spec) and type(die["total"]) is int and 1 <= die["total"] <= 6
                and digest(die["values"]) == digest([die["total"]]), "wrong invulnerable save die")
        seen.add(die["roll_id"])
        faces.append(die["total"])
    asked = tail[-1]["payload"]
    require(asked["request_id"].strip() and asked["request_id"] not in (
        command["stratagem_use"]["request_id"], command["reroll_request"]["request_id"])
        and asked["payload"]["stratagem_context"]["timing_window_id"] != ctx["timing_window_id"], "stale save offer")
    melee.check_offer(asked, game, request, tail[1], roll_type=SAVE, actor=A)
    return faces


def check_events(events, game, before, request, ledgers):
    kinds = [e["event_type"] for e in events]
    require(kinds[:6] == PREFIX, "expected one paid Command Re-roll")
    record, spend, use, replacement, state, command, *_ = pile.history(events, before, kinds)
    ctx = check_spend(record, spend, use, game, before, ledgers)
    check_replacement(ctx, use, replacement, state, command, game, before)
    seen = {replacement["roll_id"]}
    tail = events[6:]
    sequence, contexts, steps = check_steps(tail, before, state, seen)
    if not contexts:
        kinds = [e["event_type"] for e in tail]
        require(kinds.count("attack_sequence_completed") == kinds.count("melee_attack_sequence_completed") == 1
                and tail[kinds.index("attack_sequence_completed")]["payload"]["sequence_id"] == sequence
                and kinds.count("decision_requested") == 1 and not set(kinds).intersection(PREFIX + [STEP])
                and digest(tail[kinds.index("decision_requested")]["payload"]) == digest(roll.decision_fields(request)),
                "unexpected resolution after all Wounds failed")
        saves = []
    else:
        saves = check_saves(tail, sequence, contexts, seen, game, request, ctx, command)
    first = steps[0]
    result = "critical wound" if first["critical"] else "wound" if first["successful"] else "failed wound"
    return dict(face=replacement["total"], result=result, save=saves[0] if saves else None,
                evidence=digest([steps, saves, spend, ledgers]))


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[0-9a-f]{32}", session) and set(baseline) == {A, B}, "invalid session")
    game = session.removeprefix("session-")
    outcomes = {}
    for viewer in (A, B):
        before = baseline[viewer]
        ids, indices = before["wounds"], before["indices"]
        require(type(before["revision"]) is int and before["revision"] >= 0 and before["cursor"].strip()
                and before["request"].strip() and type(before["face"]) is int and 1 <= before["face"] <= 6
                and type(before["cost"]) is int and before["cost"] == 1 and isinstance(ids, list)
                and isinstance(indices, list) and indices == sorted(set(indices)) and all(
                    type(i) is int and 0 <= i < 7 for i in indices)
                and len(indices) == len(ids) == len(set(ids)) > 0
                and all(re.fullmatch(r"[0-9a-f]{64}", v) for v in [
                    *ids, before["strike"], before["decision"], before["rows"], before["ledgers"]]), "invalid receipt")
        revision, view = core.projection(session, viewer)
        request = view["pending_decision"]
        require(type(revision) is int and revision > before["revision"] and view["viewer_player_id"] == viewer
                and view["game_id"] == game and re.fullmatch(r"[0-9a-f]{64}", view["projection_state_hash"])
                and digest(view["battlefield_view"]["authoritative"]["models_by_id"]) == before["rows"]
                and request["schema_version"] == "decision-request-view-v6-viewer-identities",
                "wrong board or projection")
        events = pile.multi.viewer_events(session, viewer, before, dict(revision=revision), view)
        outcomes[viewer] = check_events(events, game, before, request, roll.ledger_map(view))
        if outcomes[viewer]["save"] is not None:
            pile.impact.check_phase({**view, "phase": view["current_battle_phase"]}, game, "fight")
            require(view["stage"] == "battle" and view["current_setup_step"] is None
                    and view["pending_proposal"] is None, "wrong Fight projection")
    require(outcomes[A] == outcomes[B], "players disagree on Wounds, saves or spend")
    if outcomes[B]["save"] is None:
        raise SystemExit("UNTESTED — no successful Wounds, no A save offer")
    return {key: outcomes[B][key] for key in ("face", "result", "save")}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    require(path.is_absolute() and re.fullmatch(r"p5reroll-[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected an absolute private Wound re-roll receipt path")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        result = verify(json.loads(path.read_bytes()))
        print("PASS — replacement face {face}, {result}, B spent 1 CP, first A save face {save}".format(**result))
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    private = json.dumps(saved)
    require(len(private) <= 8192, "oversized receipt")
    with path.open("x", encoding="utf-8") as stream:
        stream.write(private)
    row = saved["baseline"][B]
    print(json.dumps({"face": row["face"], "cost": row["cost"]}))


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 melee re-roll failed — {type(error).__name__}") from None
