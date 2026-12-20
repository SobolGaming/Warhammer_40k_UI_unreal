"""First Overwatch group on a dedicated Core 49.4.0 at 127.0.0.1:19159.

--prepare / --verify cover all four rifles with a p5order494- receipt.
--prepare-pair / --verify-pair cover two rifles with a p5pair494- receipt.
--prepare-trio / --verify-trio cover three rifles with a p5trio494- receipt.
Each preparation activates Fire Overwatch, declares the rifles and verifies
the unanswered group offer. Only the client selects the rifle at (1, 17).
Verification reads both histories through the first unanswered decision.
Keep the receipt private and never retry a command.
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

snap = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_snap494.py"))))
core, ow, digest = snap.core, snap.ow, snap.digest
A, B = PLAYERS = snap.PLAYERS
PREFIX = "p5order494-"
VARIABLE = "WH_P5ORDER494_DISPOSABLE_SESSION"
MODES = {
    4: ("", PREFIX, VARIABLE),
    2: ("-pair", "p5pair494-", "WH_P5PAIR494_DISPOSABLE_SESSION"),
    3: ("-trio", "p5trio494-", "WH_P5TRIO494_DISPOSABLE_SESSION"),
}
POSITION = (1, 17)
REROLL, ORDER, ALLOCATE = "use_stratagem", "select_allocation_order", "select_damage_allocation_model"
HASHES = ("vp", "cp", "uses", "models", "window", "issued", "descriptor")


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Overwatch group failed - {reason}")


def unchanged(row, old, view, *, phase="movement"):
    require(view["current_battle_phase"] == phase and view["pending_proposal"] is None
            and view["nested_interaction_requests"] == [] and view["pending_decision"]["is_parameterized"] is False
            and all(row[k] == old[k] for k in ("vp", "cp", "uses"))
            and digest(view["battlefield_view"]["authoritative"]["models_by_id"]) == old["models"],
            "unexpected phase, board, scores, stratagem use or CP")


def descriptor(request):
    # Compare the second matrix to the verified first descriptor. Only its
    # issued inventory changes. Its ordered IDs must still match this request.
    ui = request["interaction"]
    limits = ui["constraints"]
    require(limits["candidate_option_ids"] == [o["option_id"] for o in request["options"]],
            "wrong candidate options")
    return digest(dict(ui, constraints=dict(limits, candidate_option_ids=[])))


def prepare(*, count=4):
    _, prefix, _ = MODES[count]
    saved = snap.prepare(grouped=True, group_count=count)
    if count != 4:
        saved["rifles"] = count
    session, baseline = saved["session_id"], saved["baseline"]
    # Read B's current offer again and bind it to the paid reaction before
    # sending the declaration. Never use A's aliases in a command.
    old = baseline[B]
    revision, view = core.projection(session, B)
    require(type(revision) is int and revision == old["revision"] and view["viewer_player_id"] == B
            and view["viewer_role"] == "player" and view["game_id"] == session.removeprefix("session-")
            and view["current_battle_phase"] == "movement" and view["active_player_id"] == A
            and digest(ow.decision(view["pending_decision"])) == old["issued"]
            and digest(view["pending_proposal"]) == digest(view["pending_decision"]["payload"]["proposal_request"]),
            "stale declaration")
    proposal = snap.volley(view, snap.volley_order(view), count)
    require(digest(proposal) == old["expected"], "changed rifle order or visibility")
    body = dict(submission_kind="parameterized_payload", payload=proposal)
    ow.command(session, B, revision, body, old["request"], prefix=prefix)

    inventories = {}
    for viewer in PLAYERS:
        old = baseline[viewer]
        row, view, events = snap.read_view(session, viewer, old)
        unchanged(row, old, view)
        inventories[viewer] = snap.check_history(events, old, view, grouped=True, group_count=count)
        request = view["pending_decision"]
        baseline[viewer] = dict(row, models=old["models"], window=old["window"],
                                issued=digest(ow.decision(request)), descriptor=descriptor(request))
    require(inventories[A] == inventories[B], "players disagree on the physical pools")
    return saved


def chosen_group(record, old, positions, count=4):
    issued, result = record["request"], record["result"]
    require(digest(issued) == old["issued"] and record["record_id"].strip() and result["result_id"].strip()
            and len(issued["options"]) == count and issued["actor_id"] == result["actor_id"] == B
            and issued["decision_type"] == result["decision_type"] == snap.GROUP
            and issued["request_id"] == result["request_id"] == old["request"], "wrong group record")
    # The declaration verifier has already checked the issued options and
    # contributions. Resolve the chosen rifle independently in each projection.
    matches = [o for o in issued["options"] if positions[B][
        o["payload"]["gathered_group"]["contributions"][0]["attacker_model_instance_id"]] == POSITION]
    require(len(matches) == 1 and result["selected_option_id"] == matches[0]["option_id"]
            and digest(result["payload"]) == digest(matches[0]["payload"]), "wrong rifle or group result")
    return matches[0]["payload"]["gathered_group"]["contributions"][0]


def remaining_groups(request, record):
    issued, result = record["request"], record["result"]
    remaining = {o["option_id"]: o for o in issued["options"] if o["option_id"] != result["selected_option_id"]}
    options = request["options"]
    ids = [o["option_id"] for o in options]
    require(request["actor_id"] == B and request["decision_type"] == snap.GROUP
            and len(ids) == len(set(ids)) == len(issued["options"]) - 1 and set(ids) == set(remaining)
            and digest(request["payload"]) == digest(dict(issued["payload"], group_ids=ids))
            and all(digest(o) == digest(remaining[o["option_id"]]) for o in options),
            "expected exactly the unselected groups")


def last_rifle(queue, record, pending):
    # In a pair only, Core records a finite choice for the one original
    # option left over. This is evidence, never another client submission.
    events = [take(queue, kind) for kind in snap.AUTO]
    auto = snap.automatic_record(events, snap.GROUP)
    choice, result = auto["request"], auto["result"]
    remaining_groups(choice, record)
    shot, = result["payload"]["gathered_group"]["contributions"]
    require(type(shot["pool_index"]) is int and shot["pool_index"] == 1, "wrong final rifle pool")
    require(choice["request_id"] not in (record["request"]["request_id"], pending["request_id"])
            and result["result_id"] != record["result"]["result_id"]
            and auto["record_id"] != record["record_id"], "stale automatic selection")
    return shot


def take(events, kind):
    require(events and events[0]["event_type"] == kind, "missing, reordered or extra event")
    return events.popleft()


def die(events, actor, kind, seen):
    event = take(events, "dice_rolled")
    roll = event["payload"]
    require(isinstance(roll, dict) and isinstance(roll.get("spec"), dict)
            and {"roll_id", "source", "total", "values"} <= roll.keys(), "incomplete die")
    spec = roll["spec"]
    forbidden = [snap.SNAP] if kind == "hit" else []
    require(roll["roll_id"].strip() and roll["roll_id"] not in seen and roll["source"] == "rng"
            and spec["actor_id"] == actor and spec["roll_type"] == "attack_sequence." + kind
            and spec["reroll_forbidden_rule_ids"] == forbidden
            and digest(spec["expression"]) == digest(dict(quantity=1, sides=6, modifier=0))
            and type(roll["total"]) is int and 1 <= roll["total"] <= 6
            and digest(roll["values"]) == digest([roll["total"]]), "wrong die, actor or roll identity")
    seen.add(roll["roll_id"])
    return event


def step(events, kind, sequence, pool, index):
    row = take(events, "attack_sequence_step")["payload"]
    require(row["step"] == kind and row["sequence_id"] == sequence and row["attack_context_id"].strip()
            and type(row["pool_index"]) is int and row["pool_index"] == pool
            and type(row["attack_index"]) is int and row["attack_index"] == index, "wrong attack step or pool")
    return row


def attacks(events, kind, sequence, pool, indices, seen, hits=None):
    # Core rolls the pool together before publishing each outcome. Inspect
    # Core's success flags and their journal links without resolving the dice.
    dice = [die(events, B, kind, seen)["payload"] for _ in indices]
    steps = {}
    for index, roll in zip(indices, dice, strict=True):
        row = step(events, kind, sequence, pool, index)
        detail = row["payload"]
        context = row["attack_context_id"]
        state = detail["roll_state"]
        require(detail["weapon_profile_id"] == snap.RIFLE and detail["skipped"] is False
                and type(detail["successful"]) is type(detail["critical"]) is bool
                and digest(state["original_result"]) == digest(roll) and state["rerolls"] == []
                and state["result_override"] is None and type(detail["unmodified_roll"]) is int
                and type(state["current_total"]) is int and detail["unmodified_roll"] == state["current_total"] == roll["total"]
                and digest(state["current_values"]) == digest(roll["values"])
                and (hits is None or context == hits[index]["attack_context_id"]), "wrong attack roll or evidence")
        if kind == "hit":
            require(type(detail["minimum_unmodified_success"]) is int and detail["minimum_unmodified_success"] == 6,
                    "missing Snap evidence")
        if detail["critical"]:
            extra = take(events, "attack_sequence_step")["payload"]
            require(detail["successful"] and digest(extra) == digest(dict(row, step="critical_" + kind)),
                    "wrong critical evidence")
        steps[index] = row
    require(len({s["attack_context_id"] for s in steps.values()}) == len(steps), "duplicate attack context")
    return steps


def save_offer(request, first):
    payload = request["payload"]
    context, window = payload["stratagem_context"], payload["opportunity_window"]
    trigger = context["trigger_payload"]
    roll = first["payload"]
    ids = [o["option_id"] for o in request["options"]]
    actions = window["legal_actions"]
    require(payload["submission_family"] == "opportunity_window" and context["player_id"] == A
            and context["trigger_kind"] == "after_dice_roll" and trigger["affected_unit_instance_id"] == snap.TARGET
            and trigger["source_phase"] == "shooting" and trigger["roll_id"] == roll["roll_id"]
            and trigger["roll_type"] == roll["spec"]["roll_type"]
            and digest(trigger["dice_roll_state"]["original_result"]) == digest(roll)
            and window["anchor_event_ids"] == [first["event_id"]] and window["eligible_player_ids"] == [A]
            and window["window_id"] == payload["opportunity_window_id"] == context["timing_window_id"]
            and len(ids) == len(set(ids)) == len(actions) == 2 and set(ids) == {a["action_id"] for a in actions}
            and {a["action_kind"] for a in actions} == {"pass", "reroll"}, "wrong save re-roll opportunity")
    action, = (a for a in actions if a["action_kind"] == "reroll")
    require(action["source_id"] == "core:command-reroll" and action["controller_id"] == A
            and action["target_ids"] == [snap.TARGET] and action["target_spec"]["roll_id"] == roll["roll_id"]
            and digest(action["payload"]["roll_state"]) == digest(trigger["dice_roll_state"])
            and digest(action["cost"]) == digest([dict(amount=1, resource="cp")]), "wrong save re-roll action")


def defender(events, request, sequence, contribution, wounds, seen, targets):
    kind, payload = request["decision_type"], request["payload"]
    ids = [o["option_id"] for o in request["options"]]
    ui = request["interaction"]
    families = {ORDER: "ordered_sequencing", ALLOCATE: "entity_selection", REROLL: "opportunity_window"}
    require(request["actor_id"] == A and kind in families and ui["interaction_kind"] == families[kind]
            and len(ids) == len(set(ids)) >= 2 and all(key.strip() for key in ids)
            and ui["submission_kind"] == "finite" and ui["constraints"]["candidate_option_ids"] == ids,
            "unexpected defender decision")
    pool = contribution["pool_index"]
    if kind == ORDER:
        # Core publishes the optional order request immediately before its
        # allocation step. A forced order precedes the save dice instead.
        asked = take(events, "decision_requested")["payload"]
    allocation = step(events, "allocate", sequence, pool, 0)
    evidence = allocation["payload"]
    contexts = [s["attack_context_id"] for s in wounds]
    groups = {g["group_id"]: g for g in evidence["allocation_groups"]}
    models = [m for g in groups.values() for m in g["model_ids"]]
    require(evidence["grouped_save_before_allocation"] is True and evidence["attack_context_ids"] == contexts
            and evidence["forced"] is (kind != ORDER)
            and evidence["allocation_context"]["target_unit_instance_id"] == snap.TARGET
            and len(groups) == len(evidence["allocation_groups"]) and all(k.strip() for k in groups)
            and all(g["target_unit_instance_id"] == snap.TARGET and g["model_ids"] for g in groups.values())
            and len(models) == len(set(models)) and set(models) == set(targets),
            "unrelated allocation")
    rolls = []
    if kind != ORDER:
        rolls = [die(events, A, "save.armour", seen) for _ in wounds]
        asked = take(events, "decision_requested")["payload"]
    if kind == REROLL:
        save_offer(request, rolls[0])
    else:
        context = payload["attack_context"]
        require(context["sequence_id"] == sequence and type(context["pool_index"]) is int and context["pool_index"] == pool
                and context["attacker_player_id"] == B and context["defender_player_id"] == A
                and context["attacking_unit_instance_id"] == snap.SHOOTER
                and context["attacker_model_instance_id"] == contribution["attacker_model_instance_id"]
                and context["weapon_instance_id"] == contribution["weapon_instance_id"]
                and context["weapon_profile_id"] == snap.RIFLE and context["target_unit_instance_id"] == snap.TARGET
                and payload["allocation_context"]["target_unit_instance_id"] == snap.TARGET,
                "wrong defender attack context")
        if kind == ORDER:
            require(payload["selection_kind"] == "allocation_group_order"
                    and context["attack_context_id"] == allocation["attack_context_id"]
                    and [c["attack_context_id"] for c in payload["attack_contexts"]] == contexts
                    and digest(payload["allocation_groups"]) == digest(evidence["allocation_groups"]),
                    "wrong allocation order")
            orders = set()
            for option in request["options"]:
                selected = option["payload"]
                keys = selected["ordered_group_ids"]
                require(selected["submission_kind"] == kind and len(keys) == len(groups) and set(keys) == set(groups)
                        and digest(selected["ordered_groups"]) == digest([groups[k] for k in keys]),
                        "unrelated allocation groups")
                orders.add(tuple(keys))
            require(len(orders) == len(ids), "duplicate allocation order")
        else:
            save = payload["save_die"]
            group = payload["allocation_group"]
            rolls_by_context = dict(zip(contexts, rolls, strict=True))
            require(payload["selection_kind"] == "damage_allocation_model" and ids == payload["legal_model_ids"]
                    and digest(groups.get(group["group_id"])) == digest(group) and set(ids) <= set(group["model_ids"])
                    and context["attack_context_id"] in contexts
                    and digest(save["attack_context"]) == digest(context)
                    and digest(save["roll_state"]["original_result"]) == digest(rolls_by_context[context["attack_context_id"]]["payload"])
                    and all(o["payload"] == dict(submission_kind=kind, selected_model_id=o["option_id"])
                            for o in request["options"]), "wrong damage allocation")
    members = sorted(sorted(targets[m] for m in g["model_ids"]) for g in groups.values())
    eligible = sorted(targets[m] for m in ids) if kind == ALLOCATE else []
    return asked, (members, eligible, [r["payload"]["total"] for r in rolls])


def resolve_pool(queue, sequence, contribution, seen, contexts):
    pool = contribution["pool_index"]
    hits = attacks(queue, "hit", sequence, pool, (0, 1), seen)
    current = {hit["attack_context_id"] for hit in hits.values()}
    require(contexts.isdisjoint(current), "repeated attack context across pools")
    contexts.update(current)
    successes = [i for i, hit in hits.items() if hit["payload"]["successful"]]
    wounds = attacks(queue, "wound", sequence, pool, successes, seen, hits)
    wounded = [s for s in wounds.values() if s["payload"]["successful"]]
    outcomes = [(s["step"], s["attack_index"], s["payload"]["unmodified_roll"], s["payload"]["successful"],
                 s["payload"]["critical"]) for s in (*hits.values(), *wounds.values())]
    return wounded, (pool, outcomes)


def check_history(events, old, view, *, count=4):
    queue = deque(events)
    record = take(queue, "decision_recorded")["payload"]
    positions = snap.use.board(view, moved=True)
    contribution = chosen_group(record, old, positions, count)
    context = record["request"]["payload"]
    sequence = context["sequence_id"]
    request = view["pending_decision"]
    seen, contexts = set(), set()
    wounded, first = resolve_pool(queue, sequence, contribution, seen, contexts)
    outcomes = [first]
    if not wounded:
        completed = take(queue, "attack_sequence_models_attacked")["payload"]
        snap.completed_model(completed, context["game_id"], sequence, contribution)
        if count == 2:
            contribution = last_rifle(queue, record, request)
            wounded, last = resolve_pool(queue, sequence, contribution, seen, contexts)
            outcomes.append(last)
            if not wounded:
                resume = snap.shooting_transition(queue, view, sequence, contribution)
                snap.check_reaction(resume, old, record)
                return request["actor_id"], request["decision_type"], outcomes, None

    # An interruption in either rifle leaves the reaction open. Otherwise
    # three or four declared rifles must leave two or three options for B.
    require(view["current_battle_phase"] == "movement", "wrong interrupted phase")
    if wounded:
        asked, facts = defender(queue, request, sequence, contribution, wounded, seen, positions[A])
    else:
        asked = take(queue, "decision_requested")["payload"]
        remaining_groups(request, record)
        require(descriptor(request) == old["descriptor"], "changed group descriptor")
        facts = sorted(positions[B][o["payload"]["gathered_group"]["contributions"][0]["attacker_model_instance_id"]]
                       for o in request["options"])
    continued = take(queue, "reaction_window_continued")["payload"]
    require(not queue and digest(asked) == digest(ow.decision(request)) and continued["next_request_id"] == request["request_id"],
            "extra events or wrong next request")
    snap.check_reaction(continued, old, record)
    # Opaque request, group, roll, model and context identities stay local.
    return request["actor_id"], request["decision_type"], outcomes, facts


def verify(saved, *, count=4, capture=False):
    _, _, variable = MODES[count]
    session, baseline = saved["session_id"], saved["baseline"]
    fields = {"session_id", "version", "build", "baseline"}
    if count != 4:
        fields.add("rifles")
        require(type(saved.get("rifles")) is int and saved["rifles"] == count, "wrong rifle count")
    require(set(saved) == fields and re.fullmatch(snap.use.SESSION, session)
            and os.environ.get(variable, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong session or receipt")
    for viewer in PLAYERS:
        old = baseline[viewer]
        require(set(old) == {"viewer", "revision", "request", "cursor", *HASHES} and old["viewer"] == viewer
                and type(old["revision"]) is int and old["revision"] > 0 and old["request"].strip()
                and old["cursor"].strip() and len(old["cursor"]) <= 2048
                and all(re.fullmatch(ow.SHA, old[k]) for k in HASHES), "invalid viewer receipt")
    observed, verified = {}, {}
    for viewer in PLAYERS:
        old = baseline[viewer]
        row, view, events = snap.read_view(session, viewer, old)
        completed = count == 2 and view["pending_decision"]["decision_type"] == ow.shoot.UNIT
        unchanged(row, old, view, phase="shooting" if completed else "movement")
        observed[viewer] = check_history(events, old, view, count=count)
        if capture:
            verified[viewer] = row, view, events
    require(observed[A] == observed[B], "players disagree on the public results or next choice")
    if capture:
        # Reuse exactly the checked responses for a read-only inspection proof.
        return verified


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    modes = {action + suffix: count for count, (suffix, _, _) in MODES.items() for action in ("--prepare", "--verify")}
    require(len(args) == 2 and args[0] in modes, "expected preparation or verification and a path")
    count = modes[args[0]]
    preparing = args[0].startswith("--prepare")
    prefix = MODES[count][1]
    path = Path(args[1])
    require(path.is_absolute() and re.fullmatch(prefix + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected private receipt")
    for actor in ((core.ADMIN, *PLAYERS) if preparing else PLAYERS):
        require(re.fullmatch(r"[!-~]{1,256}", os.environ.get(core.TOKENS[actor], "")), "invalid credentials")
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(count=count), stream, allow_nan=False)
        print("Choose only B's group at (1, 17). Leave the next request unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()), count=count)
        print("PASS - both histories confirm one player choice, the Overwatch rolls and the next unanswered request.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Overwatch group failed - {type(error).__name__}") from None
