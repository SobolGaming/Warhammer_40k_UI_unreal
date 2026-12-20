"""Prepare Goaded to Fury on dedicated Core 49.3.0 at 127.0.0.1:19159.

--prepare fires one Ranger long rifle, declines optional re-rolls and stops at B's offer.
Only the client pays. Pass the private session ID to WH_P4FURY_DISPOSABLE_SESSION
for the automated client. --verify reads both histories and leaves Surge unanswered.
Never resume setup or retry a command.
"""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

rifle = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_rifle.py"))))
core, focus, rect, decl = rifle.core, rifle.focus, rifle.rect, rifle.decl
digest, SHA, UNITS = rifle.digest, focus.SHA, focus.UNITS
A, B = PLAYERS = rifle.PLAYERS
PREFIX = "p4fury-"
SESSION = r"session-p4fury-[0-9a-f]{32}"
SOURCE = "gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:goaded-to-fury"
STEP = "just_after_enemy_unit_has_shot"
FURY = "goaded-to-fury"
USE = "use-stratagem:goaded-to-fury:target:" + UNITS[B]
SELECT = "select_triggered_movement"
ROLL = "generic_rule_ir_triggered_normal_move"
HISTORY = ["decision_recorded", "command_points_spent", "stratagem_used", "rule_execution_effect_applied",
           "dice_rolled", "decision_requested", "generic_stratagem_triggered_normal_move_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 Goaded to Fury failed - {reason}")


def reroll_decline(request, game):
    actor = request["actor_id"]
    ctx = request["payload"]["stratagem_context"]
    decl.context(ctx, game)
    trigger = ctx["trigger_payload"]
    roll = trigger["roll_type"]
    allowed = (rifle.HIT, "attack_sequence.wound") if actor == A else (
        "attack_sequence.save.armour", "attack_sequence.save.invulnerable")
    require(ctx["trigger_kind"] == "after_dice_roll" and ctx["player_id"] == actor and roll in allowed
            and trigger["source_phase"] == "shooting" and trigger["affected_unit_instance_id"] == UNITS[actor]
            and request["payload"]["finite"] is True and len(request["options"]) == 2, "unexpected attack window")
    use = rect.flow.choose(request, ("use-stratagem:command-reroll:target:" + UNITS[actor],))["payload"]
    skip = rect.flow.choose(request, (decl.DECLINE,))
    require(use["submission_kind"] == decl.STRATAGEM and digest(use["context"]) == digest(ctx)
            and use["catalog_record"]["definition"]["stratagem_id"] == "command-reroll"
            and skip["payload"]["submission_kind"] == decl.DECLINE, "wrong re-roll offer")
    return skip["option_id"]


def decline_after_shooting(request, game):
    # A hit can open this separate attacker window during sequencing.
    ctx = request["payload"]["stratagem_context"]
    decl.context(ctx, game)
    trigger = ctx["trigger_payload"]
    names = ("aeldari:path-of-the-outcast:casting-back-the-veil", "aeldari:path-of-the-outcast:eldritch-suppression")
    keys = {f"use-stratagem:{name}:target:{UNITS[A]}:effect:hit_enemy_unit:{UNITS[B]}": name for name in names}
    nomads = "aeldari:path-of-the-outcast:nomads-of-the-hidden-way"
    keys[f"use-stratagem:{nomads}:target:{UNITS[A]}"] = nomads
    option = rect.flow.choose(request, keys)
    name = keys[option["option_id"]]
    hits = trigger["hit_target_unit_instance_ids"]
    effect = None if name == nomads else dict(effect_selection_kind="hit_enemy_unit", hit_enemy_unit_instance_id=UNITS[B])
    require(request["actor_id"] == ctx["player_id"] == A and request["payload"]["finite"] is True
            and ctx["trigger_kind"] == "just_after_friendly_unit_has_shot" and ctx["timing_window_id"].strip()
            and trigger["attack_sequence_id"].strip() and trigger["shot_unit_instance_id"] == UNITS[A]
            and (hits == [UNITS[B]] or (name == nomads and hits == []))
            and trigger["destroyed_target_unit_instance_ids"] == trigger["destroyed_enemy_unit_instance_ids"] == []
            and len(request["options"]) == 2, "unexpected after-shooting window")
    skip = rect.flow.choose(request, (decl.DECLINE,))
    use = option["payload"]
    require(skip["payload"] == dict(submission_kind=decl.DECLINE)
            and use["submission_kind"] == decl.STRATAGEM and digest(use["context"]) == digest(ctx)
            and use["catalog_record"]["definition"]["stratagem_id"] == name
            and use["target_binding"] == dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=UNITS[A])
            and use["effect_selection"] == effect,
            "wrong after-shooting offer")
    return skip["option_id"]


def sequencing(request, game):
    # Use the first supplied ordering in this disposable game only.
    ctx = request["payload"]["sequencing_conflict"]
    turn = ctx["timing_window"]
    decl.context(turn, game)
    first = request["options"][0]
    payload = first["payload"]
    require(ctx["game_id"] == game and ctx["active_player_id"] == A and ctx["conflict_id"].strip()
            and payload["sequencing_conflict_id"] == ctx["conflict_id"]
            and payload["deciding_player_id"] == request["actor_id"] and first["option_id"].strip()
            and digest(payload["timing_window"]) == digest(turn), "wrong shooting sequence")
    return first["option_id"]


def session_pattern(prefix):
    require(prefix in (PREFIX, "p4surgepath-"), "unexpected scenario")
    return "session-" + re.escape(prefix) + r"[0-9a-f]{32}"


def fire_once(*, prefix=PREFIX):
    pattern = session_pattern(prefix)
    saved = rifle.prepare(prefix=prefix)
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(pattern, session), "wrong setup session")
    row, view, request = rifle.snapshot(session, A, decl.DECLARE)
    proposal = rifle.declaration(view, request)
    require(dict(row, decision=digest(rifle.ranger.decision(request)), expected=digest(proposal)) == baseline[A],
            "declaration changed before submission")
    core.command(session, A, row["revision"], focus.parameterized(proposal), row["request"])

    # Track each viewer's own sequence. No identifiers are joined across viewers.
    sequences = {}
    for viewer in PLAYERS:
        old = baseline[viewer]
        hit, view, request = rifle.snapshot(session, viewer, decl.STRATAGEM)
        require(hit["revision"] > old["revision"] and hit["request"] != old["request"]
                and hit["rows"] == old["rows"] and hit["ledgers"] == old["ledgers"], "stale or altered hit")
        events = rifle.multi.viewer_events(session, viewer, old, hit, view)
        rifle.check_events(events, old, view)
        sequences[viewer] = events[2]["payload"]["payload"]["sequence_id"]
        if viewer == A:
            first = hit["revision"], digest(request)
    seen = {(viewer, baseline[viewer]["request"]) for viewer in PLAYERS}
    revisions = {viewer: baseline[viewer]["revision"] for viewer in PLAYERS}
    for index in range(24):
        actor, revision, view, request = rect.flow.current(session)
        kind, key = request["decision_type"], (actor, request["request_id"])
        require(actor in PLAYERS and key not in seen and key[1].strip()
                and type(revision) is int and revision > revisions[actor]
                and view["game_id"] == session.removeprefix("session-") and view["viewer_player_id"] == actor
                and view["stage"] == "battle" and view["active_player_id"] == A and view["current_battle_phase"] == "shooting"
                and type(view["battle_round"]) is int and view["battle_round"] == 1
                and view["current_setup_step"] is None and request["actor_id"] == actor
                and request["schema_version"] == "decision-request-view-v6-viewer-identities"
                and request["is_parameterized"] is False and view["pending_proposal"] is None
                and view["pending_decision"] == request and request["options"]
                and focus.board(view, points=rifle.MOVED) == baseline[actor]["rows"], "unexpected attack decision")
        require(index or (actor == A and first == (revision, digest(request))), "first hit changed")
        seen.add(key)
        revisions[actor] = revision
        if kind == decl.STRATAGEM:
            if request["payload"]["stratagem_context"]["trigger_kind"] == STEP:
                require(actor == B, "wrong reaction owner")
                offer(request, view["game_id"], sequence=sequences[actor])
                return session, revision, digest(request), sequences
            if request["payload"]["stratagem_context"]["trigger_kind"] == "just_after_friendly_unit_has_shot":
                require(request["payload"]["stratagem_context"]["trigger_payload"]["attack_sequence_id"] == sequences[actor],
                        "wrong attacker sequence")
                selected = decline_after_shooting(request, view["game_id"])
            else:
                selected = reroll_decline(request, view["game_id"])
        elif kind == "resolve_sequencing_order":
            selected = sequencing(request, view["game_id"])
        elif kind in ("select_dice_reroll", "select_modifier_ignores"):
            selected = rect.flow.choose(request, ("keep", "decline", "keep_all_modifiers"))["option_id"]
        elif kind in ("select_resolve_target_unit", "select_attack_weapon_group", "select_post_roll_attack_pool",
                      "select_damage_allocation_model", "select_allocation_order") and len(request["options"]) == 1:
            selected = request["options"][0]["option_id"]
        else:
            raise SystemExit("P4 Goaded to Fury failed - unrecognized attack choice")
        require(selected.strip(), "missing option ID")
        core.command(session, actor, revision, focus.finite(request, selected), key[1])
    raise SystemExit("P4 Goaded to Fury failed - decision limit")


def snapshot(session, player, kind):
    row, view, request = rifle.snapshot(session, player, kind, actor=B)
    ui = request["interaction"]
    ids = [o["option_id"] for o in request["options"]]
    require(view["pending_proposal"] is None and ui["interaction_kind"] == "opportunity_window"
            and ui["submission_kind"] == "finite" and len(ids) == len(set(ids)) == 2
            and ui["constraints"]["candidate_option_ids"] == ids, "wrong opportunity")
    display = view["model_display_by_id"]
    models = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(set(display) == set(models), "wrong public models")
    health = {}
    for model, item in display.items():
        owner = models[model]["owner_player_id"]
        left, top = item["wounds_remaining"], item["starting_wounds"]
        sheet = "000000592" if owner == A else "000002638"
        require(item["datasheet_id"] == view["unit_display_by_id"][UNITS[owner]]["datasheet_id"] == sheet,
                "wrong unit or model datasheet")
        require(item["visible_status"] == "visible" and item["unit_instance_id"] == UNITS[owner]
                and item["model_instance_id"] == model and type(top) is int and top == (1 if owner == A else 12)
                and type(left) is int and 0 < left <= top, "wrong Ranger or Forgefiend wounds")
        health[model] = left
    ledgers = {r["player_id"]: r for r in view["public_command_point_ledgers"]}
    require(len(view["public_command_point_ledgers"]) == 2 and set(ledgers) == set(PLAYERS)
            and all(type(r["command_points"]) is int for r in ledgers.values())
            and ledgers[A]["command_points"] == 1 and ledgers[B]["command_points"] == int(kind == decl.STRATAGEM),
            "wrong public CP")
    row.update(decision=digest(rifle.ranger.decision(request)), health=digest(health), ledgers=digest(ledgers),
               vp=digest(view["public_victory_point_ledgers"]))
    return row, view, request


def offer(request, game, *, sequence=None):
    payload = request["payload"]
    ctx = payload["stratagem_context"]
    decl.context(ctx, game)
    trigger = ctx["trigger_payload"]
    require(payload["finite"] is True and ctx["player_id"] == B and ctx["trigger_kind"] == STEP
            and ctx["timing_window_id"].strip() and trigger["shot_unit_instance_id"] == UNITS[A]
            and trigger["shooting_player_id"] == A and trigger["targeted_unit_instance_ids"] == [UNITS[B]]
            and trigger["attack_sequence_id"].strip() and (sequence is None or trigger["attack_sequence_id"] == sequence)
            and ("attack_sequence_completed_event_id" not in trigger
                 or re.fullmatch(r"view-event-[a-f0-9]{64}", trigger["attack_sequence_completed_event_id"]))
            and trigger["hit_target_unit_instance_ids"] in ([], [UNITS[B]])
            and trigger["destroyed_target_unit_instance_ids"] == trigger["destroyed_enemy_unit_instance_ids"] == [],
            "wrong shooter or target")
    by_id = {o["option_id"]: o for o in request["options"]}
    require(len(request["options"]) == 2 and set(by_id) == {USE, decl.DECLINE}
            and by_id[decl.DECLINE]["payload"]["submission_kind"] == decl.DECLINE, "wrong actions")
    chosen = by_id[USE]
    body = chosen["payload"]
    catalog = body["catalog_record"]
    rule = catalog["definition"]
    require(chosen["label"] == rule["name"] == "Goaded to Fury" and body["submission_kind"] == decl.STRATAGEM
            and digest(body["context"]) == digest(ctx) and body["effect_selection"] is None
            and body["target_binding"] == dict(target_kind="friendly_unit", target_player_id=B, target_unit_instance_id=UNITS[B])
            and catalog["disabled"] is False and catalog["detachment_id"] == "brazen-engines"
            and catalog["availability_kind"] == "detachment" and rule["stratagem_id"] == FURY and rule["source_id"] == SOURCE
            and rule["handler_id"] == "generic:rule-ir" and type(rule["command_point_cost"]) is int
            and rule["command_point_cost"] == 1 and rule["timing"]["trigger_kind"] == STEP
            and rule["timing"]["phase"] == "shooting", "wrong price, source or binding")
    payload = rule["effect_payload"]
    require(set(payload) == {"rule_ir", "requires_opponent_turn", "target_required_trigger_context_list_key",
                             "target_requires_surge_eligibility"} and payload["requires_opponent_turn"] is True
            and payload["target_required_trigger_context_list_key"] == "targeted_unit_instance_ids"
            and payload["target_requires_surge_eligibility"] is True, "unsupported effect payload")
    rule_ir = payload["rule_ir"]
    clause, = rule_ir["clauses"]
    require(rule_ir["diagnostics"] == clause["diagnostics"] == clause["conditions"] == []
            and clause["unsupported_reason"] is clause["trigger"] is clause["duration"] is None
            and clause["template_id"] == "phase17c:grant-ability"
            and clause["target"]["kind"] == "friendly_unit" and clause["target"]["parameters"] == [], "unsupported rule")
    effect, = clause["effects"]
    parameters = dict(ability="triggered_normal_move", movement_kind="surge", roll_sides=6, source_step=STEP, one_per_phase=True)
    require(rule_ir["source_id"] == SOURCE and rule_ir["rule_id"] == SOURCE + ":rule"
            and rule_ir["ir_hash"] == "52593b25af76583a164c5a647cd57bc0324457d9eb3c435612e3dd54410188aa" and clause["clause_id"] == "targeted-vehicle-surge"
            and effect["kind"] == "grant_ability" and len(effect["parameters"]) == len(parameters)
            and digest({p["key"]: p["value"] for p in effect["parameters"]}) == digest(parameters),
            "wrong Surge effect")
    return chosen


def prepare(*, prefix=PREFIX):
    session, revision, pending, sequences = fire_once(prefix=prefix)
    baseline = {}
    for player in PLAYERS:
        row, view, request = snapshot(session, player, decl.STRATAGEM)
        offer(request, view["game_id"], sequence=sequences[player])
        if player == B:
            require(revision == row["revision"] and pending == digest(request), "stale offer")
        baseline[player] = row
    require(baseline[A]["health"] == baseline[B]["health"], "different public wounds")
    return dict(session_id=session, baseline=baseline)


def payment(view, before, record, spend, use, effect):
    old, result = record["request"], record["result"]
    chosen = offer(old, view["game_id"])
    rule = chosen["payload"]["catalog_record"]["definition"]
    require(digest(old) == before["decision"] and old["request_id"] == before["request"] == result["request_id"]
            and old["actor_id"] == result["actor_id"] == B and old["decision_type"] == result["decision_type"] == decl.STRATAGEM
            and result["selected_option_id"] == chosen["option_id"] and digest(result["payload"]) == digest(chosen["payload"])
            and result["result_id"].strip(), "wrong recorded payment decision")
    ctx = chosen["payload"]["context"]
    tx = dict(transaction_id=use["command_point_transaction_id"], player_id=B, amount=-1, battle_round=1,
              cap_exempt=False, source_id=use["use_id"], source_kind="stratagem_spend")
    expected = dict(player_id=B, battle_round=1, applied_amount=1, requested_amount=1, status="applied",
                    transaction=tx, insufficient_reason=None, source_kind=tx["source_kind"], source_id=tx["source_id"])
    ledgers = {r["player_id"]: r for r in view["public_command_point_ledgers"]}
    transactions = ledgers[B]["transactions"]
    require(tx["transaction_id"].strip() and use["use_id"].strip() and digest(spend) == digest(expected)
            and transactions and digest(transactions[-1]) == digest(tx)
            and all(t["transaction_id"] != tx["transaction_id"] for t in transactions[:-1]), "wrong payment transaction")
    ledgers[B] = dict(ledgers[B], transactions=transactions[:-1], command_points=1)
    require(digest(ledgers) == before["ledgers"], "prior CP changed")
    require(use["player_id"] == B and use["active_player_id"] == A and use["phase"] == "shooting"
            and type(use["battle_round"]) is int and use["battle_round"] == 1
            and use["request_id"] == before["request"] and use["result_id"] == result["result_id"]
            and use["selected_option_id"] == USE and use["timing_window_id"] == ctx["timing_window_id"]
            and use["stratagem_id"] == FURY and use["source_id"] == SOURCE and use["handler_id"] == rule["handler_id"]
            and use["effects_resolved"] is True and type(use["command_point_cost"]) is int and use["command_point_cost"] == 1
            and use["target_binding"] == chosen["payload"]["target_binding"]
            and use["targeted_unit_instance_ids"] == use["affected_unit_instance_ids"] == [UNITS[B]]
            and digest(use["effect_payload"]) == digest(rule["effect_payload"]), "wrong stratagem use")
    context = effect["context"]
    trigger = context["trigger_payload"]
    require(context["target_player_id"] == context["player_id"] == B
            and context["source_unit_instance_id"] == UNITS[B] and context["target_unit_instance_ids"] == [UNITS[B]]
            and context["game_id"] == view["game_id"] and context["active_player_id"] == A
            and context["phase"] == "shooting" and type(context["battle_round"]) is int and context["battle_round"] == 1
            and context["timing_window_id"] == ctx["timing_window_id"], "wrong Surge recipient")
    require(effect["source_id"] == SOURCE and effect["clause_id"] == "targeted-vehicle-surge"
            and effect["target_unit_instance_ids"] == [UNITS[B]] and trigger["stratagem_use_id"] == use["use_id"]
            and digest(trigger) == digest(dict(ctx["trigger_payload"], stratagem_id=FURY, stratagem_use_id=use["use_id"],
                                               stratagem_context=ctx, effect_selection=None))
            and effect["rule_ir_hash"] == rule["effect_payload"]["rule_ir"]["ir_hash"]
            and digest(effect["effect"]) == digest(rule["effect_payload"]["rule_ir"]["clauses"][0]["effects"][0]),
            "wrong Surge grant")


def selection(view, request, use, effect, die, grant):
    p = request["payload"]
    desc = p["descriptor"]
    timing = desc["trigger_timing"]
    unit, = p["eligible_units"]
    replay = unit["replay_payload"]
    roll, distance = replay["distance_roll"], desc["max_distance_inches"]
    require(type(distance) in (int, float) and distance in range(1, 7) and die["source"] == "rng" and die["roll_id"].strip()
            and die["spec"]["actor_id"] == B and die["spec"]["roll_type"] == ROLL
            and digest(die["spec"]["expression"]) == digest(dict(quantity=1, sides=6, modifier=0))
            and digest([die["values"], die["total"], roll["current_values"], roll["current_total"]])
            == digest([[int(distance)], int(distance)] * 2) and digest(roll["original_result"]) == digest(die)
            and roll["rerolls"] == [] and roll["result_override"] is None, "wrong D6 roll or allowance")
    # The trigger event alias and the stratagem use ID belong to different wire fields.
    require(p["game_id"] == grant["game_id"] == view["game_id"] and p["active_player_id"] == A
            and type(p["battle_round"]) is type(grant["battle_round"]) is int
            and p["player_id"] == grant["player_id"] == B and p["battle_round"] == grant["battle_round"] == 1
            and p["current_phase"] == grant["phase"] == timing["phase"] == "shooting"
            and timing["source_step"] == STEP and timing["window_kind"] == "rule_trigger" and timing["source_event_id"].strip()
            and p["trigger_timing"] == timing and p["source_rule_id"] == desc["source_rule_id"] == unit["source_id"] == SOURCE
            and p["triggered_movement_kind"] == desc["movement_kind"] == "surge" and desc["movement_mode"] == "normal"
            and desc["optional"] is desc["one_per_phase"] is True and p["requires_movement_proposal"] is True
            and p["movement_phase_action"] == "surge_move" and unit["unit_instance_id"] == grant["unit_instance_id"] == UNITS[B]
            and unit["hook_id"] == "generic:rule-ir" and unit["distance_reroll_permission"] is None
            and replay["stratagem_use_id"] == use["use_id"] and replay["effect_kind"] == ROLL
            and grant["request_id"] == request["request_id"] and type(grant["max_distance_inches"]) in (int, float)
            and grant["max_distance_inches"] == distance
            and digest(grant["stratagem_use"]) == digest(use) and digest(grant["distance_roll"]) == digest(roll)
            and digest(grant["generic_rule_effect"]) == digest(replay["generic_rule_effect"]) == digest(effect),
            "wrong pending Surge or payment link")
    take = rect.flow.choose(request, ("surge:" + UNITS[B] + ":target:" + UNITS[A],))["payload"]
    skip = rect.flow.choose(request, ("decline_triggered_movement",))["payload"]
    require(skip["declined"] is True and skip["requires_movement_proposal"] is False
            and take["unit_instance_id"] == UNITS[B] and take["surge_target_unit_instance_id"] == UNITS[A]
            and take["closest_target_unit_instance_ids"] == [UNITS[A]] and take["requires_movement_proposal"] is True
            and skip["movement_phase_action"] is None and take["movement_phase_action"] == "surge_move"
            and take["take_to_the_skies"] is False and digest(take["eligible_unit"]) == digest(unit)
            and all(digest(o["descriptor"]) == digest(desc) and o["triggered_movement_kind"] == "surge"
                    and o["source_rule_id"] == SOURCE and digest(o["trigger_timing"]) == digest(timing)
                    and o["displacement_kind"] == "surge_move" for o in (take, skip)), "wrong Surge choices")
    return int(distance)


def verify(saved, *, prefix=PREFIX):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "baseline"} and re.fullmatch(session_pattern(prefix), session) and set(baseline) == set(PLAYERS), "wrong disposable session")
    distances = {}
    for player in PLAYERS:
        before = baseline[player]
        require(set(before) == {"viewer", "revision", "cursor", "request", "decision", "rows", "ledgers", "vp", "health"}
                and before["viewer"] == player and type(before["revision"]) is int and before["revision"] > 0
                and before["cursor"].strip() and before["request"].strip() and all(re.fullmatch(SHA, before[k])
                for k in ("decision", "rows", "ledgers", "vp", "health")), "invalid receipt")
    for player in PLAYERS:
        before = baseline[player]
        row, view, request = snapshot(session, player, SELECT)
        require(row["revision"] > before["revision"] and row["request"] != before["request"]
                and all(row[k] == before[k] for k in ("health", "rows", "vp")), "stale selection or changed board")
        events = rifle.multi.viewer_events(session, player, before, row, view)
        require([e["event_type"] for e in events] == HISTORY and len({e["event_id"] for e in events}) == len(events)
                and all(e["event_id"].strip() for e in events), "unexpected payment history")
        record, spend, use, effect, die, issued, grant = (e["payload"] for e in events)
        require(digest(issued) == row["decision"], "pending choice differs from history")
        payment(view, before, record, spend, use, effect)
        distances[player] = selection(view, request, use, effect, die, grant)
    require(distances[A] == distances[B] and baseline[A]["health"] == baseline[B]["health"], "different public results")
    return distances[B]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    require(path.is_absolute() and re.fullmatch(r"p4fury-[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected private receipt")
    for actor in (PLAYERS if args.verify else (core.ADMIN, *PLAYERS)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Prepared B's Goaded to Fury offer. Pay once and leave the Surge choice unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        saved = json.loads(path.read_bytes())
        require(os.environ.get("WH_P4FURY_DISPOSABLE_SESSION", saved["session_id"]) == saved["session_id"],
                "wrong client session")
        distance = verify(saved)
        print(f"PASS - both players confirm one 1 CP spend, six unchanged models and an unanswered {distance}-inch Surge.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Goaded to Fury failed - {type(error).__name__}") from None
