"""B's Normal Scout declaration on disposable Core 49.4.0 at 127.0.0.1:19159.

Use --prepare or --verify with an absolute .local/p5bshoot494-<32 lowercase hex>.json
receipt. A moves four inches and skips Shooting. B stays put and chooses Normal.
Only Unreal declares the two rifles. Verification reads both public histories
through B's unanswered weapon groups. Never resume or retry a command.
"""

import http.client
import json
import re
import runpy
import sys
from pathlib import Path
from types import SimpleNamespace

root = next(p for p in Path(__file__).resolve().parents if (p / "WarhammerClient.uproject").is_file())
skip = SimpleNamespace(**runpy.run_path(str(root / "tests/migration/prepare_p5_skip494.py")))
squad = skip.volley.squad
use, snap, ow, core = squad.use, squad.snap, squad.ow, squad.core
digest, same = squad.digest, skip.volley.same
A, B = PLAYERS = use.PLAYERS
UNIT, TARGET = use.setup.UNITS[B], use.setup.UNITS[A]
MOVE, ACTION, STAY = "select_movement_unit", "select_movement_action", "remain_stationary"
SHOOT, TYPE, DECLARE = ow.shoot.UNIT, ow.shoot.TYPE, use.DECLARE
PREFIX = "p5bshoot494-"
VARIABLE = "WH_P5BSHOOT494_DISPOSABLE_SESSION"
SELECTED = {(1, 17), (1, 15.2)}
# B faces A's moved squad. The two inventories need not contain the same models.
COUNTS = {(1, 17): (5, 4), (1, 15.2): (5, 2), (1, 13.4): None, (2.8, 17): (2, 4), (2.8, 15.2): (3, 2)}
DECLINE = dict(submission_kind="parameterized_payload", payload=dict(submission_kind="decline_stratagem_window"))


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 B Shooting failed - {reason}")


def turn(view, phase="shooting"):
    return dict(game_id=view["game_id"], battle_round=1, active_player_id=B, phase=phase)


def snapshot(session, viewer, old, *, entering=False):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    ow.metadata(meta, session, viewer)
    request, status = view["pending_decision"], meta["lifecycle_status"]
    require(old["viewer"] == view["viewer_player_id"] == viewer and view["viewer_role"] == "player"
            and type(revision) is int and revision == meta["session_revision"] > old["revision"]
            and view["game_id"] == meta["game_id"] and view["projection_state_hash"] == meta["projection_state_hash"]
            and meta["terminal_reason"] is None and view["stage"] == status["stage"] == "battle"
            and view["current_setup_step"] is None and view["active_player_id"] == B
            and type(view["battle_round"]) is int and view["battle_round"] == 1
            and status["status_kind"] == "waiting_for_decision" and status["actor_id"] == request["actor_id"] in PLAYERS
            and status["decision_type"] == request["decision_type"] and view["nested_interaction_requests"] == []
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and status["pending_request_id"] == request["request_id"] != old["request"] and request["request_id"].strip(),
            "wrong viewer, turn or pending choice")
    ledgers, scores = view["public_command_point_ledgers"], view["public_victory_point_ledgers"]
    for items, key, value in ((ledgers, "command_points", 2), (scores, "victory_points", 0)):
        require(len(items) == 2 and {p["player_id"] for p in items} == set(PLAYERS)
                and all(type(p[key]) is int and p[key] == value for p in items), "wrong public points")
    require(view["public_stratagem_use_records"] == [] and digest(scores) == old["vp"]
            and (entering or digest(ledgers) == old["ledgers"]), "changed ledgers or paid reaction")
    skip.scouts(view, old)
    row = dict(viewer=viewer, revision=revision, cursor=meta["event_cursor"], request=request["request_id"],
               decision=digest(ow.decision(request)), ledgers=digest(ledgers), models=old["models"], vp=old["vp"])
    events = ow.multi.viewer_events(session, viewer, old, row, view)
    return row, view, events


def current(view, kind):
    request = view["pending_decision"]
    phase = "movement" if kind in (MOVE, ACTION, ow.REACTION) else "shooting"
    parameterized = kind in (DECLARE, ow.REACTION)
    require(view["current_battle_phase"] == phase and request["decision_type"] == kind
            and request["actor_id"] == (A if kind == ow.REACTION else B)
            and request["is_parameterized"] is parameterized and (view["pending_proposal"] is not None) == parameterized,
            "unexpected phase, acting player or request")
    return request


def option(request, key):
    items = request["options"]
    ids = [o["option_id"] for o in items]
    require(key in ids and len(ids) == len(set(ids)), "missing or duplicate offered choice")
    return items[ids.index(key)]["payload"]


def reaction(view):
    request = current(view, ow.REACTION)
    proposal, payload = view["pending_proposal"], request["payload"]
    ctx, catalog = proposal["context"], proposal["catalog_record"]
    definition = catalog["definition"]
    window = ctx["timing_window_id"]
    trigger = dict(timing_window_id=window, trigger_window="end_opponent_movement_phase")
    same(ctx, dict(turn(view, "movement"), player_id=A, trigger_kind="end_phase", trigger_payload=trigger,
                   timing_window_id=window), "wrong reaction context")
    descriptor = dict(descriptor_id="core-fire-overwatch-end-opponent-movement", source_rule_id="core:fire-overwatch",
                      phase="movement", source_step=ow.STEP, trigger_kind="end_phase", metadata=trigger)
    timing = dict(turn(view, "movement"), window_id=window, trigger_event_id=None, descriptor=descriptor)
    handler = dict(declinable=True, proposal_request=proposal)
    expected = dict(handler, handler_payload=handler, interrupts_parent=True, parent=dict(phase="movement", step=ow.STEP),
                    reaction_window=dict(timing_window=timing, eligible_player_ids=[A], blocks_parent=True))
    require(window.strip() and proposal["request_id"] == request["request_id"] and proposal["actor_id"] == A
            and proposal["decision_type"] == ow.REACTION and proposal["proposal_kind"] == ow.KIND
            and proposal["target_binding"] is proposal["effect_selection"] is None and catalog["disabled"] is False
            and definition["stratagem_id"] == "fire-overwatch" and definition["handler_id"] == "core:fire-overwatch"
            and definition["timing"] == dict(phase="movement", trigger_kind="end_phase", timing_window_id=None)
            and digest(definition["command_point_cost"]) == digest(1) and digest(payload) == digest(expected)
            and len(request["options"]) == 1 and option(request, ow.SUBMIT) == dict(submission_kind="parameterized"),
            "wrong Fire Overwatch decline")


def recorded(events, old, view, actor, kind, key):
    choices = [e for e in events if e["event_type"] in ("decision_requested", "decision_recorded")]
    require([e["event_type"] for e in choices] == ["decision_recorded", "decision_requested"]
            and len({e["event_id"] for e in events}) == len(events) and all(e["event_id"].strip() for e in events)
            and not any(e["event_type"].startswith(("attack_", "dice_", "shooting_declaration_accepted")) for e in events),
            "unexpected preparation history")
    record, pending = (e["payload"] for e in choices)
    issued, result = record["request"], record["result"]
    expected = DECLINE["payload"] if key == ow.SUBMIT else option(issued, key)
    require(digest(issued) == old["decision"] and issued["request_id"] == result["request_id"] == old["request"]
            and record["record_id"].strip() and result["result_id"].strip()
            and issued["decision_type"] == result["decision_type"] == kind and issued["actor_id"] == result["actor_id"] == actor
            and result["selected_option_id"] == key and digest(result["payload"]) == digest(expected)
            and digest(pending) == digest(ow.decision(view["pending_decision"])), "wrong recorded preparation choice")
    ids = dict(request_id=old["request"], result_id=result["result_id"])
    if kind == ACTION:
        completed = [e["payload"] for e in events if e["event_type"] == "movement_activation_completed"]
        same(completed, [dict(turn(view, "movement"), **ids, **expected, phase_body_status="activation_complete")],
             "wrong stationary movement completion")
    if kind == ow.REACTION:
        window = issued["payload"]["reaction_window"]["timing_window"]["window_id"]
        declines = [e["payload"] for e in events if e["event_type"] == "stratagem_window_declined"]
        same(declines, [dict(turn(view, "movement"), **ids, player_id=A, trigger_kind="end_phase",
              timing_window_id=window, decision_type=kind)], "wrong A decline")
    return result


def prepare():
    # This setup moves A's squad. The stationary opening would leave B out of range.
    saved = use.prepare()
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(use.SESSION, session) and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(before) == set(PLAYERS), "wrong opening")
    ow.command(session, B, before[B]["revision"], DECLINE, before[B]["request"], prefix=PREFIX)
    rows, views = {}, {}
    for viewer in PLAYERS:
        old = before[viewer]
        row, view = squad.snapshot(session, viewer, old)
        ow.check_history(ow.multi.viewer_events(session, viewer, old, row, view), old, view)
        skip.shooting_offer(view)
        skip.scouts(view, old)
        rows[viewer] = row

    def advance(actor, kind, key):
        submission = DECLINE if key == ow.SUBMIT else dict(submission_kind="finite_option", option_id=key)
        ow.command(session, actor, rows[actor]["revision"], submission, rows[actor]["request"], prefix=PREFIX)
        results = {}
        for viewer in PLAYERS:
            old = rows[viewer]
            row, view, events = snapshot(session, viewer, old, entering=key == skip.COMPLETE)
            if key == skip.COMPLETE:
                skip.check_history(events, old, view)
                current(view, MOVE)
            else:
                results[viewer] = recorded(events, old, view, actor, kind, key)
            rows[viewer], views[viewer] = row, view
        return results

    advance(A, SHOOT, skip.COMPLETE)
    advance(B, MOVE, UNIT)
    for view in views.values():
        request = current(view, ACTION)
        same(request["payload"], dict(turn(view, "movement"), unit_instance_id=UNIT,
             source_rule_id="gw-11e-core-rules:movement-phase:move-units-step"), "wrong moving squad")
        same(option(request, STAY), dict(movement_phase_action=STAY, unit_instance_id=UNIT, movement_inches=0,
             model_movements=[], witness=None), "wrong stationary action")
    advance(B, ACTION, STAY)
    # This game must demonstrate both declines, even though other games may omit the offer.
    for view in views.values():
        reaction(view)
    advance(A, ow.REACTION, ow.SUBMIT)
    for view in views.values():
        request = current(view, SHOOT)
        same(request["payload"], turn(view), "wrong Shooting context")
        require(len(request["options"]) == 2 and option(request, UNIT) == dict(unit_instance_id=UNIT),
                "wrong shooter")
        same(option(request, skip.COMPLETE), dict(turn(view), submission_kind=skip.COMPLETE,
             phase_body_status="shooting_phase_complete", skipped_unit_ids=[UNIT]), "wrong Shooting completion")
    results = advance(B, SHOOT, UNIT)
    sources = {}
    for viewer, view in views.items():
        request = current(view, TYPE)
        result = results[viewer]
        source = dict(source_decision_request_id=result["request_id"], source_decision_result_id=result["result_id"])
        context = dict(turn(view), unit_instance_id=UNIT, **source)
        same(request["payload"], dict(context, legal_shooting_types=["normal"]), "wrong unit selection source")
        require(len(request["options"]) == 1 and digest(option(request, "normal")) == digest(
                dict(context, submission_kind=TYPE, shooting_type="normal")), "wrong Normal offer")
        sources[viewer] = source
    advance(B, TYPE, "normal")
    # Preserve B's issued order. Only public positions cross the viewer boundary.
    order = None
    for viewer in (B, A):
        body, order = declaration(views[viewer], sources[viewer], order)
        rows[viewer]["expected"] = digest(body)
    return dict(saved, baseline=rows)

def matrix(request, selected, ids, *, finite):
    ui = request["interaction"]
    limits, variants = ui["constraints"], ui["submission_variants"]
    proposal = None if finite else "shooting_declaration"
    entities = ["weapon_group"] if finite else ["attacking_model", "weapon_instance", "target_unit"]
    kind = "finite" if finite else "parameterized"
    require(ui["schema_version"] == "interaction-descriptor-v2-variants" and ui["submission_kind"] == kind
            and ui["proposal_kind"] == proposal and ui["selected_entity_ids"] == [selected]
            and len(variants) == 1 and variants[0]["variant_id"] == ("finite_option" if finite else proposal)
            and ui["interaction_kind"] == variants[0]["interaction_kind"] == "weapon_allocation_matrix"
            and ui["required_inputs"] == variants[0]["required_inputs"] == ["weapon_allocations", "target_allocations"]
            and limits["candidate_option_ids"] == ids and limits["entity_kinds"] == entities
            and limits["minimum_selections"] is limits["maximum_selections"] is None
            and limits["submission_schema_ref"] == kind + "-submission.schema.json"
            and limits["proposal_schema_ref"] == variants[0]["proposal_schema_ref"] == (None if finite else snap.SCHEMA),
            "wrong weapon allocation descriptor")


def declaration(view, source, order):
    request, p = current(view, DECLARE), view["pending_proposal"]
    require(p["actor_id"] == B and p["request_id"] == request["request_id"] != source["source_decision_request_id"]
            and p["decision_type"] == DECLARE and p["proposal_kind"] == "shooting_declaration"
            and p["unit_instance_id"] == UNIT and p["selected_shooting_type"] == "normal"
            and p["visibility_cache_key"].strip() and p["ruleset_descriptor_hash"].strip()
            and all(p[k] == v for k, v in source.items()) and digest({k: p[k] for k in turn(view)}) == digest(turn(view))
            and p["firing_deck_value"] is None and p["shooting_weapon_selection_limits"] == []
            and p.get("targetless_weapon_candidates", []) == [] and len(request["options"]) == 1
            and option(request, ow.SUBMIT) == dict(submission_kind="parameterized"), "wrong B Normal declaration")
    same(request["payload"], dict(proposal_request=p, request_context=None, nested_interaction_requests=[]),
         "stale proposal or out-of-phase request")
    matrix(request, UNIT, [ow.SUBMIT], finite=False)
    board = use.board(view, moved=True)
    weapons, candidates = p["available_weapons"], p["target_candidates"]
    by_copy = {c["weapon_instance_id"]: c for c in candidates}
    require(len(weapons) == len(candidates) == len(by_copy) == 5
            and set(board[B]) == {w["model_instance_id"] for w in weapons}
            and set(by_copy) == {w["weapon_instance_id"] for w in weapons}, "wrong B inventory")
    pair = {}
    for weapon in weapons:
        key, model, profile = weapon["weapon_instance_id"], weapon["model_instance_id"], weapon["weapon_profile"]
        candidate = by_copy[key]
        context = dict(source_request_id=p["request_id"], weapon_instance_id=key,
                       target_profiles=[dict(target_unit_instance_id=TARGET, weapon_profile=profile)])
        require(key.strip() and weapon["wargear_id"] == "core-bolt-rifle"
                and weapon["weapon_profile_id"] == candidate["weapon_profile_id"] == profile["profile_id"] == snap.RIFLE
                and digest(profile["attack_profile"]) == digest(dict(fixed_attacks=2, dice_expression=None))
                and digest(profile["range_profile"]) == digest(dict(kind="distance", distance_inches=24))
                and weapon.get("firing_deck_source_model_instance_id") is weapon.get("firing_deck_source_unit_instance_id") is None
                and candidate["attacker_unit_instance_id"] == UNIT and candidate["target_unit_instance_id"] == TARGET
                and candidate["visibility_cache_key"] == p["visibility_cache_key"]
                and candidate["required_weapon_ability_selections"] == [] and digest(candidate["hit_roll_modifier"]) == digest(0)
                and digest(candidate["weapon_ability_selection_context"]) == digest(context), "wrong physical rifle or target")
        position = board[B][model]
        counts = COUNTS[position]
        if counts is None:
            require(candidate["is_legal"] is False and candidate["violation_code"] == "out_of_range"
                    and candidate["observer_model_id"] is candidate["line_of_sight_witness"] is None
                    and candidate["shooting_types"] == candidate["targeting_rule_ids"] == []
                    and candidate["target_visible_model_ids"] == candidate["target_in_range_model_ids"] == [],
                    "wrong excluded rifle")
            continue
        require(candidate["is_legal"] is True and candidate["violation_code"] is None
                and candidate["observer_model_id"] == model and candidate["shooting_types"] == ["normal"]
                and candidate["targeting_rule_ids"] in ([], ["core-rules:benefit-of-cover"]), "wrong rifle availability")
        snap.sight(p, model, candidate, board[A], counts)
        if position in SELECTED:
            pair[position] = dict(attacker_model_instance_id=model, weapon_instance_id=key, wargear_id=weapon["wargear_id"],
                                  weapon_profile_id=weapon["weapon_profile_id"], shooting_type="normal",
                                  target_unit_instance_id=TARGET, selected_weapon_ability_ids=[],
                                  firing_deck_source_model_instance_id=None, firing_deck_source_unit_instance_id=None)
    if order is None:
        order = tuple(pair)
    require(len(order) == 2 and set(order) == set(pair) == SELECTED, "wrong selected bearers")
    return dict(source, proposal_kind=p["proposal_kind"], proposal_request_id=p["request_id"], player_id=B,
                battle_round=1, unit_instance_id=UNIT, visibility_cache_key=p["visibility_cache_key"],
                firing_deck_selection=None, declarations=[pair[pos] for pos in order]), order


def check_history(events, old, view):
    require([e["event_type"] for e in events] == squad.EVENTS and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() for e in events), "unexpected declaration, attack or extra choice")
    record, accepted, choice, auto, _, offered = (e["payload"] for e in events)
    issued, result = record["request"], record["result"]
    body, pools = result["payload"], accepted["attack_pools"]
    shots = body["declarations"]
    require(digest(issued) == old["decision"] and digest(body) == old["expected"] and len(shots) == len(pools) == 2
            and issued["request_id"] == result["request_id"] == body["proposal_request_id"] == old["request"]
            and issued["actor_id"] == result["actor_id"] == B and issued["decision_type"] == result["decision_type"] == DECLARE
            and result["selected_option_id"] == ow.SUBMIT, "wrong declaration, rifles or order")
    ids = dict(request_id=old["request"], result_id=result["result_id"])
    history = dict(ids, player_id=B, active_player_id=B, phase="shooting", battle_round=1, unit_instance_id=UNIT)
    same(accepted, dict(turn(view), **ids, phase_body_status="declaration_accepted", proposal_request_id=old["request"],
         visibility_cache_key=body["visibility_cache_key"], unit_instance_id=UNIT, ranged_attack_history_record=history,
         one_shot_weapon_use_records=[], ineligible_unit_instance_ids=[], attack_pools=pools), "wrong acceptance")
    candidates = {c["weapon_instance_id"]: c for c in issued["payload"]["proposal_request"]["target_candidates"]}
    for shot, pool in zip(shots, pools, strict=True):
        c = candidates[shot["weapon_instance_id"]]
        binding = c["weapon_ability_selection_context"]
        fields = ("target_visible_model_ids", "target_in_range_model_ids", "hit_roll_modifier", "targeting_rule_ids")
        expected = dict(shot, **{k: c[k] for k in fields}, attacks=2, weapon_selection_context=binding,
                        weapon_profile=binding["target_profiles"][0]["weapon_profile"])
        same(pool, expected, "wrong physical attack pool")
    snap.automatic_record(events[2:5], snap.RESOLVE)
    sequence = choice["payload"]["sequence_id"]
    ctx = dict(game_id=view["game_id"], battle_round=1, phase="shooting", sequence_id=sequence,
               attacker_player_id=B, attacking_unit_instance_id=UNIT)
    require(sequence.strip(), "missing attack sequence")
    same(choice["payload"], dict(ctx, submission_kind=snap.RESOLVE, target_unit_instance_ids=[TARGET]),
         "wrong automatic target offer")
    same(auto["result"]["payload"], dict(sequence_id=sequence, submission_kind=snap.RESOLVE, target_unit_instance_id=TARGET),
         "wrong automatic target resolution")
    for keys in ((body["source_decision_request_id"], old["request"], choice["request_id"], offered["request_id"]),
                 (body["source_decision_result_id"], result["result_id"], auto["result"]["result_id"]),
                 (record["record_id"], auto["record_id"])):
        require(all(k.strip() for k in keys) and len(set(keys)) == len(keys), "missing or reused decision identity")

    request = current(view, snap.GROUP)
    same(ow.decision(request), offered, "wrong pending group request")
    options = offered["options"]
    group_ids = [o["option_id"] for o in options]
    require(len(group_ids) == len(set(group_ids)) == 2 and all(i.strip() for i in group_ids), "wrong weapon groups")
    same(offered["payload"], dict(ctx, submission_kind=snap.GROUP, target_unit_instance_id=TARGET, group_ids=group_ids),
         "wrong group context")
    matrix(request, TARGET, group_ids, finite=True)
    board, observed = use.board(view, moved=True), {}
    for item in options:
        group = item["payload"]["gathered_group"]
        index, = group["pool_indices"]
        require(type(index) is int and index in (0, 1) and index not in observed, "missing or repeated pool")
        pool = pools[index]
        signature = squad.signature(pool)
        expected = dict(group_id=item["option_id"], target_unit_instance_id=TARGET, target_has_character=False,
                        pool_indices=[index], contributions=[snap.contribution(shots[index], index)],
                        total_attacks=2, signature=signature)
        same(item["payload"], dict(sequence_id=sequence, submission_kind=snap.GROUP, target_unit_instance_id=TARGET,
             gathered_group=expected), "wrong contribution, rule or rifle group")
        require(item["label"] == item["option_id"], "wrong group label")
        observed[index] = (board[B][pool["attacker_model_instance_id"]],
                           sorted(board[A][m] for m in pool["target_visible_model_ids"]),
                           sorted(board[A][m] for m in pool["target_in_range_model_ids"]),
                           digest({k: v for k, v in signature.items() if k not in snap.GROUP_POOL_FIELDS}))
    require({group[0] for group in observed.values()} == SELECTED, "wrong public rifle positions")
    return observed


def verify(saved):
    session, baseline = squad.check_receipt(saved, VARIABLE)
    observed = {}
    for viewer in PLAYERS:
        old = baseline[viewer]
        _, view, events = snapshot(session, viewer, old)
        observed[viewer] = check_history(events, old, view)
    require(observed[A] == observed[B], "players disagree on B's public groups")


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    path, preparing = squad.receipt_path(args, PREFIX)
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("As B declare only the Normal rifles at (1, 17) and (1, 15.2). Leave B's weapon groups unanswered.")
    else:
        verify(json.loads(path.read_bytes()))
        print("PASS - both histories confirm B's two Normal rifles, 2 CP and 0 VP each, and no group selected.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 B Shooting failed - {type(error).__name__}") from None
