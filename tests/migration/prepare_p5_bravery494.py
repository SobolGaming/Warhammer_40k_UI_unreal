"""One disposable 49.4.0 Fixed game, 127.0.0.1:19159 only.

--prepare <private path> stops at B's unanswered Insane Bravery if offered.
--prepare-decline <private path> also declines that offer once if reached.
--offer <private path> checks that both views still show the original unanswered offer.
--verify <private path> checks the decline or confirms a game with no offer.
--verify-paid <private path> checks one paid use by B in the Unreal client.
All three checks only read both players' views, event histories and the receipt.
Every preparation creates one new game. No command retry or resume.
"""

import hashlib
import http.client
import json
import os
import re
import runpy
import secrets
import sys
from pathlib import Path
from types import SimpleNamespace

ROOT = next(p for p in Path(__file__).resolve().parents if (p / "WarhammerClient.uproject").is_file())
ow = SimpleNamespace(**runpy.run_path(str(ROOT / "tests/migration/prepare_p5_ow494.py")))
core, digest = ow.core, ow.digest
A, B = PLAYERS = ow.PLAYERS
PREFIX = "p5bravery494-"
SESSION = "session-" + PREFIX + r"[0-9a-f]{32}"
ARMY = {A: "army-alpha", B: "army-beta"}
UNIT = {A: "army-alpha:cannon-unit", B: "army-beta:leader-unit"}
MODEL = {A: UNIT[A] + ":core-vehicle-monster:001", B: UNIT[B] + ":core-character-leader:001"}
POSE = {A: (2.5, 45, 0), B: (1, 17, 180)}
PROFILE = "core-heavy-cannon:standard"
DEPLOY, MOVE = "submit_deployment_placement", "select_movement_unit"
DECLARE, REROLL = "submit_shooting_declaration", "use_stratagem"
DECLINE = "decline_stratagem_window"
DICE = {"attack_sequence.hit": A, "attack_sequence.wound": A, "attack_sequence.save.armour": B}
SETUP = {
    "select_secondary_missions": core.FIXED,
    "select_reserve_declaration": "complete_reserve_declarations",
    "select_redeploy_unit": "complete_redeploys",
    "select_prebattle_action": "complete_prebattle_actions",
}
BATTLE = (
    (MOVE, UNIT[A]), ("select_movement_action", "remain_stationary"),
    ("select_shooting_unit", UNIT[A]), ("select_shooting_type", "normal"),
)


def require(condition, reason):
    if not condition:
        raise SystemExit("Insane Bravery probe stopped - " + reason)


def same(value, expected, reason):
    require(digest(value) == digest(expected), reason)


def creation_payload():
    raw = (ROOT / "Content/RuntimeData/Core" / core.PIN / "session-create.json").read_bytes()
    require(hashlib.sha256(raw).hexdigest() == core.FIXTURE_SHA256, "canonical fixture changed")
    body = json.loads(raw)
    config = body["config"]
    a, b = config["army_muster_requests"]
    vehicle, = (u for u in a["unit_selections"] if u["datasheet_id"] == "core-vehicle-monster")
    leader, = (s for s in config["army_catalog"]["datasheets"] if s["datasheet_id"] == "core-character-leader")
    profile, = leader["model_profiles"]
    require(config["allow_legacy_non_strict_rosters"] is True and config["turn_order"] == list(PLAYERS)
            and all(row["player_id"] == p and row["army_id"] == ARMY[p] and not row["attachment_declarations"]
                    and row["roster_legality_required"] is False for row, p in zip((a, b), PLAYERS))
            and profile["model_profile_id"] == leader["datasheet_id"], "unexpected canonical roster")
    # Non-strict disposable roster only. Leave the mission, profiles, equipment and rules unchanged.
    a["unit_selections"] = [dict(vehicle, unit_selection_id="cannon-unit")]
    b["unit_selections"] = [dict(unit_selection_id="leader-unit", datasheet_id=leader["datasheet_id"],
                                 model_profile_selections=[dict(model_profile_id=profile["model_profile_id"], model_count=1)],
                                 mustering_option_selections=[], wargear_selections=[])]
    config.update(reserve_unit_points=[], game_id=PREFIX + secrets.token_hex(16), private_rng_seed=secrets.token_hex(32))
    return body


def begin():
    body = creation_payload()
    session = "session-" + body["config"]["game_id"]
    created = core.request(core.ADMIN, "/sessions", body, expected=201)
    ow.metadata(created, session, core.ADMIN, "created")
    require(created["session_revision"] == 0, "unexpected creation revision")
    ow.command(session, core.ADMIN, 0, dict(submission_kind="start_session"), prefix=PREFIX)
    return session


def read(session, viewer):
    meta = core.request(viewer, f"/sessions/{session}")
    state = meta["session_state"]
    require(state in ("active", "terminal"), "unexpected session state")
    ow.metadata(meta, session, viewer, state)
    data = core.request(viewer, f"/sessions/{session}/projection")
    view = data["projection"]
    require(data["schema_version"] == "session-projection-v10-viewer-identities" and data["session_id"] == session
            and data["game_id"] == meta["game_id"] == view["game_id"]
            and view["projection_schema"] == "game-view-v14-viewer-identities"
            and view["viewer_role"] == data["visibility_role"] == "player" and view["viewer_player_id"] == viewer
            and data["projection_state_hash"] == view["projection_state_hash"] == meta["projection_state_hash"]
            and data["event_cursor"] == meta["event_cursor"] and type(data["session_revision"]) is int
            and data["session_revision"] == meta["session_revision"], "inconsistent viewer checkpoint")
    req = view["pending_decision"]
    if state == "active" and req and (req.get("actor_id") == viewer or view["stage"] == "battle"):
        status = meta["lifecycle_status"]
        require(req["schema_version"] == "decision-request-view-v6-viewer-identities" and req["request_id"].strip()
                and meta["terminal_reason"] is None and status["status_kind"] == "waiting_for_decision"
                and status["stage"] == view["stage"] and status["actor_id"] == req["actor_id"] in PLAYERS
                and status["decision_type"] == req["decision_type"] and status["pending_request_id"] == req["request_id"],
                "inconsistent pending player decision")
    return dict(viewer=viewer, revision=meta["session_revision"], cursor=meta["event_cursor"], state=state), view


def current(session):
    for actor in PLAYERS:
        row, view = read(session, actor)
        req = view["pending_decision"]
        if row["state"] == "terminal" or (req and req.get("actor_id") == actor):
            return row, view
    raise SystemExit("Insane Bravery probe stopped - no acting player")


def finite(req, key):
    ids = [item["option_id"] for item in req["options"]]
    require(req["is_parameterized"] is False and len(set(ids)) == len(ids) and key in ids,
            "missing or duplicate issued choice")
    return dict(submission_kind="finite_option", option_id=ids[ids.index(key)])


def parameterized(body):
    return dict(submission_kind="parameterized_payload", payload=body)


def proposal(view, decision_type, actor):
    req, p = view["pending_decision"], view["pending_proposal"]
    require(req["is_parameterized"] is True and req["actor_id"] == actor and req["decision_type"] == decision_type
            and p["request_id"] == req["request_id"] and p["request_id"].strip()
            and [o["option_id"] for o in req["options"]] == [ow.SUBMIT]
            and req["options"][0]["payload"] == {"submission_kind": "parameterized"}, "wrong parameterized request")
    same(p, req["payload"]["proposal_request"], "inconsistent proposal copies")
    return p


def deployment(view, actor):
    p = proposal(view, DEPLOY, actor)
    require(p["proposal_kind"] == "deployment_placement" and p["game_id"] == view["game_id"]
            and p["player_id"] == actor and p["unit_instance_id"] == UNIT[actor]
            and p["model_instance_ids"] == [MODEL[actor]], "wrong deploying unit")
    x, y, facing = POSE[actor]
    body = {k: p[k] for k in ("proposal_kind", "game_id", "ruleset_descriptor_hash", "setup_step",
                                "player_id", "unit_instance_id", "placement_kind", "context")}
    body.update(proposal_request_id=p["request_id"], model_placements=[
        dict(army_id=ARMY[actor], player_id=actor, unit_instance_id=p["unit_instance_id"],
             model_instance_id=p["model_instance_ids"][0], pose=dict(position=dict(x=x, y=y, z=0),
                                                                     facing=dict(degrees=facing)))])
    return parameterized(body)


def send(session, row, view, submission, seen):
    req = view["pending_decision"]
    actor, key = row["viewer"], req["request_id"]
    require(row["state"] == "active" and actor == req["actor_id"] == view["viewer_player_id"]
            and (actor, key) not in seen and key.strip(), "repeated choice or wrong actor")
    seen.add((actor, key))
    ow.command(session, actor, row["revision"], submission, key, prefix=PREFIX)


def reach_declaration(session, seen):
    deployed, missions, step = set(), set(), 0
    for _ in range(24):
        row, view = current(session)
        req, actor = view["pending_decision"], row["viewer"]
        kind = req["decision_type"]
        if view["stage"] == "setup":
            require(step == 0, "unexpected return to setup")
            if kind == DEPLOY:
                require(actor not in deployed, "second deployment")
                deployed.add(actor)
                submission = deployment(view, actor)
            elif kind == "select_deployment_unit":
                submission = finite(req, "deploy:" + UNIT[actor])
            else:
                require(kind in SETUP, "unexpected setup decision")
                if kind == "select_secondary_missions":
                    require(actor not in missions, "repeated mission choice")
                    missions.add(actor)
                submission = finite(req, SETUP[kind])
        else:
            require(deployed == missions == set(PLAYERS) and view["stage"] == "battle"
                    and view["active_player_id"] == A and view["battle_round"] == 1, "wrong first turn")
            if kind == DECLARE:
                require(actor == A and step == len(BATTLE), "unexpected declaration")
                return
            if kind == ow.REACTION and step == 2:
                require(actor == B, "unexpected movement reaction")
                ow.offer(view)
                submission = parameterized(dict(submission_kind=DECLINE))
            else:
                require(actor == A and step < len(BATTLE) and kind == BATTLE[step][0]
                        and view["current_battle_phase"] == ("movement" if step < 2 else "shooting"),
                        "unexpected first turn decision")
                submission = finite(req, BATTLE[step][1])
                step += 1
        send(session, row, view, submission, seen)
    raise SystemExit("Insane Bravery probe stopped - setup limit reached")


def board(view, left):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(set(rows) == set(MODEL.values()), "unexpected board")
    for owner, remaining, starting in ((A, 12, 12), (B, left, 5)):
        key = MODEL[owner]
        row = rows[key]
        display = view["model_display_by_id"][key]
        require(row["owner_player_id"] == owner and row["model_instance_id"] == display["model_instance_id"] == key
                and row["unit_instance_id"] == display["unit_instance_id"] == row["rules_unit_instance_id"] == UNIT[owner]
                and display["starting_wounds"] == starting and display["wounds_remaining"] == remaining,
                "wrong model identity or public wounds")
        if remaining == 0:
            require(row["state"] == "destroyed" and row["pose"] is None, "unconfirmed casualty")
        else:
            x, y, facing = POSE[owner]
            pose = row["pose"]
            require(row["state"] == "placed" and display["visible_status"] == "visible"
                    and tuple(pose["position"][k + "_inches"] for k in "xyz") == (x, y, 0)
                    and pose["facing_degrees"] == facing, "changed deployment")


def declaration(view):
    p = proposal(view, DECLARE, A)
    require(view["stage"] == "battle" and view["current_battle_phase"] == p["phase"] == "shooting"
            and view["active_player_id"] == p["actor_id"] == p["active_player_id"] == A
            and view["battle_round"] == p["battle_round"] == 1 and p["game_id"] == view["game_id"]
            and p["decision_type"] == DECLARE and p["proposal_kind"] == "shooting_declaration"
            and p["unit_instance_id"] == UNIT[A] and p["selected_shooting_type"] == "normal"
            and p["firing_deck_value"] is None and p["shooting_weapon_selection_limits"] == []
            and not p.get("targetless_weapon_candidates") and not view["nested_interaction_requests"],
            "wrong Normal declaration context")
    weapon, = p["available_weapons"]
    target, = p["target_candidates"]
    profile = weapon["weapon_profile"]
    require(weapon["model_instance_id"] == target["observer_model_id"] == MODEL[A]
            and weapon["weapon_instance_id"] == target["weapon_instance_id"] and weapon["weapon_instance_id"].strip()
            and weapon["wargear_id"] == "core-heavy-cannon"
            and weapon["weapon_profile_id"] == target["weapon_profile_id"] == profile["profile_id"] == PROFILE
            and profile["attack_profile"]["fixed_attacks"] == 2 and profile["damage_profile"]["fixed_damage"] == 3
            and target["attacker_unit_instance_id"] == UNIT[A] and target["target_unit_instance_id"] == UNIT[B]
            and target["visibility_cache_key"] == p["visibility_cache_key"] and p["visibility_cache_key"].strip()
            and target["target_visible_model_ids"] == target["target_in_range_model_ids"] == [MODEL[B]]
            and target["is_legal"] is True and target["violation_code"] is None and target["shooting_types"] == ["normal"]
            and target["required_weapon_ability_selections"] == [], "expected one issued legal cannon attack")
    body = {k: p[k] for k in ("proposal_kind", "battle_round", "unit_instance_id", "source_decision_request_id",
                                "source_decision_result_id", "visibility_cache_key")}
    body.update(proposal_request_id=p["request_id"], player_id=A, firing_deck_selection=None,
                declarations=[dict(attacker_model_instance_id=weapon["model_instance_id"],
                                   weapon_instance_id=weapon["weapon_instance_id"], wargear_id=weapon["wargear_id"],
                                   weapon_profile_id=weapon["weapon_profile_id"],
                                   target_unit_instance_id=target["target_unit_instance_id"],
                                   shooting_type=target["shooting_types"][0], selected_weapon_ability_ids=[],
                                   firing_deck_source_unit_instance_id=None, firing_deck_source_model_instance_id=None)])
    return body


def reroll(req, game):
    ctx = req["payload"]["stratagem_context"]
    window = issued_window(ctx)
    actor = req["actor_id"]
    trigger = ctx["trigger_payload"]
    die = trigger["dice_roll_state"]["original_result"]
    roll = die["spec"]["roll_type"]
    require(req["decision_type"] == REROLL and ctx["trigger_kind"] == "after_dice_roll" and ctx["game_id"] == game
            and window == req["payload"]["opportunity_window_id"]
            and ctx["phase"] == trigger["source_phase"] == "shooting" and ctx["battle_round"] == 1
            and ctx["active_player_id"] == A and ctx["player_id"] == actor == DICE[roll]
            and die["spec"]["actor_id"] == actor
            and trigger["roll_type"] == roll and trigger["affected_unit_instance_id"] == UNIT[actor]
            and trigger["roll_id"] == die["roll_id"] and die["roll_id"].strip() and die["source"] == "rng"
            and type(die["total"]) is int and 1 <= die["total"] <= 6 and die["values"] == [die["total"]],
            "wrong reroll or shooting die")
    skip, = (o for o in req["options"] if o["option_id"] == DECLINE)
    submission = skip["payload"]["opportunity_submission"]
    action = submission["action"]
    require(skip["payload"]["submission_kind"] == action["action_id"] == DECLINE
            and submission["window_id"] == window and action["action_kind"] == "pass" and action["cost"] == [],
            "wrong free reroll decline")
    return die


def issued_window(ctx):
    window = ctx.get("timing_window_id")
    require(isinstance(window, str) and re.fullmatch("view-window-" + ow.SHA, window),
            "invalid viewer timing window")
    return window


def bravery_request(req, game):
    p = req["payload"]["proposal_request"]
    catalog = p["catalog_record"]
    rule = catalog["definition"]
    policy, spec = rule["restriction_policy"], rule["target_spec"]
    require(req["decision_type"] == p["decision_type"] == ow.REACTION and req["actor_id"] == p["actor_id"] == B
            and p["request_id"] == req["request_id"] and p["proposal_kind"] == ow.KIND
            and p["target_binding"] is p["effect_selection"] is None and req["payload"]["declinable"] is True
            and set(req["payload"]) == {"proposal_request", "declinable"}
            and catalog["availability_kind"] == "core" and catalog["disabled"] is False
            and rule["stratagem_id"] == "insane-bravery" and rule["handler_id"] == "core:insane-bravery"
            and type(rule["command_point_cost"]) is int and rule["command_point_cost"] == 1
            and rule["timing"] == dict(phase="command", trigger_kind="start_phase", timing_window_id=None)
            and policy["once_per_battle"] is True and policy["allow_battle_shocked_targets"] is False
            and spec["enumerable"] is False and spec["target_kind"] == "friendly_unit"
            and spec["target_policy_id"] == "battle_shock_test_unit", "wrong Insane Bravery offer")
    # The assigned window is opaque. Compare only with copies from this same viewer.
    ctx = dict(game_id=game, player_id=B, active_player_id=B, phase="command", battle_round=1,
               trigger_kind="start_phase", timing_window_id=issued_window(p["context"]))
    same(p["context"], ctx, "wrong Command window")
    return ctx


def offer(view):
    proposal(view, ow.REACTION, B)
    req = view["pending_decision"]
    bravery_request(req, view["game_id"])
    ui = req["interaction"]
    variant, = ui["submission_variants"]
    limits = ui["constraints"]
    require(view["stage"] == "battle" and view["battle_round"] == 1 and view["active_player_id"] == B
            and view["current_setup_step"] is None and view["current_battle_phase"] == "command"
            and view["nested_interaction_requests"] == [] and ui["selected_entity_ids"] == []
            and ui["schema_version"] == "interaction-descriptor-v2-variants" and ui["submission_kind"] == "parameterized"
            and ui["proposal_kind"] == variant["variant_id"] == ow.KIND
            and variant["interaction_kind"] == ui["interaction_kind"] == "entity_selection"
            and variant["required_inputs"] == ui["required_inputs"] == ["selected_entities"]
            and variant["proposal_schema_ref"] == limits["proposal_schema_ref"] == ow.SCHEMA
            and limits["submission_schema_ref"] == "parameterized-submission.schema.json"
            and limits["candidate_option_ids"] == [ow.SUBMIT] and limits["entity_kinds"] == ["target"]
            and all(type(limits[k]) is int and limits[k] == 1 for k in ("minimum_selections", "maximum_selections")),
            "wrong Command interaction")


def cp(view, expected):
    ledgers = view["public_command_point_ledgers"]
    require(len(ledgers) == 2 and not view["public_stratagem_use_records"], "unexpected stratagem use")
    same({row["player_id"]: row["command_points"] for row in ledgers}, dict.fromkeys(PLAYERS, expected),
         "unexpected CP balance")


def shooting_end(session, seen):
    # A single cannon has at most two hits, two wounds and two saving throws.
    for _ in range(7):
        row, view = current(session)
        if row["state"] == "terminal" or view["current_battle_phase"] != "shooting" or view["active_player_id"] != A:
            return
        req = view["pending_decision"]
        require(view["battle_round"] == 1 and len(seen) < 32, "unexpected shooting turn")
        reroll(req, view["game_id"])
        send(session, row, view, finite(req, DECLINE), seen)
    raise SystemExit("Insane Bravery probe stopped - shooting decision bound exceeded")


def payloads(events, kind):
    return [e["payload"] for e in events if e["event_type"] == kind]


def check_damage(events):
    left = 5
    lethal = None
    for event in events:
        if event["event_type"] != "attack_sequence_step" or event["payload"]["step"] != "damage":
            continue
        item = event["payload"]["payload"]
        require(item["weapon_profile_id"] == PROFILE, "wrong damage weapon")
        damage = item["damage_application"]
        if damage is None:
            continue
        remaining = {5: 2, 2: 0}[left]
        same(damage, dict(target_unit_instance_id=UNIT[B], model_instance_id=MODEL[B], damage_kind="normal",
                          requested_damage=3, wounds_lost=left - remaining, excess_damage_lost=3 - left + remaining,
                          starting_wounds_remaining=left, final_wounds_remaining=remaining, destroyed=not remaining),
             "wrong cannon damage")
        left = remaining
        if left == 0:
            lethal = event["event_id"]
    removed = payloads(events, "model_destroyed")
    if left:
        require(not removed, "unexplained casualty")
    else:
        removal, = removed
        require(removal["model_instance_id"] == MODEL[B] and removal["target_unit_instance_id"] == UNIT[B]
                and removal["damage_event_id"] == lethal and removal["attacking_unit_instance_id"] == UNIT[A],
                "missing lethal damage link")
    return left


def check_shot(events, original, game):
    require(events[0]["event_type"] == "decision_recorded" and events[1]["event_type"] == "shooting_declaration_accepted",
            "missing shooting response")
    record, accepted = (e["payload"] for e in events[:2])
    result = record["result"]
    require(digest(record["request"]) == original["decision"] and digest(result["payload"]) == original["shot"]
            and result["actor_id"] == A and result["decision_type"] == DECLARE and result["selected_option_id"] == ow.SUBMIT
            and result["request_id"] == original["request"] == accepted["request_id"] == accepted["proposal_request_id"]
            and accepted["result_id"] == result["result_id"] and accepted["game_id"] == game
            and accepted["unit_instance_id"] == UNIT[A] and accepted["phase_body_status"] == "declaration_accepted",
            "wrong shot or receipt")
    pool, = accepted["attack_pools"]
    shot, = result["payload"]["declarations"]
    same({k: pool[k] for k in shot}, shot, "wrong cannon pool")
    turns = payloads(events, "decision_recorded")[1:]
    issued = payloads(events, "decision_requested")
    require(len(issued) in (len(turns), len(turns) + 1)
            and len({r["request_id"] for r in issued}) == len(issued)
            and original["request"] not in {r["request_id"] for r in issued},
            "duplicated or missing public decision")
    # A single legal target and group resolve automatically, with two public attestations.
    auto = payloads(events, "attack_sequence_auto_selection_recorded")
    kinds = ("select_resolve_target_unit", "select_attack_weapon_group")
    require(len(auto) == 2 and tuple(t["request"]["decision_type"] for t in turns[:2]) == kinds,
            "missing automatic target or group")
    dice, declines = [], []
    for index, turn in enumerate(turns):
        req, result = turn["request"], turn["result"]
        same(req, issued[index], "recorded decision does not match issued request")
        if index < 2:
            option, = req["options"]
            evidence = dict(request_id=req["request_id"], result_id=result["result_id"],
                            selected_option_id=option["option_id"], decision_type=kinds[index])
            require(req["actor_id"] == A and option["payload"]["target_unit_instance_id"] == UNIT[B]
                    and result["result_id"].strip(), "wrong automatic actor or target")
            same(auto[index], evidence, "unconfirmed automatic choice")
            same(result, dict(evidence, actor_id=A, payload=option["payload"]), "wrong automatic choice")
        elif req["decision_type"] == REROLL:
            die = reroll(req, game)
            selected, = (o for o in req["options"] if o["option_id"] == DECLINE)
            require(result["selected_option_id"] == DECLINE and result["actor_id"] == req["actor_id"]
                    and result["decision_type"] == req["decision_type"] and result["request_id"] == req["request_id"],
                    "unrelated shooting choice")
            same(result["payload"], selected["payload"], "changed decline")
            ctx = req["payload"]["stratagem_context"]
            declines.append(dict({k: v for k, v in ctx.items() if k != "trigger_payload"},
                                 request_id=req["request_id"], result_id=result["result_id"], decision_type=REROLL))
            dice.append(die)
        else:
            require(req["decision_type"] == ow.REACTION and index == len(turns) - 1, "unrelated recorded choice")
    actual = [p for p in payloads(events, "dice_rolled") if p["spec"]["roll_type"] in DICE]
    require(2 <= len(dice) <= 6 and len(set(d["roll_id"] for d in dice)) == len(dice)
            and sum(d["spec"]["roll_type"] == "attack_sequence.hit" for d in dice) == 2, "missing hits or repeated die")
    same(dice, actual, "unmatched shooting rolls")
    recorded = payloads(events, "stratagem_window_declined")
    same(recorded[:len(dice)], declines, "wrong shooting decline")
    require(len(recorded) == len(dice) + (turns[-1]["request"]["decision_type"] == ow.REACTION), "wrong decline count")
    return [(d["spec"]["roll_type"], d["total"]) for d in dice]


def check_decline(events, asked, game):
    order = [e["event_type"] for e in events if e["event_type"] in (
        "decision_recorded", "stratagem_window_declined", "battle_shock_test_requested", "dice_rolled",
        "battle_shock_test_resolved", "decision_requested")]
    require(order == ["decision_recorded", "stratagem_window_declined", "battle_shock_test_requested",
                      "dice_rolled", "battle_shock_test_resolved", "decision_requested"],
            "wrong decline or Battle-shock order")
    recorded, = payloads(events, "decision_recorded")
    same(recorded["request"], asked, "wrong declined request")
    ctx = bravery_request(asked, game)
    result = recorded["result"]
    require(result["request_id"] == asked["request_id"] and result["actor_id"] == B
            and result["decision_type"] == ow.REACTION and result["selected_option_id"] == ow.SUBMIT
            and result["result_id"].strip() and result["payload"] == dict(submission_kind=DECLINE),
            "wrong Command response")
    declined, = payloads(events, "stratagem_window_declined")
    same(declined, dict(ctx, request_id=asked["request_id"], decision_type=ow.REACTION, result_id=result["result_id"]),
         "wrong decline event")
    tested, = payloads(events, "battle_shock_test_requested")
    resolved, = payloads(events, "battle_shock_test_resolved")
    die, = payloads(events, "dice_rolled")
    req = tested["battle_shock_test_request"]
    shock = resolved["battle_shock_result"]
    strength = req["below_half_strength_context"]
    scope = dict(game_id=game, active_player_id=B, phase="command", source_kind="command_battle_shock", battle_round=1)
    for event in (tested, resolved):
        same({k: event[k] for k in scope}, scope, "wrong Battle-shock turn")
    same(req, shock["request"], "wrong Battle-shock request")
    same(die["spec"], req["spec"], "wrong Battle-shock roll specification")
    same(die, shock["roll_state"]["original_result"], "wrong Battle-shock dice")
    same(shock["modified_roll"]["unmodified"], dict(roll_id=die["roll_id"], roll_type="battle_shock_roll",
         value=die["total"], component_values=die["values"], result_override=None), "wrong original roll evidence")
    require(req["player_id"] == B and req["unit_instance_id"] == UNIT[B] and req["game_id"] == game
            and req["battle_round"] == 1 and req["reason"] == "command_phase_required"
            and strength["single_model_starting_wounds"] == 5 and strength["single_model_wounds_remaining"] == 2
            and resolved["auto_passed"] is False and type(shock["passed"]) is bool
            and die["source"] == "rng" and die["spec"]["roll_type"] == "battle_shock_roll"
            and die["spec"]["actor_id"] == UNIT[B] and die["roll_id"].strip()
            and len(die["values"]) == 2 and all(type(x) is int and 1 <= x <= 6 for x in die["values"])
            and die["values"] == shock["roll_state"]["current_values"] and not shock["roll_state"]["rerolls"]
            and die["total"] == shock["roll_state"]["current_total"] and shock["roll_state"]["result_override"] is None
            and shock["leadership_target"] == req["leadership_target"] == 5 and type(shock["total"]) is int
            and shock["total"] == shock["modified_roll"]["final_value"],
            "unexpected Battle-shock result")
    return dict(dice=die["values"], leadership=shock["leadership_target"], total=shock["total"], passed=shock["passed"])


def history(events, original, view):
    game, pending = view["game_id"], view["pending_decision"]
    require(len({e["event_id"] for e in events}) == len(events) and all(e["event_id"].strip() for e in events)
            and not any(e["event_type"] in (
        "command_points_spent", "stratagem_used", "insane_bravery_auto_pass_registered", "battle_shock_test_auto_passed"
    ) for e in events), "duplicate event, paid use or automatic pass")
    left = check_damage(events)
    board(view, left)
    rolls = check_shot(events, original, game)
    asks = [i for i, e in enumerate(events) if e["event_type"] == "decision_requested"
            and e["payload"]["decision_type"] == ow.REACTION]
    facts = dict(wounds=left, rolls=rolls)
    if not left:
        require(not asks, "unexpected offer after destruction")
        return dict(facts, status="leader_destroyed")
    require(view["active_player_id"] == B and view["battle_round"] == 1 and pending["actor_id"] == B
            and view["stage"] == "battle" and original["state"] == "active", "unexpected turn after cannon attack")
    cp(view, 2)
    same(events[-1]["payload"], ow.decision(pending), "wrong outstanding player decision")
    require(events[-1]["event_type"] == "decision_requested", "unexpected events after pending choice")
    shock = None
    if left == 2:
        index, = asks
        asked = events[index]["payload"]
        bravery_request(asked, game)
        require(not any(e["event_type"] in ("battle_shock_test_requested", "battle_shock_test_resolved")
                        or (e["event_type"] == "dice_rolled" and e["payload"]["spec"]["roll_type"] not in DICE)
                        for e in events[:index]), "test started before offer")
        if index == len(events) - 1:
            offer(view)
            return dict(facts, status="offer")
        shock = check_decline(events[index + 1:], asked, game)
    else:
        require(not asks and not payloads(events, "battle_shock_test_requested"), "unexpected test at full strength")
    require(view["current_battle_phase"] == "movement" and pending["decision_type"] == MOVE
            and pending["is_parameterized"] is False and view["pending_proposal"] is None
            and [o["option_id"] for o in pending["options"]] == [UNIT[B]], "expected B's unanswered Movement choice")
    return dict(facts, status="declined" if shock else "no_damage", shock=shock)


def checkpoint(row, view):
    # Bind the opaque cursor as well as the validated projection and issued interaction.
    return digest([row, view["projection_state_hash"], view["pending_decision"], view["pending_proposal"]])


def validate_receipt(saved):
    require(set(saved) == {"session_id", "version", "build", "baseline", "status", "stop"}
            and re.fullmatch(SESSION, saved["session_id"]) and saved["version"] == ow.VERSION and saved["build"] == ow.BUILD
            and saved["status"] in ("offer", "no_damage", "leader_destroyed")
            and set(saved["baseline"]) == set(saved["stop"]) == set(PLAYERS), "invalid receipt")
    for viewer in PLAYERS:
        original = saved["baseline"][viewer]
        stop = saved["stop"][viewer]
        require(set(original) == {"viewer", "state", "request", "revision", "cursor", "decision", "shot"}
                and original["viewer"] == viewer and original["state"] == "active" and original["request"].strip()
                and type(original["revision"]) is int and original["revision"] > 0
                and original["cursor"].strip() and len(original["cursor"]) <= 2048
                and re.fullmatch(ow.SHA, original["decision"]) and re.fullmatch(ow.SHA, original["shot"])
                and set(stop) == {"revision", "history", "checkpoint"} and type(stop["revision"]) is int
                and 0 < stop["revision"] - original["revision"] <= 500 and re.fullmatch(ow.SHA, stop["history"])
                and re.fullmatch(ow.SHA, stop["checkpoint"]), "invalid viewer receipt")


def observe(session, baseline, *, previous=None):
    facts, stops = {}, {}
    for viewer in PLAYERS:
        original = baseline[viewer]
        row, view = read(session, viewer)
        require(0 < row["revision"] - original["revision"] <= 500, "stale or oversized history")
        events = ow.multi.viewer_events(session, viewer, original, row, view)
        facts[viewer] = history(events, original, view)
        require(row["state"] == "active" or facts[viewer]["status"] == "leader_destroyed", "unexpected terminal game")
        stops[viewer] = dict(revision=row["revision"], history=digest(events), checkpoint=checkpoint(row, view))
        if previous is not None:
            old = previous[viewer]
            if facts[viewer]["status"] == "declined":
                # A later decline must extend this exact viewer's original unanswered offer.
                count = old["revision"] - original["revision"]
                require(count < len(events) and digest(events[:count]) == old["history"]
                        and events[count - 1]["event_type"] == "decision_requested"
                        and events[count - 1]["payload"]["decision_type"] == ow.REACTION,
                        "decline does not follow the saved offer")
            else:
                same(stops[viewer], old, "changed viewer checkpoint or history")
    same(facts[A], facts[B], "different outcomes across player histories")
    return facts[A], stops


def verify(saved, *, unanswered=False):
    validate_receipt(saved)
    if unanswered:
        require(saved["status"] == "offer", "no offer in this game")
    facts, _ = observe(saved["session_id"], saved["baseline"], previous=saved["stop"])
    if saved["status"] == "offer":
        require(facts["status"] == ("offer" if unanswered else "declined"),
                "expected the unanswered offer" if unanswered else "expected one confirmed decline")
    else:
        require(facts["status"] == saved["status"], "changed non-offer outcome")
    return facts


def paid_ledgers(view, events, spend, use):
    tx = dict(transaction_id=use["command_point_transaction_id"], player_id=B, battle_round=1, amount=-1,
              source_id=use["use_id"], source_kind="stratagem_spend", cap_exempt=False)
    same(spend, dict(player_id=B, battle_round=1, requested_amount=1, applied_amount=1, status="applied",
                     source_id=tx["source_id"], source_kind=tx["source_kind"], transaction=tx, insufficient_reason=None),
         "wrong CP spend")
    # The saved history starts during A's Shooting. It includes B's Command start and both public gains.
    ledgers = view["public_command_point_ledgers"]
    require(len(ledgers) == 2 and {row["player_id"] for row in ledgers} == set(PLAYERS), "wrong CP players")
    keys, gains = set(), []
    for player in PLAYERS:
        ledger, = (row for row in ledgers if row["player_id"] == player)
        entries = ledger["transactions"]
        same(ledger["command_points"], 2 if player == A else 1, "wrong final CP")
        require(len(entries) == (2 if player == A else 3), "extra or missing CP transaction")
        for item in entries:
            key = item["transaction_id"]
            require(key.strip() and key not in keys, "duplicate CP transaction")
            keys.add(key)
        for actor, item in zip(PLAYERS, entries):
            source = dict(player_id=player, battle_round=1, source_kind="command_phase_start",
                          source_id="gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-" + actor)
            same(item, dict(source, amount=1, cap_exempt=True, transaction_id=item["transaction_id"]), "wrong CP credit")
        gains.append(dict(source, requested_amount=1, applied_amount=1, status="applied", capped_reason=None,
                          transaction=entries[1]))
        if player == B:
            same(entries[-1], tx, "unmatched CP transaction")
    same(payloads(events, "command_points_gained"), gains, "unmatched public CP gains")
    same(view["public_victory_point_ledgers"], [dict(player_id=p, victory_points=0, transactions=[]) for p in PLAYERS],
         "unexpected score")


def paid_command(view, events, asked, record, accepted, spend, use, registered):
    ctx = bravery_request(asked, view["game_id"])
    issued = asked["payload"]["proposal_request"]
    rule = issued["catalog_record"]["definition"]
    source = "gw-11e-core-stratagems:core:insane-bravery"
    require(rule["source_id"] == source and rule["effect_payload"] is None and use["use_id"].strip()
            and re.fullmatch("view-record-" + ow.SHA, record["record_id"]), "wrong paid source or record")
    same(record["request"], asked, "wrong paid request")
    ids = dict(request_id=asked["request_id"], result_id=record["result"]["result_id"])
    require(re.fullmatch("view-request-" + ow.SHA, ids["request_id"])
            and re.fullmatch("view-result-" + ow.SHA, ids["result_id"]), "invalid paid decision identities")
    binding = dict(target_kind="friendly_unit", target_player_id=B, target_unit_instance_id=UNIT[B])
    bound = dict(proposal_kind=ow.KIND, context=ctx, catalog_record=issued["catalog_record"],
                 target_binding=binding, effect_selection=None)
    same(record["result"], dict(ids, actor_id=B, decision_type=ow.REACTION, selected_option_id=ow.SUBMIT,
                                payload=dict(proposal=bound)), "wrong paid choice")
    same(accepted, dict(ids, proposal=bound), "wrong accepted binding")
    paid = dict(ids, use_id=use["use_id"], player_id=B, active_player_id=B, battle_round=1, phase="command",
                stratagem_id="insane-bravery", source_id=source, timing_window_id=ctx["timing_window_id"],
                selected_option_id=ow.SUBMIT, target_binding=binding, targeted_unit_instance_ids=[UNIT[B]],
                affected_unit_instance_ids=[UNIT[B]], command_point_cost=1, command_point_modifier_ids=[],
                command_point_modifier_source_ids=[], command_point_transaction_id=use["command_point_transaction_id"],
                handler_id="core:insane-bravery", effects_resolved=True, unresolved_reason=None,
                effect_selection=None, effect_payload=None)
    same(use, paid, "wrong stratagem use")
    same(view["public_stratagem_use_records"], [paid], "wrong projected use")
    paid_ledgers(view, events, spend, use)
    effect = registered["persisting_effect"]
    require(effect["effect_id"].strip(), "missing registered effect")
    same(effect, dict(effect_id=effect["effect_id"], source_rule_id=source, owner_player_id=B,
                      target_unit_instance_ids=[UNIT[B]], started_battle_round=1, started_phase="command",
                      expiration=dict(expiration_kind="end_phase", battle_round=1, phase="command", player_id=B),
                      effect_payload=dict(effect_kind="battle_shock_auto_pass", stratagem_use_id=paid["use_id"])),
         "wrong auto-pass effect")
    same(registered, dict(game_id=view["game_id"], player_id=B, battle_round=1, phase="command",
                          stratagem_use=paid, persisting_effect=effect), "unmatched registration")
    return effect


def paid_shock(turn, effect, snapshot, tested, die, automatic, modifiers, resolved, completed):
    scope = dict(turn, phase="command")
    strength = dict(player_id=B, unit_instance_id=UNIT[B], starting_model_count=1, current_model_count=1,
                    single_model_starting_wounds=5, single_model_wounds_remaining=2,
                    is_below_starting_strength=True, is_at_half_strength=False, is_below_half_strength=True)
    candidate = dict(unit_instance_id=UNIT[B], component_unit_instance_ids=[UNIT[B]], is_battle_shocked=False,
                     eligibility_reasons=["at_or_below_half_strength"], forced_test_applications=[],
                     below_half_strength_context=strength)
    same(snapshot, dict(scope, battle_shock_phase_start_unit_ids=[], battle_shock_candidate_inventory=[candidate]),
         "wrong Battle-shock candidate")
    req = tested["battle_shock_test_request"]
    shock = resolved["battle_shock_result"]
    require(re.fullmatch("view-request-" + ow.SHA, req["request_id"])
            and re.fullmatch("view-result-" + ow.SHA, shock["result_id"])
            and re.fullmatch("view-roll-" + ow.SHA, die["roll_id"]), "invalid Battle-shock identity")
    spec = req["spec"]
    same(spec, dict(actor_id=UNIT[B], roll_type="battle_shock_roll", expression=dict(quantity=2, sides=6, modifier=0),
                    reason="Battle-shock test for " + UNIT[B], reroll_forbidden_rule_ids=[]), "wrong Battle-shock dice")
    same(req, dict(request_id=req["request_id"], game_id=turn["game_id"], battle_round=1, player_id=B,
                   unit_instance_id=UNIT[B], leadership_target=5, reason="command_phase_required",
                   below_half_strength_context=strength, spec=spec), "wrong Battle-shock test")
    base = dict(scope, source_kind="command_battle_shock")
    same(tested, dict(base, battle_shock_test_request=req), "wrong test scope")
    # 49.4 records fixed sixes before the explicit auto-pass. Never treat a natural 12 as evidence.
    same(die, dict(roll_id=die["roll_id"], spec=spec, source="fixed", values=[6, 6], total=12), "wrong fixed roll")
    same(automatic, dict(scope, unit_instance_id=UNIT[B], persisting_effect=effect), "unmatched auto-pass")
    same(modifiers, dict(tested, phase_start_battle_shocked_unit_ids=[], battle_shock_modifier_applications=[]),
         "unexpected test modifiers")
    roll = dict(original_result=die, current_values=[6, 6], current_total=12, rerolls=[], result_override=None)
    raw = dict(roll_id=die["roll_id"], roll_type="battle_shock_roll", value=12, component_values=[6, 6], result_override=None)
    modified = dict(unmodified=raw, intrinsic_offset=0, modifiers=[], unbounded_value=12,
                    modified_value=12, final_value=12, applied_modifier_ids=[])
    same(shock, dict(result_id=shock["result_id"], request=req, roll_state=roll, modified_roll=modified,
                     passed=True, total=12, leadership_target=5), "wrong test outcome")
    same(resolved, dict(base, battle_shock_result=shock, auto_passed=True, state_update="not_required",
                        cleared_battle_shocked_unit_ids=[]), "missing automatic pass or changed state")
    same(completed, dict(scope, battle_shock_test_count=1, battle_shock_results=[shock],
                         completed_battle_shock_test_request_ids=[req["request_id"]]), "unmatched test completion")


def paid_history(events, original, stop, view):
    count = stop["revision"] - original["revision"]
    prior, after = events[:count], events[count:]
    require(after and digest(prior) == stop["history"] and prior[-1]["event_type"] == "decision_requested"
            and len({e["event_id"] for e in events}) == len(events)
            and all(re.fullmatch("view-event-" + ow.SHA, e["event_id"]) for e in events),
            "expected one answer after the saved offer")
    asked = prior[-1]["payload"]
    require(check_damage(prior) == 2 and not any(e["event_type"] in (
        "command_points_spent", "stratagem_used", "stratagem_target_proposal_accepted",
        "insane_bravery_auto_pass_registered", "battle_shock_test_requested", "battle_shock_test_auto_passed",
        "battle_shock_test_resolved") for e in prior), "unexpected paid baseline")
    rolls = check_shot(prior, original, view["game_id"])
    board(view, 2)
    oc = view["model_display_by_id"][MODEL[B]]["current_characteristics"]["OC"]
    require(oc["redaction"]["hidden"] is False and oc["characteristic"] == "objective_control"
            and type(oc["final"]) is int and oc["final"] == 1, "wrong Leader objective control")
    # Mission checkpoints are viewer scoped. Never compare their number, revisions or identities across players.
    auxiliary = {"timing_window_opened", "timing_window_resolved", "end_boundary_objective_control_determined",
                 "primary_scoring_commit_checkpoint_recorded", "primary_mission_boundary_checkpoint_recorded"}
    path = [e for e in after if e["event_type"] not in auxiliary]
    require([e["event_type"] for e in path] == [
        "decision_recorded", "stratagem_target_proposal_accepted", "command_points_spent", "stratagem_used",
        "insane_bravery_auto_pass_registered", "battle_shock_step_snapshot_created", "battle_shock_test_requested",
        "dice_rolled", "battle_shock_test_auto_passed", "battle_shock_modifier_applications_recorded",
        "battle_shock_test_resolved", "battle_shock_step_completed", "battle_phase_completed",
        "movement_phase_entered", "decision_requested"] and after[0] is path[0] and after[-1] is path[-1],
        "wrong paid Command path")
    rows = [e["payload"] for e in path]
    effect = paid_command(view, prior, asked, *rows[:5])
    turn = dict(game_id=view["game_id"], active_player_id=B, battle_round=1)
    paid_shock(turn, effect, *rows[5:12])
    for commit in payloads(after, "primary_scoring_commit_checkpoint_recorded"):
        evidence = commit["checkpoint"]
        require(evidence["player_id"] == original["viewer"] == B and evidence["game_id"] == view["game_id"]
                and evidence["phase"] == "command" and evidence["battle_shocked_unit_instance_ids"] == [],
                "wrong scoring checkpoint owner or Battle-shock state")
    same(rows[-3], dict(turn, completed_phase="command", next_phase="movement", phase_body_status="command_phase_complete"),
         "wrong Command completion")
    same(rows[-2], dict(turn, phase="movement"), "wrong Movement entry")
    pending = view["pending_decision"]
    same(rows[-1], ow.decision(pending), "wrong pending Movement request")
    require(view["stage"] == "battle" and view["active_player_id"] == pending["actor_id"] == B
            and view["current_setup_step"] is None and view["current_battle_phase"] == "movement"
            and type(view["battle_round"]) is int and view["battle_round"] == 1
            and view["pending_proposal"] is None and view["nested_interaction_requests"] == []
            and pending["decision_type"] == MOVE and pending["is_parameterized"] is False
            and re.fullmatch("view-request-" + ow.SHA, pending["request_id"])
            and pending["request_id"] not in {r["request_id"] for r in payloads(prior, "decision_requested")},
            "expected B's first unanswered Movement request")
    same(pending["payload"], dict(turn, phase="movement", source_rule_id="gw-11e-core-rules:movement-phase:move-units-step"),
         "wrong Movement turn")
    option, = pending["options"]
    require(option["option_id"] == UNIT[B], "wrong Movement unit")
    same(option["payload"], dict(unit_instance_id=UNIT[B], component_unit_instance_ids=[UNIT[B]],
                                 model_instance_ids=[MODEL[B]], unit_location="battlefield"), "wrong Movement models")
    return dict(status="paid", rolls=rolls, wounds=2, objective_control=1, auto_passed=True,
                cp_spent=1, cp=[2, 1], vp=[0, 0], pending=MOVE)


def verify_paid(saved):
    validate_receipt(saved)
    require(saved["status"] == "offer", "no offer in this game")
    session, facts = saved["session_id"], {}
    for viewer in PLAYERS:
        original = saved["baseline"][viewer]
        row, view = read(session, viewer)
        require(row["state"] == "active" and 0 < row["revision"] - original["revision"] <= 500,
                "terminal, stale or oversized paid history")
        events = ow.multi.viewer_events(session, viewer, original, row, view)
        facts[viewer] = paid_history(events, original, saved["stop"][viewer], view)
    same(facts[A], facts[B], "different paid outcomes across player histories")
    return facts[A]


def prepare(decline=False):
    session, seen = begin(), set()
    reach_declaration(session, seen)
    baseline = {}
    for viewer in PLAYERS:
        row, view = read(session, viewer)
        board(view, 5)
        cp(view, 1)
        req = view["pending_decision"]
        baseline[viewer] = dict(row, request=req["request_id"], decision=digest(ow.decision(req)),
                                shot=digest(declaration(view)))
    saved = dict(session_id=session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)
    row, view = read(session, A)
    shot = declaration(view)
    require(row["revision"] == baseline[A]["revision"] and digest(shot) == baseline[A]["shot"]
            and digest(ow.decision(view["pending_decision"])) == baseline[A]["decision"], "declaration changed")
    send(session, row, view, parameterized(shot), seen)
    shooting_end(session, seen)
    facts, stops = observe(session, baseline)
    require(facts["status"] != "declined", "unexpected external answer")
    saved.update(status=facts["status"], stop=stops)
    validate_receipt(saved)
    if decline and facts["status"] == "offer":
        row, view = read(session, B)
        offer(view)
        require(checkpoint(row, view) == stops[B]["checkpoint"], "B's offer changed before decline")
        send(session, row, view, parameterized(dict(submission_kind=DECLINE)), seen)
        facts = verify(saved)
    return saved, facts


def main(args):
    if args in (["--help"], ["-h"]):
        print(__doc__)
        return
    checks = ("--offer", "--verify", "--verify-paid")
    require(len(args) == 2 and args[0] in ("--prepare", "--prepare-decline", *checks), "expected mode and path")
    mode, path = args[0], Path(args[1])
    require(path.is_absolute() and re.fullmatch(PREFIX + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "invalid private path")
    read_only = mode in checks
    for actor in (PLAYERS if read_only else (core.ADMIN, *PLAYERS)):
        require(re.fullmatch(r"[!-~]{1,256}", os.environ.get(core.TOKENS[actor], "")), "missing development credentials")
    if read_only:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        saved = json.loads(path.read_bytes())
        facts = verify_paid(saved) if mode == "--verify-paid" else verify(saved, unanswered=mode == "--offer")
    else:
        with path.open("x", encoding="utf-8") as stream:
            saved, facts = prepare(decline=mode == "--prepare-decline")
            json.dump(saved, stream, allow_nan=False)
    print(json.dumps(facts, allow_nan=False))
    if facts["status"] in ("no_damage", "leader_destroyed"):
        print("No Insane Bravery window in this game. Do not count as acceptance.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        trace = error.__traceback__
        while trace.tb_next is not None:
            trace = trace.tb_next
        # Report the failing check without displaying the server message, requests, headers or receipt.
        source = Path(trace.tb_frame.f_code.co_filename).name
        raise SystemExit(f"Insane Bravery probe stopped - {type(error).__name__} at {source} line {trace.tb_lineno}") from None
