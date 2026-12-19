"""Prepare A's last melee save offer. Verify one decline up to Core's next request."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

reroll = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_melee_reroll.py"))))
A, B, core, melee = reroll.A, reroll.B, reroll.core, reroll.melee
pile, roll, digest = reroll.pile, reroll.roll, reroll.digest
units, models = melee.units, pile.rect.MODELS
STEP, SAVE = reroll.STEP, reroll.SAVE
DECLINED = ["decision_recorded", "stratagem_window_declined"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 melee damage failed — {reason}")


def display(view):
    health = {}
    for actor in (A, B):
        row = view["model_display_by_id"][models[actor]]
        top, left = row["starting_wounds"], row["wounds_remaining"]
        require(row["model_instance_id"] == models[actor] and row["unit_instance_id"] == units[actor]
                and row["visible_status"] == "visible" and type(top) is int and type(left) is int
                and top > 0 and 0 <= left <= top, "wrong public model or wound count")
        health[actor] = [top, left]
    return health


def submit(session, actor, row, request, submission):
    require(request["request_id"] == row["request"] and digest(roll.decision_fields(request)) == row["decision"]
            and request["actor_id"] == actor, "changed opportunity")
    option, = (o for o in request["options"] if o["payload"]["submission_kind"] == submission)
    choice = dict(submission_kind="finite_option", option_id=option["option_id"])
    core.command(session, actor, row["revision"], choice, row["request"])


def check_decline(events, game, before, position):
    kinds = [e["event_type"] for e in events]
    require(kinds[:2] == DECLINED and kinds.count("decision_recorded") == kinds.count("decision_requested") == 1,
            "expected a single decline and a new decision")
    record, declined, *_ = pile.history(events, before, kinds)
    ctx = reroll.wound.hit.check_decline(record, declined, game, before, A)
    trigger = ctx["trigger_payload"]
    state = trigger["dice_roll_state"]
    die = state["original_result"]
    save = before["saves"][position]
    require(ctx["trigger_kind"] == "after_dice_roll" and trigger["source_phase"] == "fight"
            and trigger["roll_type"] == SAVE and trigger["affected_unit_instance_id"] == units[A]
            and trigger["roll_id"] == die["roll_id"] and digest(die) == save["die"]
            and digest(state["current_total"]) == digest(save["face"]) and state["rerolls"] == []
            and digest(before["request"]) == before["requests"][position]
            and digest(ctx["timing_window_id"]) == before["windows"][position], "wrong save declined")


def offer(row, request, event, game, requests, windows):
    asked = roll.decision_fields(request)
    melee.check_offer(asked, game, request, event, roll_type=SAVE, actor=A)
    request_key = digest(asked["request_id"])
    window_key = digest(asked["payload"]["stratagem_context"]["timing_window_id"])
    require(request_key not in requests and window_key not in windows, "repeated save opportunity")
    actions = asked["payload"]["opportunity_window"]["legal_actions"]
    use, = (a for a in actions if a["action_kind"] == "reroll")
    row.update(requests=[*requests, request_key], windows=[*windows, window_key],
               face=event["payload"]["total"], cost=use["cost"][0]["amount"])


def first_save(session, viewer, before):
    row, view, request = pile.snapshot(session, viewer, True, actors=(A,))
    events = pile.multi.viewer_events(session, viewer, before, row, view)
    require(row["rows"] == before["rows"], "board changed during the Wound re-roll")
    outcome = reroll.check_events(events, view["game_id"], before, request, roll.ledger_map(view))
    require(outcome["save"] is not None, "missing A save after the Wound re-roll")
    allocation, = (e for e in events if e["event_type"] == STEP and e["payload"]["step"] == "allocate")
    group = allocation["payload"]["payload"]["allocation_group"]["group_id"]
    indices = [e["payload"]["attack_index"] for e in events if e["event_type"] == STEP
               and e["payload"]["step"] == "wound" and e["payload"]["payload"]["successful"]]
    dice = events[events.index(allocation) + 1:-1]
    saves = [dict(index=i, face=e["payload"]["total"], die=digest(e["payload"]))
             for i, e in zip(indices, dice, strict=True)]
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    removed = {**rows, models[A]: dict(rows[models[A]], state="destroyed", pose=None)}
    health = display(view)
    require(all(health[p][1] > 0 for p in (A, B)), "unexpected destroyed model before saves")
    row.update(summary=before["summary"], strike=before["strike"], group=digest(group), saves=saves,
               health=health, removed=digest(removed))
    offer(row, request, dice[0], view["game_id"], [], [])
    return row, request, dice, outcome["evidence"]


def prepare():
    saved = reroll.prepare(decline_terror=True)
    session, baseline = saved["session_id"], saved["baseline"]
    current, _, request = pile.snapshot(session, B, True)
    require(all(digest(current[k]) == digest(baseline[B][k]) for k in (
        "revision", "request", "decision", "rows", "ledgers")), "stale Wound opportunity")
    submit(session, B, current, request, melee.USE)
    reroll.verify(saved)  # Includes the exceptional no-success path, where there is no A save.
    issued = {p: first_save(session, p, baseline[p]) for p in (A, B)}
    for p in (A, B):
        baseline[p] = issued[p][0]
    require(issued[A][3] == issued[B][3] and all(baseline[A][k] == baseline[B][k]
            for k in ("strike", "group", "health", "ledgers")), "inconsistent Wound outcome")
    request = issued[A][1]
    for position in range(len(baseline[A]["saves"]) - 1):
        submit(session, A, baseline[A], request, melee.DECLINE)
        for viewer in (A, B):
            before = baseline[viewer]
            row, view, pending = pile.snapshot(session, viewer, True, actors=(A,))
            require(row["rows"] == before["rows"] and row["ledgers"] == before["ledgers"]
                    and display(view) == before["health"], "model or CP change between save offers")
            events = pile.multi.viewer_events(session, viewer, before, row, view)
            check_decline(events, view["game_id"], before, position)
            require(len(events) == 3 and digest(events[-1]["payload"]) == row["decision"],
                    "unexpected action between save offers")
            die = issued[viewer][2][position + 1]
            offer(row, pending, die, view["game_id"], before["requests"], before["windows"])
            baseline[viewer] = {**before, **row}
            if viewer == A:
                request = pending
    return saved


def check_damage(application, actor, previous, kind):
    a = application
    require(a["damage_kind"] == kind and a["model_instance_id"] == models[actor]
            and a["target_unit_instance_id"] == units[actor]
            and all(type(a[k]) is int and a[k] >= 0 for k in ("starting_wounds_remaining", "final_wounds_remaining",
                    "requested_damage", "excess_damage_lost", "wounds_lost")), "wrong damage recipient or amount")
    # Reconcile the reported accounting. No weapon, save, modifier or damage rules are evaluated.
    final = a["final_wounds_remaining"]
    require(previous == a["starting_wounds_remaining"] == final + a["wounds_lost"]
            and a["requested_damage"] == a["wounds_lost"] + a["excess_damage_lost"]
            and a["destroyed"] is (final == 0), "inconsistent damage accounting")
    return final


def check_pair(save, damage, original, before, previous):
    detail = save["payload"]
    index = original["index"]
    context = f"{save['sequence_id']}:pool-001:attack-{index + 1:03d}"
    require(save["step"] == "save" and save["attack_context_id"] == context
            and type(save["attack_index"]) is int and save["attack_index"] == index
            and type(save["pool_index"]) is int and save["pool_index"] == 0
            and digest([save["sequence_id"], detail["weapon_profile_id"]]) == before["strike"]
            and digest(detail["allocation_group_id"]) == before["group"]
            and detail["allocated_model_id"] == models[A], "save on the wrong attack or model")
    state, face = detail["roll_state"], original["face"]
    die = state["original_result"]
    expected = dict(original_result=die, current_values=[face], current_total=face, rerolls=[], result_override=None)
    require(digest(die) == original["die"] and digest(state) == digest(expected)
            and die["spec"]["reason"] == f"invulnerable save for {models[A]} from {context}"
            and die["spec"]["actor_id"] == A and die["spec"]["roll_type"] == SAVE
            and type(detail["unmodified_roll"]) is int and detail["unmodified_roll"] == face
            and type(detail["final_roll"]) is int and type(detail["target_number"]) is int
            and type(detail["successful"]) is bool and detail["resolution_rule"].strip()
            and detail["save_kind"] == detail["option"]["save_kind"] in ("armour", "invulnerable")
            and any(digest(o) == digest(detail["option"]) for o in detail["save_options"]), "wrong saving throw")
    outcome = damage["payload"]
    throw = {k: detail[k] for k in ("final_roll", "option", "resolution_rule", "roll_state", "save_kind",
                                    "successful", "target_number", "unmodified_roll")}
    require(digest(damage) == digest(dict(save, step="damage", payload=outcome))
            and outcome["weapon_profile_id"] == detail["weapon_profile_id"]
            and digest(outcome["saving_throw"]) == digest(throw), "damage does not match the saving throw")
    application = outcome["damage_application"]
    if detail["successful"]:
        require(application is None and outcome["feel_no_pain"] is None, "damage on successful save")
        final = previous
    else:
        final = check_damage(application, A, previous, "normal")
        amount = application["requested_damage"]
        expected = dict(ignored_wounds=0, requested_wounds=amount, remaining_wounds=amount, rolls=[], source=None)
        require(digest(outcome["feel_no_pain"]) == digest(expected), "unexpected mitigation")
    return final, (index, dict(throw, roll_state=None), application)


def take(events, kind):
    require(events and events[0]["event_type"] == kind, "unexpected damage or completion history")
    return events.pop(0)["payload"]


def check_collateral(events, source, sequence, context, previous, trigger_id):
    # This vehicle's published Deadly Demise uses one D6+2. The face and total are distinct.
    die = take(events, "dice_rolled")
    hit = take(events, "deadly_demise_mortal_wounds_applied")
    batch = hit["mortal_wound_application"]
    face, = die["values"]
    spec = dict(actor_id=A, roll_type="destruction_reaction.deadly_demise.mortal_wounds",
                reason=f"Deadly Demise mortal wounds for {source['source_id']} into {units[B]}",
                expression=dict(quantity=1, sides=6, modifier=2), reroll_forbidden_rule_ids=[])
    state = dict(original_result=die, current_values=die["values"], current_total=die["total"],
                 rerolls=[], result_override=None)
    require(die["source"] == "rng" and digest(die["spec"]) == digest(spec)
            and die["roll_id"].strip() and die["roll_id"] != trigger_id and type(face) is int and 1 <= face <= 6
            and type(die["total"]) is int and die["total"] == face + 2
            and digest(hit["mortal_wound_roll"]) == digest(state) and digest(hit["source"]) == digest(source)
            and hit["source_rule_id"] == source["source_rule_id"] and hit["attack_context_id"] == context
            and hit["sequence_id"] == sequence and hit["target_unit_instance_id"] == batch["target_unit_instance_id"]
            == units[B] and type(hit["mortal_wounds"]) is int and type(batch["mortal_wounds"]) is int
            and hit["mortal_wounds"] == batch["mortal_wounds"] == die["total"], "wrong Deadly Demise target or roll")
    remaining = previous
    for application in batch["applications"]:
        remaining = check_damage(application, B, remaining, "mortal")
    counters = ("ignored_mortal_wounds", "remaining_mortal_wounds_lost")
    require(all(type(batch[k]) is int and batch[k] >= 0 for k in counters)
            and previous - remaining + batch["ignored_mortal_wounds"] + batch["remaining_mortal_wounds_lost"]
            == batch["mortal_wounds"], "unaccounted mortal wounds")
    return remaining, digest([face, die["total"], batch])


def check_removal(events, game, lethal, deferred, previous):
    step = lethal["payload"]
    sequence = step["sequence_id"]
    resolved = take(events, "attack_sequence_attacks_resolved")
    require(resolved["sequence_id"] == sequence and resolved["attacker_player_id"] == B
            and resolved["attacking_unit_instance_id"] == units[B]
            and type(resolved["pending_destruction_count"]) is int and resolved["pending_destruction_count"] == 1,
            "wrong deferred removal count")
    die = take(events, "dice_rolled")
    collateral = bool(events) and events[0]["event_type"] == "dice_rolled"
    reaction, = (e["payload"] for e in events if e["event_type"] == "destruction_reaction_resolved")
    source, demise = reaction["selected_source"], reaction["deadly_demise"]
    descriptor = dict(mortal_wounds=dict(kind="d6", modifier=2), range_inches=6.0, trigger_roll_threshold=6)
    require(digest(source["payload"]) == digest(demise["descriptor"]) == digest(descriptor)
            and die["roll_id"].strip(), "wrong Deadly Demise descriptor or trigger")
    remaining, evidence = previous, None
    if collateral:
        remaining, evidence = check_collateral(events, source, sequence, step["attack_context_id"],
                                                  previous, die["roll_id"])
    take(events, "destruction_reaction_resolved")
    removed = take(events, "model_destroyed")
    pile.impact.check_phase(removed, game, "fight")
    require(all(p["sequence_id"] == sequence and p["attack_context_id"] == step["attack_context_id"]
                and p["target_unit_instance_id"] == units[A] and p["model_instance_id"] == models[A]
                for p in (deferred, reaction, removed)), "wrong destruction binding")
    state = dict(original_result=die, current_total=die["total"], current_values=die["values"],
                 rerolls=[], result_override=None)
    require(die["spec"]["actor_id"] == A and die["spec"]["roll_type"] == "destruction_reaction.deadly_demise.trigger"
            and die["spec"]["reason"] == f"Deadly Demise trigger for {source['source_id']} on {models[A]}"
            and type(die["total"]) is int and 1 <= die["total"] <= 6 and digest(die["values"]) == digest([die["total"]])
            and die["source"] == "rng" and digest(demise["trigger_roll"]) == digest(state)
            and reaction["selected_reaction_kind"] == source["reaction_kind"] == "deadly_demise"
            and type(demise["triggered"]) is bool and (not collateral or demise["triggered"])
            and reaction["execution_status"] == ("resolved" if demise["triggered"] else "resolved_no_effect")
            and demise["affected_target_unit_ids"] == ([units[B]] if collateral else []), "wrong destruction reaction")
    record = removed["removal_record"]
    require(removed["damage_event_id"] == deferred["damage_event_id"] == lethal["event_id"] == record["source_event_id"]
            and record["model_instance_id"] == models[A] and record["source_phase"] == "fight"
            and record["source_step"] == "damage" and record["removal_kind"] == "destroyed"
            and removed["destroying_player_id"] == B and removed["attacking_unit_instance_id"] == units[B]
            and removed["attacking_model_instance_id"] == models[B] and removed["damage_kind"] == "normal",
            "wrong lethal damage source")
    return remaining, [die["total"], demise["triggered"], evidence]


def check_following(tail, game, before, request):
    # A completion hook may issue a request before the usual Fight completion records.
    kinds = [e["event_type"] for e in tail]
    forbidden = {STEP, "stratagem_window_declined", "attack_sequence_completed", "model_destroyed",
                 "command_points_spent", "stratagem_used", "dice_rolled", "destruction_reaction_resolved",
                 "deadly_demise_mortal_wounds_applied", "attack_model_destruction_deferred"}
    require(kinds.count("melee_attack_sequence_completed") <= 1 and kinds.count("decision_requested") == 1
            and not set(kinds).intersection(forbidden), "unexpected action after the saves")
    index = kinds.index("decision_requested")
    asked = tail[index]["payload"]
    require(digest(asked) == digest(roll.decision_fields(request)) and asked["request_id"].strip()
            and digest(asked["request_id"]) not in before["requests"] and asked["actor_id"] in (A, B)
            and re.fullmatch(r"[a-z][a-z_]{1,63}", asked["decision_type"]), "wrong next request")
    if "melee_attack_sequence_completed" in kinds:
        position = kinds.index("melee_attack_sequence_completed")
        done = tail[position]["payload"]
        activation = done["activation_selection"]
        require(position < index and done["game_id"] == game and done["phase"] == "fight"
                and type(done["battle_round"]) is int and done["battle_round"] == 1
                and activation["player_id"] == B and activation["unit_instance_id"] == units[B],
                "wrong completed Fight activation")
    if "fight_movement_requested" in kinds:
        opened, = (e["payload"] for e in tail[index + 1:] if e["event_type"] == "fight_movement_requested")
        proposal = asked["payload"]["proposal_request"]
        require(asked["decision_type"] == "submit_movement_proposal" and opened["request_id"] == asked["request_id"]
                and opened["player_id"] == asked["actor_id"] and opened["proposal_kind"] == proposal["proposal_kind"]
                and opened["unit_instance_id"] == proposal["unit_instance_id"] == units[asked["actor_id"]],
                "wrong movement continuation")
    return asked


def check_events(events, game, before, request):
    check_decline(events, game, before, -1)
    remaining = {p: before["health"][p][1] for p in (A, B)}
    tail, results = events[2:], []
    # Core offers in attack order, then resolves low to high with the attack index breaking ties.
    for original in sorted(before["saves"], key=lambda item: (item["face"], item["index"])):
        save = take(tail, STEP)
        damage = tail[0]
        remaining[A], outcome = check_pair(save, take(tail, STEP), original, before, remaining[A])
        results.append(outcome)
        if remaining[A] == 0:
            deferred = take(tail, "attack_model_destruction_deferred")
            break
    sequence = save["sequence_id"]
    attacked = take(tail, "attack_sequence_models_attacked")
    pile.impact.check_phase(attacked, game, "fight")
    require(attacked["sequence_id"] == sequence and attacked["attack_phase"] == "fight"
            and attacked["attacking_unit_instance_id"] == units[B] and attacked["model_instance_ids"] == [models[B]],
            "wrong attacking model")
    if remaining[A] == 0:
        remaining[B], reaction = check_removal(tail, game, damage, deferred, remaining[B])
        results.append(reaction)
    completed = take(tail, "attack_sequence_completed")
    require(completed == dict(sequence_id=sequence, attacker_player_id=B, attacking_unit_instance_id=units[B]),
            "wrong completed attack")
    asked = check_following(tail, game, before, request)
    return dict(remaining=remaining, actor=asked["actor_id"], decision=asked["decision_type"],
                evidence=digest(results))


def receipt(row):
    saves = row["saves"]
    require(type(row["revision"]) is int and row["revision"] >= 0 and row["cursor"].strip() and row["request"].strip()
            and isinstance(saves, list) and 1 <= len(saves) <= 7 and type(row["face"]) is int
            and row["face"] == saves[-1]["face"] and type(row["cost"]) is int and row["cost"] == 1
            and all(type(i["index"]) is int and 0 <= i["index"] < 7 and type(i["face"]) is int
                    and 1 <= i["face"] <= 6 for i in saves)
            and [s["index"] for s in saves] == sorted({s["index"] for s in saves})
            and all(type(top) is int and type(left) is int and 0 < left <= top
                    for top, left in (row["health"][A], row["health"][B])), "invalid receipt")
    for ids in (row["requests"], row["windows"], [s["die"] for s in saves]):
        require(isinstance(ids, list) and len(ids) == len(set(ids)) == len(saves)
                and all(re.fullmatch(r"[a-f0-9]{64}", k) for k in ids), "invalid opportunity identities")
    require(all(re.fullmatch(r"[a-f0-9]{64}", row[k])
                for k in ("decision", "rows", "removed", "ledgers", "strike", "group")), "invalid receipt binding")


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[0-9a-f]{32}", session) and set(baseline) == {A, B}, "invalid session")
    game = session.removeprefix("session-")
    outcomes = {}
    for viewer in (A, B):
        before = baseline[viewer]
        receipt(before)
        revision, view = core.projection(session, viewer)
        request = view["pending_decision"]
        require(type(revision) is int and revision > before["revision"] and view["viewer_player_id"] == viewer
                and view["game_id"] == game and re.fullmatch(r"[0-9a-f]{64}", view["projection_state_hash"])
                and view["stage"] == "battle" and view["current_setup_step"] is None
                and request["schema_version"] == "decision-request-view-v6-viewer-identities"
                and type(request["is_parameterized"]) is bool
                and request["is_parameterized"] is (view["pending_proposal"] is not None)
                and digest(view["pending_proposal"]) == digest(request["payload"].get("proposal_request"))
                and digest(roll.ledger_map(view)) == before["ledgers"], "wrong projection, proposal or CP change")
        events = pile.multi.viewer_events(session, viewer, before, dict(revision=revision), view)
        outcome = check_events(events, game, before, request)
        remaining = outcome["remaining"]
        expected = before["removed"] if remaining[A] == 0 else before["rows"]
        health = display(view)
        require(digest(view["battlefield_view"]["authoritative"]["models_by_id"]) == expected
                and all(health[p] == [before["health"][p][0], remaining[p]] for p in (A, B)),
                "public model placement or wounds disagree with the damage history")
        outcomes[viewer] = outcome
    require(outcomes[A] == outcomes[B], "viewers disagree on saves, wounds or the next decision")
    return {k: outcomes[A][k] for k in ("remaining", "actor", "decision")}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    require(path.is_absolute() and re.fullmatch(r"p5damage-[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected an absolute private damage receipt path")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        result = verify(json.loads(path.read_bytes()))
        remaining = result["remaining"]
        status = {p: ("destroyed" if n == 0 else f"{n} wound" if n == 1 else f"{n} wounds")
                  for p, n in remaining.items()}
        actor = "A" if result["actor"] == A else "B"
        print(f"PASS — A {status[A]}, B {status[B]}, next {actor} {result['decision']}")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    private = json.dumps(saved)
    require(len(private) <= 8192, "oversized receipt")
    with path.open("x", encoding="utf-8") as stream:
        stream.write(private)
    row = saved["baseline"][A]
    print(json.dumps({"face": row["face"], "cost": row["cost"]}))


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 melee damage failed — {type(error).__name__}") from None
