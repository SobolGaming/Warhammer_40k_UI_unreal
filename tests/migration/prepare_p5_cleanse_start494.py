"""Start A's Fixed Cleanse on a dedicated Core 49.4.0 host at 127.0.0.1:19159.

--prepare leaves both issued options unanswered. Only Unreal starts Cleanse.
--verify uses player reads only and stops at A's choice of the remaining shooter.
Keep .local/p5cleansestart494-<32 lowercase hex>.json private. Never retry a mutation.
"""

import hashlib
import http.client
import json
import os
import re
import runpy
import secrets
from pathlib import Path
from types import SimpleNamespace


cleanse = SimpleNamespace(**runpy.run_path(str(Path(__file__).resolve().with_name("prepare_p5_cleanse494.py"))))
ROOT = cleanse.ROOT
route, ow, setup, core = cleanse.route, cleanse.ow, cleanse.setup, cleanse.core
digest = cleanse.digest
A, B = PLAYERS = cleanse.PLAYERS
DEEP, VEHICLE = ow.p4.normal.RESERVES
PREFIX = "p5cleansestart494-"
SESSION = "session-" + PREFIX + r"[0-9a-f]{32}"
ENV = "WH_P5CLEANSESTART494_DISPOSABLE_SESSION"
# Core 743670f, ai/canonical_deployment.py:129-144,205-220. Inches and degrees.
PARKED = (7.0, 57.0, 0.0)
START_EVENTS = ["decision_recorded", "mission_action_started", "decision_requested"]
DEPLOYMENT = "submit_deployment_placement"
STEPS = (
    (A, "select_secondary_missions", cleanse.FIXED),
    (B, "select_secondary_missions", core.FIXED),
    (A, "select_reserve_declaration", "declare_deep_strike:" + DEEP),
    (A, "select_reserve_declaration", "complete_reserve_declarations"),
    (B, "select_deployment_unit", "deploy:" + setup.UNITS[B]),
    (B, DEPLOYMENT, None),
    (A, "select_deployment_unit", "deploy:" + cleanse.UNIT),
    (A, DEPLOYMENT, None),
    (A, "select_deployment_unit", "deploy:" + VEHICLE),
    (A, DEPLOYMENT, None),
    (A, "select_redeploy_unit", "complete_redeploys"),
    (B, "select_redeploy_unit", "complete_redeploys"),
    (A, "select_prebattle_action", "complete_prebattle_actions"),
    (B, "select_prebattle_action", "complete_prebattle_actions"),
    (A, "select_movement_unit", cleanse.UNIT),
    (A, "select_movement_action", route.NORMAL),
    (A, route.MOVE, None),
    (A, "select_movement_unit", DEEP),
    (A, "select_movement_action", "remain_stationary"),
    (A, "select_movement_unit", VEHICLE),
    (A, "select_movement_action", "remain_stationary"),
)


def require(ok, message):
    if not ok:
        raise SystemExit(f"P5 Cleanse start 49.4 failed - {message}")


def create():
    raw = (ROOT / "Content/RuntimeData/Core" / core.PIN / "session-create.json").read_bytes()
    require(core.ROOT == ROOT and ow.VERSION == "49.4.0"
            and hashlib.sha256(raw).hexdigest() == core.FIXTURE_SHA256, "Wrong fixture or profile")
    game = PREFIX + secrets.token_hex(16)
    session = "session-" + game
    body = json.loads(raw)
    body["config"].update(game_id=game, private_rng_seed=secrets.token_hex(32))
    created = core.request(core.ADMIN, "/sessions", body, expected=201)
    ow.metadata(created, session, core.ADMIN, "created")
    require(created["session_revision"] == 0, "Unexpected creation revision")
    ow.command(session, core.ADMIN, 0, dict(submission_kind="start_session"), prefix=PREFIX)
    return session, game


def placement(actor, proposal, selected):
    require(proposal["proposal_kind"] == "deployment_placement" and proposal["player_id"] == actor
            and proposal["setup_step"] == "deploy_armies"
            and selected == "deploy:" + proposal["unit_instance_id"], "Incorrect deployment")
    if proposal["unit_instance_id"] != VEHICLE:
        answer = setup.placement(actor, proposal)
        if actor == A:
            for row, xy in zip(answer["payload"]["model_placements"], cleanse.DEPLOY, strict=True):
                row["pose"] = route.pose(*xy, 0)
        return answer
    model, = proposal["model_instance_ids"]
    require(actor == A and model.strip(), "Unexpected vehicle or owner")
    payload = {key: proposal[key] for key in (
        "proposal_kind", "game_id", "ruleset_descriptor_hash", "setup_step",
        "player_id", "unit_instance_id", "placement_kind", "context",
    )}
    payload["proposal_request_id"] = proposal["request_id"]
    payload["model_placements"] = [dict(
        army_id="army-alpha", player_id=actor, unit_instance_id=proposal["unit_instance_id"],
        model_instance_id=model, pose=route.pose(*PARKED),
    )]
    return dict(submission_kind="parameterized_payload", payload=payload)


def deploy_and_move(session, game):
    seen, last, selected, move_source = set(), {}, None, None
    for actor, kind, choice in STEPS:
        revision, view = core.projection(session, actor)
        key = setup.check_offer(view, actor, kind, choice)
        request = view["pending_decision"]
        require(type(revision) is int and revision > last.get(actor, -1) and view["game_id"] == game
                and view["viewer_player_id"] == actor and key.strip() and (actor, key) not in seen
                and request["schema_version"] == "decision-request-view-v6-viewer-identities",
                "Stale or mismatched setup request")
        seen.add((actor, key))
        last[actor] = revision
        if choice is not None:
            option, = (o for o in request["options"] if o["option_id"] == choice)
            require(view["pending_proposal"] is None, "Unexpected proposal")
            if choice == cleanse.FIXED:
                require(option["payload"] == dict(mode="fixed", fixed_mission_ids=cleanse.FIXED_IDS),
                        "Wrong Fixed cards")
            if kind == "select_deployment_unit":
                selected = option["option_id"]
            if choice == route.NORMAL:
                move_source = key
            answer = dict(submission_kind="finite_option", option_id=option["option_id"])
        else:
            p = view["pending_proposal"]
            require(p["request_id"] == key and p["game_id"] == game and p["actor_id"] == actor
                    and p["decision_type"] == kind and digest(p) == digest(request["payload"]["proposal_request"])
                    and [o["option_id"] for o in request["options"]] == [ow.SUBMIT], "Wrong proposal")
            if kind == DEPLOYMENT:
                answer = placement(actor, p, selected)
                selected = None
            else:
                require(actor == A and kind == route.MOVE and move_source, "Missing Normal Move choice")
                answer = cleanse.move(view, p, move_source)
        ow.command(session, actor, revision, answer, key, prefix=PREFIX)
    return seen, last


def snapshot(session, viewer):
    # The shared checks bind game, turn, viewer, metadata, A's five Scouts,
    # objective, active cards, 1 CP per player, 0 VP and no scoring transaction.
    row, view = cleanse.snapshot(session, viewer)
    models = view["battlefield_view"]["authoritative"]["models_by_id"]
    groups = {unit: [] for unit in (cleanse.UNIT, setup.UNITS[B], VEHICLE, DEEP)}
    for model, item in models.items():
        unit = item["unit_instance_id"]
        require(unit in groups and model.strip() and item["model_instance_id"] == model
                and item["owner_player_id"] == (B if unit == setup.UNITS[B] else A)
                and item["entity_kind"] == "model", "Unexpected unit or model")
        groups[unit].append(item)
        if unit == DEEP:
            require(item["state"] == "reserves" and item["pose"] is None
                    and item["state_context"]["reserve_kind"] == "deep_strike", "Wrong reserves")
        else:
            require(item["state"] == "placed" and item["rules_unit_instance_id"] == unit,
                    "Wrong placed model")
    require([len(group) for group in groups.values()] == [5, 5, 1, 3], "Wrong model counts")
    pose = groups[VEHICLE][0]["pose"]
    point = pose["position"]
    require(all(type(n) in (int, float) for n in (*point.values(), pose["facing_degrees"]))
            and point == dict(x_inches=PARKED[0], y_inches=PARKED[1], z_inches=0)
            and pose["facing_degrees"] == PARKED[2], "Wrong vehicle pose")
    return row, view


def start_option(issued, game):
    # The earlier verifier checks the entire pair and returns the continuation.
    cleanse.check_offer(issued, game)
    start, = (option for option in issued["options"] if option["option_id"] == cleanse.START)
    return start


def prepare():
    session, game = create()
    seen, last = deploy_and_move(session, game)
    before, baseline = {}, {}
    for viewer in PLAYERS:
        row, view = snapshot(session, viewer)
        ow.offer(view)
        require(row["revision"] > last[viewer] and (viewer, row["request"]) not in seen, "Stale Overwatch")
        before[viewer] = row
    decline = dict(submission_kind="parameterized_payload", payload=dict(submission_kind="decline_stratagem_window"))
    ow.command(session, B, before[B]["revision"], decline, before[B]["request"], prefix=PREFIX)
    for viewer in PLAYERS:
        row, view = snapshot(session, viewer)
        start = start_option(cleanse.finite(view, cleanse.KIND), game)
        expected = [*ow.EVENTS[:-1], *([cleanse.CHECKPOINT] if viewer == A else []), "decision_requested"]
        events = cleanse.history(session, viewer, before[viewer], row, view, expected)
        if viewer == A:
            cleanse.checkpoint(events[-2], view)
            events = events[:-2] + events[-1:]
        ow.check_history(events, before[viewer], view)
        baseline[viewer] = dict(row, option=start["option_id"])
    saved = dict(session_id=session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)
    check_receipt(saved)
    return saved


def check_receipt(saved):
    require(isinstance(saved, dict) and set(saved) == {"session_id", "version", "build", "baseline"},
            "Unexpected receipt")
    session, baseline = saved["session_id"], saved["baseline"]
    require(isinstance(session, str) and re.fullmatch(SESSION, session)
            and os.environ.get(ENV, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and isinstance(baseline, dict) and set(baseline) == set(PLAYERS),
            "Wrong receipt or session")
    hashes = {"decision", *cleanse.STABLE}
    for viewer in PLAYERS:
        row = baseline[viewer]
        require(isinstance(row, dict) and set(row) == {"viewer", "revision", "cursor", "request", "option", *hashes}
                and row["viewer"] == viewer and type(row["revision"]) is int and row["revision"] > 0
                and isinstance(row["request"], str) and row["request"].strip()
                and isinstance(row["cursor"], str) and row["cursor"].strip() and len(row["cursor"]) <= 2048
                and row["option"] == cleanse.START
                and all(isinstance(row[k], str) and re.fullmatch(ow.SHA, row[k]) for k in hashes),
                "Invalid viewer baseline")


def check_started(event, game, option):
    fields = option["payload"]
    state = event["mission_action_state"]
    require(isinstance(state.get("action_id"), str) and state["action_id"].strip(), "Missing issued action identity")
    # Viewer result aliases are distinct from action identities. Compare the
    # same viewer's recorded choice and the entire source-backed state.
    expected_state = {key: fields[key] for key in (
        "mission_action_id", "player_id", "unit_instance_id", "target_id", "condition_target_id",
        "mission_id", "start_timing", "completion_timing", "eligible_unit_instance_ids",
        "interruption_conditions", "scoring_source_id", "victory_points",
    )}
    expected_state.update(action_id=state["action_id"], battle_round_started=1, phase_started="shooting",
                          status="started", completed_battle_round=None, completed_phase=None,
                          interrupted_reason=None, score_transaction_id=None)
    expected = dict(game_id=game, player_id=A, battle_round=1, phase="shooting",
                    mission_action_id=cleanse.ACTION, target_id=cleanse.TARGET, condition_target_id=cleanse.TARGET,
                    target_policy="objective_marker", mission_action_state=expected_state)
    require(digest(event) == digest(expected), "Wrong Cleanse start")


def check_shooter(view):
    issued = cleanse.finite(view, cleanse.NEXT)
    turn = dict(game_id=view["game_id"], battle_round=1, active_player_id=A, phase="shooting")
    complete = dict(turn, submission_kind=cleanse.COMPLETE, phase_body_status="shooting_phase_complete",
                    skipped_unit_ids=[VEHICLE])
    options = [dict(option_id=VEHICLE, label="CORE Vehicle Monster", payload=dict(unit_instance_id=VEHICLE)),
               dict(option_id=cleanse.COMPLETE, label="Complete Shooting Phase", payload=complete)]
    require(digest(issued["payload"]) == digest(turn) and digest(issued["options"]) == digest(options),
            "Wrong remaining shooter or completion choice")


def verify(saved):
    check_receipt(saved)
    session = saved["session_id"]
    for viewer in PLAYERS:
        before = saved["baseline"][viewer]
        row, view = snapshot(session, viewer)
        check_shooter(view)
        events = cleanse.history(session, viewer, before, row, view, START_EVENTS)
        record = events[0]["payload"]
        require(set(record) == {"record_id", "request", "result"} and record["record_id"].strip()
                and digest(record["request"]) == before["decision"]
                and record["request"]["request_id"] == before["request"], "Wrong original decision")
        offered = start_option(record["request"], view["game_id"])
        require(offered["option_id"] == before["option"], "Wrong start option")
        cleanse.single.fight.choose(record, A, offered["option_id"], offered["payload"])
        check_started(events[1]["payload"], view["game_id"], offered)


def main():
    if cleanse.single.run_cli(__doc__, PREFIX, prepare, verify):
        print("Open as A. Start Cleanse once at Expansion Objective 1. Leave the vehicle choice unanswered.")
    else:
        print("PASS - both histories confirm one Cleanse start, unchanged models, 1 CP and 0 VP each, "
              "and only A's vehicle remaining to shoot. No turn-end scoring was tested.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Cleanse start 49.4 failed - {type(error).__name__}. Do not retry.") from None
