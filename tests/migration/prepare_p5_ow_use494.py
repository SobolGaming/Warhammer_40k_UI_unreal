"""One paid Fire Overwatch on a dedicated Core 49.4.0 at 127.0.0.1:19159.

--prepare stops at B's reaction. Only the client chooses the friendly shooter.
--verify reads both public histories through B's unanswered Snap declaration.
Never retry a command or share the private receipt.
"""

import argparse
import hashlib
import http.client
import json
import math
import os
import re
import runpy
import secrets
from pathlib import Path
from types import SimpleNamespace

ow = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_ow494.py"))))
core, digest, setup = ow.core, ow.digest, ow.p4.setup
A, B = PLAYERS = ow.PLAYERS
PREFIX = "p5owuse494-"
SESSION = "session-" + PREFIX + r"[0-9a-f]{32}"
VARIABLE = "WH_P5OWUSE494_DISPOSABLE_SESSION"
MOVE, NORMAL, ADVANCE = "submit_movement_proposal", "normal_move", "advance"
DECLARE = "submit_shooting_declaration"
STEPS = (*ow.p4.normal.STEPS, (A, "select_movement_unit", setup.UNITS[A]),
         (A, "select_movement_action", NORMAL), (A, MOVE, None),
         *(step for unit in ow.p4.normal.RESERVES for step in
           ((A, "select_movement_unit", unit), (A, "select_movement_action", "remain_stationary"))))
EVENTS = ["decision_recorded", "stratagem_target_proposal_accepted", "command_points_spent",
          "stratagem_used", "out_of_phase_shooting_started", "decision_requested",
          "shooting_declaration_requested", "fire_overwatch_shooting_requested", "reaction_window_continued"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Fire Overwatch use failed - {reason}")


def scout_layout(*, layout="standard", short=False, solo=False):
    # Keep the existing short and solo callers. New fixtures pass a single layout name.
    require(layout in ("standard", "short", "solo", "full") and sum((layout != "standard", short, solo)) <= 1,
            "unknown or conflicting Scout layout")
    return "solo" if solo else "short" if short else layout


def positions(actor, moved, **formation):
    # Keep the canonical roster, terrain and reserves. Deploy near the left edge.
    layout = scout_layout(**formation)
    if layout == "full" and moved and actor == A:
        # The first column moves 5.8 inches. The second keeps its four-inch move.
        return [(1, 37.2), (1, 39), (1, 40.8), (2.8, 39), (2.8, 40.8)]
    if layout == "solo" and moved and actor == A:
        # A's first column moves 2.2 inches, the second moves 0.4.
        return [(1, 40.8), (1, 42.6), (1, 44.4), (2.8, 42.6), (2.8, 44.4)]
    y = (39 if moved else 43) if actor == A else 17
    points = [(1.0 + 1.8 * (i // 3), y + (1.8 if actor == A else -1.8) * (i % 3)) for i in range(5)]
    if layout == "short" and moved and actor == A:
        # Only the Scout starting at (2.8, 44.8) takes a shorter Normal Move.
        points[4] = (2.8, 42.6)
    return points


def pose(x, y, facing):
    return dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=facing))


def board(view, *, moved, **formation):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    groups = {player: {} for player in PLAYERS}
    reserves = []
    for model, row in rows.items():
        owner = row["owner_player_id"]
        require(model.strip() and row["model_instance_id"] == model and row["entity_kind"] == "model"
                and owner in PLAYERS, "wrong model identity")
        if row["state"] == "reserves":
            require(owner == A and row["pose"] is None, "unexpected reserve")
            reserves.append((row["unit_instance_id"], row["state_context"]["reserve_kind"]))
            continue
        require(row["state"] == "placed" and row["rules_unit_instance_id"] == row["unit_instance_id"] == setup.UNITS[owner],
                "unexpected Scout membership")
        point = row["pose"]["position"]
        x, y, z, facing = point["x_inches"], point["y_inches"], point["z_inches"], row["pose"]["facing_degrees"]
        require(all(type(n) in (int, float) and math.isfinite(n) for n in (x, y, z, facing))
                and z == 0 and facing == (0 if owner == A else 180), "wrong Scout pose")
        groups[owner][model] = (x, y)
    deep, strategic = ow.p4.normal.RESERVES
    require(sorted(reserves) == sorted([(deep, "deep_strike")] * 3 + [(strategic, "strategic_reserves")])
            and all(sorted(groups[p].values()) == sorted(positions(p, moved, **formation)) for p in PLAYERS),
            "wrong deployment, movement or reserves")
    return groups


def advance_die(state):
    die = state["original_result"]
    face, roll_id = die["total"], die["roll_id"]
    spec = dict(expression=dict(quantity=1, sides=6, modifier=0), reason=die["spec"]["reason"],
                actor_id=setup.UNITS[A], roll_type="advance_roll", reroll_forbidden_rule_ids=[])
    expected = dict(roll_id=roll_id, spec=spec, source="rng", values=[face], total=face)
    require(type(face) is int and 1 <= face <= 6 and roll_id.strip() and spec["reason"].strip()
            and digest(state) == digest(dict(original_result=expected, current_values=[face], current_total=face,
                                             rerolls=[], result_override=None)), "wrong Advance die")
    return roll_id, face, spec


def settled_advance(view, roll, kept):
    state = roll["roll_state"]
    roll_id, face, spec = advance_die(state)
    request = dict(request_id=roll["request"]["request_id"], game_id=view["game_id"], battle_round=1,
                   player_id=A, unit_instance_id=setup.UNITS[A], spec=spec, roll_modifiers=[], reroll_permission=None)
    raw = dict(roll_id=roll_id, roll_type="advance_roll", value=face, component_values=[face], result_override=None)
    trace = dict(unmodified=raw, intrinsic_offset=0, modifiers=[], unbounded_value=face,
                 modified_value=face, final_value=face, applied_modifier_ids=[])
    require(request["request_id"].strip() and (kept is None or digest(state) == kept)
            and digest(roll) == digest(dict(request=request, roll_state=state, value=face, modified_roll=trace)),
            "changed or unsettled Advance roll")


def advance_pass(view):
    # Only the free pass on this unit's Advance Command Re-roll may precede the proposal.
    # Load the shared action checks lazily since their own setup uses this module.
    checks = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_snap_armour494.py"))))
    request = view["pending_decision"]
    checks.check_interaction(request)
    payload = request["payload"]
    window, fingerprint = payload["opportunity_window"], payload["legal_action_fingerprint"]
    key = window["window_id"]
    state = payload["stratagem_context"]["trigger_payload"]["dice_roll_state"]
    roll_id, _, _ = advance_die(state)
    target = dict(roll_id=roll_id, roll_type="advance_roll", affected_unit_instance_id=setup.UNITS[A])
    trigger = dict(target, source_phase="movement", dice_roll_state=state)
    turn = dict(game_id=view["game_id"], active_player_id=A, battle_round=1, phase="movement")
    context = dict(turn, player_id=A, timing_window_id=key, trigger_kind="after_dice_roll", trigger_payload=trigger)
    timing = window["timing_window"]
    descriptor = dict(descriptor_id=timing["descriptor"]["descriptor_id"], source_rule_id=checks.RULE,
                      phase="movement", trigger_kind="after_dice_roll", source_step="advance_roll", metadata=target)
    expected = dict(turn, window_id=key, descriptor=descriptor, trigger_event_id=timing["trigger_event_id"])
    require(view["pending_proposal"] is None and view["active_player_id"] == A
            and view["current_battle_phase"] == "movement" and view["nested_interaction_requests"] == []
            and type(view["battle_round"]) is int and view["battle_round"] == 1
            and payload["finite"] is True and payload["submission_family"] == "opportunity_window"
            and key.strip() and key == payload["opportunity_window_id"] and window["acting_player_id"] == A
            and window["priority_order"] == window["eligible_player_ids"] == [A]
            and window["default_action_id"] == checks.DECLINE and window["closes_on"] == "all_players_pass_current_revision"
            and type(window["revision"]) is int and window["revision"] == 1
            and type(window["sequence_number"]) is int and window["sequence_number"] > 0
            and re.fullmatch(ow.SHA, window["state_hash"]) and re.fullmatch(ow.SHA, fingerprint)
            and window["metadata"] == dict(roll_id=roll_id, roll_type="advance_roll", phase="movement")
            and descriptor["descriptor_id"].strip() and timing["trigger_event_id"].strip()
            and window["anchor_event_ids"] == [timing["trigger_event_id"]] and digest(timing) == digest(expected)
            and digest(payload["stratagem_context"]) == digest(context), "wrong Advance opportunity")
    checks.check_actions(request["options"], window, fingerprint, context, target, state)
    use, = (o for o in request["options"] if o["option_id"] != checks.DECLINE)
    require(use["payload"]["catalog_record"]["definition"]["eligible_roll_types"].count("advance_roll") == 1,
            "Command Re-roll does not cover Advance")
    return window["default_action_id"], digest(state)


def move(view, source, *, advance=False, kept=None, **formation):
    p = view["pending_proposal"]
    action = ADVANCE if advance else NORMAL
    ctx = dict(movement_mode=ADVANCE if advance else "normal", source_selected_option_id=action,
               selected_movement_action_grant_hook_ids=[], selected_movement_action_grants=[])
    if advance:
        require(type(view["battle_round"]) is int and view["battle_round"] == 1
                and type(p["battle_round"]) is int and p["battle_round"] == 1, "wrong Advance round")
        ctx["advance_roll"] = p["context"]["advance_roll"]
        settled_advance(view, ctx["advance_roll"], kept)
    require(view["active_player_id"] == A and view["current_battle_phase"] == "movement"
            and p["unit_instance_id"] == setup.UNITS[A] and p["phase"] == "movement"
            and p["source_decision_request_id"] == source and p["source_decision_result_id"].strip()
            and p["proposal_kind"] == p["movement_phase_action"] == action and p["context"] == ctx
            and re.fullmatch(ow.SHA, p["spatial_context_hash"]), "unexpected movement proposal")
    # Bind endpoints to public start poses even when Core permutes the model inventory.
    endpoints = dict(zip(positions(A, False), positions(A, True, **formation), strict=True))
    paths = [dict(model_id=model, poses=[pose(*start, 0), pose(*endpoints[start], 0)])
             for model, start in board(view, moved=False)[A].items()]
    body = dict(proposal_request_id=p["request_id"], proposal_kind=action, movement_phase_action=action,
                movement_mode=ctx["movement_mode"], unit_instance_id=p["unit_instance_id"], witness=dict(model_paths=paths))
    return dict(submission_kind="parameterized_payload", payload=body)


def start(*, advance=False, **formation):
    layout = scout_layout(**formation)
    require(not advance or layout == "standard", "conflicting Scout movement choices")
    raw = (core.ROOT / "Content/RuntimeData/Core" / core.PIN / "session-create.json").read_bytes()
    require(hashlib.sha256(raw).hexdigest() == core.FIXTURE_SHA256, "unexpected creation bytes")
    body = json.loads(raw)
    game = PREFIX + secrets.token_hex(16)
    session = "session-" + game
    body["config"].update(game_id=game, private_rng_seed=secrets.token_hex(32))
    created = core.request(core.ADMIN, "/sessions", body, expected=201)
    ow.metadata(created, session, core.ADMIN, "created")
    require(created["session_revision"] == 0, "unexpected creation revision")
    ow.command(session, core.ADMIN, 0, dict(submission_kind="start_session"), prefix=PREFIX)
    last, seen, action, kept = {}, set(), None, None

    def current(actor):
        revision, view = core.projection(session, actor)
        request = view["pending_decision"]
        key = request["request_id"]
        require(view["game_id"] == game and view["viewer_player_id"] == actor
                and type(revision) is int and revision > last.get(actor, -1)
                and key.strip() and (actor, key) not in seen
                and request["schema_version"] == "decision-request-view-v6-viewer-identities",
                "stale setup decision")
        seen.add((actor, key))
        last[actor] = revision
        return revision, view, request

    for actor, kind, option in STEPS:
        if advance and option == NORMAL:
            option = ADVANCE
        revision, view, request = current(actor)
        if advance and kind == MOVE and request["decision_type"] == "use_stratagem":
            decline, kept = advance_pass(view)
            ow.command(session, actor, revision, dict(submission_kind="finite_option", option_id=decline),
                       request["request_id"], prefix=PREFIX)
            revision, view, request = current(actor)
        key = setup.check_offer(view, actor, kind, option)
        if option is not None:
            submission = dict(submission_kind="finite_option", option_id=option)
            if option == ADVANCE:
                selected, = (o for o in request["options"] if o["option_id"] == ADVANCE)
                require(view["active_player_id"] == A and view["current_battle_phase"] == "movement"
                        and view["pending_proposal"] is None and selected["payload"] == dict(
                            unit_instance_id=setup.UNITS[A], movement_mode=ADVANCE, movement_phase_action=ADVANCE),
                        "wrong Advance option")
            if option in (NORMAL, ADVANCE):
                action = key
        else:
            p = view["pending_proposal"]
            require(p["game_id"] == game and p["request_id"] == key and p["actor_id"] == actor
                    and p["decision_type"] == kind and digest(p) == digest(request["payload"]["proposal_request"])
                    and [o["option_id"] for o in request["options"]] == [ow.SUBMIT], "wrong setup proposal")
            if kind == MOVE:
                submission = move(view, action, advance=advance, kept=kept, layout=layout)
            else:
                submission = setup.placement(actor, p)
                placements = submission["payload"]["model_placements"]
                for model, (x, y) in zip(placements, positions(actor, False), strict=True):
                    model["pose"] = pose(x, y, 0 if actor == A else 180)
        ow.command(session, actor, revision, submission, key, prefix=PREFIX)
    return session


def target(proposal, unit):
    # The submitted object omits the three identities carried by the issued proposal.
    binding = dict(target_kind="friendly_unit", target_player_id=B, target_unit_instance_id=unit)
    return dict(proposal_kind=proposal["proposal_kind"], catalog_record=proposal["catalog_record"],
                context=proposal["context"], effect_selection=proposal["effect_selection"], target_binding=binding)


def before_use(session, viewer, **formation):
    row, view = ow.snapshot(session, viewer)
    ow.offer(view)
    board(view, moved=True, **formation)
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    shooter, = {m["rules_unit_instance_id"] for m in rows.values() if m["owner_player_id"] == B}
    vp = view["public_victory_point_ledgers"]
    require(len(vp) == 2 and {l["player_id"] for l in vp} == set(PLAYERS)
            and all(type(l["victory_points"]) is int and l["victory_points"] == 0 for l in vp), "wrong opening VP")
    proposal = target(view["pending_proposal"], shooter)
    return dict(row, vp=digest(vp), expected=digest(proposal)), proposal


def prepare(*, advance=False, **formation):
    session = start(advance=advance, **formation)
    baseline = {viewer: before_use(session, viewer, **formation)[0] for viewer in PLAYERS}
    return dict(session_id=session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)


def payment(view, before, record, accepted, spend, use):
    issued, result = record["request"], record["result"]
    p = target(issued["payload"]["proposal_request"], setup.UNITS[B])
    require(record["record_id"].strip() and digest(issued) == before["decision"]
            and issued["request_id"] == result["request_id"] == before["request"]
            and issued["actor_id"] == result["actor_id"] == B
            and issued["decision_type"] == result["decision_type"] == ow.REACTION
            and result["selected_option_id"] == ow.SUBMIT and result["result_id"].strip()
            and digest(p) == before["expected"] and digest(result["payload"]) == digest(dict(proposal=p)),
            "wrong nested response or shooter")
    ids = dict(request_id=before["request"], result_id=result["result_id"])
    require(digest(accepted) == digest(dict(ids, proposal=p)), "wrong accepted proposal")
    ctx, rule = p["context"], p["catalog_record"]["definition"]
    tx = dict(transaction_id=use["command_point_transaction_id"], player_id=B, battle_round=1, amount=-1,
              source_id=use["use_id"], source_kind="stratagem_spend", cap_exempt=False)
    expected = dict(player_id=B, battle_round=1, requested_amount=1, applied_amount=1, status="applied",
                    source_id=tx["source_id"], source_kind=tx["source_kind"], transaction=tx, insufficient_reason=None)
    require(tx["transaction_id"].strip() and tx["source_id"].strip() and digest(spend) == digest(expected),
            "wrong CP debit")
    ledgers = list(view["public_command_point_ledgers"])
    require(len(ledgers) == 2 and {l["player_id"] for l in ledgers} == set(PLAYERS), "wrong CP players")
    for i, ledger in enumerate(ledgers):
        if ledger["player_id"] == B:
            history = ledger["transactions"]
            require(type(ledger["command_points"]) is int and ledger["command_points"] == 0
                    and history and digest(history[-1]) == digest(tx)
                    and all(item["transaction_id"] != tx["transaction_id"] for item in history[:-1]),
                    "missing or duplicate CP spend")
            ledgers[i] = dict(ledger, command_points=1, transactions=history[:-1])
    require(digest(ledgers) == before["ledgers"], "changed earlier CP")
    paid = dict(ids, use_id=use["use_id"], player_id=B, active_player_id=A, battle_round=1, phase="movement",
                stratagem_id="fire-overwatch", source_id=rule["source_id"], timing_window_id=ctx["timing_window_id"],
                selected_option_id=ow.SUBMIT, target_binding=p["target_binding"], targeted_unit_instance_ids=[setup.UNITS[B]],
                affected_unit_instance_ids=[setup.UNITS[B]], command_point_cost=1, command_point_modifier_ids=[],
                command_point_modifier_source_ids=[], command_point_transaction_id=tx["transaction_id"],
                handler_id="core:fire-overwatch", effects_resolved=True, unresolved_reason=None,
                effect_selection=None, effect_payload=rule["effect_payload"])
    require(digest(use) == digest(paid) and digest(view["public_stratagem_use_records"]) == digest([paid]),
            "wrong public use record")
    return dict(source_kind="fire_overwatch", stratagem_use=use, trigger_kind="end_phase",
                trigger_payload=ctx["trigger_payload"])


def declaration(view, source, origin):
    request, p = view["pending_decision"], view["pending_proposal"]
    payload, ui = request["payload"], request["interaction"]
    context = dict(request_kind="out_of_phase_shooting", source_rule_id="core:fire-overwatch", source_context=source)
    require(request["decision_type"] == p["decision_type"] == DECLARE and request["is_parameterized"] is True
            and request["actor_id"] == p["actor_id"] == p["active_player_id"] == B
            and request["request_id"] == p["request_id"] != origin["source_decision_request_id"]
            and p["phase"] == "movement" and p["game_id"] == view["game_id"]
            and type(p["battle_round"]) is int and p["battle_round"] == 1 and p["unit_instance_id"] == setup.UNITS[B]
            and all(p[key] == value for key, value in origin.items()) and p["selected_shooting_type"] is None
            and p["visibility_cache_key"].strip() and p["ruleset_descriptor_hash"].strip()
            and digest(payload) == digest(dict(proposal_request=p, request_context=context, nested_interaction_requests=[]))
            and [o["option_id"] for o in request["options"]] == [ow.SUBMIT]
            and request["options"][0]["payload"] == dict(submission_kind="parameterized")
            and ui["schema_version"] == "interaction-descriptor-v2-variants" and ui["submission_kind"] == "parameterized"
            and ui["interaction_kind"] == "weapon_allocation_matrix" and ui["selected_entity_ids"] == [setup.UNITS[B]]
            and ui["proposal_kind"] == p["proposal_kind"] == "shooting_declaration"
            and ui["required_inputs"] == ["weapon_allocations", "target_allocations"], "wrong out-of-phase request")
    groups = board(view, moved=True)
    weapons, candidates = p["available_weapons"], p["target_candidates"]
    by_copy = {c["weapon_instance_id"]: c for c in candidates}
    require(len(weapons) == len(candidates) == len(by_copy) == 5
            and set(by_copy) == {w["weapon_instance_id"] for w in weapons}
            and set(groups[B]) == {w["model_instance_id"] for w in weapons}, "wrong Scout inventory")
    legal = 0
    for weapon in weapons:
        key = weapon["weapon_instance_id"]
        c = by_copy[key]
        require(key.strip() and weapon["weapon_profile_id"] == c["weapon_profile_id"] == "core-bolt-rifle:standard"
                and c["attacker_unit_instance_id"] == setup.UNITS[B] and c["target_unit_instance_id"] == setup.UNITS[A]
                and c["visibility_cache_key"] == p["visibility_cache_key"]
                and c["required_weapon_ability_selections"] == [], "wrong Snap candidate")
        if c["is_legal"] is True:
            require(c["shooting_types"] == ["snap"] and c["violation_code"] is None
                    and c["observer_model_id"] == weapon["model_instance_id"]
                    and c["target_visible_model_ids"] and set(c["target_visible_model_ids"]) <= set(groups[A])
                    and c["target_in_range_model_ids"] and set(c["target_in_range_model_ids"]) <= set(groups[A]),
                    "wrong legal Snap candidate")
            legal += 1
        else:
            require(c["is_legal"] is False and c["shooting_types"] == [] and c["violation_code"].strip(),
                    "wrong unavailable candidate")
    require(legal > 0, "no legal Snap candidates")


def check_history(events, before, view):
    require([e["event_type"] for e in events] == EVENTS and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() for e in events), "unexpected Fire Overwatch history")
    record, accepted, spend, use, started, asked, announced, fire, continued = (e["payload"] for e in events)
    source = payment(view, before, record, accepted, spend, use)
    origin = dict(source_decision_request_id=before["request"], source_decision_result_id=use["result_id"])
    start = dict(origin, battle_round=1, player_id=B, parent_phase="movement", source_rule_id="core:fire-overwatch",
                 source_context=source, selected_unit_instance_id=setup.UNITS[B], target_unit_ids=None,
                 grant_effect_ids=[], attack_pools=[], attack_sequence=None, allocated_model_ids=[])
    require(digest(started) == digest(start), "wrong out-of-phase shooting state")
    declaration(view, source, origin)
    request, p = view["pending_decision"], view["pending_proposal"]
    base = dict(game_id=view["game_id"], battle_round=1, phase="movement")
    notice = dict(base, **origin, active_player_id=B, unit_instance_id=setup.UNITS[B], request_id=request["request_id"],
                  selected_shooting_type=None, available_weapon_count=5, target_candidate_count=5,
                  visibility_cache_key=p["visibility_cache_key"])
    expected = dict(base, player_id=B, stratagem_use=use, shooting_unit_instance_id=setup.UNITS[B])
    require(digest(asked) == digest(ow.decision(request)) and digest(announced) == digest(notice)
            and digest(fire) == digest(expected), "wrong declaration events")
    resume = dict(reaction_window=record["request"]["payload"]["reaction_window"], parent_phase="movement",
                  parent_step=ow.STEP, decision_record=record, next_request_id=request["request_id"])
    require(digest(continued) == digest(resume), "reaction did not continue to the issued declaration")


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(SESSION, session)
            and os.environ.get(VARIABLE, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong session or receipt")
    for viewer in PLAYERS:
        old = baseline[viewer]
        hashes = ("decision", "expected", "ledgers", "models", "vp")
        require(set(old) == {"viewer", "revision", "cursor", "request", *hashes} and old["viewer"] == viewer
                and type(old["revision"]) is int and old["revision"] > 0 and old["request"].strip()
                and old["cursor"].strip() and len(old["cursor"]) <= 2048
                and all(re.fullmatch(ow.SHA, old[key]) for key in hashes), "invalid viewer receipt")
    for viewer in PLAYERS:
        old = baseline[viewer]
        revision, view = core.projection(session, viewer)
        meta = core.request(viewer, f"/sessions/{session}")
        ow.metadata(meta, session, viewer)
        status, request = meta["lifecycle_status"], view["pending_decision"]
        require(type(revision) is int and revision == meta["session_revision"] > old["revision"]
                and view["game_id"] == meta["game_id"] and view["projection_state_hash"] == meta["projection_state_hash"]
                and view["viewer_role"] == "player" and view["viewer_player_id"] == viewer
                and status["stage"] == view["stage"] == "battle" and view["current_setup_step"] is None
                and view["current_battle_phase"] == "movement" and view["active_player_id"] == A
                and type(view["battle_round"]) is int and view["battle_round"] == 1
                and status["status_kind"] == "waiting_for_decision" and status["actor_id"] == request["actor_id"] == B
                and status["decision_type"] == request["decision_type"] == DECLARE
                and status["pending_request_id"] == request["request_id"] and request["request_id"].strip()
                and request["schema_version"] == "decision-request-view-v6-viewer-identities"
                and view["nested_interaction_requests"] == [], "wrong next player view")
        require(digest(view["battlefield_view"]["authoritative"]["models_by_id"]) == old["models"]
                and digest(view["public_victory_point_ledgers"]) == old["vp"], "model or VP changes")
        events = ow.multi.viewer_events(session, viewer, old, dict(revision=revision), view)
        check_history(events, old, view)


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(PREFIX + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected private receipt")
    for actor in (PLAYERS if args.verify else (core.ADMIN, *PLAYERS)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Use Fire Overwatch once as B. Leave the Snap declaration unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both views confirm one Fire Overwatch, one CP spent and B's pending Snap declaration.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Fire Overwatch use failed - {type(error).__name__}") from None
