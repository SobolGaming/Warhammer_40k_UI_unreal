"""Prepare B's melee offer. Verify one Strike declaration through the first defender or hit re-roll opportunity."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

clarity = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_selected_fighter.py"))))
A, B, units, core = clarity.A, clarity.B, clarity.units, clarity.core
pile, roll, digest = clarity.pile, clarity.roll, clarity.digest
MELEE, USE, DECLINE = clarity.MELEE, clarity.USE, clarity.DECLINE
TARGET, GROUP, HIT = "select_resolve_target_unit", "select_attack_weapon_group", "attack_sequence.hit"
AUTO = ["decision_requested", "decision_recorded", "attack_sequence_auto_selection_recorded"]
KINDS = ["decision_recorded", "melee_declaration_accepted", *AUTO, *AUTO, *(["dice_rolled"] * 7), "decision_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 melee declaration failed — {reason}")


def declaration(issued, game):
    p = issued["payload"]["proposal_request"]
    pile.impact.check_phase(p, game, "fight")
    option = dict(option_id=pile.SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    require(len(issued["payload"]) == 2 and len(p) == 14
            and issued["actor_id"] == p["actor_id"] == B and issued["decision_type"] == p["decision_type"] == MELEE
            and issued["request_id"] == p["request_id"] and issued["options"] == [option]
            and issued["payload"]["nested_interaction_requests"] == [] and p["proposal_kind"] == "melee_declaration"
            and p["unit_instance_id"] == units[B] and p["target_unit_instance_ids"] == [units[A]]
            and p["source_decision_request_id"].strip() and p["source_decision_result_id"].strip()
            and len({p["request_id"], p["source_decision_request_id"], p["source_decision_result_id"]}) == 3
            and re.fullmatch(r"[0-9a-f]{64}", p["ruleset_descriptor_hash"]), "wrong melee proposal or activation")
    weapons = p["available_weapons"]
    clarity.check_weapons(weapons)
    # Core uses a separate viewer alias for the weapon selection context.
    source = weapons[0]["weapon_ability_selection_context"]["source_request_id"]
    require(source.strip() and source not in (p["request_id"], p["source_decision_request_id"],
                                              p["source_decision_result_id"])
            and weapons[1]["weapon_ability_selection_context"]["source_request_id"] == source, "wrong weapon context")
    profiles = {w["weapon_profile_id"].rpartition(":")[-1]: w for w in weapons}
    require(set(profiles) == {"strike", "sweep"}, "missing Strike or Sweep")
    for name, base, effective in (("strike", 6, 7), ("sweep", 18, 19)):
        weapon = profiles[name]
        profile = weapon["weapon_profile"]
        target = weapon["weapon_ability_selection_context"]["target_profiles"][0]["weapon_profile"]
        for detail in (profile, target):
            require(detail["abilities"] == detail["keywords"] == [] and detail["range_profile"]["distance_inches"] is None
                    and detail["attack_profile"]["dice_expression"] is None, "unexpected melee profile or random attacks")
        raw, applied = profile["attack_profile"], target["attack_profile"]
        require(weapon["weapon_profile_id"].endswith(":" + name) and profile["name"].lower().endswith(name)
                and profile["name"] == target["name"] and type(raw["fixed_attacks"]) is int
                and type(applied["source_fixed_value"]) is int
                and raw["fixed_attacks"] == applied["source_fixed_value"] == base
                and weapon["fixed_attacks"] == effective, "wrong profile or issued attack count")
    strike = profiles["strike"]
    row = {k: strike[k] for k in ("weapon_instance_id", "weapon_profile_id", "wargear_id")}
    row.update(attacker_model_instance_id=strike["model_instance_id"], selected_weapon_ability_ids=[],
               target_allocations=[dict(target_unit_instance_id=units[A], attacks=strike["fixed_attacks"])])
    answer = {k: p[k] for k in ("proposal_kind", "unit_instance_id", "battle_round",
                                 "source_decision_request_id", "source_decision_result_id")}
    return dict(answer, proposal_request_id=p["request_id"], player_id=B, declarations=[row])


def baseline_row(session, viewer, before):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    game, request = view["game_id"], view["pending_decision"]
    pile.impact.check_phase({**view, "phase": view["current_battle_phase"]}, session.removeprefix("session-"), "fight")
    require(meta["session_state"] == "active" and meta["game_id"] == game and meta["event_cursor"].strip()
            and type(revision) is int and type(meta["session_revision"]) is int and meta["session_revision"] == revision
            and re.fullmatch(r"[0-9a-f]{64}", view["projection_state_hash"])
            and meta["projection_state_hash"] == view["projection_state_hash"] and view["viewer_player_id"] == viewer
            and view["stage"] == "battle" and view["current_setup_step"] is None
            and request["schema_version"] == "decision-request-view-v6-viewer-identities", "stale melee projection")
    require(digest(view["battlefield_view"]["authoritative"]["models_by_id"]) == before["rows"]
            and digest(roll.ledger_map(view)) == before["ledgers"], "board or CP changed during preparation")
    issued = roll.decision_fields(request)
    row = dict(revision=revision, request=request["request_id"], cursor=meta["event_cursor"], decision=digest(issued),
               rows=before["rows"], ledgers=before["ledgers"], summary=before["summary"])
    # Recheck the exact handoff at the cursor we save, including both copies of the proposal and source activation.
    events = pile.multi.viewer_events(session, viewer, before, row, view)
    clarity.check_events(events, game, before, request, view["pending_proposal"])
    row["expected"] = digest(declaration(issued, game))
    return row


def prepare(*, decline_terror=False):
    saved = clarity.prepare(decline_terror=decline_terror)
    session, original = saved["session_id"], saved["baseline"][B]
    row, view, request = pile.snapshot(session, B, True)
    require(all(row[k] == original[k] for k in ("revision", "request", "decision", "rows", "ledgers")),
            "stale Clarity offer")
    clarity.check_offer(roll.decision_fields(request), view["game_id"], original["selection"])
    decline, = (o for o in request["options"] if o["payload"]["submission_kind"] == DECLINE)
    core.command(session, B, row["revision"], dict(submission_kind="finite_option", option_id=decline["option_id"]),
                 row["request"])
    clarity.verify(saved)
    return {"session_id": session, "baseline": {p: baseline_row(session, p, saved["baseline"][p]) for p in (A, B)}}


def check_automatic(asked, record, auto, game, sequence, kind, strike, *, attacks=7):
    scope = dict(game_id=game, phase="fight", battle_round=1, sequence_id=sequence, submission_kind=kind,
                 attacker_player_id=B, attacking_unit_instance_id=units[B])
    require(asked["actor_id"] == B and asked["decision_type"] == kind and len(asked["options"]) == 1
            and digest(asked) == digest(record["request"]), "wrong automatic decision")
    option = asked["options"][0]
    payload = dict(submission_kind=kind, sequence_id=sequence, target_unit_instance_id=units[A])
    if kind == TARGET:
        scope.update(target_unit_instance_ids=[units[A]])
    else:
        group = option["payload"]["gathered_group"]
        signature = group["signature"]
        scope.update(group_ids=[option["option_id"]], target_unit_instance_id=units[A])
        payload.update(gathered_group=group)
        contribution = {k: strike[k] for k in ("attacker_model_instance_id", "weapon_instance_id",
                                              "weapon_profile_id", "wargear_id")}
        contribution.update(pool_index=0, attacks=attacks, target_unit_instance_id=units[A],
                            firing_deck_source_model_instance_id=None, firing_deck_source_unit_instance_id=None)
        require(group["group_id"] == option["option_id"] and group["target_unit_instance_id"] == units[A]
                and digest(group["pool_indices"]) == digest([0]) and type(group["total_attacks"]) is int
                and group["total_attacks"] == attacks
                and digest(group["contributions"]) == digest([contribution])
                and signature["attacker_model_instance_id"] == pile.rect.MODELS[B]
                and signature["targeting_rule_ids"] == ["fight_phase_melee"]
                and signature["target_in_range_model_ids"] == signature["target_visible_model_ids"] == [pile.rect.MODELS[A]],
                "wrong gathered melee weapon, count or target")
    result = record["result"]
    expected = dict(request_id=asked["request_id"], decision_type=kind, result_id=result["result_id"],
                    selected_option_id=option["option_id"])
    require(option["option_id"].strip() and digest(asked["payload"]) == digest(scope)
            and digest(option["payload"]) == digest(payload) and digest(auto) == digest(expected)
            and digest(result) == digest(dict(expected, actor_id=B, payload=payload)), "wrong automatic selection")


def check_hits(hits, sequence, profile):
    require(len({hit["roll_id"] for hit in hits}) == 7, "repeated hit roll")
    for i, hit in enumerate(hits, 1):
        reason = f"Hit roll for {profile} attack {sequence}:pool-001:attack-{i:03d}"
        spec = dict(actor_id=B, expression=dict(quantity=1, sides=6, modifier=0), reason=reason,
                    roll_type=HIT, reroll_forbidden_rule_ids=[])
        require(hit["roll_id"].strip() and hit["source"] == "rng" and digest(hit["spec"]) == digest(spec)
                and type(hit["total"]) is int and 1 <= hit["total"] <= 6
                and digest(hit["values"]) == digest([hit["total"]]), "wrong hit roll or attack context")


def check_offer(asked, game, request, first, *, roll_type=HIT, actor=B):
    payload = asked["payload"]
    ctx = payload["stratagem_context"]
    window = payload["opportunity_window"]
    timing = window["timing_window"]
    options = asked["options"]
    ids = [o["option_id"] for o in options]
    reroll = "use-stratagem:command-reroll:target:" + units[actor]
    interaction = request["interaction"]
    require(request["is_parameterized"] is False and digest(asked) == digest(roll.decision_fields(request))
            and asked["actor_id"] == actor and asked["decision_type"] == USE and payload["finite"] is True
            and len(ids) == 2 and set(ids) == {DECLINE, reroll} and interaction["interaction_kind"] == "opportunity_window"
            and interaction["submission_kind"] == "finite" and interaction["constraints"]["candidate_option_ids"] == ids,
            "wrong pending Command Re-roll")
    pile.impact.check_phase(ctx, game, "fight")
    pile.impact.check_phase(timing, game, "fight")
    hit = first["payload"]
    state = dict(original_result=hit, current_values=hit["values"], current_total=hit["total"],
                 rerolls=[], result_override=None)
    target = dict(affected_unit_instance_id=units[actor], roll_type=roll_type, roll_id=hit["roll_id"])
    descriptor = timing["descriptor"]
    require(ctx["player_id"] == actor and ctx["trigger_kind"] == descriptor["trigger_kind"] == "after_dice_roll"
            and descriptor["phase"] == "fight" and descriptor["metadata"] == target
            and digest(ctx["trigger_payload"]) == digest(dict(target, source_phase="fight", dice_roll_state=state))
            and timing["trigger_event_id"] == first["event_id"] and window["anchor_event_ids"] == [first["event_id"]]
            and window["window_id"].strip() and payload["opportunity_window_id"] == window["window_id"]
            == timing["window_id"] == ctx["timing_window_id"] and window["default_action_id"] == DECLINE
            and window["acting_player_id"] == B and window["priority_order"] == window["eligible_player_ids"] == [actor]
            and window["metadata"] == dict(phase="fight", roll_id=hit["roll_id"], roll_type=roll_type),
            "wrong Fight roll, actor or timing")
    actions = window["legal_actions"]
    require(len(actions) == 2 and {a["action_id"] for a in actions} == set(ids)
            and type(window["revision"]) is int and window["revision"] == 1
            and type(window["sequence_number"]) is int and window["sequence_number"] > 0
            and re.fullmatch(r"[a-f0-9]{64}", window["state_hash"])
            and re.fullmatch(r"[a-f0-9]{64}", payload["legal_action_fingerprint"]), "wrong opportunity")
    for option in options:
        action, = (a for a in actions if a["action_id"] == option["option_id"])
        value = option["payload"]
        submission = {k: window[k] for k in ("sequence_number", "revision", "window_id", "state_hash")}
        submission.update(action=action, submission_kind="opportunity_action",
                          legal_action_fingerprint=payload["legal_action_fingerprint"])
        require(digest(value["opportunity_submission"]) == digest(submission), "wrong opportunity submission")
        if option["option_id"] == DECLINE:
            require(option["label"] == "Decline Stratagem Window" and action["label"] == "Decline Command Re-roll"
                    and value["submission_kind"] == DECLINE and action["action_kind"] == "pass" and action["cost"] == []
                    and action["controller_id"] is None and action["payload"]["pass"] is True, "wrong pass")
            continue
        catalog = value["catalog_record"]
        definition = catalog["definition"]
        binding = dict(target_kind="friendly_unit", target_player_id=actor, target_unit_instance_id=units[actor])
        expected = dict(option_id=reroll, stratagem_id="command-reroll", roll_state=state)
        require(value["submission_kind"] == USE and value["effect_selection"] is None
                and option["label"] == definition["name"] == action["label"] == "Command Re-roll"
                and catalog["disabled"] is False and value["target_binding"] == binding
                and definition["stratagem_id"] == "command-reroll" and action["source_id"] == "core:command-reroll"
                and type(definition["command_point_cost"]) is int and definition["command_point_cost"] == 1
                and definition["timing"] == dict(phase=None, timing_window_id=None, trigger_kind="after_dice_roll")
                and digest(value["context"]) == digest(ctx) and action["action_kind"] == "reroll"
                and action["controller_id"] == actor and action["target_ids"] == [units[actor]] and action["target_spec"] == target
                and digest(action["cost"]) == digest([dict(amount=1, resource="cp")])
                and digest(action["payload"]) == digest(expected),
                "wrong Command Re-roll action, target or cost")


def snapshot(session, viewer):
    return pile.snapshot(session, viewer, True, actors=(A, B))


def check_defender(asked, opened, game, request, sequence):
    # A can receive a defensive stratagem before Core starts the hit rolls.
    trigger = dict(attack_sequence_id=sequence, attacking_player_id=B, attacking_unit_instance_id=units[B],
                   selected_target_unit_instance_ids=[units[A]])
    turn = dict(game_id=game, player_id=A, active_player_id=B, battle_round=1, phase="fight")
    timing = dict(phase="fight", trigger_kind="after_unit_selected_as_target", timing_window_id=None)
    window = asked["payload"]["stratagem_context"]["timing_window_id"]
    ctx = dict(turn, trigger_kind=timing["trigger_kind"], trigger_payload=trigger, timing_window_id=window)
    expected = dict(turn, **trigger, stratagem_context=ctx, request_id=asked["request_id"],
                    phase_body_status="unit_selected_as_target_stratagem_pending")
    options = asked["options"]
    ids = [o["option_id"] for o in options]
    ui = request["interaction"]
    use_id = "use-stratagem:000008431004:target:" + units[A]
    require(window.strip() and asked["actor_id"] == A and asked["decision_type"] == USE
            and digest(asked) == digest(roll.decision_fields(request)) and request["is_parameterized"] is False
            and ui["interaction_kind"] == "opportunity_window" and ui["submission_kind"] == "finite"
            and ui["constraints"]["candidate_option_ids"] == ids and len(ids) == 2 and set(ids) == {DECLINE, use_id}
            and digest(asked["payload"]) == digest(dict(finite=True, stratagem_context=ctx))
            and digest(opened) == digest(expected), "wrong target window or attacking unit")
    skip, = (o for o in options if o["option_id"] == DECLINE)
    use, = (o for o in options if o["option_id"] == use_id)
    choice = use["payload"]
    catalog = choice["catalog_record"]
    definition = catalog["definition"]
    binding = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=units[A])
    require(skip["label"] == "Decline Stratagem Window" and skip["payload"] == dict(submission_kind=DECLINE)
            and use["label"] == definition["name"] == "Frenzied Resilience" and catalog["disabled"] is False
            and definition["stratagem_id"] == "000008431004" and definition["timing"] == timing
            and type(definition["command_point_cost"]) is int and definition["command_point_cost"] == 2
            and choice["submission_kind"] == USE and choice["target_binding"] == binding
            and choice["effect_selection"] is None and digest(choice["context"]) == digest(ctx),
            "wrong defender choices")


def check_events(events, game, original, request):
    defender = request["actor_id"] == A
    target = KINDS[:2] + ["decision_requested", "unit_selected_as_target_stratagem_window_opened"]
    payloads = pile.history(events, original, target if defender else KINDS)
    record, accepted = payloads[:2]
    issued, result = record["request"], record["result"]
    answer = declaration(issued, game)
    expected = dict(request_id=original["request"], result_id=result["result_id"], decision_type=MELEE, actor_id=B,
                    selected_option_id=pile.SUBMIT, payload=answer)
    sequence = accepted["attack_sequence_id"]
    acceptance = dict(game_id=game, phase="fight", battle_round=1, phase_body_status="melee_declaration_accepted",
                      attack_sequence_id=sequence, request_id=original["request"], result_id=result["result_id"],
                      proposal=answer, proposal_request=issued["payload"]["proposal_request"], one_shot_weapon_use_records=[])
    require(digest(answer) == original["expected"] and digest(result) == digest(expected) and sequence.strip()
            and digest(accepted) == digest(acceptance), "wrong recorded or accepted Strike declaration")
    if defender:
        require(payloads[2]["request_id"].strip() and payloads[2]["request_id"] != original["request"]
                and record["record_id"].strip() and result["result_id"].strip(), "invalid defender sequence")
        check_defender(payloads[2], payloads[3], game, request, sequence)
        return
    records = [record, payloads[3], payloads[6]]
    for ids in ([r["record_id"] for r in records], [r["result"]["result_id"] for r in records],
                [r["request"]["request_id"] for r in records] + [payloads[-1]["request_id"]]):
        require(len(ids) == len(set(ids)) and all(i.strip() for i in ids), "repeated decision identity")
    strike, = answer["declarations"]
    check_automatic(*payloads[2:5], game, sequence, TARGET, strike)
    check_automatic(*payloads[5:8], game, sequence, GROUP, strike)
    check_hits(payloads[8:-1], sequence, strike["weapon_profile_id"])
    # Core has rolled all seven dice. The offer belongs to the first one.
    check_offer(payloads[-1], game, request, events[8])


def verify(saved):
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[a-f0-9]{32}", session) and set(before) == {A, B}, "invalid session")
    actors = set()
    for viewer in (A, B):
        original = before[viewer]
        require(type(original["revision"]) is int and original["revision"] >= 0 and original["cursor"].strip()
                and original["request"].strip() and all(re.fullmatch(r"[a-f0-9]{64}", original[k])
                for k in ("rows", "ledgers", "decision", "expected")), "invalid receipt")
        row, view, request = snapshot(session, viewer)
        actors.add(request["actor_id"])
        require(row["rows"] == original["rows"] and row["ledgers"] == original["ledgers"], "board or CP changed")
        events = pile.multi.viewer_events(session, viewer, original, row, view)
        check_events(events, view["game_id"], original, request)
    require(len(actors) == 1, "players disagree on the pending actor")
    return actors.pop()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    require(path.is_absolute() and re.fullmatch(r"p5melee-[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected an absolute private melee receipt path")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        actor = verify(json.loads(path.read_bytes()))
        pending = "A's Frenzied Resilience" if actor == A else "B's first hit Command Re-roll"
        print(f"PASS — B declared Strike once, both boards and CP ledgers unchanged, {pending} pending")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print("Prepared B's pending melee declaration")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 melee declaration failed — {type(error).__name__}") from None
