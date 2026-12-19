"""Prepare B's optional Path of the Outcast reaction on dedicated Core 49.3.0 at 127.0.0.1:19159.

--prepare creates a fresh game and leaves the finite offer unanswered.
--verify reads both players' histories after B accepts once in the client.
Both stop before submitting B’s path. Never retry a command or resume setup.
"""

import argparse
import http.client
import json
import os
import re
import runpy
import secrets
from dataclasses import replace
from pathlib import Path
from types import SimpleNamespace

helpers = Path(__file__).resolve().parent
multi = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p5_multi.py")))
core, flow, digest, A, B = multi.core, multi.rect.flow, multi.digest, multi.A, multi.B
ARMIES = {A: "rangers-a", B: "rangers-b"}
MOVER, NEXT, REACTOR = "rangers-a:rangers-1", "rangers-a:rangers-2", "rangers-b:rangers-1"
LAYOUT = "reconnaissance-vs-reconnaissance-layout-3"
SELECT, MOVE = "select_triggered_movement", "submit_movement_proposal"
SOURCE = "data-package:core-v2:court-of-slaughter-anvanth-bridge:2026-08:Datasheets_abilities:000000592:4"
CHOICES = {
    "select_secondary_missions": core.FIXED,
    "select_reserve_declaration": "complete_reserve_declarations",
    "select_redeploy_unit": "complete_redeploys",
    "select_prebattle_action": "complete_prebattle_actions",
    "select_movement_action_grant": "decline_movement_action_grant",
    "use_stratagem": "decline_stratagem_window",
}


def require(ok, message):
    if not ok:
        raise SystemExit(f"P4 Path of the Outcast failed — {message}")


def rangers(request):
    # Test-only small armies. Keep the priced selections, catalog and geometry from the pin.
    ids = {"rangers-1", "rangers-2"} if request.player_id == A else {"rangers-1"}
    units = tuple(u for u in request.unit_selections if u.unit_selection_id in ids)
    points = tuple(p for p in request.unit_points if p.unit_selection_id in ids)
    require(request.force_disposition_id == "reconnaissance" and len(units) == len(points) == len(ids)
            and all(u.datasheet_id == "000000592" and len(u.model_profile_selections) == 1
                    and u.model_profile_selections[0].model_count == 5 for u in units), "wrong Ranger roster")
    return replace(request, unit_selections=units, unit_points=points, attachment_declarations=(),
                   dedicated_transport_manifests=(), warlord_selection=None, roster_legality_required=False,
                   enhancement_assignments=(), enhancement_point_values=(),
                   detachment_selection=replace(request.detachment_selection, enhancement_ids=()))


def create():
    from warhammer40k_core.build_identity import verified_engine_build_identity
    from warhammer40k_core.core.ruleset_descriptor import RulesetDescriptor
    from warhammer40k_core.engine.game_state import GameConfig
    from warhammer40k_core.engine.mission_setup import MissionSetup
    from warhammer40k_core.engine.tournament import current_tournament_muster

    require(verified_engine_build_identity().build_id == core.BUILD, "wrong installed Core")
    first, second = (current_tournament_muster("anvanth-11th", army_id=ARMIES[p], player_id=p) for p in (A, B))
    game = "p4surge-" + secrets.token_hex(16)
    config = GameConfig(
        game_id=game, private_rng_seed=secrets.token_hex(32), player_ids=(A, B), turn_order=(A, B),
        ruleset_descriptor=RulesetDescriptor.warhammer_40000_eleventh_chapter_approved_2026_27(
            descriptor_version="anvanth-v1008"),
        army_catalog=first.catalog, model_geometries=first.model_geometries,
        army_muster_requests=(rangers(first.request), rangers(second.request)),
        allow_legacy_non_strict_rosters=True,
        fixed_secondary_mission_ids=("assassination", "bring_it_down", "cleanse"),
        mission_setup=MissionSetup.from_mission_pack(
            mission_pack=first.mission_pack, mission_pool_entry_id="mission-" + LAYOUT,
            terrain_layout_id=LAYOUT, attacker_player_id=A, defender_player_id=B,
            attacker_force_disposition_id="reconnaissance", defender_force_disposition_id="reconnaissance"),
    )
    created = core.request(core.ADMIN, "/sessions", {
        "schema_version": "session-create-v6-numerical-identity", "config": config.to_payload(),
    }, expected=201)
    session = "session-" + game
    core.check_metadata(created, session, core.ADMIN)
    require(created["game_id"] == game and created["session_state"] == "created"
            and type(created["session_revision"]) is int and created["session_revision"] == 0, "wrong new game")
    core.command(session, core.ADMIN, 0, {"submission_kind": "start_session"})
    return session


def points(unit, moved):
    # Two forward Infiltrators and one untouched squad for A's next activation.
    left = {MOVER: 14 if moved else 13, NEXT: 2, REACTOR: 28}[unit]
    return [(left + 2.5 * (i % 3), 56.25 + 2.5 * (i // 3), 180 if unit == REACTOR else 0) for i in range(5)]


def pose(x, y, facing):
    return {"position": {"x": x, "y": y, "z": 0}, "facing": {"degrees": facing}}


def deployment(actor, view, request, unit):
    p = view["pending_proposal"]
    ids = p["model_instance_ids"]
    require(request["is_parameterized"] is True and p == request["payload"]["proposal_request"]
            and p["request_id"] == request["request_id"] and p["game_id"] == view["game_id"]
            and p["proposal_kind"] == "deployment_placement" and p["player_id"] == actor
            and p["unit_instance_id"] == unit and len(ids) == len(set(ids)) == 5, "wrong deployment")
    payload = {k: p[k] for k in ("proposal_kind", "game_id", "ruleset_descriptor_hash", "setup_step",
                                 "player_id", "unit_instance_id", "placement_kind", "context")}
    payload.update(proposal_request_id=p["request_id"], model_placements=[
        dict(army_id=ARMIES[actor], player_id=actor, unit_instance_id=unit, model_instance_id=model, pose=pose(*xyz))
        for model, xyz in zip(ids, points(unit, False), strict=True)
    ])
    return {"submission_kind": "parameterized_payload", "payload": payload}


def board(view, moved):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(len(rows) == 15, "wrong model count")
    groups = {unit: {} for unit in (MOVER, NEXT, REACTOR)}
    for model, row in rows.items():
        unit = row["unit_instance_id"]
        require(row["model_instance_id"] == model and row["entity_kind"] == "model"
                and row["state"] == "placed" and unit in groups and row["rules_unit_instance_id"] == unit
                and row["owner_player_id"] == (B if unit == REACTOR else A), "wrong physical membership")
        pos = row["pose"]["position"]
        xyz = pos["x_inches"], pos["y_inches"], row["pose"]["facing_degrees"]
        require(all(type(value) in (float, int) for value in (*xyz, pos["z_inches"]))
                and pos["z_inches"] == 0 and xyz not in groups[unit], "invalid Ranger pose")
        groups[unit][xyz] = model
    for unit, by_pose in groups.items():
        require(set(by_pose) == set(points(unit, moved)), "Rangers in unexpected positions")
    return groups


def movement(view, request):
    p = view["pending_proposal"]
    require(request["is_parameterized"] is True and p == request["payload"]["proposal_request"]
            and p["request_id"] == request["request_id"] and p["game_id"] == view["game_id"]
            and p["unit_instance_id"] == MOVER and p["actor_id"] == A and p["decision_type"] == MOVE
            and p["phase"] == "movement" and p["battle_round"] == 1
            and p["proposal_kind"] == p["movement_phase_action"] == "normal_move"
            and p["context"]["movement_mode"] == "normal"
            and p["context"]["source_selected_option_id"] == "normal_move", "wrong Normal Move")
    models = board(view, False)[MOVER]
    paths = [dict(model_id=models[start], poses=[pose(*start), pose(*end)])
             for start, end in zip(points(MOVER, False), points(MOVER, True), strict=True)]
    payload = {k: p[k] for k in ("proposal_kind", "unit_instance_id", "movement_phase_action")}
    payload.update(proposal_request_id=p["request_id"], movement_mode=p["context"]["movement_mode"],
                   witness={"model_paths": paths})
    return {"submission_kind": "parameterized_payload", "payload": payload}


def start():
    session = create()
    remaining = {A: [MOVER, NEXT], B: [REACTOR]}
    seen, step = set(), "select_movement_unit"
    for _ in range(48):
        actor, revision, view, request = flow.current(session)
        kind, key = request["decision_type"], (actor, request["request_id"])
        require(key not in seen and type(revision) is int and revision >= 0
                and view["game_id"] == session.removeprefix("session-") and (view["stage"] == "setup"
                or (view["stage"] == "battle" and view["battle_round"] == 1 and view["active_player_id"] in (None, A)
                    and view["current_battle_phase"] in (None, "command", "movement"))), "stale or unexpected turn")
        seen.add(key)
        if kind == SELECT:
            require(step == SELECT and actor == B and not any(remaining.values()), "wrong reaction order")
            return session, revision, request["request_id"]
        if kind == "submit_deployment_placement":
            require(view["stage"] == "setup" and remaining[actor], "unexpected deployment")
            answer = deployment(actor, view, request, remaining[actor].pop(0))
        elif kind == MOVE:
            require(actor == A and step == MOVE, "unexpected movement proposal")
            answer, step = movement(view, request), SELECT
        else:
            if kind == "resolve_sequencing_order":
                choice = request["options"][0]["option_id"]
            elif kind == "select_deployment_unit":
                require(view["stage"] == "setup" and remaining[actor], "no remaining deployment")
                choice = "deploy:" + remaining[actor][0]
            elif kind == "select_movement_unit":
                require(step == kind and actor == A and not any(remaining.values()), "unexpected movement selection")
                choice, step = MOVER, "select_movement_action"
            elif kind == "select_movement_action":
                require(step == kind and actor == A and request["payload"]["unit_instance_id"] == MOVER,
                        "wrong moving unit")
                choice, step = "normal_move", MOVE
            else:
                require(kind in CHOICES, "unrecognized preparation decision")
                choice = CHOICES[kind]
            answer = {"submission_kind": "finite_option", "option_id": flow.choose(request, (choice,))["option_id"]}
        core.command(session, actor, revision, answer, request["request_id"])
    raise SystemExit("P4 Path of the Outcast failed — preparation decision limit")


def offer(request, game):
    p = request["payload"]
    descriptor, unit = p["descriptor"], p["eligible_units"][0]
    timing, trigger = descriptor["trigger_timing"], unit["replay_payload"]
    limit = descriptor["max_distance_inches"]
    require(p["game_id"] == game and p["battle_round"] == 1 and p["active_player_id"] == A
            and p["player_id"] == B and p["current_phase"] == timing["phase"] == "movement"
            and timing["source_step"] == "after_enemy_unit_ends_move" and timing["window_kind"] == "rule_trigger"
            and p["trigger_timing"] == timing and timing["source_event_id"] == trigger["trigger_event_id"]
            and trigger["triggering_unit_instance_id"] == MOVER and trigger["movement_phase_action"] == "normal_move"
            and p["source_rule_id"] == descriptor["source_rule_id"] == unit["source_id"] == SOURCE
            and p["triggered_movement_kind"] == descriptor["movement_kind"] == "triggered"
            and descriptor["movement_mode"] == "normal" and descriptor["optional"] is True
            and p["requires_movement_proposal"] is True and p["movement_phase_action"] == "surge_move"
            and len(p["eligible_units"]) == 1 and unit["unit_instance_id"] == REACTOR
            and unit["decision_effect_payload"] is None and unit["distance_reroll_permission"] is None
            and type(limit) in (int, float) and limit in range(1, 7)
            and trigger["distance_spec"]["dice_expression"] == {"quantity": 1, "sides": 6, "modifier": 0},
            "wrong reaction source, timing, unit or D6 allowance")
    options = request["options"]
    chosen, = (o for o in options if o["payload"].get("unit_instance_id") == REACTOR)
    declined, = (o for o in options if o["payload"].get("declined") is True)
    require(len(options) == 2 and chosen["option_id"] != declined["option_id"]
            and declined["option_id"] == "decline_triggered_movement"
            and chosen["option_id"] == "triggered:" + REACTOR and chosen["payload"]["take_to_the_skies"] is False
            and chosen["payload"]["flying_model_instance_ids"] == [] and chosen["payload"]["flight_penalty_inches"] == 0
            and chosen["payload"]["eligible_unit"] == unit and chosen["payload"]["requires_movement_proposal"] is True
            and all(o["payload"]["descriptor"] == descriptor for o in options), "wrong optional reaction")
    return chosen


def decision(request):
    return {k: request[k] for k in ("actor_id", "decision_type", "request_id", "options", "payload")}


def snapshot(session, viewer, kind):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    request = view["pending_decision"]
    require(meta["session_state"] == "active" and meta["game_id"] == view["game_id"] == session.removeprefix("session-")
            and type(revision) is int and revision >= 0 and type(meta["session_revision"]) is int
            and meta["session_revision"] == revision and meta["event_cursor"].strip()
            and re.fullmatch(r"[a-f0-9]{64}", view["projection_state_hash"])
            and meta["projection_state_hash"] == view["projection_state_hash"]
            and view["stage"] == "battle" and view["current_setup_step"] is None and view["battle_round"] == 1
            and view["active_player_id"] == A and view["current_battle_phase"] == "movement"
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["actor_id"] == B and request["request_id"].strip() and request["decision_type"] == kind
            and request["is_parameterized"] is (kind == MOVE) and (view["pending_proposal"] is None) == (kind == SELECT),
            "wrong reaction snapshot")
    board(view, True)
    row = dict(viewer=viewer, revision=revision, cursor=meta["event_cursor"], request=request["request_id"],
               decision=digest(decision(request)), rows=digest(view["battlefield_view"]["authoritative"]["models_by_id"]),
               ledgers=digest(view["public_command_point_ledgers"]))
    return row, view, request


def prepare():
    session, revision, request_id = start()
    baseline = {}
    for viewer in (A, B):
        row, view, request = snapshot(session, viewer, SELECT)
        require(request["interaction"]["interaction_kind"] == "opportunity_window", "wrong interaction")
        option = offer(request, view["game_id"])
        row.update(option=option["option_id"], limit=request["payload"]["descriptor"]["max_distance_inches"])
        if viewer == B:
            require(row["revision"] == revision and row["request"] == request_id, "stale B offer")
        baseline[viewer] = row
    require(baseline[A]["limit"] == baseline[B]["limit"], "inconsistent allowance")
    return dict(session_id=session, baseline=baseline)


def check_events(events, before, view, request):
    require([e["event_type"] for e in events] == [
        "decision_recorded", "decision_requested", "triggered_movement_unit_selected",
    ] and len({e["event_id"] for e in events}) == len(events), "unexpected reaction history")
    record, issued, selected = (e["payload"] for e in events)
    old, result = record["request"], record["result"]
    chosen = offer(old, view["game_id"])
    require(digest(old) == before["decision"] and old["actor_id"] == result["actor_id"] == B
            and old["decision_type"] == result["decision_type"] == SELECT
            and old["request_id"] == result["request_id"] == before["request"] != request["request_id"]
            and chosen["option_id"] == before["option"] == result["selected_option_id"]
            and digest(chosen["payload"]) == digest(result["payload"]) and result["result_id"].strip(),
            "wrong recorded answer")
    p = view["pending_proposal"]
    context, prior = p["context"], old["payload"]
    require(digest(issued) == digest(decision(request)) and p == request["payload"]["proposal_request"]
            and p["actor_id"] == B and p["decision_type"] == MOVE and p["request_id"] == request["request_id"]
            and p["game_id"] == view["game_id"] and p["battle_round"] == 1 and p["phase"] == "movement"
            and p["proposal_kind"] == p["movement_phase_action"] == "surge_move"
            and p["unit_instance_id"] == selected["unit_instance_id"] == REACTOR
            and p["source_decision_request_id"] == context["selection_request_id"]
            == selected["request_id"] == before["request"]
            and p["source_decision_result_id"] == context["selection_result_id"]
            == selected["result_id"] == result["result_id"]
            and context["selection_option_id"] == before["option"] and context["context_kind"] == "triggered_movement"
            and context["descriptor"] == prior["descriptor"] and context["descriptor"]["max_distance_inches"] == before["limit"]
            and context["selected_unit"] == selected["eligible_unit"] == prior["eligible_units"][0]
            and context["take_to_the_skies"] is False and "movement_mode" not in context
            and selected["source_rule_id"] == SOURCE
            and selected["proposal_request_id"] == request["request_id"]
            and selected["game_id"] == view["game_id"] and selected["battle_round"] == 1
            and selected["trigger_timing"] == prior["trigger_timing"] and selected["phase"] == "movement" and selected["active_player_id"] == A
            and selected["phase_body_status"] == "triggered_movement_proposal_pending"
            and request["interaction"]["interaction_kind"] == "path_editor"
            and [o["option_id"] for o in request["options"]] == ["submit_parameterized_payload"],
            "wrong pending path or selection link")


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p4surge-[0-9a-f]{32}", session) and set(baseline) == {A, B}, "invalid session")
    for viewer in (B, A):
        before = baseline[viewer]
        require(before["viewer"] == viewer and type(before["revision"]) is int and before["revision"] >= 0 and before["cursor"].strip()
                and before["request"].strip() and before["option"].strip(), "invalid receipt")
        row, view, request = snapshot(session, viewer, MOVE)
        require(row["rows"] == before["rows"] and row["ledgers"] == before["ledgers"],
                "movement or CP change during selection")
        events = multi.viewer_events(session, viewer, before, row, view)
        check_events(events, before, view, request)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    prefix = "p4surge-"
    require(path.is_absolute() and re.fullmatch(prefix + r"[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected a private receipt under .local")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — B accepted one reaction. Both players see an unanswered path and 15 unchanged Rangers.")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    private = json.dumps(saved, allow_nan=False)
    require(len(private.encode()) <= 8192, "oversized receipt")
    with path.open("x", encoding="utf-8") as stream:
        stream.write(private)
    print("Prepared B's Path of the Outcast offer. Accept once and leave the path unanswered.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Path of the Outcast failed — {type(error).__name__}") from None
