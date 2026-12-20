"""Prepare A's Ranger grant on disposable Core 49.3.0 at 127.0.0.1:19159.

--prepare stops before the Battle Focus decision. The client picks Flitting
Shadows once. --verify only reads the two player views and their event deltas.
Leave the Normal Move unanswered. Never retry a command or share the receipt.
"""

import argparse
import http.client
import json
import os
import re
import runpy
import secrets
import time
from dataclasses import replace
from pathlib import Path
from types import SimpleNamespace

ranger = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_surge.py"))))
core, rect, digest = ranger.core, ranger.multi.rect, ranger.digest
A, B = PLAYERS = ranger.A, ranger.B
SESSION = r"session-p4focus-[0-9a-f]{32}"
SHA = r"[0-9a-f]{64}"
SELECT, MOVE = "select_movement_action_grant", ranger.MOVE
ARMIES = {A: ranger.ARMIES[A], B: rect.ARMIES[B]}
UNITS = {A: ranger.MOVER, B: ARMIES[B] + ":forgefiend-1"}
FORGE = UNITS[B] + ":000002638:forgefiend:001"
SOURCE = "phase17f:phase17e:aeldari:army-rule"
DECLINE = "decline_movement_action_grant"
GRANT = "warhammer_40000_11th:aeldari:army_rule:flitting_shadows"
SWIFT = "warhammer_40000_11th:aeldari:army_rule:swift_as_the_wind"
LAYOUT = "purge-the-foe-vs-reconnaissance-layout-3"
POINTS = {A: [(7, 58, 0), (9, 58, 0), (11, 58, 0), (7, 56, 0), (9, 56, 0)],
          B: [(40, 58, 180)]}


def require(ok, reason="unexpected fixture or setup decision"):
    if not ok:
        raise SystemExit(f"P4 Battle Focus failed - {reason}")


def configuration(*, prefix="p4focus-"):
    from warhammer40k_core.build_identity import verified_engine_build_identity
    from warhammer40k_core.core.army_catalog import ArmyCatalog
    from warhammer40k_core.core.ruleset import RulesetId
    from warhammer40k_core.core.ruleset_descriptor import RulesetDescriptor
    from warhammer40k_core.engine.game_state import GameConfig
    from warhammer40k_core.engine.mission_setup import MissionSetup
    from warhammer40k_core.engine.tournament import current_tournament_muster

    require(verified_engine_build_identity().build_id == core.BUILD and prefix in ("p4focus-", "p5rifle-", "p4fury-", "p4surgepath-", "p4swift-"))
    first = current_tournament_muster("anvanth-11th", army_id=ARMIES[A], player_id=A)
    second = current_tournament_muster("vehicle-zerkers", army_id=ARMIES[B], player_id=B)
    # Distinct development identity for a union of the two complete published
    # catalogs. Preserve all source records, prices, profiles and geometries.
    a, b = first.catalog, second.catalog
    name = "flitting-vehicles-v1008"
    fields = ("datasheets", "wargear", "factions", "army_rules", "detachments",
              "enhancements", "stratagems", "model_keyword_assignments")
    catalog = ArmyCatalog(
        catalog_id=name, source_package_id="data-package:development:" + name,
        ruleset_id=RulesetId.warhammer_40000_eleventh(version=name),
        source_ids=tuple(sorted({*a.source_ids, *b.source_ids, a.source_package_id, b.source_package_id})),
        **{key: getattr(a, key) + getattr(b, key) for key in fields},
    )

    def roster(original, selection, sheet):
        unit, = (u for u in original.unit_selections if u.unit_selection_id == selection)
        price, = (p for p in original.unit_points if p.unit_selection_id == selection)
        require(unit.datasheet_id == sheet)
        return replace(original, catalog_id=catalog.catalog_id, source_package_id=catalog.source_package_id,
                       ruleset_id=catalog.ruleset_id, unit_selections=(unit,), unit_points=(price,),
                       attachment_declarations=(), dedicated_transport_manifests=(), warlord_selection=None,
                       roster_legality_required=False, enhancement_assignments=(), enhancement_point_values=(),
                       detachment_selection=replace(original.detachment_selection, enhancement_ids=()))

    attacker = roster(first.request, "rangers-1", "000000592")
    defender = roster(second.request, "forgefiend-1", "000002638")
    require("brazen-engines" in defender.detachment_selection.detachment_ids)
    mission = MissionSetup.from_mission_pack(
        mission_pack=first.mission_pack, mission_pool_entry_id="mission-" + LAYOUT, terrain_layout_id=LAYOUT,
        attacker_player_id=A, defender_player_id=B, attacker_force_disposition_id=attacker.force_disposition_id,
        defender_force_disposition_id=defender.force_disposition_id)
    return GameConfig(
        game_id=prefix + secrets.token_hex(16), private_rng_seed=secrets.token_hex(32),
        player_ids=(A, B), turn_order=(A, B), army_catalog=catalog,
        model_geometries=first.model_geometries + second.model_geometries,
        ruleset_descriptor=RulesetDescriptor.warhammer_40000_eleventh_chapter_approved_2026_27(
            descriptor_version=name),
        army_muster_requests=(attacker, defender), allow_legacy_non_strict_rosters=True,
        fixed_secondary_mission_ids=("assassination", "bring_it_down", "cleanse"), mission_setup=mission)


def create(config):
    session = "session-" + config.game_id
    body = dict(schema_version="session-create-v6-numerical-identity", config=config.to_payload())
    result = core.request(core.ADMIN, "/sessions", body, expected=201)
    core.check_metadata(result, session, core.ADMIN)
    require(result["game_id"] == config.game_id and result["session_state"] == "created"
            and type(result["session_revision"]) is int and result["session_revision"] == 0)
    core.command(session, core.ADMIN, 0, dict(submission_kind="start_session"))
    return session


def finite(request, *ids):
    option = rect.flow.choose(request, ids)
    return dict(submission_kind="finite_option", option_id=option["option_id"])


def parameterized(payload):
    return dict(submission_kind="parameterized_payload", payload=payload)


def proposal(actor, view, request, kind):
    p = view["pending_proposal"]
    require(request["is_parameterized"] is True and p == request["payload"]["proposal_request"]
            and p["actor_id"] == actor == request["actor_id"] and p["request_id"] == request["request_id"]
            and p["game_id"] == view["game_id"] and p["decision_type"] == request["decision_type"]
            and p["proposal_kind"] == kind and p["unit_instance_id"] == UNITS[actor])
    return p


def placement(actor, view, request, *, points=POINTS):
    p = proposal(actor, view, request, "deployment_placement")
    ids = p["model_instance_ids"]
    require(p["player_id"] == actor and p["terrain_layout_id"] == LAYOUT
            and len(set(ids)) == len(ids) == len(points[actor]) and (actor != B or ids == [FORGE]))
    body = {key: p[key] for key in ("proposal_kind", "game_id", "ruleset_descriptor_hash", "setup_step",
                                    "player_id", "unit_instance_id", "placement_kind", "context")}
    body.update(proposal_request_id=p["request_id"], model_placements=[
        dict(army_id=ARMIES[actor], player_id=actor, unit_instance_id=p["unit_instance_id"],
             model_instance_id=model, pose=ranger.pose(*xyz))
        for model, xyz in zip(ids, points[actor], strict=True)])
    return parameterized(body)


def start(*, prefix="p4focus-", points=POINTS):
    session = create(configuration(prefix=prefix))
    seen, last, placed = set(), {}, set()
    stage = "setup"
    deadline = time.monotonic() + 360
    for _ in range(48):
        actor, revision, view, request = rect.flow.current(session)
        kind = request["decision_type"]
        key = actor, request["request_id"]
        require(view["game_id"] == session.removeprefix("session-") and actor == view["viewer_player_id"]
                and key not in seen and type(revision) is int and revision > last.get(actor, -1)
                and (view["stage"] == "setup" or (view["stage"] == "battle" and view["battle_round"] == 1
                     and view["active_player_id"] in (A, None)
                     and view["current_battle_phase"] in (None, "command", "movement"))))
        seen.add(key)
        last[actor] = revision
        if kind == SELECT:
            require(stage == "grant" and actor == A, "unexpected grant actor or order")
            return session, revision, request["request_id"]
        if kind == "submit_deployment_placement":
            require(stage == "setup" and actor not in placed and view["stage"] == "setup")
            answer = placement(actor, view, request, points=points)
            placed.add(actor)
        elif kind == "select_deployment_unit":
            require(stage == "setup" and actor not in placed)
            answer = finite(request, "deploy:" + UNITS[actor])
        elif kind == "resolve_sequencing_order":
            answer = finite(request, request["options"][0]["option_id"])
        elif kind == "select_movement_unit":
            require(stage == "setup" and placed == {A, B} and actor == A)
            answer, stage = finite(request, UNITS[A]), "movement"
        elif kind == "select_movement_action":
            require(stage == "movement" and actor == A and request["payload"]["unit_instance_id"] == UNITS[A])
            answer, stage = finite(request, "normal_move"), "grant"
        else:
            require(stage == "setup" and kind in ("select_secondary_missions", "select_reserve_declaration",
                    "select_redeploy_unit", "select_prebattle_action", "select_faction_rule_battle_round_option",
                    "use_stratagem"), "unexpected setup choice")
            answer = finite(request, rect.CHOICES[kind])
        require(time.monotonic() < deadline, "setup deadline")
        core.command(session, actor, revision, answer, request["request_id"])
    raise SystemExit("P4 Battle Focus failed - preparation step limit")


def board(view, *, points=POINTS):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    seen = {A: set(), B: set()}
    for model, row in rows.items():
        owner = row["owner_player_id"]
        require(model.strip() and model == row["model_instance_id"] and row["entity_kind"] == "model"
                and row["state"] == "placed" and owner in PLAYERS and (owner == B) == (model == FORGE)
                and row["unit_instance_id"] == row["rules_unit_instance_id"] == UNITS[owner],
                "wrong physical membership")
        point = row["pose"]["position"]
        pose = point["x_inches"], point["y_inches"], row["pose"]["facing_degrees"]
        require(all(type(n) in (int, float) for n in (*pose, point["z_inches"]))
                and point["z_inches"] == 0 and pose not in seen[owner], "invalid or duplicate pose")
        seen[owner].add(pose)
    require(all(seen[side] == set(points[side]) for side in PLAYERS), "model missing or moved")
    return digest(rows)


def snapshot(session, viewer, kind, *, points=POINTS):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    request = view["pending_decision"]
    require(meta["session_state"] == "active" and meta["game_id"] == view["game_id"] == session.removeprefix("session-")
            and type(revision) is int and revision > 0 and type(meta["session_revision"]) is int
            and meta["session_revision"] == revision and meta["event_cursor"].strip()
            and re.fullmatch(SHA, view["projection_state_hash"]) and meta["projection_state_hash"] == view["projection_state_hash"]
            and view["viewer_player_id"] == viewer and view["stage"] == "battle" and view["current_setup_step"] is None
            and type(view["battle_round"]) is int and view["battle_round"] == 1 and view["active_player_id"] == A
            and view["current_battle_phase"] == "movement" and view["nested_interaction_requests"] == []
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["actor_id"] == A and request["request_id"].strip() and request["decision_type"] == kind
            and request["is_parameterized"] is (kind == MOVE) and (view["pending_proposal"] is None) == (kind == SELECT),
            "wrong snapshot, viewer or movement decision")
    row = dict(viewer=viewer, revision=revision, cursor=meta["event_cursor"], request=request["request_id"],
               decision=digest(ranger.decision(request)), rows=board(view, points=points),
               ledgers=digest(view["public_command_point_ledgers"]))
    return row, view, request


def check_grant(grant, action):
    hook = grant["hook_id"]
    label, bonus, expiry, effect = {
        GRANT: ("Flitting Shadows", 0, "end_turn", dict(fire_overwatch_forbidden=True)),
        SWIFT: ("Swift as the Wind", 2, "end_phase", dict(movement_bonus_inches=2)),
    }[hook]
    common = dict(maneuver=hook.split(":")[-1], unit_instance_id=UNITS[A],
                  movement_action_request_id=action["source_decision_request_id"],
                  movement_action_result_id=action["source_decision_result_id"])
    agile = dict(common, effect_kind="aeldari_agile_manoeuvre")
    spend = dict(common, effect_kind="aeldari_battle_focus_token_spent", battle_focus_token_cost=1, turn_player_id=A)
    require(grant["label"] == "Battle Focus: " + label and grant["source_id"] == SOURCE
            and grant["automatic"] is False and grant["granted_ranged_weapon_keywords"] == []
            and type(grant["movement_bonus_inches"]) is int and grant["movement_bonus_inches"] == bonus
            and grant["movement_bonus_dice_expression"] is None and grant["fixed_advance_inches"] is None
            and grant["ignores_vertical_distance"] is False and grant["rule_frequency_usage"] is None
            and grant["unit_effect_expiration"] == expiry
            and digest(grant["unit_effect_payload"]) == digest(dict(agile, **effect))
            and digest(grant["replay_payload"]) == digest(dict(agile, movement_phase_action="normal_move"))
            and digest(grant["decision_effect_payload"]) == digest(spend), "wrong grant, price or effect")


def offer(request, game, *, hook=GRANT):
    require(hook in (GRANT, SWIFT), "unknown Battle Focus grant")
    p = request["payload"]
    require(request["decision_type"] == SELECT and request["actor_id"] == A and request["request_id"].strip()
            and p["unit_instance_id"] == UNITS[A] and p["movement_phase_action"] == "normal_move"
            and p["movement_mode"] == "normal" and p["game_id"] == game and type(p["battle_round"]) is int
            and p["battle_round"] == 1 and p["phase"] == "movement" and p["active_player_id"] == A
            and p["timing_participant_id"].strip() and p["source_decision_request_id"].strip()
            and p["source_decision_request_id"] != request["request_id"] and p["source_decision_result_id"].strip(),
            "wrong grant timing or action")
    grants = {g["hook_id"]: g for g in p["available_grants"]}
    options = {o["option_id"]: o for o in request["options"]}
    require(len(grants) == len(p["available_grants"]) == 2 and set(grants) == {GRANT, SWIFT}
            and len(options) == len(request["options"]) == 3 and set(options) == {DECLINE, *grants},
            "unexpected grant inventory")
    for g in grants.values():
        check_grant(g, p)
    for key, option in options.items():
        selected = [] if key == DECLINE else [grants[key]]
        payload = {k: p[k] for k in ("unit_instance_id", "movement_phase_action", "movement_mode",
                                      "source_decision_request_id", "source_decision_result_id")}
        payload.update(submission_kind=SELECT, selected_movement_action_grants=selected)
        label = "Decline Movement Action Grant" if key == DECLINE else grants[key]["label"]
        require(option["label"] == label and digest(option["payload"]) == digest(payload), "wrong offered submission")
    return options[hook]


def prepare():
    session, revision, request_id = start()
    baseline = {}
    for viewer in PLAYERS:
        row, view, request = snapshot(session, viewer, SELECT)
        ui = request["interaction"]
        limits = ui["constraints"]
        require(ui["interaction_kind"] == "opportunity_window" and ui["submission_kind"] == "finite"
                and ui["proposal_kind"] is None and ui["selected_entity_ids"] == [UNITS[A]]
                and ui["required_inputs"] == ["selected_option"]
                and limits["candidate_option_ids"] == [o["option_id"] for o in request["options"]]
                and digest([limits["minimum_selections"], limits["maximum_selections"]]) == digest([1, 1]),
                "wrong grant controls")
        row["option"] = offer(request, view["game_id"])["option_id"]
        if viewer == A:
            require(row["revision"] == revision and row["request"] == request_id, "stale grant")
        baseline[viewer] = row
    return dict(session_id=session, baseline=baseline)


def check_grant_history(events, before, game, *, hook):
    """Check the granted action and the issued path from this viewer’s events."""
    require([e["event_type"] for e in events] == [
        "decision_recorded", "movement_action_grant_decision_resolved", "decision_requested",
        "movement_proposal_requested",
    ] and len({e["event_id"] for e in events}) == 4 and all(e["event_id"].strip() for e in events),
            "unexpected movement grant history")
    record, resolved, issued, path = (e["payload"] for e in events)
    old, result = record["request"], record["result"]
    chosen = offer(old, game, hook=hook)
    require(digest(old) == before["decision"] and result["actor_id"] == A and result["decision_type"] == SELECT
            and old["request_id"] == result["request_id"] == resolved["request_id"] == before["request"] != issued["request_id"]
            and chosen["option_id"] == before["option"] == result["selected_option_id"] == resolved["selected_option_id"]
            and digest(chosen["payload"]) == digest(result["payload"])
            and result["result_id"].strip() and resolved["result_id"] == result["result_id"]
            and resolved["timing_participant_id"] == old["payload"]["timing_participant_id"], "wrong recorded grant")
    selected = chosen["payload"]["selected_movement_action_grants"]
    p = issued["payload"]["proposal_request"]
    ctx = p["context"]
    for carrier in (resolved, path, p):
        require(all(carrier[k] == old["payload"][k] for k in (
            "game_id", "source_decision_request_id", "source_decision_result_id", "movement_phase_action",
            "unit_instance_id", "phase")) and type(carrier["battle_round"]) is int and carrier["battle_round"] == 1,
            "lost the original movement action")
    require(resolved["active_player_id"] == path["active_player_id"] == A
            and digest(resolved["selected_grants"]) == digest(ctx["selected_movement_action_grants"]) == digest(selected)
            and ctx["selected_movement_action_grant_hook_ids"] == [hook]
            and ctx["source_selected_option_id"] == "normal_move" and ctx["movement_mode"] == "normal",
            "wrong selected grant or mode")
    effects = resolved["persisting_effects"]
    require(len(effects) == len({e["effect_id"] for e in effects}) == 2 and all(e["effect_id"].strip() for e in effects),
            "missing or duplicate grant effects")
    for effect, expected, expiration, owner in (
        (effects[0], selected[0]["decision_effect_payload"], "end_battle_round", None),
        (effects[1], selected[0]["unit_effect_payload"], selected[0]["unit_effect_expiration"], A),
    ):
        require(effect["source_rule_id"] == SOURCE and effect["owner_player_id"] == A
                and effect["target_unit_instance_ids"] == [UNITS[A]] and effect["started_phase"] == "movement"
                and type(effect["started_battle_round"]) is int and effect["started_battle_round"] == 1
                and digest(effect["expiration"]) == digest(dict(expiration_kind=expiration, battle_round=1,
                                                                phase="movement" if expiration == "end_phase" else None,
                                                                player_id=owner))
                and digest(effect["effect_payload"]) == digest(expected), "wrong token spend or movement grant")
    require(p["request_id"] == issued["request_id"] == path["request_id"] and issued["request_id"].strip()
            and p["actor_id"] == issued["actor_id"] == A and p["decision_type"] == issued["decision_type"] == MOVE
            and p["proposal_kind"] == path["proposal_kind"] == "normal_move" and p["placement_kinds"] == []
            and path["phase_body_status"] == "movement_proposal_required"
            and [o["option_id"] for o in issued["options"]] == ["submit_parameterized_payload"],
            "wrong successor path")
    return issued


def check_events(events, before, view, request):
    issued = check_grant_history(events, before, view["game_id"], hook=GRANT)
    require(digest(issued) == digest(ranger.decision(request))
            and digest(view["pending_proposal"]) == digest(request["payload"]["proposal_request"])
            and request["interaction"]["interaction_kind"] == "path_editor", "wrong successor path")


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "baseline"} and re.fullmatch(SESSION, session)
            and set(baseline) == set(PLAYERS), "invalid session")
    for viewer in PLAYERS:
        old = baseline[viewer]
        require(set(old) == {"viewer", "revision", "request", "cursor", "decision", "option", "rows", "ledgers"}
                and old["viewer"] == viewer and old["option"] == GRANT and old["request"].strip() and old["cursor"].strip()
                and type(old["revision"]) is int and old["revision"] > 0
                and all(re.fullmatch(SHA, old[k]) for k in ("decision", "rows", "ledgers")), "invalid receipt")
    for viewer in PLAYERS:
        old = baseline[viewer]
        row, view, request = snapshot(session, viewer, MOVE)
        require(row["revision"] > old["revision"] and row["request"] != old["request"]
                and row["rows"] == old["rows"] and row["ledgers"] == old["ledgers"],
                "unchanged decision, model change or unexpected CP change")
        events = ranger.multi.viewer_events(session, viewer, old, row, view)
        check_events(events, old, view, request)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(r"p4focus-[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path,
            "expected a private Battle Focus receipt")
    for actor in (PLAYERS if args.verify else (core.ADMIN, *PLAYERS)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Prepared A's Ranger Battle Focus offer. Choose Flitting Shadows once and leave the path unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both histories confirmed Flitting Shadows, one token spent, six unchanged models and a pending path")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Battle Focus failed - {type(error).__name__}") from None
