"""Reach round two with both vehicles engaged. Leave A's Blessings unanswered."""

import re
import runpy
from pathlib import Path
from types import SimpleNamespace

helper = Path(__file__).with_name("prepare_p5_return_fight.py")
fight = SimpleNamespace(**runpy.run_path(str(helper)))
melee, pile, roll, core = fight.melee, fight.pile, fight.roll, fight.core
A, B, units, models = fight.A, fight.B, fight.units, fight.models
require, same, digest = fight.require, fight.same, fight.digest
RESILIENCE = "000008431004"


def observe(session, actor, kind, previous=None):
    frames = {}
    for viewer in (A, B):
        row, view, request = fight.snapshot(session, viewer)
        issued = roll.decision_fields(request)
        events = []
        if previous is not None:
            before = previous[viewer]
            delta = pile.multi.viewer_events(session, viewer, before.row, row, view)
            events = fight.history(delta, before.row, row)
            asked = [e["payload"] for e in events if e["event_type"] == "decision_requested"]
            require(asked and digest(asked[-1]) == digest(issued), "current decision differs from history")
            if before.request["decision_type"] != melee.USE:
                require(before.row["ledgers"] == row["ledgers"], "unexpected CP change")
            require(before.row["objectives"] == row["objectives"], "objectives changed")
        frames[viewer] = SimpleNamespace(row=row, view=view, request=request, issued=issued, events=events)
    fight.compare_views({p: f.row for p, f in frames.items()}, {p: f.row["health"] for p, f in frames.items()})
    for viewer, frame in frames.items():
        if any(left == 0 for _, left in frame.row["health"].values()):
            raise SystemExit("UNTESTED — both vehicles must survive Sweep")
        require(frame.request["actor_id"] == actor and frame.request["decision_type"] == kind
                and frame.view["battle_round"] == (2 if kind == fight.consolidate.NEXT else 1),
                f"expected {actor} {kind} in the correct round")
        if previous is not None:
            require(frame.row["rows"] == previous[viewer].row["rows"], "vehicle poses changed")
    return frames


def sweep(frame, selection=None):
    actor, game = frame.request["actor_id"], frame.view["game_id"]
    # Both existing validators check the source activation and both effective profiles.
    answer = (melee.declaration(frame.issued, game) if actor == B
              else fight.declaration(frame.issued, game, selection))
    weapons = frame.issued["payload"]["proposal_request"]["available_weapons"]
    weapon, = (w for w in weapons if w["weapon_profile_id"].endswith(":sweep"))
    target = units[fight.OTHER[actor]]
    require(weapon["model_instance_id"] == models[actor] and weapon["engaged_target_unit_instance_ids"] == [target],
            "wrong Sweep model or target")
    row = {k: weapon[k] for k in ("weapon_instance_id", "weapon_profile_id", "wargear_id")}
    row.update(attacker_model_instance_id=weapon["model_instance_id"], selected_weapon_ability_ids=[],
               target_allocations=[dict(target_unit_instance_id=target, attacks=weapon["fixed_attacks"])])
    return dict(answer, declarations=[row])


def stay(frame):
    actor, key = frame.request["actor_id"], frame.request["request_id"]
    p = frame.view["pending_proposal"]
    context = p["context"]
    pile.impact.check_phase(dict(p, active_player_id=context["active_player_id"]), frame.view["game_id"], "fight")
    fight.consolidate.check_markers(context["objective_markers"], frame.view["battlefield_view"]["authoritative"]["objectives_by_id"])
    require(p["request_id"] == key and p["actor_id"] == actor and p["decision_type"] == fight.MOVE
            and p["proposal_kind"] == p["movement_phase_action"] == context["fight_movement_step"]
            == context["movement_mode"] == "consolidate" and p["unit_instance_id"] == units[actor]
            and p["placement_kinds"] == [] and context["eligible_unit_ids"] == [units[actor]]
            and context["legal_consolidation_modes"] == ["ongoing"] and context["maximum_distance_inches"] == 3.0
            and re.fullmatch(r"[a-f0-9]{64}", p["spatial_context_hash"])
            and fight.distinct([key, p["source_decision_request_id"], p["source_decision_result_id"]]),
            "expected the current fighter's ongoing Consolidation")
    return dict(proposal_request_id=key, proposal_kind=p["proposal_kind"], unit_instance_id=p["unit_instance_id"],
                movement_phase_action=p["movement_phase_action"], movement_mode=context["movement_mode"])


def use_option(frame):
    actor = frame.request["actor_id"]
    stratagem, cost = (RESILIENCE, 2) if actor == A else ("command-reroll", 1)
    choices = [o for o in frame.request["options"] if o["payload"]["submission_kind"] == melee.USE]
    require(len(choices) == 1, "expected one paid choice")
    definition = choices[0]["payload"]["catalog_record"]["definition"]
    require(definition["stratagem_id"] == stratagem and type(definition["command_point_cost"]) is int
            and definition["command_point_cost"] == cost and roll.ledger_map(frame.view)[actor]["command_points"] >= cost,
            "wrong or unaffordable stratagem")
    return choices[0]


def submit(session, frame, *, selection=None):
    request, row = frame.request, frame.row
    actor, kind = request["actor_id"], request["decision_type"]
    ids = [o["option_id"] for o in request["options"]]
    require(frame.view["viewer_player_id"] == actor and frame.view["game_id"] == session.removeprefix("session-")
            and row["request"] == request["request_id"] and digest(roll.decision_fields(request)) == row["decision"]
            and digest(frame.issued) == row["decision"] and digest(roll.ledger_map(frame.view)) == row["ledgers"]
            and fight.distinct(ids), "stale, ambiguous or wrong-viewer request")
    if kind in (fight.MELEE, fight.MOVE):
        require(request["is_parameterized"] is True and ids == [pile.SUBMIT]
                and digest(frame.view["pending_proposal"]) == digest(request["payload"]["proposal_request"]),
                "unissued proposal")
        payload = sweep(frame, selection) if kind == fight.MELEE else stay(frame)
        choice = dict(submission_kind="parameterized_payload", payload=payload)
    else:
        require(kind in (melee.USE, fight.ACTIVATE) and request["is_parameterized"] is False, "unexpected finite decision")
        option = use_option(frame) if kind == melee.USE else fight.fighter(frame.issued, frame.view["game_id"])[0]
        choice = dict(submission_kind="finite_option", option_id=option["option_id"])
    core.command(session, actor, row["revision"], choice, row["request"])


def accepted(before, after, selection=None):
    record, event = after.events[:2]
    require(record["event_type"] == "decision_recorded" and event["event_type"] == "melee_declaration_accepted",
            "missing melee acceptance")
    answer = sweep(before, selection)
    fight.choose(record["payload"], answer["player_id"], pile.SUBMIT, answer)
    result = event["payload"]
    same(result["proposal"], answer, "different accepted Sweep")
    same(result["proposal_request"], before.issued["payload"]["proposal_request"], "different melee offer")
    require(result["request_id"] == before.row["request"] and result["result_id"] == record["payload"]["result"]["result_id"]
            and result["attack_sequence_id"].strip(), "wrong Sweep receipt")
    return result["attack_sequence_id"], answer["declarations"][0]


def check_resilience(before, after):
    events = after.events.copy()
    record, spend, use = [fight.take(events, kind) for kind in ("decision_recorded", "command_points_spent", "stratagem_used")]
    option = use_option(before)
    fight.choose(record, A, option["option_id"], option["payload"])
    require(use["player_id"] == A and use["stratagem_id"] == RESILIENCE and use["command_point_cost"] == 2
            and use["effects_resolved"] is True and use["target_binding"] == option["payload"]["target_binding"]
            and use["request_id"] == before.row["request"] and use["result_id"] == record["result"]["result_id"]
            and use["selected_option_id"] == option["option_id"] and use["use_id"].strip()
            and use["command_point_transaction_id"].strip(), "wrong Frenzied Resilience use")
    tx = dict(transaction_id=use["command_point_transaction_id"], player_id=A, amount=-2, battle_round=1,
              cap_exempt=False, source_id=use["use_id"], source_kind="stratagem_spend")
    same(spend, dict(player_id=A, battle_round=1, applied_amount=2, requested_amount=2, status="applied",
                     transaction=tx, insufficient_reason=None, source_kind=tx["source_kind"], source_id=tx["source_id"]),
         "wrong Frenzied Resilience debit")
    ledger = roll.ledger_map(before.view)
    old = ledger[A]
    require(all(t["transaction_id"] != tx["transaction_id"] for t in old["transactions"]), "reused transaction")
    ledger[A] = dict(old, command_points=old["command_points"] - 2, transactions=[*old["transactions"], tx])
    same(roll.ledger_map(after.view), ledger, "expected exactly one 2 CP debit")
    # Core also emits RuleIR effect records. Only two automatic selections can intervene.
    controls = [e for e in events if e["event_type"] in (*melee.AUTO, "command_points_spent", "stratagem_used", "dice_rolled")]
    require([e["event_type"] for e in controls[:6]] == [*melee.AUTO, *melee.AUTO]
            and controls[0]["payload"]["decision_type"] == melee.TARGET
            and controls[3]["payload"]["decision_type"] == melee.GROUP
            and controls[-1]["event_type"] == "decision_requested", "unexpected decisions before first hit")
    return controls[6:-1]


def attacks(frame, before, actor, sequence, weapon, tail, hits, seen, replacement=None, selection=None):
    defender = fight.OTHER[actor]
    profile = weapon["weapon_profile_id"]
    evidence = []
    saves, group = fight.attacks(tail, actor, sequence, profile, hits, seen, evidence, replacement)
    health = before.row["health"]
    top, original = health[defender]
    left, lethal = fight.saves(tail, defender, sequence, profile, saves, group, original, evidence)
    require(not lethal and frame.row["health"] == {**health, defender: [top, left]}, "wrong Sweep damage")
    fight.finished(tail, frame.view["game_id"], actor, sequence, selection)
    return evidence


def open_defense(session, baseline):
    game = session.removeprefix("session-")
    start = observe(session, B, fight.MELEE)
    for viewer, frame in start.items():
        before = baseline[viewer]
        require(all(frame.row[k] == before[k] for k in ("revision", "decision", "request", "rows", "ledgers")),
                "stale B melee declaration")
    same(start[B].row["health"], {A: [24, 24], B: [24, 24]}, "expected two full-strength vehicles")
    submit(session, start[B])
    defense = observe(session, A, melee.USE, start)
    declarations = {}
    for p, frame in defense.items():
        same(frame.row["health"], start[p].row["health"], "damage before the defense offer")
        declarations[p] = accepted(start[p], frame)
        _, _, asked, opened = pile.history(frame.events, start[p].row, [
            "decision_recorded", "melee_declaration_accepted", "decision_requested", "unit_selected_as_target_stratagem_window_opened"])
        melee.check_defender(asked, opened, game, frame.request, declarations[p][0])
    return defense, declarations


def first_sweep(session, baseline):
    game = session.removeprefix("session-")
    defense, declarations = open_defense(session, baseline)
    submit(session, defense[A])
    hit = observe(session, B, melee.USE, defense)
    batches = {}
    for p, frame in hit.items():
        dice = check_resilience(defense[p], frame)
        sequence, weapon = declarations[p]
        count = weapon["target_allocations"][0]["attacks"]
        seen = set()
        hits = fight.batch(dice, fight.HIT, B, sequence, weapon["weapon_profile_id"], range(count), seen)
        require(not dice and frame.row["health"] == defense[p].row["health"], "unexpected rolls or early damage")
        melee.check_offer(frame.issued, game, frame.request, hits[0][1])
        batches[p] = hits, seen
    submit(session, hit[B])
    fighter = observe(session, A, fight.ACTIVATE, hit)
    evidence = {}
    for p, frame in fighter.items():
        hits, seen = batches[p]
        tail = frame.events.copy()
        state = fight.paid(tail, game, hit[p].row, roll.ledger_map(frame.view), B, fight.HIT, hits[0][1])
        require(state["rerolls"][0]["replacement_result"]["roll_id"] not in seen, "reused hit replacement")
        evidence[p] = attacks(frame, hit[p], B, *declarations[p], tail, hits, seen, replacement=state)
        fight.opening(tail, frame.view, frame.request)
    same(evidence[A], evidence[B], "B's Sweep histories disagree")
    if fighter[A].row["health"][A][1] <= 12:
        raise SystemExit("UNTESTED — A reached half strength or less")
    return fighter


def return_sweep(session, fighter):
    game = session.removeprefix("session-")
    submit(session, fighter[A])
    returning = observe(session, A, fight.MELEE, fighter)
    selections = {}
    for p, frame in returning.items():
        option, _ = fight.fighter(fighter[p].issued, game)
        record, activated, _, opened = pile.history(frame.events, fighter[p].row, [
            "decision_recorded", "fight_activation_selected", "decision_requested", "melee_declaration_requested"])
        fight.choose(record, A, option["option_id"], option["payload"])
        selections[p] = fight.activation(A, fighter[p].row["request"], record["result"]["result_id"])
        for event in (activated, opened):
            same(event["activation_selection"], selections[p], "wrong return activation")
        same(frame.row["health"], fighter[p].row["health"], "damage before return Sweep")
    submit(session, returning[A], selection=selections[A])
    current = observe(session, B, fight.MOVE, returning)
    evidence = {}
    for p, frame in current.items():
        sequence, weapon = accepted(returning[p], frame, selections[p])
        tail = frame.events[2:]
        for kind in (melee.TARGET, melee.GROUP):
            fight.automatic(tail, kind, game, sequence, weapon)
        seen = set()
        count = weapon["target_allocations"][0]["attacks"]
        hits = fight.batch(tail, fight.HIT, A, sequence, weapon["weapon_profile_id"], range(count), seen)
        evidence[p] = attacks(frame, returning[p], A, sequence, weapon, tail, hits, seen, selection=selections[p])
        fight.check_phase_step(fight.take(tail, "fight_step_completed"), game, "fight_step_completed", 3)
        require(len(tail) == 2, "unexpected decision before Consolidation")
    same(evidence[A], evidence[B], "A's Sweep histories disagree")
    return current


def prepare_rows():
    """Return the session and both viewer-specific public receipts before A's Blessings."""
    saved = melee.prepare(decline_terror=True)
    session = saved["session_id"]
    game = session.removeprefix("session-")
    fighter = first_sweep(session, saved["baseline"])
    current = return_sweep(session, fighter)
    evidence = {}
    for actor, following in ((B, fight.MOVE), (A, fight.consolidate.NEXT)):
        submit(session, current[actor])
        after = observe(session, A, following, current)
        for p, frame in after.items():
            same(current[p].row["health"], frame.row["health"], "damage during Consolidation")
            fight.stay(current[p].events[-2:] + frame.events[:2], game, actor,
                       frame.view["battlefield_view"]["authoritative"]["objectives_by_id"])
            if actor == A:
                evidence[p] = fight.next_round(frame.events[2:], p, game, frame.request)
            else:
                require(len(frame.events) == 4, "unexpected event between Stays")
        current = after
    same(evidence[A], evidence[B], "different round-two offers")
    return session, {p: frame.row for p, frame in current.items()}


def prepare():
    session, rows = prepare_rows()
    return session, {p: rows[p]["health"][p][1] for p in (A, B)}
