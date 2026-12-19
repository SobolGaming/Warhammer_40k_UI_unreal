"""Prepare B's seventh Strike hit offer. Verify its decline through the first Wound re-roll opportunity."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

hit = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_melee_hit_roll.py"))))
A, B, core, melee = hit.A, hit.B, hit.core, hit.melee
pile, roll, digest = hit.pile, hit.roll, hit.digest
WOUND = "attack_sequence.wound"
STEP = "attack_sequence_step"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Fight Wound failed — {reason}")


def check_hit(events, game, before, index):
    # The critical step is additional evidence for the same roll, never another attack.
    kinds = ["decision_recorded", "stratagem_window_declined", STEP]
    if len(events) > 3 and events[3]["event_type"] == STEP:
        kinds.append(STEP)
    tail = events[len(kinds):]
    payloads = pile.history(events, before, kinds + [e["event_type"] for e in tail])
    record, declined, step, *critical = payloads[:len(kinds)]
    ctx = hit.check_decline(record, declined, game, before, B)
    trigger = ctx["trigger_payload"]
    state = trigger["dice_roll_state"]
    detail = step["payload"]
    require(ctx["trigger_kind"] == "after_dice_roll" and trigger["roll_type"] == melee.HIT
            and trigger["source_phase"] == "fight" and trigger["affected_unit_instance_id"] == melee.units[B]
            and trigger["roll_id"] == state["original_result"]["roll_id"]
            and digest(trigger["roll_id"]) == before["rolls"][index]
            and digest(ctx["timing_window_id"]) == before["windows"][index]
            and digest(before["request"]) == before["requests"][index]
            and type(state["current_total"]) is int and state["current_total"] == before["face"]
            and digest(detail["roll_state"]) == digest(state), "wrong resolved hit die")
    require(step["step"] == "hit" and digest([step["sequence_id"], detail["weapon_profile_id"]]) == before["strike"]
            and type(step["pool_index"]) is int and step["pool_index"] == 0
            and type(step["attack_index"]) is int and step["attack_index"] == index
            and step["attack_context_id"] == f"{step['sequence_id']}:pool-001:attack-{index + 1:03d}"
            and detail["skipped"] is False and detail["is_psychic_attack"] is False
            and detail["selected_weapon_ability_ids"] == []
            and all(type(detail[k]) is int and detail[k] == before["face"] for k in ("unmodified_roll", "final_roll"))
            and all(type(detail[k]) is int and detail[k] == 0 for k in ("modifier", "capped_modifier"))
            and type(detail["generated_hits"]) is int and detail["generated_hits"] == 1
            and type(detail["successful"]) is bool and detail["critical"] is bool(critical), "wrong Strike hit step")
    if critical:
        require(detail["successful"] and digest(critical[0]) == digest(dict(step, step="critical_hit")),
                "wrong critical hit confirmation")
    return ctx, step, tail


def check_following(asked, request, ctx, before):
    new = asked["payload"]["stratagem_context"]
    require(asked["request_id"].strip() and digest(asked["request_id"]) not in before["requests"]
            and digest(new["timing_window_id"]) not in before["windows"]
            and new["trigger_payload"]["roll_id"] != ctx["trigger_payload"]["roll_id"]
            and request["request_id"] == asked["request_id"], "stale roll opportunity")


def prepare(*, need_defense=False, decline_terror=False):
    captured = {}
    saved = hit.prepare(capture=captured, decline_terror=decline_terror)
    session, baseline = saved["session_id"], saved["baseline"]
    game = session.removeprefix("session-")
    if need_defense and all(baseline[p]["defender_offered"] is False for p in (A, B)):
        raise SystemExit("UNTESTED — no prior A defensive opportunity, stopping before the first hit choice")
    for viewer in (A, B):
        request, dice = captured[viewer]
        row = baseline[viewer]
        require(len(dice) == 7 and digest(roll.decision_fields(request)) == row["decision"]
                and request["request_id"] == row["request"], "wrong initial hit offer")
        row.update(successes=[], rolls=[digest(e["payload"]["roll_id"]) for e in dice],
                   requests=[digest(request["request_id"])],
                   windows=[digest(request["payload"]["stratagem_context"]["timing_window_id"])])
        melee.check_offer(roll.decision_fields(request), game, request, dice[0])

    # Each new projection is checked once and supplies the next command's exact request and revision.
    for index in range(6):
        current = baseline[B]
        request = captured[B][0]
        decline, = (o for o in request["options"] if o["payload"]["submission_kind"] == hit.DECLINE)
        choice = dict(submission_kind="finite_option", option_id=decline["option_id"])
        core.command(session, B, current["revision"], choice, current["request"])
        for viewer in (A, B):
            before, dice = baseline[viewer], captured[viewer][1]
            row, view, request = pile.snapshot(session, viewer, True)
            require(row["rows"] == before["rows"] and row["ledgers"] == before["ledgers"], "board or CP changed")
            events = pile.multi.viewer_events(session, viewer, before, row, view)
            ctx, step, tail = check_hit(events, game, before, index)
            require([e["event_type"] for e in tail] == ["decision_requested"], "unexpected action after hit")
            asked = tail[0]["payload"]
            check_following(asked, request, ctx, before)
            melee.check_offer(asked, game, request, dice[index + 1])
            successes = before["successes"].copy()
            if step["payload"]["successful"]:
                successes.append(step["attack_index"])
            actions = asked["payload"]["opportunity_window"]["legal_actions"]
            use, = (a for a in actions if a["action_kind"] == "reroll")
            row.update(defender_offered=before["defender_offered"], summary=before["summary"], strike=before["strike"], successes=successes, rolls=before["rolls"],
                       requests=[*before["requests"], digest(asked["request_id"])],
                       windows=[*before["windows"], digest(asked["payload"]["stratagem_context"]["timing_window_id"])],
                       face=dice[index + 1]["payload"]["total"], cost=use["cost"][0]["amount"])
            baseline[viewer] = row
            captured[viewer] = (request, dice)
    return saved


def check_wounds(events, step, successes, before):
    # Match the issued Wound dice to Core's successful attacks, preserving their order and any gaps.
    require(len(events) == len(successes) and all(e["event_type"] == "dice_rolled" for e in events),
            "wrong number of Wound dice or additional action")
    seen = set(before["rolls"])
    for event, index in zip(events, successes, strict=True):
        die = event["payload"]
        context = f"{step['sequence_id']}:pool-001:attack-{index + 1:03d}"
        reason = f"Wound roll for {step['payload']['weapon_profile_id']} attack {context}"
        spec = dict(actor_id=B, expression=dict(quantity=1, sides=6, modifier=0), roll_type=WOUND,
                    reason=reason, reroll_forbidden_rule_ids=[])
        key = digest(die["roll_id"])
        require(die["roll_id"].strip() and key not in seen and die["source"] == "rng"
                and digest(die["spec"]) == digest(spec) and type(die["total"]) is int and 1 <= die["total"] <= 6
                and digest(die["values"]) == digest([die["total"]]), "wrong Wound roll or attack binding")
        seen.add(key)


def check_events(events, game, original, request):
    ctx, step, tail = check_hit(events, game, original, 6)
    detail = step["payload"]
    successes = original["successes"].copy()
    if detail["successful"]:
        successes.append(step["attack_index"])
    if not successes:
        kinds = [e["event_type"] for e in tail]
        require("melee_attack_sequence_completed" in kinds and "dice_rolled" not in kinds
                and "decision_recorded" not in kinds, "unexpected continuation after all misses")
        return None
    require(tail and tail[-1]["event_type"] == "decision_requested", "missing Wound offer")
    check_wounds(tail[:-1], step, successes, original)
    asked = tail[-1]["payload"]
    check_following(asked, request, ctx, original)
    melee.check_offer(asked, game, request, tail[0], roll_type=WOUND)
    actions = asked["payload"]["opportunity_window"]["legal_actions"]
    use, = (a for a in actions if a["action_kind"] == "reroll")
    result = "critical hit" if detail["critical"] else "hit" if detail["successful"] else "miss"
    return dict(face=tail[0]["payload"]["total"], cost=use["cost"][0]["amount"], result=result)


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[0-9a-f]{32}", session) and set(baseline) == {A, B}, "invalid session")
    game = session.removeprefix("session-")
    outcomes = {}
    for viewer in (A, B):
        before = baseline[viewer]
        successes = before["successes"]
        for field in ("rolls", "windows", "requests"):
            ids = before[field]
            require(isinstance(ids, list) and len(ids) == len(set(ids)) == 7
                    and all(re.fullmatch(r"[0-9a-f]{64}", v) for v in ids), "invalid hit identities")
        require(type(before["revision"]) is int and before["revision"] >= 0 and before["cursor"].strip()
                and before["request"].strip() and type(before["face"]) is int and 1 <= before["face"] <= 6
                and type(before["cost"]) is int and before["cost"] == 1
                and isinstance(successes, list) and all(type(i) is int and 0 <= i < 6 for i in successes)
                and successes == sorted(set(successes))
                and all(re.fullmatch(r"[0-9a-f]{64}", before[k]) for k in ("rows", "ledgers", "decision", "strike")),
                "invalid receipt")
        # The exceptional all-miss path can move on to a different decision family.
        revision, view = core.projection(session, viewer)
        require(type(revision) is int and revision > before["revision"] and view["viewer_player_id"] == viewer
                and view["game_id"] == game and re.fullmatch(r"[0-9a-f]{64}", view["projection_state_hash"])
                and digest(view["battlefield_view"]["authoritative"]["models_by_id"]) == before["rows"]
                and digest(roll.ledger_map(view)) == before["ledgers"], "stale projection, board or CP change")
        events = pile.multi.viewer_events(session, viewer, before, dict(revision=revision), view)
        request = view["pending_decision"]
        outcomes[viewer] = check_events(events, game, before, request)
        if outcomes[viewer] is not None:
            pile.impact.check_phase({**view, "phase": view["current_battle_phase"]}, game, "fight")
            require(view["stage"] == "battle" and view["current_setup_step"] is None and view["pending_proposal"] is None
                    and request["schema_version"] == "decision-request-view-v6-viewer-identities", "wrong Fight projection")
    require(outcomes[A] == outcomes[B], "players disagree on hit resolution or Wound offer")
    if outcomes[B] is None:
        raise SystemExit("UNTESTED — all seven attacks missed, no Wound offer")
    return outcomes[B]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    require(path.is_absolute() and re.fullmatch(r"p5wound-[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected an absolute private Wound receipt path")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        result = verify(json.loads(path.read_bytes()))
        print("PASS — last attack {result}, first Wound face {face}, cost {cost} CP".format(**result))
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    row = saved["baseline"][B]
    print(json.dumps({"face": row["face"], "cost": row["cost"]}))


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Fight Wound failed — {type(error).__name__}") from None
