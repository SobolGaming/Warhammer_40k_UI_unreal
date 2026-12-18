"""Inspect two rectangular models on dedicated Core 49.3.0 at 127.0.0.1:19159.

--prepare creates a disposable game and stops before A chooses a shooter.
--verify only reads each player's view. Never resume or retry a command.
"""

import argparse
import hashlib
import http.client
import json
import os
import re
import runpy
import secrets
from dataclasses import replace
from pathlib import Path
from types import SimpleNamespace

helpers = Path(__file__).resolve().parents[2] / "tests/migration"
flow = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_ingress.py")))
core, A, B = flow.core, flow.A, flow.B
ARMIES = {A: "vehicles-a", B: "vehicles-b"}
LORD = "khorne-lord-of-skulls"
UNITS = {side: army + ":" + LORD for side, army in ARMIES.items()}
MODELS = {side: unit + ":000002642:khorne-lord-of-skulls:001" for side, unit in UNITS.items()}
POSES = {A: (6.6, 57.4, 0), B: (40, 57.4, 180)}
LAYOUT = "purge-the-foe-vs-purge-the-foe-layout-3"
END = "select_shooting_unit"
CHOICES = {
    "select_secondary_missions": core.FIXED,
    "select_reserve_declaration": "complete_reserve_declarations",
    "select_redeploy_unit": "complete_redeploys",
    "select_prebattle_action": "complete_prebattle_actions",
    "select_faction_rule_battle_round_option": "world_eaters:blessings:none",
    "select_movement_unit": UNITS[A],
    "select_movement_action": "remain_stationary",
    "select_movement_action_grant": "decline_movement_action_grant",
    "use_stratagem": "decline_stratagem_window",
    "start_mission_action": "continue_to_shooting",
}


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P3 rectangular models failed — {reason}")


def one_lord(request):
    selection, = (s for s in request.unit_selections if s.unit_selection_id == LORD)
    points, = (p for p in request.unit_points if p.unit_selection_id == LORD)
    require(selection.datasheet_id == "000002642", "wrong vehicle catalog")
    return replace(request, unit_selections=(selection,), unit_points=(points,),
                   attachment_declarations=(), dedicated_transport_manifests=(),
                   enhancement_assignments=(), enhancement_point_values=(),
                   detachment_selection=replace(request.detachment_selection, enhancement_ids=()),
                   warlord_selection=None, roster_legality_required=False)


def creation_payload(*, prefix="p3rect-"):
    require(prefix in ("p3rect-", "p5decl-"), "unexpected development game prefix")
    # Only preparation needs the pinned runtime. Keep its published equipment,
    # provisional geometry and layout intact in two non-strict development rosters.
    from warhammer40k_core.build_identity import verified_engine_build_identity
    from warhammer40k_core.core.ruleset_descriptor import RulesetDescriptor
    from warhammer40k_core.engine.game_state import GameConfig
    from warhammer40k_core.engine.mission_setup import MissionSetup
    from warhammer40k_core.engine.tournament import current_tournament_muster

    require(verified_engine_build_identity().build_id == core.BUILD, "wrong Core build")
    first, second = (current_tournament_muster("vehicle-zerkers", army_id=ARMIES[p], player_id=p)
                     for p in (A, B))
    config = GameConfig(
        game_id=prefix + secrets.token_hex(16), private_rng_seed=secrets.token_hex(32),
        ruleset_descriptor=RulesetDescriptor.warhammer_40000_eleventh_chapter_approved_2026_27(
            descriptor_version="world-eaters-v1008"),
        army_catalog=first.catalog, model_geometries=first.model_geometries,
        army_muster_requests=(one_lord(first.request), one_lord(second.request)),
        player_ids=(A, B), turn_order=(A, B), allow_legacy_non_strict_rosters=True,
        fixed_secondary_mission_ids=("assassination", "bring_it_down", "cleanse"),
        mission_setup=MissionSetup.from_mission_pack(
            mission_pack=first.mission_pack, mission_pool_entry_id="mission-" + LAYOUT,
            terrain_layout_id=LAYOUT, attacker_player_id=A, defender_player_id=B,
            attacker_force_disposition_id="purge-the-foe", defender_force_disposition_id="purge-the-foe"),
    )
    return {"schema_version": "session-create-v6-numerical-identity", "config": config.to_payload()}


def create(*, prefix="p3rect-", equipment=None):
    payload = creation_payload(prefix=prefix)
    if equipment is not None:
        equipment(payload)
    game = payload["config"]["game_id"]
    session = "session-" + game
    created = core.request(core.ADMIN, "/sessions", payload, expected=201)
    core.check_metadata(created, session, core.ADMIN)
    require(created["game_id"] == game and created["session_state"] == "created"
            and type(created["session_revision"]) is int and created["session_revision"] == 0,
            "unexpected creation response")
    core.command(session, core.ADMIN, 0, {"submission_kind": "start_session"})
    return session


def deployment(actor, view, request):
    p = view["pending_proposal"]
    require(view["stage"] == "setup" and request["is_parameterized"] is True
            and p == request["payload"]["proposal_request"] and p["request_id"] == request["request_id"]
            and p["game_id"] == view["game_id"] and p["proposal_kind"] == "deployment_placement"
            and p["player_id"] == request["actor_id"] == actor and p["unit_instance_id"] == UNITS[actor]
            and p["model_instance_ids"] == [MODELS[actor]], "wrong deployment")
    x, y, facing = POSES[actor]
    payload = {key: p[key] for key in (
        "proposal_kind", "game_id", "ruleset_descriptor_hash", "setup_step",
        "player_id", "unit_instance_id", "placement_kind", "context",
    )}
    payload.update(proposal_request_id=p["request_id"], model_placements=[{
        "army_id": ARMIES[actor], "player_id": actor, "unit_instance_id": p["unit_instance_id"],
        "model_instance_id": p["model_instance_ids"][0],
        "pose": {"position": {"x": x, "y": y, "z": 0}, "facing": {"degrees": facing}},
    }])
    return {"submission_kind": "parameterized_payload", "payload": payload}


def prepare(*, prefix="p3rect-", equipment=None):
    session = create(prefix=prefix) if equipment is None else create(prefix=prefix, equipment=equipment)
    seen = set()
    for _ in range(36):
        actor, revision, view, request = flow.current(session)
        kind = request["decision_type"]
        key = (actor, request["request_id"])
        require(view["game_id"] == session.removeprefix("session-") and key not in seen,
                "wrong session or repeated request")
        seen.add(key)
        if kind == END:
            require(actor == A, "wrong shooting player")
            check_offer(view)
            return session
        require(view["stage"] == "setup" or (view["stage"] == "battle" and view["battle_round"] == 1
                and view["active_player_id"] in (A, None)
                and view["current_battle_phase"] in (None, "command", "movement", "shooting")),
                "outside first turn preparation")
        if kind == "submit_deployment_placement":
            submission = deployment(actor, view, request)
        else:
            if kind == "resolve_sequencing_order":
                choice = request["options"][0]["option_id"]
            elif kind == "select_deployment_unit":
                choice = "deploy:" + UNITS[actor]
            else:
                require(kind in CHOICES, "unexpected preparation decision")
                choice = CHOICES[kind]
            option = flow.choose(request, (choice,))
            submission = {"submission_kind": "finite_option", "option_id": option["option_id"]}
        core.command(session, actor, revision, submission, request["request_id"])
    raise SystemExit("P3 rectangular models failed — decision limit")


def check_offer(view):
    request = view["pending_decision"]
    require(view["stage"] == "battle" and view["current_setup_step"] is None
            and type(view["battle_round"]) is int and view["battle_round"] == 1
            and view["current_battle_phase"] == "shooting" and view["active_player_id"] == A
            and view["pending_proposal"] is None
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["actor_id"] == A and request["decision_type"] == END
            and request["is_parameterized"] is False and isinstance(request["request_id"], str)
            and request["request_id"].strip(), "expected A's first Shooting choice")
    context = request["payload"]
    options = {o["option_id"]: o["payload"] for o in request["options"]}
    require(context["game_id"] == view["game_id"] and context["active_player_id"] == A
            and context["phase"] == "shooting" and type(context["battle_round"]) is int and context["battle_round"] == 1
            and len(request["options"]) == 2 and set(options) == {UNITS[A], "complete_shooting_phase"}
            and options[UNITS[A]] == {"unit_instance_id": UNITS[A]}
            and options["complete_shooting_phase"]["skipped_unit_ids"] == [UNITS[A]], "wrong shooter or choices")


def numbers(actual, expected):
    return all(type(n) in (int, float) for n in actual) and actual == expected


def check_models(view):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(set(rows) == set(MODELS.values()), "unexpected models")
    for actor, model in MODELS.items():
        row = rows[model]
        require(row["entity_kind"] == "model" and row["model_instance_id"] == model
                and row["unit_instance_id"] == row["rules_unit_instance_id"] == UNITS[actor]
                and row["owner_player_id"] == actor and "split_origin" not in row
                and row["state"] == "placed" and row["pose"] is not None
                and row["state_context"] == {"reserve_kind": None, "transport_unit_instance_id": None},
                "wrong model identity or placement state")
        pose = row["pose"]
        point = pose["position"]
        x, y, facing = POSES[actor]
        require(numbers((point["x_inches"], point["y_inches"], point["z_inches"], pose["facing_degrees"]),
                        (x, y, 0, facing)), "wrong vehicle pose")
        geometry = row["geometry"]
        require(len(geometry["measurement_shapes"]) == 1, "expected one measurement shape")
        for shape in (geometry["support_shape"], geometry["measurement_shapes"][0]):
            require(shape["kind"] == "rectangle" and shape["radius_inches"] is None and shape["vertices"] == []
                    and numbers((shape["center"]["x_inches"], shape["center"]["y_inches"], shape["rotation_degrees"],
                                 shape["length_inches"], shape["width_inches"]), (0, 0, 0, 7.5, 5)),
                    "expected a centered 7.5 by 5 inch rectangle")


def snapshot(session):
    require(re.fullmatch(r"session-p3rect-[0-9a-f]{32}", session), "invalid session")
    result = {}
    for viewer in (A, B):
        metadata = core.request(viewer, f"/sessions/{session}")
        core.check_metadata(metadata, session, viewer)
        revision, view = core.projection(session, viewer)
        require(metadata["session_state"] == "active" and type(revision) is int and revision >= 0
                and type(metadata["session_revision"]) is int and metadata["session_revision"] == revision
                and view["viewer_player_id"] == viewer
                and metadata["game_id"] == view["game_id"] == session.removeprefix("session-")
                and re.fullmatch(r"[0-9a-f]{64}", view["projection_state_hash"])
                and metadata["projection_state_hash"] == view["projection_state_hash"], "inconsistent projection")
        check_offer(view)
        check_models(view)
        # Include all fields, even if an upstream hash fails to reflect a change.
        digest = hashlib.sha256(json.dumps(view, allow_nan=False, sort_keys=True).encode()).hexdigest()
        result[viewer] = {"revision": revision, "hash": view["projection_state_hash"],
                          "request": view["pending_decision"]["request_id"], "view": digest}
    return result


def verify(saved):
    baseline = saved["baseline"]
    require(isinstance(baseline, dict) and set(baseline) == {A, B}
            and all(type(row["revision"]) is int for row in baseline.values()), "invalid receipt")
    require(snapshot(saved["session_id"]) == baseline, "player revision, request or projection changed")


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
    require(re.fullmatch(r"p3rect-[0-9a-f]{32}\.json", path.name) and core.LOCAL.resolve() == core.LOCAL
            and path.resolve() == core.LOCAL / path.name, "expected private rectangular model receipt")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 4096, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — both player views, revisions, rectangular models and A's Shooting choice are unchanged")
        return
    require(not path.exists(), "receipt already exists")
    session = prepare()
    saved = {"session_id": session, "baseline": snapshot(session)}
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print("Prepared two rectangular models at A's Shooting choice")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P3 rectangular models failed — {type(error).__name__}") from None
