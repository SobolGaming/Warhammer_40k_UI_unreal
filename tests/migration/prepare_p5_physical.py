"""Prepare three Forgefiend cannons against one Lord of Skulls on Core 49.3.0.

Only the client selects copies 3 then 1 and confirms. Verification reads both
player histories through A's unanswered first attack-count re-roll offer.
"""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

oval = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p3_oval.py"))))
core, rect, digest = oval.core, oval.rect, oval.digest
multi = oval.complete.multi
decl = multi.decl
A, B = PLAYERS = oval.PLAYERS
UNITS, MODELS = oval.UNITS, oval.MODELS
# The isolated oval helper changes A's roster after rect builds its finite choices.
rect.CHOICES["select_movement_unit"] = UNITS[A]
SESSION = r"session-p5physical-[0-9a-f]{32}"
WARGEAR = "000002638:ectoplasma-cannon"
PROFILE = WARGEAR + ":standard"
D3 = dict(quantity=1, sides=3, modifier=0)
ROLL = "number_of_attacks_roll"
TARGET = "select_resolve_target_unit"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 physical weapons failed - {reason}")


def configure(payload):
    oval.configure(payload)
    config = payload["config"]
    require(re.fullmatch(oval.SESSION, "session-" + config["game_id"]), "wrong oval game")
    config["game_id"] = "p5physical-" + config["game_id"].removeprefix("p3oval-")


def decision(request):
    return {k: request[k] for k in ("request_id", "actor_id", "decision_type", "options", "payload")}


def snapshot(session, player, kind, *, session_pattern=SESSION):
    require(re.fullmatch(session_pattern, session), "invalid session")
    revision, view = core.projection(session, player)
    meta = oval.complete.metadata(session, player, revision, view)
    status, request = meta["lifecycle_status"], view["pending_decision"]
    require(meta["session_state"] == "active" and meta["terminal_reason"] is None
            and status["status_kind"] == "waiting_for_decision" and status["stage"] == view["stage"] == "battle"
            and status["actor_id"] == request["actor_id"] == view["active_player_id"] == A
            and status["decision_type"] == request["decision_type"] == kind
            and status["pending_request_id"] == request["request_id"] and request["request_id"].strip()
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is (kind == decl.DECLARE)
            and (kind == decl.DECLARE or view["pending_proposal"] is None)
            and view["current_setup_step"] is None and view["nested_interaction_requests"] == []
            and view["current_battle_phase"] == "shooting" and type(view["battle_round"]) is int
            and view["battle_round"] == 1, "expected A's first Shooting phase")
    oval.check_models(view)
    board = [view["battlefield_view"]["authoritative"]["models_by_id"], view["public_command_point_ledgers"]]
    row = dict(revision=revision, request=request["request_id"], cursor=meta["event_cursor"], rows=digest(board))
    return row, view, request


def declaration(view, request):
    """Reconstruct the expected wire payload for comparison only."""
    p, ctx, ui = view["pending_proposal"], request["payload"], request["interaction"]
    decl.context(p, view["game_id"])
    require(digest(p) == digest(ctx["proposal_request"]) and p["request_id"] == request["request_id"]
            and p["decision_type"] == request["decision_type"] == decl.DECLARE and p["actor_id"] == A
            and p["unit_instance_id"] == UNITS[A] and p["selected_shooting_type"] == "normal"
            and p["source_decision_request_id"].strip() and p["source_decision_result_id"].strip()
            and p["visibility_cache_key"].strip() and p["ruleset_descriptor_hash"].strip()
            and [o["option_id"] for o in request["options"]] == [decl.PARAMETERIZED]
            and request["options"][0]["payload"] == {"submission_kind": "parameterized"}
            and ui["schema_version"] == "interaction-descriptor-v2-variants"
            and ui["interaction_kind"] == "weapon_allocation_matrix" and ui["submission_kind"] == "parameterized"
            and ui["proposal_kind"] == p["proposal_kind"] == "shooting_declaration"
            and ui["selected_entity_ids"] == [UNITS[A]] and ui["required_inputs"] == ["weapon_allocations", "target_allocations"]
            and ctx["request_context"] is None and ctx["nested_interaction_requests"] == []
            and p["firing_deck_value"] is None and p["shooting_weapon_selection_limits"] == []
            and p.get("targetless_weapon_candidates", []) == [], "wrong Normal declaration")
    weapons, candidates = p["available_weapons"], p["target_candidates"]
    targets = {c["weapon_instance_id"]: c for c in candidates}
    require(len(weapons) == len(candidates) == len(targets) == 3
            and set(targets) == {w["weapon_instance_id"] for w in weapons}, "expected three distinct physical copies")
    profile = weapons[0]["weapon_profile"]
    require(profile["profile_id"] == PROFILE and profile["attack_profile"]["fixed_attacks"] is None
            and digest(profile["attack_profile"]["dice_expression"]) == digest(D3), "expected Ectoplasma cannon D3")
    rows = []
    for weapon in weapons:
        copy = weapon["weapon_instance_id"]
        c = targets[copy]
        binding, witness = c["weapon_ability_selection_context"], c["line_of_sight_witness"]
        require(copy.strip() and weapon["model_instance_id"] == MODELS[A] and weapon["wargear_id"] == WARGEAR
                and weapon["weapon_profile_id"] == c["weapon_profile_id"] == PROFILE
                and digest(weapon["weapon_profile"]) == digest(profile)
                and weapon.get("firing_deck_source_unit_instance_id") is None
                and weapon.get("firing_deck_source_model_instance_id") is None
                and c["attacker_unit_instance_id"] == UNITS[A] and c["target_unit_instance_id"] == UNITS[B]
                and c["required_weapon_ability_selections"] == [] and c["is_legal"] is True
                and c["violation_code"] is None and c["shooting_types"] == ["normal"]
                and binding["source_request_id"] == request["request_id"] and binding["weapon_instance_id"] == copy
                and binding["target_profiles"] == [dict(target_unit_instance_id=UNITS[B], weapon_profile=profile)]
                and c["observer_model_id"] == witness["observer_model_id"] == MODELS[A] and witness["unit_visible"] is True
                and c["target_visible_model_ids"] == c["target_in_range_model_ids"] == [MODELS[B]]
                and witness["visible_model_ids"] == witness["target_model_ids"] == [MODELS[B]]
                and witness["los_cache_key"] == c["visibility_cache_key"] == p["visibility_cache_key"]
                and witness["ruleset_descriptor_hash"] == p["ruleset_descriptor_hash"], "wrong cannon, binding or target")
        rows.append(dict(attacker_model_instance_id=MODELS[A], weapon_instance_id=copy, wargear_id=WARGEAR,
                         weapon_profile_id=PROFILE, target_unit_instance_id=UNITS[B], shooting_type="normal",
                         selected_weapon_ability_ids=[], firing_deck_source_unit_instance_id=None,
                         firing_deck_source_model_instance_id=None))
    base = {k: p[k] for k in ("proposal_kind", "battle_round", "unit_instance_id", "source_decision_request_id",
                               "source_decision_result_id", "visibility_cache_key")}
    return dict(base, proposal_request_id=p["request_id"], player_id=A, firing_deck_selection=None,
                declarations=[rows[0], rows[2]])


def prepare(*, equipment=configure, session_pattern=SESSION):
    # Reuse the public deployment and Remain Stationary route, then only submit finite choices.
    session = rect.prepare(equipment=equipment)
    seen, last = set(), 0
    for kind, choice in ((rect.END, UNITS[A]), (decl.STRATAGEM, decl.DECLINE), (decl.TYPE, "normal")):
        row, view, request = snapshot(session, A, kind, session_pattern=session_pattern)
        require(row["revision"] > last and row["request"] not in seen, "stale preparation request")
        option = rect.flow.choose(request, (choice,))
        if kind == rect.END:
            rect.check_offer(view)
            shooter = row["request"]
        elif kind == decl.STRATAGEM:
            ctx = decl.stratagem(request, view["game_id"], "just_after_friendly_unit_selected_to_shoot")
            trigger = ctx["trigger_payload"]
            selected = trigger["shooting_unit_selection"]
            require(trigger["selected_unit_instance_id"] == selected["unit_instance_id"] == UNITS[A]
                    and selected["player_id"] == A and selected["request_id"] == shooter
                    and selected["result_id"].strip(), "wrong shooter")
            source = dict(source_decision_request_id=shooter, source_decision_result_id=selected["result_id"])
        else:
            ctx = dict(game_id=view["game_id"], active_player_id=A, battle_round=1, phase="shooting",
                       unit_instance_id=UNITS[A], **source)
            require(digest(request["payload"]) == digest(dict(ctx, legal_shooting_types=["normal"]))
                    and len(request["options"]) == 1 and digest(option["payload"]) == digest(
                        dict(ctx, submission_kind=decl.TYPE, shooting_type="normal")), "wrong Normal choice")
        seen.add(row["request"])
        last = row["revision"]
        core.command(session, A, last, dict(submission_kind="finite_option", option_id=option["option_id"]), row["request"])
    baseline = {}
    for player in PLAYERS:
        row, view, request = snapshot(session, player, decl.DECLARE, session_pattern=session_pattern)
        expected = declaration(view, request)
        if player == A:
            require(row["revision"] > last and row["request"] not in seen
                    and all(expected[k] == v for k, v in source.items()), "stale declaration source")
        baseline[player] = dict(row, decision=digest(decision(request)), expected=digest(expected))
    return dict(session_id=session, baseline=baseline)


def automatic(payloads, kind, game, sequence):
    choice, recorded, auto = payloads
    result, ctx = recorded["result"], choice["payload"]
    require(len(choice["options"]) == 1 and digest(recorded["request"]) == digest(choice)
            and choice["actor_id"] == result["actor_id"] == ctx["attacker_player_id"] == A
            and choice["decision_type"] == result["decision_type"] == ctx["submission_kind"] == kind
            and choice["request_id"] == result["request_id"] and ctx["game_id"] == game
            and ctx["phase"] == "shooting" and type(ctx["battle_round"]) is int and ctx["battle_round"] == 1
            and ctx["attacking_unit_instance_id"] == UNITS[A], "wrong automatic decision")
    option, selection = choice["options"][0], result["payload"]
    require(option["option_id"].strip() and option["option_id"] == result["selected_option_id"]
            and digest(option["payload"]) == digest(selection) and selection["submission_kind"] == kind
            and ctx["sequence_id"] == selection["sequence_id"] == sequence and sequence.strip()
            and selection["target_unit_instance_id"] == UNITS[B]
            and auto == {k: result[k] for k in ("request_id", "result_id", "selected_option_id", "decision_type")},
            "wrong automatic selection or attestation")
    if kind == TARGET:
        require(ctx["target_unit_instance_ids"] == [UNITS[B]], "wrong automatic target")
    else:
        group = selection["gathered_group"]
        require(ctx["group_ids"] == [group["group_id"]] == [option["option_id"]]
                and ctx["target_unit_instance_id"] == group["target_unit_instance_id"] == UNITS[B]
                and digest(group["pool_indices"]) == digest([0, 1])
                and type(group["total_attacks"]) is int and group["total_attacks"] == 0, "wrong gathered group")
    return result


def check_events(events, original, view):
    auto = ["decision_requested", "decision_recorded", "attack_sequence_auto_selection_recorded"]
    kinds = ["decision_recorded", "shooting_declaration_accepted", *auto, *auto,
             "dice_rolled", "random_characteristic_rolled", "decision_requested"]
    require([e["event_type"] for e in events] == kinds and len({e["event_id"] for e in events}) == len(kinds)
            and all(e["event_id"].strip() for e in events), "unexpected events or repeated command")
    payloads = [e["payload"] for e in events]
    record, accepted = payloads[:2]
    issued, result = record["request"], record["result"]
    submitted = result["payload"]
    proposal = issued["payload"]["proposal_request"]
    require(digest(issued) == original["decision"] and digest(submitted) == original["expected"]
            and original["request"] == issued["request_id"] == result["request_id"] == submitted["proposal_request_id"]
            and issued["decision_type"] == result["decision_type"] == decl.DECLARE
            and issued["actor_id"] == result["actor_id"] == A and result["selected_option_id"] == decl.PARAMETERIZED,
            "wrong recorded request, physical copies or submission order")
    game = view["game_id"]
    decl.context(accepted, game)
    pools = accepted["attack_pools"]
    history = dict(player_id=A, unit_instance_id=UNITS[A], battle_round=1, active_player_id=A,
                   phase="shooting", request_id=original["request"], result_id=result["result_id"])
    require(accepted["request_id"] == accepted["proposal_request_id"] == original["request"]
            and accepted["unit_instance_id"] == UNITS[A] and accepted["result_id"] == result["result_id"]
            and accepted["visibility_cache_key"] == submitted["visibility_cache_key"]
            and accepted["phase_body_status"] == "declaration_accepted"
            and digest(accepted["ranged_attack_history_record"]) == digest(history)
            and accepted["one_shot_weapon_use_records"] == accepted["ineligible_unit_instance_ids"] == []
            and accepted.get("weapons_without_attacks", []) == [] and len(pools) == len(submitted["declarations"]) == 2,
            "wrong acceptance or attack history")
    contributions = []
    for index, (row, pool) in enumerate(zip(submitted["declarations"], pools, strict=True)):
        require(all(pool[k] == v for k, v in row.items())
                and pool["target_visible_model_ids"] == pool["target_in_range_model_ids"] == [MODELS[B]]
                and pool["weapon_profile"]["profile_id"] == PROFILE
                and pool["weapon_selection_context"]["weapon_instance_id"] == row["weapon_instance_id"]
                and pool["weapon_selection_context"]["source_request_id"] == proposal["request_id"]
                and type(pool["attacks"]) is int and pool["attacks"] == 0
                and type(pool["pending_attack_count_bonus"]) is int, "wrong accepted physical pool")
        fields = {k: v for k, v in row.items() if k not in ("shooting_type", "selected_weapon_ability_ids")}
        contributions.append(dict(fields, pool_index=index, attacks=0))
    sequence = payloads[2]["payload"]["sequence_id"]
    target = automatic(payloads[2:5], TARGET, game, sequence)
    group = automatic(payloads[5:8], multi.GROUP, game, sequence)
    require(digest(group["payload"]["gathered_group"]["contributions"]) == digest(contributions),
            "wrong physical contributions")
    dice, count, offered = payloads[-3:]
    requests = [submitted["source_decision_request_id"], original["request"], target["request_id"],
                group["request_id"], offered["request_id"]]
    results = [submitted["source_decision_result_id"], result["result_id"], target["result_id"], group["result_id"]]
    require(len(set(requests)) == 5 and len(set(results)) == 4 and all(k.strip() for k in requests + results),
            "reused request or result")
    request = view["pending_decision"]
    ctx = decl.stratagem(request, game, "after_dice_roll")
    trigger = ctx["trigger_payload"]
    reroll = rect.flow.choose(request, ("use-stratagem:command-reroll:target:" + UNITS[A],))
    scope = f"ranged-gather:{sequence}:pool-001:{pools[0]['weapon_instance_id']}"
    state, values = count["roll_state"], dice["values"]
    require(digest(offered) == digest(decision(request)) and request["payload"]["submission_family"] == "opportunity_window"
            and len(request["options"]) == 2 and reroll["payload"]["submission_kind"] == decl.STRATAGEM
            and trigger["affected_unit_instance_id"] == UNITS[A] and trigger["source_phase"] == "shooting"
            and trigger["ranged_attack_count_scope_id"] == count["scope_id"] == scope
            and count["characteristic"] == "attacks" and count["timing"] == "per_weapon"
            and dice["spec"]["actor_id"] == A and trigger["roll_type"] == dice["spec"]["roll_type"] == ROLL
            and trigger["roll_id"] == dice["roll_id"] and dice["roll_id"].strip()
            and digest(dice["spec"]["expression"]) == digest(D3) and len(values) == 1
            and type(values[0]) is int and 1 <= values[0] <= 3
            and all(type(v) is int and v == values[0] for v in (dice["total"], count["value"], state["current_total"]))
            and digest(state["original_result"]) == digest(dice) and digest(state["current_values"]) == digest(values)
            and state["rerolls"] == [] and state["result_override"] is None
            and digest(trigger["dice_roll_state"]) == digest(state), "expected first cannon's unanswered D3 offer")


def verify(saved, *, session_pattern=SESSION, capture=False):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "baseline"} and re.fullmatch(session_pattern, session)
            and set(baseline) == set(PLAYERS) and all(
                set(row) == {"revision", "cursor", "request", "decision", "rows", "expected"}
                and type(row["revision"]) is int and row["revision"] > 0 and row["cursor"].strip()
                and row["request"].strip() and all(re.fullmatch(oval.complete.SHA, row[k]) for k in ("rows", "expected", "decision"))
                for row in baseline.values()), "invalid receipt")
    verified = {}
    for player in PLAYERS:
        original = baseline[player]
        row, view, request = snapshot(session, player, decl.STRATAGEM, session_pattern=session_pattern)
        require(row["revision"] > original["revision"] and row["request"] != original["request"]
                and row["rows"] == original["rows"], "stale request, changed models or CP spend")
        events = multi.viewer_events(session, player, original, row, view)
        check_events(events, original, view)
        if capture:
            verified[player] = row, view, request, events
    if capture:
        return verified


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(r"p5physical-[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path,
            "expected private physical weapon receipt")
    for actor in (PLAYERS if args.verify else (core.ADMIN, *PLAYERS)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream)
        print("Prepared A's three Ectoplasma cannons for Normal shooting")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both histories show copies 1 and 3, one gathered group and an unanswered D3 offer")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 physical weapons failed - {type(error).__name__}") from None
