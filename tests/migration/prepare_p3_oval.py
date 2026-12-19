"""Inspect a Forgefiend and Lord of Skulls on dedicated Core 49.3.0 at 127.0.0.1:19159.

--prepare stops before A selects a Movement unit. --verify only reads the two
player views. Keep the receipt private. Never resume or retry a command.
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
core, rect, digest = complete.core, complete.rect, complete.digest
A, B = PLAYERS = complete.PLAYERS
SESSION = r"session-p3oval-[0-9a-f]{32}"
END = "select_movement_unit"
FORGE = "forgefiend-1"
# The isolated run_path copy also uses these expectations for deployment.
UNITS, MODELS, POSES = rect.UNITS, rect.MODELS, rect.POSES
UNITS[A] = rect.ARMIES[A] + ":" + FORGE
MODELS[A] = UNITS[A] + ":000002638:forgefiend:001"
POSES[A] = (11.5, 58, 0)
SHAPES = {A: ("ellipse", 120 / 25.4, 92 / 25.4), B: ("rectangle", 7.5, 5)}
CHOICES = {key: rect.CHOICES[key] for key in (
    "select_secondary_missions", "select_reserve_declaration", "select_redeploy_unit",
    "select_prebattle_action", "select_faction_rule_battle_round_option", "use_stratagem")}


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P3 oval inspection failed - {reason}")


def configure(payload):
    # rect.create checks the pinned build and supplies a fresh private seed,
    # the vehicle-zerkers catalog and geometry, Purge layout 3 and B's roster.
    from warhammer40k_core.engine.tournament import current_tournament_muster

    config = payload["config"]
    first, second = config["army_muster_requests"]
    require(first["player_id"] == A and first["army_id"] == rect.ARMIES[A]
            and second["player_id"] == B and second["army_id"] == rect.ARMIES[B], "wrong vehicle rosters")
    source = current_tournament_muster("vehicle-zerkers", army_id=first["army_id"], player_id=A).request
    selection, = (s for s in source.unit_selections if s.unit_selection_id == FORGE)
    points, = (p for p in source.unit_points if p.unit_selection_id == FORGE)
    require(selection.datasheet_id == "000002638", "wrong Forgefiend catalog")
    first.update(unit_selections=[selection.to_payload()], unit_points=[points.to_payload()])
    config["game_id"] = "p3oval-" + secrets.token_hex(16)


def check_models(view):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(set(rows) == set(MODELS.values()), "unexpected battlefield models")
    for player, model in MODELS.items():
        row = rows[model]
        require(row["entity_kind"] == "model" and row["model_instance_id"] == model
                and row["unit_instance_id"] == row["rules_unit_instance_id"] == UNITS[player]
                and row["owner_player_id"] == player and "split_origin" not in row
                and row["state"] == "placed" and row["pose"] is not None
                and row["state_context"] == dict(reserve_kind=None, transport_unit_instance_id=None),
                "wrong placed model or membership")
        pose, geometry = row["pose"], row["geometry"]
        point = pose["position"]
        x, y, facing = POSES[player]
        require(rect.numbers((point["x_inches"], point["y_inches"], point["z_inches"], pose["facing_degrees"]),
                             (x, y, 0, facing)), "wrong model pose")
        kind, length, width = SHAPES[player]
        require(len(geometry["measurement_shapes"]) == 1, "wrong measurement inventory")
        for shape in (geometry["support_shape"], geometry["measurement_shapes"][0]):
            require(shape["kind"] == kind and shape["radius_inches"] is None and shape["vertices"] == []
                    and rect.numbers((shape["center"]["x_inches"], shape["center"]["y_inches"],
                                      shape["rotation_degrees"], shape["length_inches"], shape["width_inches"]),
                                     (0, 0, 0, length, width)), "wrong support or measurement shape")


def check_offer(view):
    request = view["pending_decision"]
    require(view["stage"] == "battle" and view["current_setup_step"] is None
            and type(view["battle_round"]) is int and view["battle_round"] == 1
            and view["current_battle_phase"] == "movement" and view["active_player_id"] == A
            and view["pending_proposal"] is None and view["nested_interaction_requests"] == []
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["actor_id"] == A and request["decision_type"] == END
            and request["is_parameterized"] is False and request["request_id"].strip()
            and type(request["payload"]["battle_round"]) is int
            and request["payload"] == dict(game_id=view["game_id"], battle_round=1, active_player_id=A,
                                           phase="movement", source_rule_id="gw-11e-core-rules:movement-phase:move-units-step"),
            "expected A's first Movement choice")
    ui, options = request["interaction"], request["options"]
    require(ui["schema_version"] == "interaction-descriptor-v2-variants"
            and ui["submission_kind"] == "finite" and ui["interaction_kind"] == "entity_selection"
            and ui["constraints"]["entity_kinds"] == ["unit"]
            and ui["constraints"]["candidate_option_ids"] == [UNITS[A]]
            and len(options) == 1 and options[0]["option_id"] == UNITS[A] and options[0]["label"].strip()
            and options[0]["payload"] == dict(unit_instance_id=UNITS[A], component_unit_instance_ids=[UNITS[A]],
                                              model_instance_ids=[MODELS[A]], unit_location="battlefield"),
            "wrong Movement offer or membership")


def snapshot(session):
    require(re.fullmatch(SESSION, session), "invalid session")
    baseline = {}
    for viewer in PLAYERS:
        revision, view = core.projection(session, viewer)
        meta = complete.metadata(session, viewer, revision, view)
        check_models(view)
        check_offer(view)
        status, request_id = meta["lifecycle_status"], view["pending_decision"]["request_id"]
        require(meta["session_state"] == "active" and meta["terminal_reason"] is None
                and status["status_kind"] == "waiting_for_decision" and status["stage"] == "battle"
                and status["actor_id"] == A and status["decision_type"] == END
                and status["pending_request_id"] == request_id, "wrong Movement lifecycle")
        baseline[viewer] = dict(revision=revision, request=request_id, hash=view["projection_state_hash"],
                                view=digest(view))
    return baseline


def prepare():
    session = rect.create(equipment=configure)
    require(re.fullmatch(SESSION, session), "wrong preparation game")
    seen, placed = set(), set()
    for _ in range(36):
        actor, revision, view, request = rect.flow.current(session)
        kind, key = request["decision_type"], (actor, request["request_id"])
        require(key not in seen and view["game_id"] == session.removeprefix("session-")
                and (view["stage"] == "setup" or (view["stage"] == "battle" and view["battle_round"] == 1
                     and view["active_player_id"] in (None, A)
                     and view["current_battle_phase"] in (None, "command", "movement"))),
                "wrong game, repeated request or outside first turn")
        seen.add(key)
        if kind == END:
            require(actor == A and placed == set(PLAYERS), "unexpected Movement selection")
            check_offer(view)
            baseline = snapshot(session)
            require(baseline[A]["revision"] == revision and baseline[A]["view"] == digest(view),
                    "initial Movement view changed")
            return dict(session_id=session, baseline=baseline)
        if kind == "submit_deployment_placement":
            proposal = view["pending_proposal"]
            require(actor not in placed and proposal["setup_step"] == "deploy_armies"
                    and proposal["placement_kind"] == "deployment" and proposal["terrain_layout_id"] == rect.LAYOUT
                    and proposal["component_unit_instance_ids"] == [UNITS[actor]], "unexpected placement")
            submission = rect.deployment(actor, view, request)
            placed.add(actor)
        else:
            if kind == "resolve_sequencing_order":
                choice = request["options"][0]["option_id"]
            elif kind == "select_deployment_unit":
                choice = "deploy:" + UNITS[actor]
            else:
                require(kind in CHOICES, "unexpected preparation decision")
                choice = CHOICES[kind]
            option = rect.flow.choose(request, (choice,))
            submission = dict(submission_kind="finite_option", option_id=option["option_id"])
        core.command(session, actor, revision, submission, request["request_id"])
    raise SystemExit("P3 oval inspection failed - decision limit")


def verify(saved):
    baseline = saved["baseline"]
    require(set(saved) == {"session_id", "baseline"} and set(baseline) == set(PLAYERS)
            and all(set(row) == {"revision", "request", "hash", "view"}
                    and type(row["revision"]) is int and row["revision"] > 0 and row["request"].strip()
                    and all(re.fullmatch(complete.SHA, row[k]) for k in ("hash", "view"))
                    for row in baseline.values()), "invalid receipt")
    require(snapshot(saved["session_id"]) == baseline, "player revision, request or projection changed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(r"p3oval-[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path,
            "expected private oval inspection receipt")
    for actor in (PLAYERS if args.verify else (core.ADMIN, *PLAYERS)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream)
        print("Prepared the Forgefiend and Lord of Skulls at A's first Movement choice")
    else:
        require(path.is_file() and path.stat().st_size <= 4096, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both player views, revisions, models and A's Movement choice are unchanged")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P3 oval inspection failed - {type(error).__name__}") from None
