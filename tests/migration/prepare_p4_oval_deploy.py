"""Prepare B's first Forgefiend deployment on dedicated Core 49.3.0 at 127.0.0.1:19159.

Only the client submits a placement. --verify reads both player histories
through A's first unit selection. Keep the receipt private. Never retry a command.
"""

import argparse
import http.client
import json
import os
import re
import runpy
import secrets
from pathlib import Path
from types import SimpleNamespace

helpers = Path(__file__).resolve().parent
complete = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p5_complete.py")))
move = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_charge_move.py")))
core, rect, digest = complete.core, complete.rect, complete.digest
A, B = PLAYERS = complete.PLAYERS
SESSION = r"session-p4ovaldep-[0-9a-f]{32}"
SELECT, PLACE = "select_deployment_unit", "submit_deployment_placement"
STEP, POLICY = "deploy_armies", "defender_first_alternating"
CONTEXT = dict(is_attached_rules_unit=False, source_rule_id="core_rules_deploy_armies")
FORGE = "forgefiend-1"
UNITS = {A: rect.UNITS[A], B: rect.ARMIES[B] + ":" + FORGE}
MODELS = {A: rect.MODELS[A], B: UNITS[B] + ":000002638:forgefiend:001"}
SHAPES = {A: ("rectangle", 7.5, 5), B: ("ellipse", 120 / 25.4, 92 / 25.4)}
POSE = dict(position=dict(x=40, y=57.4, z=0), facing=dict(degrees=180))
PLACEMENT = dict(army_id=rect.ARMIES[B], player_id=B, unit_instance_id=UNITS[B], model_instance_id=MODELS[B], pose=POSE)


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 oval deployment failed - {reason}")


def configure(payload):
    # rect.create verifies Core, supplies a fresh seed and sets up Purge layout 3.
    # Replace only the defender's roster, keeping the published vehicle geometry.
    from warhammer40k_core.engine.tournament import current_tournament_muster

    config = payload["config"]
    attacker, defender = config["army_muster_requests"]
    require(attacker["player_id"] == A and attacker["army_id"] == rect.ARMIES[A]
            and defender["player_id"] == B and defender["army_id"] == rect.ARMIES[B], "wrong vehicle rosters")
    source = current_tournament_muster("vehicle-zerkers", army_id=defender["army_id"], player_id=B).request
    selection, = (s for s in source.unit_selections if s.unit_selection_id == FORGE)
    points, = (p for p in source.unit_points if p.unit_selection_id == FORGE)
    require(selection.datasheet_id == "000002638", "wrong Forgefiend catalog")
    defender.update(unit_selections=[selection.to_payload()], unit_points=[points.to_payload()])
    config["game_id"] = "p4ovaldep-" + secrets.token_hex(16)


def models(view, placed):
    board, state = view["battlefield_view"], view["battlefield_state"]
    rows = board["authoritative"]["models_by_id"]
    owner = dict(army_id=rect.ARMIES[B], player_id=B)
    unit = dict(owner, unit_instance_id=UNITS[B], model_placements=[PLACEMENT])
    armies = [dict(owner, unit_placements=[unit])] if placed else []
    require(set(rows) == set(MODELS.values()) and board["battlefield_id"].strip()
            and board["battlefield_id"] == state["battlefield_id"] and state["removed_model_ids"] == []
            and move.matches_path(state["placed_armies"], armies), "wrong battlefield inventory")
    for player, model in MODELS.items():
        row = rows[model]
        require(row["entity_kind"] == "model" and row["model_instance_id"] == model
                and row["owner_player_id"] == player and "split_origin" not in row
                and row["rules_unit_instance_id"] == row["unit_instance_id"] == UNITS[player]
                and row["state_context"] == dict(reserve_kind=None, transport_unit_instance_id=None),
                "wrong physical model")
        geometry = row["geometry"]
        kind, length, width = SHAPES[player]
        shape = dict(kind=kind, center=dict(x_inches=0, y_inches=0), rotation_degrees=0,
                     length_inches=length, width_inches=width, vertices=[], radius_inches=None)
        require(move.matches_path(geometry["support_shape"], shape)
                and move.matches_path(geometry["measurement_shapes"], [shape]), "wrong support or measurement shape")
        if placed and player == B:
            pose = dict(position=dict(x_inches=40, y_inches=57.4, z_inches=0), facing_degrees=180)
            require(row["state"] == "placed" and move.matches_path(row["pose"], pose), "wrong Forgefiend pose")
        else:
            require(row["state"] == "undeployed" and row["pose"] is None, "unexpected placed model")
    # Only B's validated pose and state can change across the two commands.
    return digest({**rows, MODELS[B]: dict(rows[MODELS[B]], state="undeployed", pose=None)})


def check_board(view):
    board, state, mission = view["battlefield_view"], view["battlefield_state"], view["mission_setup"]
    bounds = board["bounds"]
    require(rect.numbers((bounds["min_x_inches"], bounds["min_y_inches"], bounds["min_z_inches"],
                          bounds["max_x_inches"], bounds["max_y_inches"]), (0, 0, 0, 44, 60))
            and all(rect.numbers((row["battlefield_width_inches"], row["battlefield_depth_inches"]), (44, 60))
                    for row in (state, mission)), "wrong battlefield dimensions")
    # This particular layout has one stepped polygon per player. The board
    # projection can reverse vertex order when normalizing a mission polygon.
    rows = board["authoritative"]["deployment_zones_by_id"]
    zones = mission["deployment_zones"]
    require(len(rows) == len(zones) == 2 and {z["player_id"] for z in zones} == set(PLAYERS)
            and set(rows) == {z["deployment_zone_id"] for z in zones}, "wrong deployment zones")
    for zone in zones:
        key = zone["deployment_zone_id"]
        row = rows[key]
        shape = zone["shape"]
        require(key.strip() and row["entity_kind"] == "deployment_zone" and row["deployment_zone_id"] == key
                and row["owner_player_id"] == zone["player_id"] and shape["cutouts"] == []
                and len(shape["polygons"]) == 1 and len(shape["polygons"][0]["vertices"]) == 6,
                "wrong deployment zone owner or shape")
        vertices = shape["polygons"][0]["vertices"]
        require(all(type(v["x"]) in (int, float) and 0 <= v["x"] <= 44
                    and type(v["y"]) in (int, float) and 0 <= v["y"] <= 60 for v in vertices), "wrong zone bounds")
        area = sum(p["x"] * q["y"] - q["x"] * p["y"] for p, q in zip(vertices, vertices[1:] + vertices[:1]))
        ordered = vertices if area > 0 else vertices[::-1]
        points = [dict(x_inches=p["x"], y_inches=p["y"]) for p in ordered]
        expected = dict(polygons=[points], polygon_cutouts=[], circle_cutouts=[])
        require(area != 0 and move.matches_path(row["shape"], expected), "mission and board zones disagree")
    return digest([board["battlefield_id"], rows, mission])


def offer(view, actor, kind):
    request, proposal = view["pending_decision"], view["pending_proposal"]
    option, ui = request["options"][0], request["interaction"]
    constraints = ui["constraints"]
    require(ui["schema_version"] == "interaction-descriptor-v2-variants" and option["label"].strip()
            and constraints["candidate_option_ids"] == [option["option_id"]], "wrong interaction")
    mission = view["mission_setup"]
    zones = [zone for zone in mission["deployment_zones"] if zone["player_id"] == actor]
    require(mission["attacker_player_id"] == A and mission["defender_player_id"] == B
            and mission["terrain_layout_id"] == rect.LAYOUT and len(zones) == 1
            and zones[0]["deployment_zone_id"].strip(), "wrong mission or deployment zone")
    if kind == PLACE:
        require(actor == B and digest(request["payload"]) == digest(dict(proposal_request=proposal))
                and proposal["request_id"] == request["request_id"] and proposal["decision_type"] == PLACE
                and proposal["actor_id"] == B and proposal["proposal_kind"] == "deployment_placement"
                and proposal["placement_kind"] == "deployment" and digest(proposal["context"]) == digest(CONTEXT)
                and digest(proposal["mission_setup"]) == digest(mission) and proposal["source_id"] == mission["source_id"]
                and digest(proposal["legal_deployment_zones"]) == digest(zones)
                and ui["interaction_kind"] == "multi_model_placement" and ui["submission_kind"] == "parameterized"
                and ui["selected_entity_ids"] == [UNITS[B]] and ui["required_inputs"] == ["model_poses"]
                and constraints["placement_kinds"] == ["deployment"]
                and all(type(constraints[k]) is int and constraints[k] == 1
                        for k in ("exact_model_count", "minimum_selections", "maximum_selections"))
                and option["option_id"] == complete.multi.PARAMETERIZED
                and option["payload"] == dict(submission_kind="parameterized"), "wrong placement proposal")
        source = proposal
    else:
        source, context = option["payload"], request["payload"]
        require(proposal is None and option["option_id"] == "deploy:" + UNITS[actor]
                and source["submission_kind"] == SELECT and source["is_attached_rules_unit"] is False
                and ui["interaction_kind"] == "entity_selection" and ui["submission_kind"] == "finite"
                and constraints["entity_kinds"] == ["unit"] and context["deployment_order_policy"] == POLICY
                and digest(context["deployment_zones"]) == digest(zones)
                and all(source[k] == context[k] for k in ("game_id", "player_id", "setup_step", "ruleset_descriptor_hash",
                                                         "terrain_layout_id", "mission_pack_id", "deployment_map_id",
                                                         "deployment_zone_ids")), "wrong unit choice")
    require(source["game_id"] == view["game_id"] and source["setup_step"] == STEP and source["player_id"] == actor
            and source["unit_instance_id"] == UNITS[actor] and source["component_unit_instance_ids"] == [UNITS[actor]]
            and source["model_instance_ids"] == [MODELS[actor]] and source["ruleset_descriptor_hash"].strip()
            and source["deployment_zone_ids"] == [zones[0]["deployment_zone_id"]]
            and all(source[k] == mission[k] for k in ("terrain_layout_id", "mission_pack_id", "deployment_map_id")),
            "wrong deployment membership or mission")
    return digest([check_board(view), source["ruleset_descriptor_hash"]])


def snapshot(session, viewer, actor, kind):
    revision, view = core.projection(session, viewer)
    meta = complete.metadata(session, viewer, revision, view)
    status, request = meta["lifecycle_status"], view["pending_decision"]
    require(meta["session_state"] == "active" and meta["terminal_reason"] is None
            and status["status_kind"] == "waiting_for_decision" and status["stage"] == view["stage"] == "setup"
            and view["current_setup_step"] == STEP and view["current_battle_phase"] is view["active_player_id"] is None
            and type(view["battle_round"]) is int and view["battle_round"] == 0 and view["nested_interaction_requests"] == []
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and status["actor_id"] == request["actor_id"] == actor and status["decision_type"] == request["decision_type"] == kind
            and status["pending_request_id"] == request["request_id"] and request["request_id"].strip()
            and request["is_parameterized"] is (kind == PLACE) and len(request["options"]) == 1,
            "wrong deployment decision or lifecycle")
    return dict(revision=revision, cursor=meta["event_cursor"], request=request["request_id"],
                decision=digest(move.roll.decision_fields(request)), rows=models(view, actor == A),
                mission=offer(view, actor, kind)), view


def check_events(session, viewer, before, after, view, kind):
    events = complete.multi.viewer_events(session, viewer, before, after, view)
    middle = ["deployment_unit_selected"] if kind == SELECT else ["deployment_unit_placed", "battlefield_models_placed"]
    require([e["event_type"] for e in events] == ["decision_recorded", *middle, "decision_requested"]
            and len({e["event_id"] for e in events}) == len(events) and all(e["event_id"].strip() for e in events)
            and before["request"] != after["request"] and before["rows"] == after["rows"]
            and before["mission"] == after["mission"] and digest(events[-1]["payload"]) == after["decision"],
            "wrong deployment history, models or next request")
    record, effect = events[0]["payload"], events[1]["payload"]
    issued, result = record["request"], record["result"]
    require(digest(issued) == before["decision"] and issued["actor_id"] == result["actor_id"] == B
            and issued["decision_type"] == result["decision_type"] == kind
            and issued["request_id"] == result["request_id"] == before["request"]
            and result["result_id"].strip() and result["selected_option_id"] == issued["options"][0]["option_id"]
            and effect["source_decision_record_id"] == record["record_id"] and record["record_id"].strip()
            and effect["game_id"] == view["game_id"] and effect["setup_step"] == STEP
            and effect["player_id"] == B and effect["unit_instance_id"] == UNITS[B]
            and effect["deployment_order_policy"] == POLICY, "wrong recorded deployment")
    if kind == SELECT:
        option, proposal = issued["options"][0], view["pending_proposal"]
        require(digest(result["payload"]) == digest(option["payload"])
                and effect["selected_option_id"] == option["option_id"] and effect["placement_request_id"] == after["request"]
                and effect["source_decision_request_id"] == proposal["source_decision_request_id"] == before["request"]
                and effect["source_decision_result_id"] == proposal["source_decision_result_id"] == result["result_id"],
                "wrong selection source")
        return
    proposal = issued["payload"]["proposal_request"]
    expected = {k: proposal[k] for k in ("game_id", "setup_step", "player_id", "unit_instance_id", "proposal_kind",
                                        "ruleset_descriptor_hash", "placement_kind", "context")}
    expected.update(proposal_request_id=before["request"], model_placements=[PLACEMENT])
    resolved, placed = effect["resolution"], events[2]["payload"]
    require(all(move.matches_path(payload, expected) and digest(payload["context"]) == digest(CONTEXT)
                for payload in (result["payload"], resolved["proposal"]))
            and resolved["is_valid"] is True and resolved["violations"] == []
            and resolved["coherency_result"]["status"] == "coherent", "wrong submitted or resolved placement")
    for payload in (effect, placed):
        require(payload["game_id"] == view["game_id"] and payload["setup_step"] == STEP
                and payload["battlefield_id"] == view["battlefield_view"]["battlefield_id"]
                and payload["placement_kind"] == "deployment" and type(payload["placed_model_count"]) is int
                and payload["placed_model_count"] == 1, "wrong placement count or board")
    batch = placed["transition_batch"]
    require(digest(batch) == digest(resolved["transition_batch"]) and batch["displacements"] == batch["removals"] == []
            and len(batch["placements"]) == 1, "wrong placement batch")
    entry = batch["placements"][0]
    require(entry["model_instance_id"] == MODELS[B] and entry["placement_kind"] == "deployment"
            and entry["source_step"] == STEP and entry["source_phase"] is None and entry["source_event_id"].strip()
            and entry["source_rule_id"] == CONTEXT["source_rule_id"] and move.matches_path(entry["pose"], POSE),
            "wrong placement transition")


def prepare():
    session = rect.create(equipment=configure)
    require(re.fullmatch(SESSION, session), "unexpected game")
    seen, requests, last = set(), set(), {p: -1 for p in PLAYERS}
    for _ in range(5):  # Two mission choices, at most two reserve completions, then B selects.
        actor, revision, view, request = rect.flow.current(session)
        kind, request_id = request["decision_type"], request["request_id"]
        require(view["stage"] == "setup" and view["game_id"] == session.removeprefix("session-")
                and request["actor_id"] == view["viewer_player_id"] == actor and type(revision) is int
                and revision > last[actor] and view["pending_proposal"] is None
                and (actor, kind) not in seen and (actor, request_id) not in requests, "stale or unexpected setup decision")
        if kind == SELECT:
            require(actor == B and all((p, "select_secondary_missions") in seen for p in PLAYERS), "wrong first deployment")
            before = {p: snapshot(session, p, B, SELECT)[0] for p in PLAYERS}
            require(before[B]["revision"] == revision and before[B]["decision"] == digest(move.roll.decision_fields(request)),
                    "selection changed")
            choice = "deploy:" + UNITS[B]
        else:
            require(kind in ("select_secondary_missions", "select_reserve_declaration"), "unexpected setup choice")
            choice = rect.CHOICES[kind]
        option = rect.flow.choose(request, (choice,))
        seen.add((actor, kind))
        requests.add((actor, request_id))
        last[actor] = revision
        core.command(session, actor, revision, dict(submission_kind="finite_option", option_id=option["option_id"]), request_id)
        if kind == SELECT:
            baseline = {}
            for viewer in PLAYERS:
                baseline[viewer], pending = snapshot(session, viewer, B, PLACE)
                check_events(session, viewer, before[viewer], baseline[viewer], pending, SELECT)
            return dict(session_id=session, baseline=baseline)
    raise SystemExit("P4 oval deployment failed - decision limit")


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "baseline"} and re.fullmatch(SESSION, session)
            and set(baseline) == set(PLAYERS) and all(set(row) == {"revision", "cursor", "request", "decision", "rows", "mission"}
            and type(row["revision"]) is int and row["revision"] > 0 and row["request"].strip() and row["cursor"].strip()
            and all(re.fullmatch(complete.SHA, row[k]) for k in ("decision", "rows", "mission"))
            for row in baseline.values()), "invalid receipt")
    for viewer in PLAYERS:
        after, view = snapshot(session, viewer, A, SELECT)
        check_events(session, viewer, baseline[viewer], after, view, PLACE)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(r"p4ovaldep-[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path,
            "expected private oval deployment receipt")
    for actor in (PLAYERS if args.verify else (core.ADMIN, *PLAYERS)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream)
        print("Prepared B's first Forgefiend deployment")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both players saw B's one Forgefiend placement and A's next unit choice")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 oval deployment failed - {type(error).__name__}") from None
