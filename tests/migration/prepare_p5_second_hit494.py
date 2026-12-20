"""Keep A's second Normal Scout hit die on disposable Core 49.4.0 at 127.0.0.1:19159.

--prepare keeps the first die and stops before A's second hit decision.
In Unreal choose Keep die once. Leave the next Command Re-roll unanswered.
--verify only reads both player histories. Never retry a mutation or share
the private .local/p5secondhit494-<32 lowercase hex>.json receipt.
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

first = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_normal_hit494.py"))))
order, squad, ow, core, digest = first.order, first.squad, first.ow, first.core, first.digest
armour = order.armour
A, B = PLAYERS = first.PLAYERS
PREFIX = "p5secondhit494-"
VARIABLE = "WH_P5SECONDHIT494_DISPOSABLE_SESSION"
WOUND = "attack_sequence.wound"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 second Scout hit failed - {reason}")


def check_boundary(events):
    # The opportunity sequence is the count before the request, projected
    # into this viewer's stream. The anchor can be an earlier die in a batch.
    window = events[-1]["payload"]["payload"]["opportunity_window"]
    require(type(window["sequence_number"]) is int and window["sequence_number"] == events[-2]["sequence_number"],
            "wrong opportunity boundary")


def prepare():
    saved, faces = first.prepare()
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(first.use.SESSION, session) and saved["version"] == ow.VERSION and saved["build"] == ow.BUILD,
            "unexpected setup")
    row, view, events = first.history(session, A, before[A])
    require(digest(events) == before[A]["events"], "changed history before the first decline")
    order.hit_offer(view, events[-1]["payload"], events[-3])
    check_boundary(events)
    skip, = (o for o in view["pending_decision"]["options"] if o["option_id"] == armour.DECLINE)
    ow.command(session, A, row["revision"], dict(submission_kind="finite_option", option_id=skip["option_id"]),
               row["request"], prefix=PREFIX)

    observed, baseline = {}, {}
    for viewer in PLAYERS:
        old = before[viewer]
        _, view, events = first.history(session, viewer, old)
        observed[viewer] = first.check_history(events, old, view)
        initial = events[len(order.EVENTS) + 2]["payload"]["payload"]
        require(type(initial["generated_hits"]) is int and initial["generated_hits"] == 1,
                "unexpected generated hits on the first attack")
        check_boundary(events[:len(order.EVENTS)])
        check_boundary(events)
        identities(events)
        # Keep this viewer's pre-declaration cursor and a digest through the
        # unanswered second request. Do not persist the dice or the history.
        baseline[viewer] = dict({k: v for k, v in old.items() if k != "events"}, before_second=digest(events))
    require(observed[A] == observed[B] and observed[A][:2] == faces, "players disagree on the first hit")
    return dict(saved, baseline=baseline), faces


def take(events, kind):
    require(events and events[0]["event_type"] == kind, "missing, extra or reordered event")
    return events.popleft()


def identities(events):
    records = [e["payload"] for e in events if e["event_type"] == "decision_recorded"]
    source = records[0]["result"]["payload"]
    requests = [r["request"] for r in records] + [events[-1]["payload"]]
    windows = [r["payload"]["opportunity_window"] for r in requests if r["decision_type"] == "use_stratagem"]
    dice = [e["payload"] for e in events if e["event_type"] == "dice_rolled"]
    require(all(set(die) == {"roll_id", "values", "total", "source", "spec"} for die in dice),
            "unexpected roll metadata")
    keys = ([e["event_id"] for e in events], [r["record_id"] for r in records],
            [source["source_decision_request_id"], *(r["request_id"] for r in requests)],
            [source["source_decision_result_id"], *(r["result"]["result_id"] for r in records)],
            [die["roll_id"] for die in dice], [w["window_id"] for w in windows],
            [w["timing_window"]["descriptor"]["descriptor_id"] for w in windows])
    require(all(all(type(k) is str and k.strip() for k in group) and len(set(group)) == len(group) for group in keys),
            "missing or repeated public identity")


def second_hit(queue, sequence, shot, issued):
    record = take(queue, "decision_recorded")["payload"]
    declined = take(queue, "stratagem_window_declined")["payload"]
    first.check_decline(issued, record, declined)
    hit = take(queue, first.STEP)["payload"]
    pool = shot["pool_index"]
    attack = f"{sequence}:pool-{pool + 1:03d}:attack-002"
    detail = hit["payload"]
    expected = dict(sequence_id=sequence, attack_context_id=attack, pool_index=pool, attack_index=1,
                    step="hit", payload=detail)
    state = issued["payload"]["stratagem_context"]["trigger_payload"]["dice_roll_state"]
    require(digest(hit) == digest(expected) and detail["weapon_profile_id"] == shot["weapon_profile_id"]
            and detail["skipped"] is False and detail["is_psychic_attack"] is False
            and detail["selected_weapon_ability_ids"] == [] and digest(detail["roll_state"]) == digest(state)
            and type(detail["unmodified_roll"]) is int and detail["unmodified_roll"] == state["current_total"]
            and type(detail["successful"]) is type(detail["critical"]) is bool
            and type(detail["generated_hits"]) is int and detail["generated_hits"] == 1,
            "wrong second attack, changed hit die or unexpected generated hits")
    if detail["critical"]:
        critical = take(queue, first.STEP)["payload"]
        require(detail["successful"] and digest(critical) == digest(dict(hit, step="critical_hit")),
                "wrong critical hit evidence")
    return detail["successful"], detail["critical"]


def remaining_rifle(queue, group, shot, game):
    # Both attacks missed. Only the chosen model has finished. The remaining
    # group is the original other option, regardless of its position or pool.
    sequence = group["result"]["payload"]["sequence_id"]
    completed = dict(game_id=game, battle_round=1, active_player_id=A, phase="shooting", attack_phase="shooting",
                     sequence_id=sequence, attacking_unit_instance_id=squad.UNIT,
                     model_instance_ids=[shot["attacker_model_instance_id"]])
    require(digest(take(queue, "attack_sequence_models_attacked")["payload"]) == digest(completed),
            "wrong completed Scout")
    choice, record, evidence = (take(queue, kind)["payload"] for kind in squad.snap.AUTO)
    issued = group["request"]
    option, = (o for o in issued["options"] if o["option_id"] != group["result"]["selected_option_id"])
    expected = dict(issued, request_id=choice["request_id"], options=[option],
                    payload=dict(issued["payload"], group_ids=[option["option_id"]]))
    ids = dict(request_id=choice["request_id"], decision_type=squad.snap.GROUP,
               selected_option_id=option["option_id"], result_id=record["result"]["result_id"])
    result = dict(ids, actor_id=A, payload=option["payload"])
    require(digest(choice) == digest(expected) and digest(evidence) == digest(ids)
            and digest(record) == digest(dict(request=choice, result=result, record_id=record["record_id"])),
            "wrong automatic remaining group or result")
    remaining, = option["payload"]["gathered_group"]["contributions"]
    return remaining


def wound_offer(view, asked, event):
    request = view["pending_decision"]
    require(view["pending_proposal"] is None and digest(ow.decision(request)) == digest(asked),
            "wrong unanswered wound decision")
    armour.check_interaction(request)
    payload = request["payload"]
    window = payload["opportunity_window"]
    key, die = window["window_id"], event["payload"]
    state = dict(original_result=die, current_values=die["values"], current_total=die["total"],
                 rerolls=[], result_override=None)
    target = dict(roll_id=die["roll_id"], roll_type=WOUND, affected_unit_instance_id=squad.UNIT)
    trigger = dict(target, source_phase="shooting", dice_roll_state=state)
    turn = dict(game_id=view["game_id"], phase="shooting", active_player_id=A, battle_round=1)
    context = dict(turn, player_id=A, timing_window_id=key, trigger_kind="after_dice_roll", trigger_payload=trigger)
    descriptor = dict(descriptor_id=window["timing_window"]["descriptor"]["descriptor_id"], source_rule_id=armour.RULE,
                      trigger_kind="after_dice_roll", phase="shooting", source_step=WOUND, metadata=target)
    timing = dict(turn, window_id=key, descriptor=descriptor, trigger_event_id=event["event_id"])
    expected = dict(window_id=key, timing_window=timing, state_hash=window["state_hash"],
                    sequence_number=window["sequence_number"], revision=1, anchor_event_ids=[event["event_id"]],
                    acting_player_id=A, eligible_player_ids=[A], priority_order=[A], legal_actions=window["legal_actions"],
                    default_action_id=armour.DECLINE, closes_on="all_players_pass_current_revision",
                    metadata=dict(phase="shooting", roll_type=WOUND, roll_id=die["roll_id"]))
    fingerprint = payload["legal_action_fingerprint"]
    require(key.strip() and descriptor["descriptor_id"].strip() and re.fullmatch(ow.SHA, window["state_hash"])
            and re.fullmatch(ow.SHA, fingerprint)
            and digest(payload) == digest(dict(finite=True, submission_family="opportunity_window",
                                              opportunity_window_id=key, opportunity_window=expected,
                                              stratagem_context=context, legal_action_fingerprint=fingerprint)),
            "wrong wound window, anchor, die or attacker")
    armour.check_actions(request["options"], window, fingerprint, context, target, state)
    use, = (o for o in request["options"] if o["option_id"] != armour.DECLINE)
    require(use["payload"]["catalog_record"]["definition"]["eligible_roll_types"].count("wound_roll") == 1,
            "Command Re-roll does not cover wounds")


def wound_die(event, sequence, shot, index):
    die = event["payload"]
    attack = f"{sequence}:pool-{shot['pool_index'] + 1:03d}:attack-{index:03d}"
    spec = dict(actor_id=A, roll_type=WOUND, expression=dict(quantity=1, sides=6, modifier=0),
                reason=f"Wound roll for {shot['weapon_profile_id']} attack {attack}", reroll_forbidden_rule_ids=[])
    face = die["total"]
    require(type(face) is int and 1 <= face <= 6
            and digest(die) == digest(dict(roll_id=die["roll_id"], spec=spec, source="rng", total=face, values=[face])),
            "wrong wound die, attack or rifle")
    return face


def check_history(events, old, view):
    # The reviewed interval includes one extra step for a critical first hit.
    start = len(order.EVENTS)
    require(len(events) >= start + 4, "missing first decline")
    initial = events[start + 2]["payload"]["payload"]
    cut = start + 4 + int(initial["critical"] is True)
    require(digest(events[:cut]) == old["before_second"], "changed history before the second decline")
    group, die1, die2, _ = (e["payload"] for e in events[start - 4:start])
    issued = events[cut - 1]["payload"]
    choice = group["result"]["payload"]
    shot, = choice["gathered_group"]["contributions"]
    sequence = choice["sequence_id"]
    queue = deque(events[cut:])
    outcome = second_hit(queue, sequence, shot, issued)
    outcomes = ((initial["successful"], initial["critical"]), outcome)
    # Consume Core's success flags. A sole second hit still owns attack-002.
    indices = tuple(i for i, (success, _) in enumerate(outcomes, 1) if success)
    if indices:
        dice = [take(queue, "dice_rolled") for _ in indices]
        faces = tuple(wound_die(e, sequence, shot, i) for e, i in zip(dice, indices, strict=True))
        wound_offer(view, take(queue, "decision_requested")["payload"], dice[0])
        kind = "wound"
    else:
        remaining = remaining_rifle(queue, group, shot, view["game_id"])
        indices = (1, 2)
        dice = [take(queue, "dice_rolled") for _ in indices]
        faces = tuple(order.hit_roll(e, sequence, remaining, i) for e, i in zip(dice, indices, strict=True))
        order.hit_offer(view, take(queue, "decision_requested")["payload"], dice[0])
        kind = "hit"
    require(not queue, "unexpected event after the unanswered offer")
    check_boundary(events)
    identities(events)
    return (die1["total"], die2["total"]), outcomes, kind, indices, faces


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(first.use.SESSION, session)
            and os.environ.get(VARIABLE, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong session or receipt")
    hashes = ("before_second", "ledgers", "models", "vp")
    for viewer in PLAYERS:
        old = baseline[viewer]
        require(set(old) == {"viewer", "revision", "cursor", "request", *hashes} and old["viewer"] == viewer
                and type(old["revision"]) is int and old["revision"] > 0 and old["request"].strip()
                and old["cursor"].strip() and len(old["cursor"]) <= 2048
                and all(re.fullmatch(ow.SHA, old[k]) for k in hashes), "invalid player receipt")
    observed = {}
    for viewer in PLAYERS:
        old = baseline[viewer]
        _, view, events = first.history(session, viewer, old)
        observed[viewer] = check_history(events, old, view)
    require(observed[A] == observed[B], "players disagree on the attacks or next dice")
    return observed[A]


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    require(len(args) == 2 and args[0] in ("--prepare", "--verify"), "expected a mode and a path")
    preparing = args[0] == "--prepare"
    path = Path(args[1])
    require(path.is_absolute() and re.fullmatch(PREFIX + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected private receipt")
    for actor in ((core.ADMIN, *PLAYERS) if preparing else PLAYERS):
        require(re.fullmatch(r"[!-~]{1,256}", os.environ.get(core.TOKENS[actor], "")), "invalid credentials")
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            saved, (one, two) = prepare()
            json.dump(saved, stream, allow_nan=False)
        print(f"First die {one} kept. Keep A's second hit die {two} once. Leave the next offer unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        hits, outcomes, kind, indices, faces = verify(json.loads(path.read_bytes()))
        labels = ["critical hit" if critical else "hit" if success else "miss" for success, critical in outcomes]
        source = "remaining rifle" if kind == "hit" else "chosen rifle"
        print(f"PASS - both histories confirm {hits[0]} ({labels[0]}) and {hits[1]} ({labels[1]}), 1 CP each. "
              f"A left the {source}'s attack {indices[0]} {kind} die {faces[0]} unanswered.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 second Scout hit failed - {type(error).__name__}") from None
