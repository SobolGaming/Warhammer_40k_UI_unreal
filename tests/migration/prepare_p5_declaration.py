"""Prepare and verify one Normal shooting declaration on development Core 49.3.0.

--prepare stops with A's declaration pending. Only the client submits it.
--verify reads both player views and A's event delta, leaving the next choice untouched.
"""

import argparse
import hashlib
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace
from urllib.parse import urlencode

helpers = Path(__file__).resolve().parents[2] / "tests/migration"
rect = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p3_rect.py")))
core, A, B = rect.core, rect.A, rect.B
UNITS, MODELS = rect.UNITS, rect.MODELS
TYPE = "select_shooting_type"
DECLARE = "submit_shooting_declaration"
PARAMETERIZED = "submit_parameterized_payload"
STRATAGEM = "use_stratagem"
DECLINE = "decline_stratagem_window"
REROLL = "use-stratagem:command-reroll:target:" + UNITS[A]
SKULL = "000002642:skullhurler:standard"
CANNON = "000002642:gorestorm-cannon:standard"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 declaration failed — {reason}")


def digest(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True, allow_nan=False).encode()).hexdigest()


def context(payload, game):
    require(payload["game_id"] == game and payload["active_player_id"] == A and payload["phase"] == "shooting"
            and type(payload["battle_round"]) is int and payload["battle_round"] == 1, "wrong shooting context")


def read(session, viewer, kind):
    require(re.fullmatch(r"session-p5decl-[0-9a-f]{32}", session), "invalid session")
    revision, view = core.projection(session, viewer)
    request = view["pending_decision"]
    require(type(revision) is int and revision >= 0 and view["viewer_player_id"] == viewer
            and view["game_id"] == session.removeprefix("session-") and view["stage"] == "battle"
            and view["current_setup_step"] is None and view["current_battle_phase"] == "shooting"
            and type(view["battle_round"]) is int and view["battle_round"] == 1
            and view["active_player_id"] == request["actor_id"] == A and request["decision_type"] == kind
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is (kind == DECLARE) and request["request_id"].strip()
            and (kind == DECLARE or view["pending_proposal"] is None), "unexpected shooting view")
    rect.check_models(view)
    return revision, view, request


def stratagem(request, game, trigger):
    payload = request["payload"]
    ctx = payload["stratagem_context"]
    context(ctx, game)
    decline = rect.flow.choose(request, (DECLINE,))
    require(payload["finite"] is True and ctx["player_id"] == A and ctx["trigger_kind"] == trigger
            and decline["payload"]["submission_kind"] == DECLINE, "unexpected stratagem window")
    return ctx


def prepare():
    session = rect.prepare(prefix="p5decl-")
    return prepare_normal(session, declaration)


def prepare_normal(session, expected_declaration, *, both_streams=False):
    seen = set()
    last = -1
    for kind, choice in ((rect.END, UNITS[A]), (STRATAGEM, DECLINE), (TYPE, "normal")):
        revision, view, request = read(session, A, kind)
        require(revision > last and request["request_id"] not in seen, "stale preparation request")
        option = rect.flow.choose(request, (choice,))
        if kind == rect.END:
            rect.check_offer(view)
            shooter = request["request_id"]
        elif kind == STRATAGEM:
            ctx = stratagem(request, view["game_id"], "just_after_friendly_unit_selected_to_shoot")
            trigger = ctx["trigger_payload"]
            selection = trigger["shooting_unit_selection"]
            require(trigger["selected_unit_instance_id"] == selection["unit_instance_id"] == UNITS[A]
                    and selection["player_id"] == A and selection["request_id"] == shooter
                    and selection["result_id"].strip(), "wrong selected shooter")
            source = (shooter, selection["result_id"])
        else:
            ctx = request["payload"]
            context(ctx, view["game_id"])
            require((ctx["source_decision_request_id"], ctx["source_decision_result_id"]) == source
                    and ctx["unit_instance_id"] == UNITS[A] and ctx["legal_shooting_types"] == ["normal"]
                    and len(request["options"]) == 1 and option["payload"]["submission_kind"] == TYPE
                    and option["payload"]["shooting_type"] == "normal"
                    and all(option["payload"][k] == ctx[k] for k in ctx if k != "legal_shooting_types"),
                    "wrong Normal choice")
        seen.add(request["request_id"])
        last = revision
        core.command(session, A, revision, {"submission_kind": "finite_option", "option_id": option["option_id"]},
                     request["request_id"])
    baseline = {}
    for viewer in (A, B):
        row, view, request = snapshot(session, viewer, DECLARE)
        proposal = view["pending_proposal"]
        expected = expected_declaration(view, request)
        baseline[viewer] = row
        if viewer == A or both_streams:
            row["expected"] = digest(expected)
        if both_streams:
            row["decision"] = digest({k: request[k] for k in ("actor_id", "decision_type", "request_id", "options", "payload")})
        if viewer == A:
            require(row["revision"] > last and row["request"] not in seen
                    and (proposal["source_decision_request_id"], proposal["source_decision_result_id"]) == source,
                    "wrong declaration source")
    return {"session_id": session, "baseline": baseline}


def declaration(view, request):
    """Reconstruct the one permitted submission for later comparison only."""
    p, ctx, ui = view["pending_proposal"], request["payload"], request["interaction"]
    context(p, view["game_id"])
    require(ctx["proposal_request"] == p and p["request_id"] == request["request_id"]
            and p["decision_type"] == DECLARE and p["proposal_kind"] == "shooting_declaration"
            and p["actor_id"] == A and p["unit_instance_id"] == UNITS[A] and p["selected_shooting_type"] == "normal"
            and p["source_decision_request_id"].strip() and p["source_decision_result_id"].strip()
            and p["visibility_cache_key"].strip(), "wrong declaration context")
    require([o["option_id"] for o in request["options"]] == [PARAMETERIZED]
            and request["options"][0]["payload"] == {"submission_kind": "parameterized"}
            and ui["schema_version"] == "interaction-descriptor-v2-variants"
            and ui["interaction_kind"] == "weapon_allocation_matrix" and ui["submission_kind"] == "parameterized"
            and ui["proposal_kind"] == p["proposal_kind"] and ui["selected_entity_ids"] == [UNITS[A]]
            and ui["required_inputs"] == ["weapon_allocations", "target_allocations"]
            and ctx["request_context"] is None and ctx["nested_interaction_requests"] == []
            and view["nested_interaction_requests"] == [] and p["firing_deck_value"] is None
            and p["shooting_weapon_selection_limits"] == [] and not p.get("targetless_weapon_candidates"),
            "unsupported declaration variant")
    weapons, candidates = p["available_weapons"], p["target_candidates"]
    inventory = {w["weapon_profile_id"]: w for w in weapons}
    targets = {c["weapon_profile_id"]: c for c in candidates}
    require(len(weapons) == len(candidates) == 2 and set(inventory) == set(targets) == {SKULL, CANNON}
            and len({w["weapon_instance_id"] for w in weapons}) == 2, "unexpected weapon inventory")
    for profile, weapon in inventory.items():
        candidate = targets[profile]
        require(weapon["weapon_instance_id"].strip() and weapon["model_instance_id"] == MODELS[A]
                and weapon["weapon_profile"]["profile_id"] == profile and weapon["wargear_id"] == profile.rsplit(":", 1)[0]
                and weapon.get("firing_deck_source_unit_instance_id") is None
                and weapon.get("firing_deck_source_model_instance_id") is None
                and candidate["weapon_instance_id"] == weapon["weapon_instance_id"]
                and candidate["target_unit_instance_id"] == UNITS[B] and candidate["attacker_unit_instance_id"] == UNITS[A]
                and candidate["required_weapon_ability_selections"] == [], "wrong physical weapon or target")
    c, other = targets[SKULL], targets[CANNON]
    require(other["is_legal"] is False and other["violation_code"] == "out_of_range" and other["shooting_types"] == []
            and c["is_legal"] is True and c["shooting_types"] == ["normal"] and c["violation_code"] is None
            and c["observer_model_id"] == MODELS[A] and c["visibility_cache_key"] == p["visibility_cache_key"]
            and c["target_in_range_model_ids"] == c["target_visible_model_ids"] == [MODELS[B]],
            "expected one legal Normal Skullhurler target")
    payload = {key: p[key] for key in (
        "proposal_kind", "battle_round", "unit_instance_id", "source_decision_request_id",
        "source_decision_result_id", "visibility_cache_key",
    )}
    payload.update(proposal_request_id=p["request_id"], player_id=A, firing_deck_selection=None, declarations=[{
        "attacker_model_instance_id": MODELS[A], "weapon_instance_id": c["weapon_instance_id"],
        "wargear_id": inventory[SKULL]["wargear_id"], "weapon_profile_id": SKULL,
        "target_unit_instance_id": UNITS[B], "shooting_type": "normal", "selected_weapon_ability_ids": [],
        "firing_deck_source_unit_instance_id": None, "firing_deck_source_model_instance_id": None,
    }])
    return payload


def snapshot(session, viewer, kind, *, include_cursor=False):
    revision, view, request = read(session, viewer, kind)
    metadata = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(metadata, session, viewer)
    require(metadata["session_state"] == "active" and metadata["game_id"] == view["game_id"]
            and type(metadata["session_revision"]) is int and metadata["session_revision"] == revision
            and re.fullmatch(r"[0-9a-f]{64}", view["projection_state_hash"])
            and metadata["projection_state_hash"] == view["projection_state_hash"], "inconsistent projection")
    row = {"revision": revision, "request": request["request_id"],
           "rows": digest(view["battlefield_view"]["authoritative"]["models_by_id"])}
    if include_cursor or kind == DECLARE:
        require(metadata["event_cursor"].strip(), "missing event cursor")
        row["cursor"] = metadata["event_cursor"]
    return row, view, request


def check_events(events, game, original, next_request):
    automatic = ["decision_requested", "decision_recorded", "attack_sequence_auto_selection_recorded"]
    sequence = ["decision_recorded", "shooting_declaration_accepted", *automatic, *automatic,
                "dice_rolled", "random_characteristic_rolled", "decision_requested"]
    require([e["event_type"] for e in events] == sequence and len({e["event_id"] for e in events}) == len(sequence)
            and all(e["event_id"].strip() for e in events), "unexpected or repeated declaration events")
    payloads = [e["payload"] for e in events]
    record, accepted = payloads[:2]
    dice, count, offered = payloads[-3:]
    request, result = record["request"], record["result"]
    submitted = result["payload"]
    proposal = request["payload"]["proposal_request"]
    require(request["actor_id"] == result["actor_id"] == A and request["decision_type"] == result["decision_type"] == DECLARE
            and original["request"] == request["request_id"] == result["request_id"] == submitted["proposal_request_id"]
            and result["selected_option_id"] == PARAMETERIZED and digest(submitted) == original["expected"]
            and proposal["request_id"] == original["request"] and all(proposal[k] == submitted[k] for k in (
                "source_decision_request_id", "source_decision_result_id", "unit_instance_id", "visibility_cache_key"))
            and offered["request_id"] == next_request and offered["decision_type"] == STRATAGEM
            and offered["actor_id"] == A, "wrong recorded declaration or next decision")
    context(accepted, game)
    require(accepted["request_id"] == accepted["proposal_request_id"] == original["request"]
            and accepted["result_id"] == result["result_id"] and result["result_id"].strip()
            and accepted["unit_instance_id"] == UNITS[A] and accepted["phase_body_status"] == "declaration_accepted"
            and accepted["visibility_cache_key"] == submitted["visibility_cache_key"]
            and not accepted.get("weapons_without_attacks") and len(accepted["attack_pools"]) == 1,
            "wrong acceptance or pool count")
    pool = accepted["attack_pools"][0]
    require(all(pool[key] == value for key, value in submitted["declarations"][0].items())
            and pool["target_in_range_model_ids"] == pool["target_visible_model_ids"] == [MODELS[B]]
            and pool["weapon_profile"]["profile_id"] == SKULL, "wrong weapon or target in pool")

    # Core logs each single-option choice as a normal decision followed by its own
    # attestation. Join viewer-issued IDs directly, including the automatic result.
    requests = {original["request"], next_request, submitted["source_decision_request_id"]}
    results = {result["result_id"], submitted["source_decision_result_id"]}
    attack_sequence = payloads[2]["payload"]["sequence_id"]
    require(len(requests) == 3 and len(results) == 2 and attack_sequence.strip(), "reused declaration identity")
    for index, kind in ((2, "select_resolve_target_unit"), (5, "select_attack_weapon_group")):
        choice, recorded, auto = payloads[index:index + 3]
        selected = recorded["result"]
        ctx = choice["payload"]
        require(choice["request_id"].strip() and choice["request_id"] not in requests
                and selected["result_id"].strip() and selected["result_id"] not in results
                and digest(recorded["request"]) == digest(choice) and len(choice["options"]) == 1
                and choice["actor_id"] == selected["actor_id"] == ctx["attacker_player_id"] == A
                and choice["decision_type"] == selected["decision_type"] == ctx["submission_kind"] == kind
                and choice["request_id"] == selected["request_id"] and ctx["game_id"] == game
                and ctx["phase"] == "shooting" and type(ctx["battle_round"]) is int and ctx["battle_round"] == 1
                and ctx["attacking_unit_instance_id"] == UNITS[A], "wrong automatic attack decision")
        requests.add(choice["request_id"])
        results.add(selected["result_id"])
        option = choice["options"][0]
        selection = option["payload"]
        require(option["option_id"].strip() and option["option_id"] == selected["selected_option_id"]
                and digest(selection) == digest(selected["payload"]) and selection["submission_kind"] == kind
                and ctx["sequence_id"] == selection["sequence_id"] == attack_sequence
                and selection["target_unit_instance_id"] == UNITS[B]
                and auto == {k: selected[k] for k in ("request_id", "result_id", "selected_option_id", "decision_type")},
                "missing or inconsistent automatic attack selection")
        if kind == "select_resolve_target_unit":
            require(ctx["target_unit_instance_ids"] == [UNITS[B]], "wrong automatic target")
        else:
            group = selection["gathered_group"]
            contribution = {k: pool[k] for k in ("weapon_instance_id", "attacker_model_instance_id", "wargear_id",
                            "weapon_profile_id", "target_unit_instance_id", "firing_deck_source_unit_instance_id",
                            "firing_deck_source_model_instance_id")}
            require(ctx["group_ids"] == [group["group_id"]] == [option["option_id"]]
                    and ctx["target_unit_instance_id"] == group["target_unit_instance_id"] == UNITS[B]
                    and group["pool_indices"] == [0] and group["total_attacks"] == pool["attacks"] == 0
                    and digest(group["contributions"]) == digest([{**contribution, "pool_index": 0, "attacks": 0}]),
                    "wrong automatic weapon group or pool")

    window = offered["payload"]["stratagem_context"]
    context(window, game)
    trigger = window["trigger_payload"]
    require(window["player_id"] == A and window["trigger_kind"] == "after_dice_roll"
            and count["characteristic"] == "attacks" and count["timing"] == "per_weapon"
            and count["scope_id"].strip() and count["scope_id"] == trigger["ranged_attack_count_scope_id"]
            and dice["spec"]["actor_id"] == A and dice["spec"]["roll_type"] == trigger["roll_type"] == "number_of_attacks_roll"
            and dice["roll_id"].strip() and dice["roll_id"] == trigger["roll_id"]
            and digest(count["roll_state"]["original_result"]) == digest(dice)
            and digest(trigger["dice_roll_state"]) == digest(count["roll_state"])
            and trigger["affected_unit_instance_id"] == UNITS[A], "wrong roll or stratagem source")


def verify(saved):
    session, before = saved["session_id"], saved["baseline"]
    require(set(before) == {A, B} and all(type(row["revision"]) is int and row["revision"] >= 0
            and row["request"].strip() and re.fullmatch(r"[0-9a-f]{64}", row["rows"]) for row in before.values())
            and before[A]["cursor"].strip() and re.fullmatch(r"[0-9a-f]{64}", before[A]["expected"]), "invalid receipt")
    for viewer in (A, B):
        row, view, request = snapshot(session, viewer, STRATAGEM)
        original = before[viewer]
        require(row["revision"] > original["revision"] and row["request"] != original["request"]
                and row["rows"] == original["rows"], "unchanged decision or changed board")
        ctx = stratagem(request, view["game_id"], "after_dice_roll")
        require(ctx["trigger_payload"]["affected_unit_instance_id"] == UNITS[A]
                and request["payload"]["submission_family"] == "opportunity_window" and len(request["options"]) == 2
                and rect.flow.choose(request, (REROLL,))["payload"]["submission_kind"] == STRATAGEM,
                "wrong follow-up options")
        if viewer == A:
            query = urlencode({"cursor": original["cursor"], "limit": 500})
            delta = core.request(A, f"/sessions/{session}/events?{query}")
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
            check_events(delta["events"], view["game_id"], original, row["request"])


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
    require(re.fullmatch(r"p5decl-[0-9a-f]{32}\.json", path.name) and core.LOCAL.resolve() == core.LOCAL
            and path.resolve() == core.LOCAL / path.name, "expected private declaration receipt")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — one Normal Skullhurler declaration, one matching pool and both boards at A's stratagem choice")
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
        raise SystemExit(f"P5 declaration failed — {type(error).__name__}") from None
