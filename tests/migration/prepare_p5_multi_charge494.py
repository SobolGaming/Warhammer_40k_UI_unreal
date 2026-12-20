"""Two reachable enemies for B on a disposable 49.4.0 development server.

--prepare plays the free setup choices and stops at B's finite target sets.
Select the pair exactly once in the client. --verify only reads player views
and histories, leaving the subsequent Charge Move unanswered.
"""

import argparse
import http.client
import json
import math
import os
import re
import runpy
import secrets
from dataclasses import replace
from pathlib import Path
from types import SimpleNamespace

root = next(p for p in Path(__file__).resolve().parents if (p / "WarhammerClient.uproject").is_file())
co = SimpleNamespace(**runpy.run_path(str(root / "tests/migration/prepare_p5_co494.py")))
core, ow, rect, target, digest = co.core, co.ow, co.rect, co.target, co.digest
A, B = PLAYERS = co.PLAYERS
PREFIX = "p5chargepair494-"
SESSION = "session-" + PREFIX + r"[0-9a-f]{32}"
ENV = "WH_P5CHARGEPAIR494_DISPOSABLE_SESSION"
LORD, CHARGER = co.units[A], co.units[B]
HERO = rect.ARMIES[A] + ":kharn-the-betrayer"
MODELS = {LORD: co.models[A], CHARGER: co.models[B], HERO: HERO + ":000002622:kharn-the-betrayer-epic-hero:001"}
PAIR = sorted([HERO, LORD])
START = {LORD: target.A_START, HERO: (13.15, 54, 0), CHARGER: target.B_START}
END = {LORD: (18.25, 57.46, 0), HERO: (21.10, 54, 0), CHARGER: (29.5, 57.46, 180)}
# Expected approximate footprint gaps for this board only. Core issues the legal sets.
GAPS = {LORD: 3.75, HERO: 3.96}
CHOOSE, TARGETS, MOVE = target.charge.CHARGE, target.TARGETS, target.MOVE
DECLINE = "decline_charge_targets"
ORIGIN = ("source_decision_request_id", "source_decision_result_id")
SHARED = ("models", "health", "objectives", "cp", "vp")
EVENTS = ["decision_recorded", "charge_targets_selected", "decision_requested", "charge_move_proposal_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 two Charge targets failed - {reason}")


def roster(request):
    # Keep the pin's selections, equipment and prices. Kharn must be unattached.
    lord = rect.one_lord(request)
    require(request.player_id in PLAYERS and lord.unit_points[0].points == 505, "unexpected Lord roster")
    if request.player_id == B:
        return replace(lord, force_disposition_id="disruption")
    hero, = (s for s in request.unit_selections if s.unit_selection_id == "kharn-the-betrayer")
    price, = (p for p in request.unit_points if p.unit_selection_id == hero.unit_selection_id)
    require(hero.datasheet_id == "000002622" and price.points == 115, "unexpected Kharn roster")
    return replace(lord, force_disposition_id="disruption", unit_selections=(hero, *lord.unit_selections),
                   unit_points=(price, *lord.unit_points))


def create():
    from warhammer40k_core.build_identity import verified_engine_build_identity
    from warhammer40k_core.core.ruleset_descriptor import RulesetDescriptor
    from warhammer40k_core.engine.game_state import GameConfig
    from warhammer40k_core.engine.mission_setup import MissionSetup
    from warhammer40k_core.engine.tournament import current_tournament_muster

    require(verified_engine_build_identity().build_id == ow.BUILD, "wrong installed Core")
    armies = [current_tournament_muster("vehicle-zerkers", army_id=rect.ARMIES[p], player_id=p) for p in PLAYERS]
    mission = MissionSetup.from_mission_pack(
        mission_pack=armies[0].mission_pack, mission_pool_entry_id="mission-" + target.LAYOUT,
        terrain_layout_id=target.LAYOUT, attacker_player_id=A, defender_player_id=B,
        attacker_force_disposition_id="disruption", defender_force_disposition_id="disruption")
    game = PREFIX + secrets.token_hex(16)
    session = "session-" + game
    config = GameConfig(
        game_id=game, private_rng_seed=secrets.token_hex(32),
        ruleset_descriptor=RulesetDescriptor.warhammer_40000_eleventh_chapter_approved_2026_27(
            descriptor_version="world-eaters-v1008"),
        army_catalog=armies[0].catalog, model_geometries=armies[0].model_geometries,
        army_muster_requests=tuple(roster(a.request) for a in armies),
        player_ids=PLAYERS, turn_order=PLAYERS, allow_legacy_non_strict_rosters=True, mission_setup=mission,
        fixed_secondary_mission_ids=("assassination", "bring_it_down", "cleanse"))
    body = dict(schema_version="session-create-v6-numerical-identity", config=config.to_payload())
    created = core.request(core.ADMIN, "/sessions", body, expected=201)
    ow.metadata(created, session, core.ADMIN, "created")
    require(created["session_revision"] == 0, "unexpected creation revision")
    ow.command(session, core.ADMIN, 0, dict(submission_kind="start_session"), prefix=PREFIX)
    return session


def pose(point):
    x, y, facing = point
    return dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=facing))


def placed(row, unit, where):
    model = MODELS[unit]
    location = row["pose"]["position"]
    x, y, facing = where
    require(row["entity_kind"] == "model" and row["model_instance_id"] == model
            and row["unit_instance_id"] == row["rules_unit_instance_id"] == unit
            and row["owner_player_id"] == (B if unit == CHARGER else A) and row["state"] == "placed"
            and rect.numbers((location["x_inches"], location["y_inches"], location["z_inches"],
                              row["pose"]["facing_degrees"]), (x, y, 0, facing)), "wrong model, owner or pose")


def parameterized(payload):
    return dict(submission_kind="parameterized_payload", payload=payload)


def deployment(frame, unit):
    p, actor = frame.view["pending_proposal"], frame.viewer
    require(frame.view["stage"] == "setup" and p["game_id"] == frame.view["game_id"]
            and p["request_id"] == frame.request["request_id"] and p["proposal_kind"] == "deployment_placement"
            and p["unit_instance_id"] == unit and p["model_instance_ids"] == [MODELS[unit]]
            and p["player_id"] == actor == (B if unit == CHARGER else A), "unexpected deployment")
    fields = ("proposal_kind", "game_id", "ruleset_descriptor_hash", "setup_step", "player_id",
              "unit_instance_id", "placement_kind", "context")
    model = dict(army_id=rect.ARMIES[actor], player_id=actor, unit_instance_id=unit,
                 model_instance_id=MODELS[unit], pose=pose(START[unit]))
    return parameterized(dict({k: p[k] for k in fields}, proposal_request_id=p["request_id"], model_placements=[model]))


def normal(frame, unit, action):
    p = frame.view["pending_proposal"]
    require(p["actor_id"] == frame.viewer == (B if unit == CHARGER else A) and p["game_id"] == frame.view["game_id"]
            and p["request_id"] == frame.request["request_id"] and p["decision_type"] == MOVE
            and p["source_decision_request_id"] == action and p["unit_instance_id"] == unit
            and p["phase"] == "movement" and type(p["battle_round"]) is int and p["battle_round"] == 1
            and p["proposal_kind"] == p["movement_phase_action"] == p["context"]["source_selected_option_id"] == "normal_move"
            and p["context"]["movement_mode"] == "normal", "unexpected movement proposal")
    model = MODELS[unit]
    placed(frame.view["battlefield_view"]["authoritative"]["models_by_id"][model], unit, START[unit])
    path = dict(model_id=model, poses=[pose(START[unit]), pose(END[unit])])
    return parameterized(dict(proposal_request_id=p["request_id"], unit_instance_id=unit, movement_mode="normal",
                              proposal_kind="normal_move", movement_phase_action="normal_move",
                              witness=dict(model_paths=[path])))


def overwatch(frame):
    p = frame.view["pending_proposal"]
    ctx, rule = p["context"], p["catalog_record"]["definition"]
    require(frame.viewer == A and frame.view["active_player_id"] == B and frame.view["current_battle_phase"] == "movement"
            and p["request_id"] == frame.request["request_id"] and p["proposal_kind"] == ow.KIND
            and p["actor_id"] == A and p["decision_type"] == ow.REACTION and p["catalog_record"]["disabled"] is False
            and frame.request["payload"]["declinable"] is True and rule["handler_id"] == "core:fire-overwatch"
            and type(rule["command_point_cost"]) is int and rule["command_point_cost"] == 1
            and ctx["game_id"] == frame.view["game_id"] and ctx["player_id"] == A and ctx["active_player_id"] == B
            and ctx["phase"] == "movement" and ctx["trigger_kind"] == "end_phase"
            and ctx["trigger_payload"]["trigger_window"] == "end_opponent_movement_phase",
            "expected only A's optional Fire Overwatch")
    return parameterized(dict(submission_kind="decline_stratagem_window"))


def distances(values):
    require(set(values) == set(PAIR) and all(type(v) in (float, int) and math.isclose(v, GAPS[k], abs_tol=0.01)
                                             for k, v in values.items()), "unexpected Charge distances")


def roll_state(state):
    dice = state["original_result"]
    faces, spec = dice["values"], dice["spec"]
    require(dice["roll_id"].strip() and spec["actor_id"] == B and spec["roll_type"] == "charge_roll"
            and digest(spec["expression"]) == digest(dict(quantity=2, sides=6, modifier=0))
            and state["rerolls"] == [] and state["result_override"] is None
            and len(faces) == 2 and all(type(f) is int and 1 <= f <= 6 for f in faces)
            and digest(state["current_values"]) == digest(faces)
            and all(type(n) is int and n == sum(faces) for n in (state["current_total"], dice["total"])),
            "wrong original Charge dice")
    return sum(faces)


def trigger_for(frame):
    payload = frame.request["payload"]
    ctx = payload["stratagem_context"]
    trigger = ctx["trigger_payload"]
    state = trigger["dice_roll_state"]
    actions = payload["opportunity_window"]["legal_actions"]
    reroll, = (a for a in actions if a.get("source_id") == "core:command-reroll")
    require(frame.viewer == ctx["active_player_id"] == ctx["player_id"] == B
            and ctx["game_id"] == frame.view["game_id"] and ctx["phase"] == trigger["source_phase"] == "charge"
            and ctx["trigger_kind"] == "after_dice_roll" and trigger["roll_type"] == "charge_roll"
            and trigger["charge_action_id"].strip() and trigger["affected_unit_instance_id"] == CHARGER
            and trigger["roll_id"] == state["original_result"]["roll_id"]
            and reroll["controller_id"] == B and reroll["target_ids"] == [CHARGER]
            and digest(reroll["cost"]) == digest([dict(resource="cp", amount=1)]), "wrong Charge re-roll offer")
    if roll_state(state) < 4:
        raise SystemExit("UNTESTED - B rolled below four. Stop this game and use a fresh disposable game.")
    return trigger


def reach_targets(session):
    """Bounded play using only the acting player's pending request and revision."""
    route = co.Setup(session)
    deploying = moving = action = selection = trigger = None
    deployed, moved, skipped = set(), set(), set()
    for _ in range(100):
        actor, revision, view, req = route.current(session)
        frame, kind, key = route.frame, req["decision_type"], req["request_id"]
        turn, phase = view["active_player_id"], view["current_battle_phase"]
        require(view["game_id"] == route.game and (view["stage"] == "setup" or (
            view["stage"] == "battle" and type(view["battle_round"]) is int and view["battle_round"] == 1
            and turn in (None, A, B) and view["public_stratagem_use_records"] == [])), "wrong game, round or CP spend")
        answer = None
        if kind == TARGETS:
            require(actor == turn == B and phase == "charge" and trigger is not None, "premature target choice")
            return frame, selection, trigger
        require(trigger is None, "unexpected decision after keeping the Charge roll")
        if selection is not None:
            require(actor == turn == B and phase == "charge" and kind == "use_stratagem", "unexpected Charge reaction")
            trigger = trigger_for(frame)
            choice = target.DECLINE
        elif kind == "select_deployment_unit":
            require(view["stage"] == "setup" and deploying is None, "unexpected deployment order")
            remaining = [u for u in START if (actor == B) == (u == CHARGER) and u not in deployed]
            require(remaining, "extra deployment")
            deploying = remaining[0]
            choice = "deploy:" + deploying
        elif kind == "submit_deployment_placement":
            require(deploying in START, "missing deployment choice")
            answer = deployment(frame, deploying)
            deployed.add(deploying)
            deploying = None
        elif kind == "select_movement_unit":
            require(deployed == set(START) and moving is None and actor == turn and phase == "movement",
                    "unexpected moving player")
            remaining = [u for u in END if (actor == B) == (u == CHARGER) and u not in moved]
            require(remaining and (actor == A or A in skipped), "extra or early movement")
            moving = choice = remaining[0]
        elif kind == "select_movement_action":
            require(moving in START and action is None and phase == "movement" and actor == turn
                    and req["payload"]["unit_instance_id"] == moving, "unexpected movement action")
            choice, action = "normal_move", key
        elif kind == MOVE:
            require(action and actor == turn and phase == "movement", "expected a Normal Move")
            answer = normal(frame, moving, action)
            moved.add(moving)
            moving = action = None
        elif kind == ow.REACTION:
            require(moved == set(END) and B not in skipped, "unexpected reaction timing")
            answer = overwatch(frame)
        elif kind == "select_shooting_unit":
            require(actor == turn and phase == "shooting" and actor not in skipped and
                    moved == (set(PAIR) if actor == A else set(END)), "unexpected Shooting choice")
            choice = "complete_shooting_phase"
            skipped.add(actor)
        elif kind == CHOOSE:
            require(actor == turn == B and phase == "charge" and skipped == set(PLAYERS),
                    "wrong charging turn or unexpected A charge")
            choice, selection = CHARGER, key
            option = route.choose(req, (choice,))
            candidates = option["payload"]["eligibility_context"]["target_candidates"]
            require(len(candidates) == 2 and all(c["is_legal"] is True and c["violation_code"] is None
                                                for c in candidates), "expected two Charge candidates")
            distances({c["target_unit_instance_id"]: c["closest_distance_inches"] for c in candidates})
        elif kind == "resolve_sequencing_order":
            choice = req["options"][0]["option_id"]
        elif kind == "select_fight_activation":
            choice = rect.flow.OPTIONS[kind]
        else:
            require(kind in rect.CHOICES, "unrecognized setup or battle choice")
            choice = rect.CHOICES[kind]
        if answer is None:
            answer = target.finite(req, choice)
        # The single-vehicle helper forbids reactions. Only this route allows the
        # specifically checked parameterized decline while keeping its viewer guards.
        route.seen.add((actor, key))
        route.last[actor] = revision
        route.preferred, route.frame = actor, None
        ow.command(session, actor, revision, answer, key, prefix=PREFIX)
    raise SystemExit("P5 two Charge targets failed - preparation limit")


def snapshot(session, viewer, kind):
    frame = co.pending(co.read(session, viewer))
    view, req = frame.view, frame.request
    require(view["stage"] == "battle" and view["current_setup_step"] is None
            and type(view["battle_round"]) is int and view["battle_round"] == 1
            and view["current_battle_phase"] == "charge" and view["active_player_id"] == req["actor_id"] == B
            and req["decision_type"] == kind and req["is_parameterized"] is (kind == MOVE)
            and view["nested_interaction_requests"] == [] and view["public_stratagem_use_records"] == [],
            "wrong Charge phase, actor or decision")
    return capture_board(frame)


def capture_board(frame):
    """Check all three models at their pre-Charge positions and capture the viewer's public ledgers."""
    view, req, viewer = frame.view, frame.request, frame.viewer
    board = view["battlefield_view"]["authoritative"]
    rows, display = board["models_by_id"], view["model_display_by_id"]
    require(set(display) == set(rows) == set(MODELS.values()), "wrong battlefield inventory")
    health = {}
    for unit, model in MODELS.items():
        placed(rows[model], unit, END[unit])
        item = display[model]
        sheet, wounds = ("000002622", 5) if unit == HERO else ("000002642", 24)
        require(item["visible_status"] == "visible" and item["model_instance_id"] == model
                and item["unit_instance_id"] == unit and item["datasheet_id"] == sheet
                and all(type(item[k]) is int and item[k] == wounds for k in ("starting_wounds", "wounds_remaining")),
                "unexpected model display or damage")
        health[model] = item["wounds_remaining"]
    cp, vp = co.roll.ledger_map(view), view["public_victory_point_ledgers"]
    require(all(row["command_points"] == 2 for row in cp.values())
            and len(vp) == 2 and {row["player_id"] for row in vp} == set(PLAYERS)
            and all(type(row["victory_points"]) is int and row["victory_points"] >= 0 for row in vp),
            "unexpected CP or VP")
    frame.points = {p: (cp[p]["command_points"], next(v["victory_points"] for v in vp if v["player_id"] == p))
                    for p in PLAYERS}
    frame.row = dict(viewer=viewer, revision=frame.revision, cursor=frame.meta["event_cursor"],
                     request=req["request_id"], decision=digest(frame.issued), cp=digest(cp), vp=digest(vp),
                     models=digest(rows), health=digest(health), objectives=digest(board["objectives_by_id"]))
    return frame


def choice(issued, game):
    ctx = issued["payload"]
    roll, budget = ctx["charge_roll"], ctx["movement_budget"]
    source, state = roll["request"], roll["roll_state"]
    total = roll_state(state)
    gaps = ctx["reachable_target_distances_inches"]
    distances(gaps)
    require(issued["decision_type"] == TARGETS and issued["actor_id"] == B
            and ctx["source_rule_id"] == "gw-11e-core-charge:modified-charge-targets-faq"
            and ctx["game_id"] == source["game_id"] == game and ctx["phase"] == "charge"
            and all(type(v) is int and v == 1 for v in (source["battle_round"], ctx["battle_round"]))
            and ctx["unit_instance_id"] == source["unit_instance_id"] == CHARGER and source["player_id"] == B
            and ctx["action_id"].strip() and source["take_to_the_skies"] is False
            and co.fight.distinct([issued["request_id"], source["request_id"], *(source[k] for k in ORIGIN)])
            and digest(source["spec"]) == digest(state["original_result"]["spec"])
            and source["roll_modifiers"] == roll["modified_roll"]["modifiers"] == budget["distance_modifiers"] == []
            and roll["move_available"] is True and roll["status"] == "move_pending"
            and total >= 4 and all(type(v) is int and v == total for v in
                                   (roll["value"], roll["modified_roll"]["final_value"]))
            and type(budget["maximum_distance_inches"]) in (int, float) and budget["maximum_distance_inches"] == total
            and digest(roll["movement_budget"]) == digest(budget)
            and digest(roll["modified_roll"]) == digest(budget["modified_roll"])
            and digest(roll["reachable_target_distances_inches"]) == digest(gaps), "unexpected Charge source or budget")
    raw = roll["modified_roll"]["unmodified"]
    require(raw["roll_id"] == state["original_result"]["roll_id"] and raw["roll_type"] == "charge_roll"
            and digest(raw["component_values"]) == digest(state["current_values"]) and raw["value"] == total,
            "wrong original Charge roll")
    options = issued["options"]
    require(len(options) == 4 and co.fight.distinct([o["option_id"] for o in options]), "wrong issued target options")
    selected = None
    sets = {"charge-targets:0000": [PAIR[0]], "charge-targets:0001": [PAIR[1]], "charge-targets:0002": PAIR,
            DECLINE: None}
    require(set(sets) == {option["option_id"] for option in options}, "wrong issued IDs")
    for option in options:
        key = option["option_id"]
        enemies = sets[key]
        require(digest(option["payload"]) == digest(dict(context=ctx, target_ids=enemies)), "wrong option or context")
        if enemies is None:
            require(key == DECLINE and option["label"] == "Do not make a Charge move", "missing optional decline")
        else:
            require(re.fullmatch(r"charge-targets:[0-9]{4}", key) and option["label"] == ", ".join(enemies),
                    "wrong target label or option")
            if enemies == PAIR:
                selected = option
    return selected


def public_summary(context, points):
    # Public numbers only. Revisions, identities and complete ledgers stay viewer-scoped.
    return dict(dice=context["charge_roll"]["roll_state"]["current_values"], roll=context["charge_roll"]["value"],
                limit=context["movement_budget"]["maximum_distance_inches"],
                gaps=context["reachable_target_distances_inches"], points=points)


def describe(summary):
    a, b = summary["points"][A], summary["points"][B]
    return (f"B's Charge roll {summary['roll']} ({summary['dice'][0]} + {summary['dice'][1]}), "
            f"movement limit {summary['limit']:.2f} in. "
            f"A's Khârn the Betrayer {summary['gaps'][HERO]:.2f} in, "
            f"A's Khorne Lord of Skulls {summary['gaps'][LORD]:.2f} in. "
            f"A has {a[0]} CP and {a[1]} VP. B has {b[0]} CP and {b[1]} VP.")


def prepare():
    session = create()
    original, selection, trigger = reach_targets(session)
    baseline = {}
    for viewer in PLAYERS:
        frame = snapshot(session, viewer, TARGETS)
        req = frame.request
        pair = choice(frame.issued, frame.view["game_id"])
        ctx, ui = req["payload"], req["interaction"]
        roll = ctx["charge_roll"]
        require(ui["schema_version"] == "interaction-descriptor-v2-variants"
                and ui["submission_kind"] == "finite" and ui["interaction_kind"] == "finite_option_list"
                and ui["selected_entity_ids"] == [CHARGER] and ui["proposal_kind"] is None
                and ui["constraints"]["candidate_option_ids"] == [o["option_id"] for o in req["options"]],
                "wrong target descriptor")
        if viewer == B:
            # action_id and the nested request_id use different viewer mappings.
            require(frame.revision == original.revision and digest(req) == digest(original.request)
                    and roll["request"]["source_decision_request_id"] == selection
                    and ctx["action_id"] == trigger["charge_action_id"]
                    and digest(roll["roll_state"]) == digest(trigger["dice_roll_state"]), "stale target request")
        summary = public_summary(ctx, frame.points)
        frame.row.update(option=pair["option_id"], summary=digest(summary))
        baseline[viewer] = frame.row
    require(baseline[A]["summary"] == baseline[B]["summary"], "public offers disagree")
    print(describe(summary))
    return dict(session_id=session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)


def history(events, before, frame):
    require([e["event_type"] for e in events] == EVENTS and co.fight.distinct([e["event_id"] for e in events]),
            "expected one decision through the next Charge Move")
    recorded, selected, asked, notice = (e["payload"] for e in events)
    issued, result = recorded["request"], recorded["result"]
    game = frame.view["game_id"]
    pair = choice(issued, game)
    context = issued["payload"]
    roll = context["charge_roll"]
    require(recorded["record_id"].strip() and digest(issued) == before["decision"]
            and digest(public_summary(context, frame.points)) == before["summary"]
            and result["actor_id"] == B and result["decision_type"] == TARGETS
            and issued["request_id"] == result["request_id"] == before["request"]
            and result["selected_option_id"] == pair["option_id"] == before["option"]
            and digest(result["payload"]) == digest(pair["payload"]), "wrong issued or recorded target set")
    commitment = dict(request_id=before["request"], result_id=result["result_id"], unit_instance_id=CHARGER,
                      target_ids=PAIR)
    req, proposal = frame.request, frame.view["pending_proposal"]
    key = req["request_id"]
    origin = {k: roll["request"][k] for k in ORIGIN}
    require(digest(selected) == digest(commitment) and digest(asked) == frame.row["decision"]
            and co.fight.distinct([key, result["result_id"], before["request"], roll["request"]["request_id"],
                                   *origin.values()]), "wrong selection, source or next request")
    ui = req["interaction"]
    submit = dict(option_id=ow.SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    require(req["options"] == [submit] and digest(req["payload"]) == digest(dict(proposal_request=proposal))
            and ui["schema_version"] == "interaction-descriptor-v2-variants"
            and ui["submission_kind"] == "parameterized" and ui["proposal_kind"] == "charge_move"
            and ui["interaction_kind"] == "path_editor" and ui["selected_entity_ids"] == [CHARGER]
            and ui["constraints"]["candidate_option_ids"] == [ow.SUBMIT]
            and ui["required_inputs"] == ["model_paths", "final_poses"], "wrong Charge Move interaction")
    budget = context["movement_budget"]
    bounds = dict(movement_mode="charge", maximum_distance_inches=budget["maximum_distance_inches"],
                  reachable_target_unit_instance_ids=PAIR, charge_move_required_target_unit_instance_ids=[])
    expected = dict(**bounds, source_selected_option_id=CHARGER, target_selection=commitment, charge_roll=roll,
                    movement_budget=budget, reachable_target_distances_inches=context["reachable_target_distances_inches"])
    common = dict(**origin, game_id=game, battle_round=1, phase="charge", unit_instance_id=CHARGER,
                  request_id=key, movement_phase_action="charge_move", proposal_kind="charge_move")
    require(digest({k: proposal[k] for k in common}) == digest(common)
            and proposal["decision_type"] == MOVE and proposal["actor_id"] == B and proposal["placement_kinds"] == []
            and re.fullmatch(ow.SHA, proposal["spatial_context_hash"]) and digest(proposal["context"]) == digest(expected)
            and digest(notice) == digest(dict(**common, **bounds, active_player_id=B,
                                              phase_body_status="charge_move_proposal_required")),
            "unexpected commitment, reachability or movement source")


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(SESSION, session)
            and os.environ.get(ENV, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong receipt or session")
    for viewer in PLAYERS:
        row = baseline[viewer]
        require(set(row) == {"viewer", "revision", "cursor", "request", "decision", "option", "summary", *SHARED}
                and row["viewer"] == viewer and type(row["revision"]) is int and row["revision"] > 0
                and row["cursor"].strip() and len(row["cursor"]) <= 2048 and row["request"].strip()
                and re.fullmatch(r"charge-targets:[0-9]{4}", row["option"])
                and all(re.fullmatch(ow.SHA, row[k]) for k in ("decision", "summary", *SHARED)), "invalid viewer receipt")
    require(baseline[A]["summary"] == baseline[B]["summary"], "inconsistent public receipt")
    for viewer in PLAYERS:
        before = baseline[viewer]
        frame = snapshot(session, viewer, MOVE)
        require(frame.revision > before["revision"] and all(frame.row[k] == before[k] for k in SHARED),
                "no advance or changed models, CP, VP or objectives")
        history(ow.multi.viewer_events(session, viewer, before, frame.row, frame.view), before, frame)


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(PREFIX + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected a private receipt")
    for player in (PLAYERS if args.verify else (core.ADMIN, *PLAYERS)):
        token = os.environ.get(core.TOKENS[player], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "missing development credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            private = json.dumps(prepare(), allow_nan=False)
            require(len(private.encode()) <= 8192, "oversized receipt")
            stream.write(private)
        print("Select both targets once as B. Leave the Charge Move unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both views confirm one target pair, unchanged models and points, and an unanswered Charge Move.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 two Charge targets failed - {type(error).__name__}") from None
