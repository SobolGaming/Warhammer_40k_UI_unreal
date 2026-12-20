"""One Ranger long rifle on disposable Core 49.3.0 at 127.0.0.1:19159.

--prepare stops at A's Normal shooting declaration. Only the client declares.
--verify reads both player histories through the next unanswered decision.
Never resume setup, retry a mutation or share the private receipt.
"""

import argparse
import http.client
import json
import os
import re
import runpy
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace

flitting = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_flitting.py"))))
focus = flitting.focus
core, digest, ranger, rect = focus.core, focus.digest, focus.ranger, focus.rect
multi, decl = ranger.multi, ranger.multi.decl
A, B = PLAYERS = focus.PLAYERS
UNIT, ENEMY, FORGE = focus.UNITS[A], focus.UNITS[B], focus.FORGE
PREFIX = "p5rifle-"
SESSION = r"session-p5rifle-[0-9a-f]{32}"
POINTS = {A: [(3.5, 58, 0), (1, 58, 0), (1, 56, 0), (1, 54, 0), (1, 52, 0)], B: [(41, 58, 180)]}
MOVED = {A: [(x + 0.25, y, angle) for x, y, angle in POINTS[A]], B: POINTS[B]}
RIFLE = "000000592:long-rifle:standard"
PISTOL = "000000592:shuriken-pistol:standard"
TARGET, HIT = "select_resolve_target_unit", "attack_sequence.hit"


def require(ok, message):
    if not ok:
        raise SystemExit(f"P5 Ranger rifle failed - {message}")


def move_rangers(*, prefix=PREFIX):
    require(prefix in (PREFIX, "p4fury-", "p4surgepath-"), "wrong game prefix")
    session, revision, request_id = focus.start(prefix=prefix, points=POINTS)
    require(re.fullmatch("session-" + re.escape(prefix) + r"[0-9a-f]{32}", session), "wrong game")
    before, view, request = focus.snapshot(session, A, focus.SELECT, points=POINTS)
    require(before["revision"] == revision and before["request"] == request_id, "stale grant")
    before["option"] = focus.offer(request, view["game_id"])["option_id"]
    core.command(session, A, revision, focus.finite(request, before["option"]), request_id)
    row, view, request = focus.snapshot(session, A, focus.MOVE, points=POINTS)
    require(row["revision"] > revision and row["rows"] == before["rows"] and row["ledgers"] == before["ledgers"],
            "grant changed the battlefield or CP")
    focus.check_events(multi.viewer_events(session, A, before, row, view), before, view, request)
    p = focus.proposal(A, view, request, "normal_move")
    paths = []
    moved = deepcopy(view["battlefield_view"]["authoritative"]["models_by_id"])
    for model, data in moved.items():
        if data["owner_player_id"] == A:
            pose = data["pose"]
            x, y, angle = pose["position"]["x_inches"], pose["position"]["y_inches"], pose["facing_degrees"]
            paths.append(dict(model_id=model, poses=[ranger.pose(x, y, angle), ranger.pose(x + 0.25, y, angle)]))
            pose["position"]["x_inches"] += 0.25
    require(len(paths) == 5, "missing Ranger paths")
    body = dict(proposal_request_id=p["request_id"], proposal_kind=p["proposal_kind"], unit_instance_id=UNIT,
                movement_phase_action=p["movement_phase_action"], movement_mode=p["context"]["movement_mode"],
                witness=dict(model_paths=paths))
    core.command(session, A, row["revision"], focus.parameterized(body), row["request"])
    return session, dict(row, rows=digest(moved))


def snapshot(session, viewer, kind, *, actor=A):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    request, status = view["pending_decision"], meta["lifecycle_status"]
    require(meta["session_state"] == "active" and meta["terminal_reason"] is None
            and meta["game_id"] == view["game_id"] == session.removeprefix("session-")
            and view["viewer_player_id"] == viewer and type(revision) is int and type(meta["session_revision"]) is int
            and revision == meta["session_revision"] > 0 and meta["event_cursor"].strip()
            and re.fullmatch(focus.SHA, view["projection_state_hash"]) and meta["projection_state_hash"] == view["projection_state_hash"]
            and status["status_kind"] == "waiting_for_decision" and status["stage"] == view["stage"] == "battle"
            and view["current_setup_step"] is None and view["current_battle_phase"] == "shooting"
            and type(view["battle_round"]) is int and view["battle_round"] == 1 and view["nested_interaction_requests"] == []
            and request["actor_id"] == status["actor_id"] == actor and actor in PLAYERS and view["active_player_id"] == A
            and request["decision_type"] == status["decision_type"] == kind
            and request["request_id"].strip() and request["request_id"] == status["pending_request_id"]
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is (kind == decl.DECLARE)
            and (view["pending_proposal"] is not None) == (kind == decl.DECLARE), "unexpected Shooting snapshot")
    row = dict(viewer=viewer, revision=revision, cursor=meta["event_cursor"], request=request["request_id"],
               rows=focus.board(view, points=MOVED), ledgers=digest(view["public_command_point_ledgers"]))
    return row, view, request


def rifle_inventory(view, request, p):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    models = {m for m, row in rows.items() if row["owner_player_id"] == A}
    lead, = (m for m in models if rows[m]["pose"]["position"]["x_inches"] == MOVED[A][0][0])
    weapons, candidates = p["available_weapons"], p["target_candidates"]
    targets = {c["weapon_instance_id"]: c for c in candidates}
    require(len(models) == 5 and len(weapons) == len(candidates) == len(targets) == 10
            and set(targets) == {w["weapon_instance_id"] for w in weapons}
            and {(w["model_instance_id"], w["weapon_profile_id"]) for w in weapons}
            == {(model, profile) for model in models for profile in (RIFLE, PISTOL)}, "wrong Ranger weapon inventory")
    selected = None
    for weapon in weapons:
        key, model, profile = weapon["weapon_instance_id"], weapon["model_instance_id"], weapon["weapon_profile"]
        candidate = targets[key]
        binding = candidate["weapon_ability_selection_context"]
        require(key.strip() and weapon["weapon_profile_id"] == candidate["weapon_profile_id"] == profile["profile_id"]
                and weapon["wargear_id"] == profile["profile_id"].rsplit(":", 1)[0]
                and weapon.get("firing_deck_source_unit_instance_id") is None
                and weapon.get("firing_deck_source_model_instance_id") is None
                and candidate["attacker_unit_instance_id"] == UNIT and candidate["target_unit_instance_id"] == ENEMY
                and type(candidate["hit_roll_modifier"]) is int and candidate["hit_roll_modifier"] == 0
                and candidate["visibility_cache_key"] == p["visibility_cache_key"]
                and candidate["required_weapon_ability_selections"] == []
                and binding["source_request_id"] == request["request_id"] and binding["weapon_instance_id"] == key
                and digest(binding["target_profiles"]) == digest([dict(target_unit_instance_id=ENEMY, weapon_profile=profile)]),
                "wrong physical weapon, target or source context")
        witness = candidate["line_of_sight_witness"]
        if model != lead or profile["profile_id"] != RIFLE:
            require(candidate["is_legal"] is False and candidate["violation_code"] == "out_of_range"
                    and candidate["shooting_types"] == [] and candidate["observer_model_id"] is None
                    and candidate["target_visible_model_ids"] == candidate["target_in_range_model_ids"] == []
                    and witness is None, "unexpected additional shot or visibility evidence")
            continue
        require(candidate["is_legal"] is True and candidate["shooting_types"] == ["normal"]
                and candidate["violation_code"] is None and candidate["observer_model_id"] == model
                and digest(profile["attack_profile"]) == digest(dict(fixed_attacks=1, dice_expression=None))
                and candidate["target_visible_model_ids"] == candidate["target_in_range_model_ids"] == [FORGE]
                and isinstance(witness, dict) and witness["observer_model_id"] == model and witness["unit_visible"] is True
                and witness["visible_model_ids"] == witness["target_model_ids"] == [FORGE]
                and witness["los_cache_key"] == p["visibility_cache_key"]
                and witness["ruleset_descriptor_hash"] == p["ruleset_descriptor_hash"]
                and len(witness["model_records"]) == 1 and witness["model_records"][0]["target_model_id"] == FORGE
                and witness["model_records"][0]["model_visible"] is True, "wrong lead rifle or line of sight")
        selected = weapon
    require(selected is not None, "missing long rifle")
    return selected


def declaration(view, request):
    """Expected result for later comparison. Setup never submits this payload."""
    p = focus.proposal(A, view, request, "shooting_declaration")
    decl.context(p, view["game_id"])
    ctx, ui = request["payload"], request["interaction"]
    require(digest(ctx["proposal_request"]) == digest(p) and p["decision_type"] == decl.DECLARE
            and p["selected_shooting_type"] == "normal" and p["source_decision_request_id"].strip()
            and p["source_decision_request_id"] != p["request_id"] and p["source_decision_result_id"].strip()
            and p["visibility_cache_key"].strip() and p["ruleset_descriptor_hash"].strip()
            and [o["option_id"] for o in request["options"]] == [decl.PARAMETERIZED]
            and request["options"][0]["payload"] == {"submission_kind": "parameterized"}
            and ui["schema_version"] == "interaction-descriptor-v2-variants"
            and ui["interaction_kind"] == "weapon_allocation_matrix" and ui["submission_kind"] == "parameterized"
            and ui["proposal_kind"] == "shooting_declaration" and ui["selected_entity_ids"] == [UNIT]
            and ui["required_inputs"] == ["weapon_allocations", "target_allocations"]
            and ctx["request_context"] is None and ctx["nested_interaction_requests"] == []
            and p["firing_deck_value"] is None and p["shooting_weapon_selection_limits"] == []
            and p.get("targetless_weapon_candidates", []) == [], "wrong Normal declaration")
    weapon = rifle_inventory(view, request, p)
    shot = dict(attacker_model_instance_id=weapon["model_instance_id"], weapon_instance_id=weapon["weapon_instance_id"],
                wargear_id=weapon["wargear_id"], weapon_profile_id=RIFLE, target_unit_instance_id=ENEMY,
                shooting_type="normal", selected_weapon_ability_ids=[], firing_deck_source_unit_instance_id=None,
                firing_deck_source_model_instance_id=None)
    base = {k: p[k] for k in ("proposal_kind", "battle_round", "unit_instance_id", "source_decision_request_id",
                               "source_decision_result_id", "visibility_cache_key")}
    return dict(base, proposal_request_id=p["request_id"], player_id=A, firing_deck_selection=None, declarations=[shot])


def decline_ambush(session, old):
    row, view, request = snapshot(session, A, decl.STRATAGEM)
    require(row["revision"] > old["revision"] and row["request"] != old["request"]
            and row["rows"] == old["rows"] and row["ledgers"] == old["ledgers"], "move did not reach Shooting")
    option = flitting.check_ambush(request, view["game_id"])
    require(option == decl.DECLINE, "expected Outcast Ambush decline")
    core.command(session, A, row["revision"], focus.finite(request, option), row["request"])
    return row


def prepare(*, prefix=PREFIX):
    session, moved = move_rangers(prefix=prefix)
    old = decline_ambush(session, moved)
    shooter, view, request = snapshot(session, A, rect.END)
    decl.context(request["payload"], view["game_id"])
    option = rect.flow.choose(request, (UNIT,))
    require(shooter["revision"] > old["revision"] and shooter["ledgers"] == old["ledgers"] and shooter["rows"] == old["rows"]
            and shooter["request"] != old["request"] and option["payload"] == dict(unit_instance_id=UNIT)
            and {o["option_id"] for o in request["options"]} == {UNIT, "complete_shooting_phase"}, "wrong shooter")
    core.command(session, A, shooter["revision"], focus.finite(request, UNIT), shooter["request"])
    normal, view, request = snapshot(session, A, decl.TYPE)
    source = dict(source_decision_request_id=shooter["request"],
                  source_decision_result_id=request["payload"]["source_decision_result_id"])
    ctx = dict(game_id=view["game_id"], active_player_id=A, battle_round=1, phase="shooting", unit_instance_id=UNIT, **source)
    option = rect.flow.choose(request, ("normal",))
    require(normal["revision"] > shooter["revision"] and normal["request"] != shooter["request"]
            and normal["rows"] == shooter["rows"] and normal["ledgers"] == shooter["ledgers"]
            and source["source_decision_result_id"].strip()
            and digest(request["payload"]) == digest(dict(ctx, legal_shooting_types=["normal"]))
            and len(request["options"]) == 1 and digest(option["payload"]) == digest(
                dict(ctx, submission_kind=decl.TYPE, shooting_type="normal")), "wrong Normal shooting type")
    core.command(session, A, normal["revision"], focus.finite(request, "normal"), normal["request"])
    baseline = {}
    for viewer in PLAYERS:
        row, view, request = snapshot(session, viewer, decl.DECLARE)
        expected = declaration(view, request)
        if viewer == A:
            require(row["revision"] > normal["revision"] and row["request"] not in (shooter["request"], normal["request"])
                    and row["rows"] == normal["rows"] and row["ledgers"] == normal["ledgers"]
                    and all(expected[k] == v for k, v in source.items()), "stale declaration or wrong source")
        baseline[viewer] = dict(row, decision=digest(ranger.decision(request)), expected=digest(expected))
    return dict(session_id=session, baseline=baseline)


def automatic(payloads, kind, game, sequence):
    choice, record, auto = payloads
    result, ctx = record["result"], choice["payload"]
    require(len(choice["options"]) == 1 and digest(record["request"]) == digest(choice)
            and choice["actor_id"] == result["actor_id"] == ctx["attacker_player_id"] == A
            and choice["decision_type"] == result["decision_type"] == ctx["submission_kind"] == kind
            and choice["request_id"] == result["request_id"] and ctx["game_id"] == game
            and ctx["phase"] == "shooting" and type(ctx["battle_round"]) is int and ctx["battle_round"] == 1
            and ctx["attacking_unit_instance_id"] == UNIT, "wrong automatic decision")
    option, selected = choice["options"][0], result["payload"]
    require(option["option_id"].strip() and option["option_id"] == result["selected_option_id"]
            and digest(option["payload"]) == digest(selected) and selected["submission_kind"] == kind
            and ctx["sequence_id"] == selected["sequence_id"] == sequence and sequence.strip()
            and selected["target_unit_instance_id"] == ENEMY
            and auto == {k: result[k] for k in ("request_id", "result_id", "selected_option_id", "decision_type")},
            "wrong automatic choice or attestation")
    if kind == TARGET:
        require(ctx["target_unit_instance_ids"] == [ENEMY], "wrong automatic target")
    else:
        group = selected["gathered_group"]
        require(ctx["group_ids"] == [group["group_id"]] == [option["option_id"]]
                and ctx["target_unit_instance_id"] == group["target_unit_instance_id"] == ENEMY
                and digest(group["pool_indices"]) == digest([0])
                and type(group["total_attacks"]) is int and group["total_attacks"] == 1, "wrong gathered group")
    return result


def check_events(events, original, view):
    auto = ["decision_requested", "decision_recorded", "attack_sequence_auto_selection_recorded"]
    kinds = ["decision_recorded", "shooting_declaration_accepted", *auto, *auto, "dice_rolled", "decision_requested"]
    require([e["event_type"] for e in events] == kinds and len({e["event_id"] for e in events}) == len(kinds)
            and all(e["event_id"].strip() for e in events), "unexpected or duplicate declaration events")
    payloads = [e["payload"] for e in events]
    record, accepted = payloads[:2]
    issued, result = record["request"], record["result"]
    submitted = result["payload"]
    proposal = issued["payload"]["proposal_request"]
    require(digest(issued) == original["decision"] and digest(submitted) == original["expected"]
            and original["request"] == issued["request_id"] == result["request_id"] == submitted["proposal_request_id"]
            and issued["decision_type"] == result["decision_type"] == decl.DECLARE
            and issued["actor_id"] == result["actor_id"] == A and result["selected_option_id"] == decl.PARAMETERIZED,
            "wrong recorded declaration or physical rifle")
    game = view["game_id"]
    decl.context(accepted, game)
    history = dict(player_id=A, unit_instance_id=UNIT, battle_round=1, active_player_id=A,
                   phase="shooting", request_id=original["request"], result_id=result["result_id"])
    require(accepted["request_id"] == accepted["proposal_request_id"] == original["request"]
            and accepted["unit_instance_id"] == UNIT and accepted["result_id"] == result["result_id"]
            and accepted["visibility_cache_key"] == submitted["visibility_cache_key"]
            and accepted["phase_body_status"] == "declaration_accepted"
            and digest(accepted["ranged_attack_history_record"]) == digest(history)
            and accepted["one_shot_weapon_use_records"] == accepted["ineligible_unit_instance_ids"] == []
            and accepted.get("weapons_without_attacks", []) == [] and len(accepted["attack_pools"]) == 1,
            "wrong acceptance or attack history")
    shot, pool = submitted["declarations"][0], accepted["attack_pools"][0]
    target, = (c for c in proposal["target_candidates"] if c["weapon_instance_id"] == shot["weapon_instance_id"])
    binding = target["weapon_ability_selection_context"]
    # Only Core applies Heavy during declaration. The earlier candidate has no modifier.
    heavy = dict(modifier_id="declaration:weapon-ability:heavy", source_id="weapon-ability:heavy",
                 operation="add", operand=1, priority=0)
    require(all(pool[k] == v for k, v in shot.items())
            and pool["target_visible_model_ids"] == pool["target_in_range_model_ids"] == [FORGE]
            and pool["weapon_profile"]["profile_id"] == RIFLE
            and digest(pool["weapon_profile"]) == digest(binding["target_profiles"][0]["weapon_profile"])
            and "Heavy" in pool["weapon_profile"]["keywords"]
            and type(pool["hit_roll_modifier"]) is int and pool["hit_roll_modifier"] == 1
            and digest(pool["hit_roll_modifiers"]) == digest([heavy])
            and digest(pool["weapon_selection_context"]) == digest(binding)
            and type(pool["attacks"]) is int and pool["attacks"] == 1 and "pending_attack_count_bonus" not in pool,
            "wrong rifle, target, selection context or attack count")
    sequence = payloads[2]["payload"]["sequence_id"]
    resolved = automatic(payloads[2:5], TARGET, game, sequence)
    group = automatic(payloads[5:8], multi.GROUP, game, sequence)
    contribution = {k: v for k, v in shot.items() if k not in ("shooting_type", "selected_weapon_ability_ids")}
    require(digest(group["payload"]["gathered_group"]["contributions"]) == digest([dict(contribution, pool_index=0, attacks=1)]),
            "wrong physical contribution")
    dice, offered = payloads[-2:]
    requests = [submitted["source_decision_request_id"], original["request"], resolved["request_id"],
                group["request_id"], offered["request_id"]]
    results = [submitted["source_decision_result_id"], result["result_id"], resolved["result_id"], group["result_id"]]
    require(len(set(requests)) == 5 and len(set(results)) == 4 and all(k.strip() for k in requests + results),
            "reused decision identities")
    request = view["pending_decision"]
    ctx = decl.stratagem(request, game, "after_dice_roll")
    trigger = ctx["trigger_payload"]
    reroll = rect.flow.choose(request, ("use-stratagem:command-reroll:target:" + UNIT,))
    state = dict(original_result=dice, current_values=dice["values"], current_total=dice["total"],
                 rerolls=[], result_override=None)
    spec = dict(actor_id=A, roll_type=HIT, expression=dict(quantity=1, sides=6, modifier=0),
                reason=f"Hit roll for {RIFLE} attack {sequence}:pool-001:attack-001", reroll_forbidden_rule_ids=[])
    require(digest(offered) == digest(ranger.decision(request)) and request["payload"]["submission_family"] == "opportunity_window"
            and len(request["options"]) == 2 and reroll["payload"]["submission_kind"] == decl.STRATAGEM
            and trigger["affected_unit_instance_id"] == UNIT and trigger["source_phase"] == "shooting"
            and trigger["roll_id"] == dice["roll_id"] and dice["roll_id"].strip()
            and trigger["roll_type"] == HIT and dice["source"] == "rng" and digest(dice["spec"]) == digest(spec)
            and type(dice["total"]) is int and 1 <= dice["total"] <= 6 and digest(dice["values"]) == digest([dice["total"]])
            and digest(trigger["dice_roll_state"]) == digest(state), "wrong first hit roll or unanswered offer")


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "baseline"} and re.fullmatch(SESSION, session)
            and set(baseline) == set(PLAYERS), "invalid game")
    for viewer in PLAYERS:
        old = baseline[viewer]
        require(set(old) == {"viewer", "revision", "request", "cursor", "decision", "expected", "rows", "ledgers"}
                and old["viewer"] == viewer and old["request"].strip() and old["cursor"].strip()
                and type(old["revision"]) is int and old["revision"] > 0
                and all(re.fullmatch(focus.SHA, old[k]) for k in ("decision", "expected", "rows", "ledgers")),
                "invalid receipt")
    for viewer in PLAYERS:
        old = baseline[viewer]
        row, view, _ = snapshot(session, viewer, decl.STRATAGEM)
        require(row["revision"] > old["revision"] and row["request"] != old["request"]
                and row["rows"] == old["rows"] and row["ledgers"] == old["ledgers"], "stale request or changed board or CP")
        check_events(multi.viewer_events(session, viewer, old, row, view), old, view)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(r"p5rifle-[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected a private receipt")
    for actor in (PLAYERS if args.verify else (core.ADMIN, *PLAYERS)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Prepared A's Normal shooting declaration. Declare the one legal long rifle and stop at the next offer.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both histories confirm the one Ranger rifle against B's Forgefiend and the unanswered hit offer")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Ranger rifle failed - {type(error).__name__}") from None
