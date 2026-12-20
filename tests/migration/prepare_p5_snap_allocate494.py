"""Allocate one kept Fire Overwatch die on dedicated Core 49.4.0 at 127.0.0.1:19159.

--prepare uses up to ten fresh two-rifle games. A declines exactly once on
the first single save. In Unreal choose A's Scout at (1, 39) once and stop.
--verify reads both histories through the next unanswered request.
Use an absolute .local/p5allocate494-<32 lowercase hex>.json private receipt.
Never retry a command.
"""

import http.client
import json
import os
import re
import runpy
import sys
from collections import deque
from pathlib import Path
from types import SimpleNamespace

keep = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_snap_keep494.py"))))
armour, order, snap, ow, core, digest = keep.armour, keep.order, keep.snap, keep.ow, keep.core, keep.digest
A, B = PLAYERS = keep.PLAYERS
PREFIX, VARIABLE = "p5allocate494-", "WH_P5ALLOCATE494_DISPOSABLE_SESSION"
POSITION = (1, 39)
HASHES = ("vp", "cp", "uses", "models", "events")


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Overwatch allocation failed - {reason}")


def scouts(view, remaining=2):
    """Check both deployed units in this player's namespace and locate the intended Scout."""
    groups = snap.use.board(view, moved=True)
    selected, = (key for key, xy in groups[A].items() if xy == POSITION)
    for player, unit in ((A, snap.TARGET), (B, snap.SHOOTER)):
        for model in groups[player]:
            display = view["model_display_by_id"][model]
            expected = remaining if model == selected else 2
            require(display["model_instance_id"] == model and display["unit_instance_id"] == unit
                    and display["visible_status"] == "visible" and type(display["starting_wounds"]) is int
                    and display["starting_wounds"] == 2 and type(display["wounds_remaining"]) is int
                    and display["wounds_remaining"] == expected, "wrong Scout identity, visibility or wounds")
    return selected


def single_save(pair):
    # capture checks both complete histories, including the automatic rifle when needed.
    # Only verified different outcomes can consume another game.
    captured = armour.capture(pair)
    if captured is None:
        return None
    offers, _ = captured
    saved = keep.receipt(dict(pair, groups=pair["baseline"], baseline=offers))
    keep.check_receipt(saved)
    session = pair["session_id"]
    row, view, events = snap.read_view(session, A, saved["baseline"][A])
    require(offers[A] == dict(revision=row["revision"], projection=digest(view), events=digest(events)),
            "changed offer before decline")
    face, count, automatic = armour.check_offer(view, events)
    if count == 2:
        return None
    scouts(view)
    request = view["pending_decision"]
    decline, = (o for o in request["options"] if o["option_id"] == armour.DECLINE)
    body = dict(submission_kind="finite_option", option_id=decline["option_id"])
    ow.command(session, A, row["revision"], body, request["request_id"], prefix=PREFIX)

    checked = keep.verify(saved, capture=True)
    baseline = {}
    for viewer in PLAYERS:
        current, view, events = checked[viewer]
        request = view["pending_decision"]
        limits = request["interaction"]["constraints"]
        require(request["decision_type"] == order.ALLOCATE and len(request["options"]) == 5
                and scouts(view) in request["payload"]["legal_model_ids"]
                and all(o["label"] == o["option_id"] for o in request["options"])
                and digest([limits["minimum_selections"], limits["maximum_selections"]]) == digest([1, 1])
                and limits["submission_schema_ref"] == "finite-submission.schema.json",
                "expected a single choice among five Scouts")
        # Retain the group cursor to re-read the checked prefix. No dice, raw
        # decisions, seed or credentials belong in the receipt.
        old = saved["baseline"][viewer]
        baseline[viewer] = dict(viewer=viewer, revision=old["revision"], cursor=old["cursor"],
                                vp=old["vp"], cp=old["cp"], uses=old["uses"], models=old["models"],
                                request=current["request"], allocated_revision=current["revision"], events=digest(events))
    source = "automatic second rifle" if automatic else "selected rifle"
    return dict(pair, baseline=baseline), f"Armour die {face} kept ({source}). A's five Scouts have 2 wounds each."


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
    raise SystemExit("P5 Overwatch allocation stopped after ten games without a single save.")


def check_receipt(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "rifles", "baseline"}
            and re.fullmatch(snap.use.SESSION, session) and os.environ.get(VARIABLE, session) == session
            and saved["version"] == ow.VERSION and saved["build"] == ow.BUILD
            and type(saved["rifles"]) is int and saved["rifles"] == 2 and set(baseline) == set(PLAYERS),
            "wrong session or receipt")
    for viewer, row in baseline.items():
        require(set(row) == {"viewer", "revision", "cursor", "request", "allocated_revision", *HASHES}
                and row["viewer"] == viewer and type(row["revision"]) is type(row["allocated_revision"]) is int
                and 0 < row["revision"] < row["allocated_revision"] and row["request"].strip()
                and row["cursor"].strip() and len(row["cursor"]) <= 2048
                and all(re.fullmatch(ow.SHA, row[k]) for k in HASHES), "invalid viewer receipt")


def check_selection(queue, issued, selected):
    record = order.take(queue, "decision_recorded")["payload"]
    option, = (o for o in issued["options"] if o["option_id"] == selected)
    result = dict(actor_id=A, request_id=issued["request_id"], result_id=record["result"]["result_id"],
                  decision_type=order.ALLOCATE, selected_option_id=option["option_id"], payload=option["payload"])
    require(option["payload"] == dict(submission_kind=order.ALLOCATE, selected_model_id=selected)
            and digest(record) == digest(dict(record_id=record["record_id"], request=issued, result=result)),
            "wrong Scout, request, option, actor or result")


def check_pair(queue, payload, selected):
    # Follow Core's save result. Do not predict the save from the original face.
    attack, die = payload["attack_context"], payload["save_die"]
    sequence, pool, index = attack["sequence_id"], attack["pool_index"], attack["attack_index"]
    save = order.step(queue, "save", sequence, pool, index)
    damage = order.step(queue, "damage", sequence, pool, index)
    detail = save["payload"]
    face, passed = die["value"], detail["successful"]
    option = detail["option"]
    rule = detail["resolution_rule"]
    require(save["attack_context_id"] == attack["attack_context_id"]
            and detail["weapon_profile_id"] == snap.RIFLE and detail["allocated_model_id"] == selected
            and detail["allocation_group_id"] == payload["allocation_group"]["group_id"]
            and detail["save_kind"] == option["save_kind"] == "armour"
            and digest(detail["roll_state"]) == digest(die["roll_state"])
            and type(detail["unmodified_roll"]) is int and detail["unmodified_roll"] == face
            and type(detail["target_number"]) is type(option["characteristic_target_number"]) is int
            and detail["target_number"] == option["characteristic_target_number"]
            and type(detail["final_roll"]) is int and type(passed) is bool
            and rule in (("armour_save",) if passed else ("failed", "unmodified_1"))
            and sum(digest(o) == digest(option) for o in detail["save_options"]) == 1,
            "wrong attack, kept die, armour save or recipient")
    throw = {k: detail[k] for k in ("save_kind", "target_number", "roll_state", "unmodified_roll", "final_roll",
                                     "successful", "resolution_rule", "option")}
    application = mitigation = None
    if not passed:
        application = dict(target_unit_instance_id=snap.TARGET, model_instance_id=selected, damage_kind="normal",
                           requested_damage=1, wounds_lost=1, excess_damage_lost=0, starting_wounds_remaining=2,
                           final_wounds_remaining=1, destroyed=False)
        mitigation = dict(ignored_wounds=0, requested_wounds=1, remaining_wounds=1, rolls=[], source=None)
    outcome = dict(weapon_profile_id=snap.RIFLE, saving_throw=throw, damage_application=application, feel_no_pain=mitigation)
    require(digest(damage) == digest(dict(save, step="damage", payload=outcome)),
            "damage disagrees with the save, target or wound count")
    return (face, passed, rule, detail["target_number"], detail["final_roll"], pool, index)


def shooting(queue, view, sequence):
    # The decline already resolved and resumed the reaction. Core must not
    # close it again between completing the attack and leaving Movement.
    ow.shoot.check_offer(view, ow.shoot.UNIT)
    expected = ["attack_sequence_completed", "out_of_phase_shooting_completed", "timing_window_resolved",
                "battle_phase_completed", "timing_window_opened", "timing_window_resolved", "decision_requested"]
    require([e["event_type"] for e in queue] == expected, "unexpected Shooting transition")
    finished, closed, movement, transition, opened, resolved, asked = (e["payload"] for e in queue)
    attack = dict(sequence_id=sequence, attacker_player_id=B, attacking_unit_instance_id=snap.SHOOTER)
    source = dict(game_id=view["game_id"], battle_round=1, player_id=B, parent_phase="movement",
                  source_rule_id=snap.RULE, selected_unit_instance_id=snap.SHOOTER, removed_grant_effects=[])
    change = dict(game_id=view["game_id"], active_player_id=A, battle_round=1, completed_phase="movement",
                  next_phase="shooting", phase_body_status="move_units_complete")
    require(digest(finished) == digest(attack) and digest(closed) == digest(source)
            and movement["timing_window"]["phase"] == "movement" and digest(transition) == digest(change)
            and opened["timing_window"]["phase"] == "shooting" and digest(opened) == digest(resolved)
            and digest(asked) == digest(ow.decision(view["pending_decision"])), "wrong attack end or Shooting choice")


def continuation(queue, view, prefix, attack):
    sequence = attack["sequence_id"]
    request = view["pending_decision"]
    done = order.take(queue, "attack_sequence_models_attacked")["payload"]
    snap.completed_model(done, view["game_id"], sequence, attack)
    outcomes = None
    if attack["pool_index"] == 0:
        # Only the remaining issued rifle can be selected automatically.
        shot = order.last_rifle(queue, prefix[0]["payload"], request)
        seen = {e["payload"]["roll_id"] for e in prefix if e["event_type"] == "dice_rolled"}
        contexts = {e["payload"]["attack_context_id"] for e in prefix if e["event_type"] == "attack_sequence_step"
                    and e["payload"]["step"] == "hit"}
        wounds, outcomes = order.resolve_pool(queue, sequence, shot, seen, contexts)
        if wounds:
            require(request["decision_type"] == order.REROLL, "expected a new armour offer")
            pending = list(queue)
            targets = snap.use.board(view, moved=True)[A]
            asked, facts = order.defender(queue, request, sequence, shot, wounds, seen, targets)
            armour.check_offer(view, pending)
            previous = prefix[-len(keep.SUFFIX)]["payload"]["request"]["payload"]
            require(not queue and digest(asked) == digest(ow.decision(request))
                    and request["payload"]["opportunity_window_id"] != previous["opportunity_window_id"],
                    "repeated window, wrong request or extra action")
            return outcomes, facts
        last = order.take(queue, "attack_sequence_models_attacked")["payload"]
        snap.completed_model(last, view["game_id"], sequence, shot)
    shooting(queue, view, sequence)
    return outcomes, None


def check_history(events, old, view):
    cut = old["allocated_revision"] - old["revision"]
    prefix, queue = events[:cut], deque(events[cut:])
    require(cut == len(prefix) and digest(prefix) == old["events"] and prefix[-1]["event_type"] == "decision_requested",
            "history changed through the allocation request")
    issued = prefix[-1]["payload"]
    request = view["pending_decision"]
    require(issued["actor_id"] == request["actor_id"] == A and issued["decision_type"] == order.ALLOCATE
            and issued["request_id"] == old["request"], "wrong model selection or next actor")
    positions = snap.use.board(view, moved=True)[A]
    selected, = (m for m, xy in positions.items() if xy == POSITION)
    check_selection(queue, issued, selected)
    result = check_pair(queue, issued["payload"], selected)
    scouts(view, remaining=2 if result[1] else 1)
    tail = continuation(queue, view, prefix, issued["payload"]["attack_context"])
    records = [e["payload"] for e in events if e["event_type"] == "decision_recorded"]
    for keys in ([r["record_id"] for r in records], [r["result"]["result_id"] for r in records],
                 [r["request"]["request_id"] for r in records] + [request["request_id"]]):
        require(len(keys) == len(set(keys)) and all(key.strip() for key in keys), "missing or reused decision identity")
    return result, request["decision_type"], tail


def verify(saved):
    check_receipt(saved)
    results = {}
    for viewer in PLAYERS:
        old = saved["baseline"][viewer]
        row, view, events = snap.read_view(saved["session_id"], viewer, old)
        kind = view["pending_decision"]["decision_type"]
        order.unchanged(row, old, view, phase="shooting" if kind == ow.shoot.UNIT else "movement")
        armour.check_payment(view)
        results[viewer] = check_history(events, old, view)
    require(results[A] == results[B], "players disagree on the save, wounds or continuation")
    (face, passed, *_), kind, (_, facts) = results[A]
    outcome = "saved, 2 wounds remain" if passed else "failed, 1 wound remains"
    pending = "Shooting unit selection" if kind == ow.shoot.UNIT else f"next armour re-roll offer (die {facts[2][0]})"
    return f"Scout (1, 39), armour die {face} {outcome}. A has 1 CP, B has 0. A's {pending} is unanswered."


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
        print(f"Prepared - {summary} Choose A's Scout at (1, 39) once. Leave the next request unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        print(f"PASS - both histories confirm one selection. {verify(json.loads(path.read_bytes()))}")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RuntimeError, RecursionError) as error:
        raise SystemExit(f"P5 Overwatch allocation failed - {type(error).__name__}") from None
