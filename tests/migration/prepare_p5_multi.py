"""Start at A's two eligible weapons, then verify one declaration before group selection."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace
from urllib.parse import urlencode

decl = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_declaration.py"))))
core, rect, A, B = decl.core, decl.rect, decl.A, decl.B
UNITS, MODELS = decl.UNITS, decl.MODELS
digest, context, DECLARE, PARAMETERIZED = decl.digest, decl.context, decl.DECLARE, decl.PARAMETERIZED
GROUP = "select_attack_weapon_group"
ICHOR = "000002642:ichor-cannon"


def require(ok, reason="unexpected weapon or target"):
    if not ok:
        raise SystemExit(f"P5 two weapons failed — {reason}")


def prepare():
    session = rect.prepare(prefix="p5decl-", equipment=add_ichor)
    return decl.prepare_normal(session, declaration, both_streams=True)


def add_ichor(payload):
    # Only the public session-create input changes. Keep the same catalog, poses,
    # private seed generation and second player's issued roster.
    a, b = payload["config"]["army_muster_requests"]
    require(a["player_id"] == rect.A and b["player_id"] == rect.B)
    unit, = a["unit_selections"]
    skull, = unit["wargear_selections"]
    require(unit["unit_selection_id"] == rect.LORD and unit["datasheet_id"] == "000002642"
            and skull["model_profile_id"] == "000002642:khorne-lord-of-skulls"
            and skull["option_id"] == "000002642:skullhurler:option-2"
            and skull["wargear_ids"] == ["000002642:skullhurler"])
    unit["wargear_selections"] = [{
        "option_id": "000002642:gorestorm-cannon-ichor-cannon:option-1",
        "model_profile_id": skull["model_profile_id"], "wargear_ids": [ICHOR],
        "bearer_assignments": [{"wargear_id": ICHOR, "model_ordinal": 1, "selection_count": 1}],
    }, skull]


def declaration(view, request):
    p, ctx, ui = view["pending_proposal"], request["payload"], request["interaction"]
    context(p, view["game_id"])
    target, attacker = UNITS[B], UNITS[A]
    model, enemy = MODELS[A], MODELS[B]
    require(p == ctx["proposal_request"] and p["request_id"] == request["request_id"]
            and p["actor_id"] == A and p["unit_instance_id"] == attacker and p["decision_type"] == DECLARE
            and p["proposal_kind"] == ui["proposal_kind"] == "shooting_declaration"
            and p["selected_shooting_type"] == "normal" and p["visibility_cache_key"].strip()
            and p["source_decision_request_id"].strip() and p["source_decision_result_id"].strip()
            and ui["schema_version"] == "interaction-descriptor-v2-variants"
            and ui["submission_kind"] == "parameterized" and ui["interaction_kind"] == "weapon_allocation_matrix"
            and ui["selected_entity_ids"] == [attacker] and ui["required_inputs"] == ["weapon_allocations", "target_allocations"]
            and [o["option_id"] for o in request["options"]] == [PARAMETERIZED]
            and request["options"][0]["payload"] == {"submission_kind": "parameterized"}
            and ctx["request_context"] is None and ctx["nested_interaction_requests"] == view["nested_interaction_requests"] == []
            and p["firing_deck_value"] is None and p["shooting_weapon_selection_limits"] == []
            and not p.get("targetless_weapon_candidates"))
    weapons, candidates = p["available_weapons"], p["target_candidates"]
    by_copy = {c["weapon_instance_id"]: c for c in candidates}
    require(len(weapons) == len(candidates) == len(by_copy) == 2
            and set(by_copy) == {w["weapon_instance_id"] for w in weapons}
            and {w["weapon_profile_id"] for w in weapons} == {decl.SKULL, ICHOR + ":standard"})
    rows = []
    for weapon in weapons:
        copy_id, profile = weapon["weapon_instance_id"], weapon["weapon_profile_id"]
        c = by_copy[copy_id]
        require(copy_id.strip() and weapon["model_instance_id"] == model
                and weapon["weapon_profile"]["profile_id"] == c["weapon_profile_id"] == profile
                and weapon["wargear_id"] == profile.rsplit(":", 1)[0]
                and weapon.get("firing_deck_source_unit_instance_id") is None
                and weapon.get("firing_deck_source_model_instance_id") is None
                and c["attacker_unit_instance_id"] == attacker and c["target_unit_instance_id"] == target
                and c["required_weapon_ability_selections"] == [] and c["visibility_cache_key"] == p["visibility_cache_key"]
                and c["is_legal"] is True and c["violation_code"] is None and c["shooting_types"] == ["normal"]
                and c["observer_model_id"] == model and c["target_visible_model_ids"] == c["target_in_range_model_ids"] == [enemy])
        binding = c["weapon_ability_selection_context"]
        witness = c["line_of_sight_witness"]
        require(binding["source_request_id"] == request["request_id"] and binding["weapon_instance_id"] == copy_id
                and binding["target_profiles"] == [{"target_unit_instance_id": target, "weapon_profile": weapon["weapon_profile"]}]
                and witness["observer_model_id"] == model and witness["unit_visible"] is True
                and witness["visible_model_ids"] == witness["target_model_ids"] == [enemy]
                and witness["los_cache_key"] == p["visibility_cache_key"]
                and witness["ruleset_descriptor_hash"] == p["ruleset_descriptor_hash"])
        rows.append({"attacker_model_instance_id": model, "weapon_instance_id": copy_id,
                     "wargear_id": weapon["wargear_id"], "weapon_profile_id": profile,
                     "target_unit_instance_id": target, "shooting_type": c["shooting_types"][0],
                     "selected_weapon_ability_ids": [], "firing_deck_source_unit_instance_id": None,
                     "firing_deck_source_model_instance_id": None})
    result = {k: p[k] for k in ("proposal_kind", "battle_round", "unit_instance_id", "source_decision_request_id",
                                "source_decision_result_id", "visibility_cache_key")}
    return dict(result, proposal_request_id=request["request_id"], player_id=A, firing_deck_selection=None, declarations=rows)


def check_events(events, game, original, request):
    next_request = request["request_id"]
    kinds = ["decision_recorded", "shooting_declaration_accepted", "decision_requested", "decision_recorded",
             "attack_sequence_auto_selection_recorded", "decision_requested"]
    require([e["event_type"] for e in events] == kinds and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() and type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, original["revision"] + 1)), "wrong viewer history")
    payloads = [e["payload"] for e in events]
    record, accepted = payloads[:2]
    offered = payloads[-1]
    request_before, result = record["request"], record["result"]
    submitted = result["payload"]
    proposal = request_before["payload"]["proposal_request"]
    require(request_before["actor_id"] == result["actor_id"] == A and request_before["decision_type"] == result["decision_type"] == DECLARE
            and original["request"] == request_before["request_id"] == result["request_id"] == submitted["proposal_request_id"]
            and result["selected_option_id"] == PARAMETERIZED and digest(submitted) == original["expected"]
            and proposal["request_id"] == original["request"] and all(proposal[k] == submitted[k] for k in (
                "source_decision_request_id", "source_decision_result_id", "unit_instance_id", "visibility_cache_key"))
            and offered["request_id"] == next_request and offered["decision_type"] == GROUP
            and offered["actor_id"] == A, "wrong recorded declaration or next decision")
    require(digest(request_before) == original["decision"], "wrong original request")
    context(accepted, game)
    require(accepted["request_id"] == accepted["proposal_request_id"] == original["request"]
            and accepted["result_id"] == result["result_id"] and result["result_id"].strip()
            and accepted["unit_instance_id"] == UNITS[A] and accepted["phase_body_status"] == "declaration_accepted"
            and accepted["visibility_cache_key"] == submitted["visibility_cache_key"]
            and not accepted.get("weapons_without_attacks") and len(accepted["attack_pools"]) == len(submitted["declarations"]) == 2,
            "wrong acceptance or pool count")
    pools = accepted["attack_pools"]
    for row, pool in zip(submitted["declarations"], pools, strict=True):
        require(all(pool[k] == value for k, value in row.items())
                and pool["target_in_range_model_ids"] == pool["target_visible_model_ids"] == [MODELS[B]]
                and pool["weapon_profile"]["profile_id"] == row["weapon_profile_id"]
                and type(pool["attacks"]) is int and pool["attacks"] == 0, "wrong or prematurely rolled pool")
    target, recorded, auto = payloads[2:5]
    for choice in (target, offered):
        scope = choice["payload"]
        require(scope["game_id"] == game and scope["phase"] == "shooting"
                and type(scope["battle_round"]) is int and scope["battle_round"] == 1
                and scope["attacking_unit_instance_id"] == UNITS[A], "wrong attacking context")
    require(len(target["options"]) == 1, "ambiguous automatic target")
    chosen = target["options"][0]
    selected = recorded["result"]
    selection, ctx = chosen["payload"], target["payload"]
    sequence = ctx["sequence_id"]
    require(sequence.strip() and len({original["request"], target["request_id"], next_request}) == 3
            and target["request_id"].strip() and target["request_id"] == selected["request_id"]
            and selected["result_id"].strip() and selected["result_id"] != result["result_id"]
            and digest(recorded["request"]) == digest(target)
            and target["actor_id"] == selected["actor_id"] == ctx["attacker_player_id"] == A
            and target["decision_type"] == selected["decision_type"] == ctx["submission_kind"]
            == selection["submission_kind"] == "select_resolve_target_unit"
            and selected["selected_option_id"] == chosen["option_id"]
            and digest(selection) == digest(selected["payload"]) and sequence == selection["sequence_id"]
            and ctx["target_unit_instance_ids"] == [UNITS[B]] and selection["target_unit_instance_id"] == UNITS[B]
            and auto == {k: selected[k] for k in ("request_id", "result_id", "selected_option_id", "decision_type")},
            "wrong automatic target or attestation")
    ctx = offered["payload"]
    options = offered["options"]
    ids = [o["option_id"] for o in options]
    require(len(ids) == len(set(ids)) == 2 and all(i.strip() for i in ids)
            and len(ctx["group_ids"]) == 2 and set(ids) == set(ctx["group_ids"])
            and ctx["attacker_player_id"] == A and ctx["sequence_id"] == sequence
            and ctx["target_unit_instance_id"] == UNITS[B] and ctx["submission_kind"] == GROUP
            and offered["decision_type"] == GROUP and offered["actor_id"] == A
            and digest(offered) == digest({k: request[k] for k in ("actor_id", "decision_type", "request_id", "options", "payload")}),
            "wrong pending groups")
    # Group IDs can sort independently of the ordered declaration.
    remaining = {0, 1}
    for option in options:
        selection = option["payload"]
        group = selection["gathered_group"]
        require(len(group["pool_indices"]) == 1, "expected one weapon per group")
        index = group["pool_indices"][0]
        require(type(index) is int and index in remaining, "missing or repeated pool")
        remaining.remove(index)
        contribution = {k: pools[index][k] for k in ("weapon_instance_id", "attacker_model_instance_id", "wargear_id",
                        "weapon_profile_id", "target_unit_instance_id", "firing_deck_source_unit_instance_id",
                        "firing_deck_source_model_instance_id")}
        require(selection["submission_kind"] == GROUP and selection["sequence_id"] == sequence
                and selection["target_unit_instance_id"] == group["target_unit_instance_id"] == UNITS[B]
                and option["option_id"] == group["group_id"] and type(group["total_attacks"]) is int
                and group["total_attacks"] == 0
                and digest(group["contributions"]) == digest([{**contribution, "pool_index": index, "attacks": 0}]),
                "wrong group membership or attack count")


def viewer_events(session, viewer, original, row, view):
    query = urlencode({"cursor": original["cursor"], "limit": 500})
    delta = core.request(viewer, f"/sessions/{session}/events?{query}")
    require(delta["schema_version"] == "event-delta-v6-viewer-identities"
            and delta["visibility_role"] == "player" and delta["session_id"] == session
            and delta["game_id"] == view["game_id"] and delta["supplied_cursor"] == original["cursor"]
            and type(delta["from_revision"]) is int and delta["from_revision"] == original["revision"]
            and type(delta["to_revision"]) is int and delta["to_revision"] == row["revision"]
            and isinstance(delta["events"], list) and len(delta["events"]) == row["revision"] - original["revision"]
            and all(type(event.get("sequence_number")) is int and event["sequence_number"] == sequence
                    for sequence, event in enumerate(delta["events"], original["revision"] + 1))
            and delta["projection_state_hash"] == view["projection_state_hash"]
            and delta["has_more"] is False and delta["resync_required"] is False, "incomplete player events")
    return delta["events"]


def verify(saved, *, capture_groups=False):
    verified = {}
    session, before = saved["session_id"], saved["baseline"]
    require(set(before) == {A, B} and all(type(row["revision"]) is int and row["revision"] >= 0
            and row["request"].strip() and row["cursor"].strip()
            and all(re.fullmatch(r"[0-9a-f]{64}", row[k]) for k in ("rows", "decision", "expected"))
            for row in before.values()), "invalid receipt")
    for viewer in (A, B):
        row, view, request = decl.snapshot(session, viewer, GROUP, include_cursor=capture_groups)
        original = before[viewer]
        require(row["revision"] > original["revision"] and row["request"] != original["request"]
                and row["rows"] == original["rows"], "unchanged decision or changed board")
        events = viewer_events(session, viewer, original, row, view)
        check_events(events, view["game_id"], original, request)
        if capture_groups:
            verified[viewer] = row, view, request
    if capture_groups:
        return verified


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    path = args.verify or args.prepare
    require(re.fullmatch(r"p5multi-[0-9a-f]{32}\.json", path.name) and core.LOCAL.resolve() == core.LOCAL
            and path.resolve() == core.LOCAL / path.name, "expected private declaration receipt")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — one declaration, two pools, two pending groups and both viewer histories")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print("Prepared A's pending Normal shooting declaration")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 two weapons failed — {type(error).__name__}") from None
