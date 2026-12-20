"""Disposable Fire Overwatch decline on exact Core 49.4.0 at 127.0.0.1:19159.

--prepare stops before B's reply. Only the client declines, once.
--verify reads both players' projections and histories. Leave Shooting
unanswered. Keep the receipt private and never retry a mutation.
"""

import argparse
import hashlib
import http.client
import json
import os
import re
import runpy
import secrets
from pathlib import Path
from types import SimpleNamespace

helpers = Path(__file__).resolve().parent
p4 = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_overwatch.py")))
shoot = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p5_shooting.py")))
multi = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p5_multi.py")))
core, digest = multi.core, multi.digest
A, B = PLAYERS = core.A, core.B
PREFIX = "p5ow494-"
SESSION = "session-" + PREFIX + r"[0-9a-f]{32}"
SHA = r"[0-9a-f]{64}"
VERSION = "49.4.0"
BUILD = "warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"
REACTION = "submit_stratagem_target_proposal"
SUBMIT = "submit_parameterized_payload"
KIND = "stratagem_target_binding"
SCHEMA = "proposal-payload.schema.json#/$defs/stratagem_target_submission"
STEP = "end_movement_phase_reactions"
EVENTS = ["decision_recorded", "stratagem_window_declined", "reaction_window_resolved",
          "reaction_parent_resumed", "timing_window_resolved", "battle_phase_completed",
          "timing_window_opened",
          "timing_window_resolved", "decision_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Fire Overwatch 49.4 failed - {reason}")


def metadata(meta, session, actor, state="active"):
    scope = meta["visibility"]
    require(meta["schema_version"] == "session-metadata-v47-contract"
            and meta["server_contract_version"] == VERSION and meta["engine_build_id"] == BUILD
            and meta["session_id"] == session and meta["game_id"] == session.removeprefix("session-")
            and meta["session_state"] == state and type(meta["session_revision"]) is int
            and meta["session_revision"] >= 0 and re.fullmatch(SHA, meta["projection_state_hash"])
            and meta["event_cursor"].strip() and scope["role"] == (core.ADMIN if actor == core.ADMIN else "player")
            and scope["player_id"] == (None if actor == core.ADMIN else actor), "wrong build, session or viewer")


def command(session, actor, revision, submission, key=None, *, prefix=PREFIX):
    cid = prefix + secrets.token_hex(16)
    operation = {"start_session": "start_session", "finite_option": "submit_finite_decision",
                 "parameterized_payload": "submit_parameterized_decision"}[submission["submission_kind"]]
    result = core.request(actor, f"/sessions/{session}/commands", dict(
        schema_version="session-command-envelope-v3-viewer-identities", session_id=session, command_id=cid,
        expected_session_revision=revision, request_id=key, result_id=cid + "-result" if key else None,
        submission=submission))
    meta = result["session"]
    metadata(meta, session, actor)
    checkpoint = dict(visibility_role=meta["visibility"]["role"], viewer_player_id=meta["visibility"]["player_id"],
                      session_revision=meta["session_revision"], projection_state_hash=meta["projection_state_hash"],
                      event_cursor=meta["event_cursor"])
    require(result["schema_version"] == "session-command-outcome-v47-contract" and result["command_id"] == cid
            and result["operation"] == operation and result["outcome_code"] == "command_committed"
            and result["accepted"] is True and result["committed"] is True
            and digest(result["checkpoint"]) == digest(checkpoint), "unexpected command receipt")


def start():
    # Share only the unchanged creation bytes, setup route, geometry and transport.
    # The historical helpers' metadata and command checks stay pinned to 49.3.0.
    raw = (core.ROOT / "Content/RuntimeData/Core" / core.PIN / "session-create.json").read_bytes()
    require(hashlib.sha256(raw).hexdigest() == core.FIXTURE_SHA256, "unexpected creation fixture")
    body = json.loads(raw)
    game = PREFIX + secrets.token_hex(16)
    session = "session-" + game
    body["config"].update(game_id=game, private_rng_seed=secrets.token_hex(32))
    created = core.request(core.ADMIN, "/sessions", body, expected=201)
    metadata(created, session, core.ADMIN, "created")
    require(created["session_revision"] == 0, "unexpected creation revision")
    command(session, core.ADMIN, created["session_revision"], dict(submission_kind="start_session"))
    scouts = {}
    for actor, kind, option in p4.STEPS:
        revision, view = core.projection(session, actor)
        key = p4.setup.check_offer(view, actor, kind, option)
        require(view["game_id"] == game and type(revision) is int and revision >= 0 and key.strip()
                and view["pending_decision"]["schema_version"] == "decision-request-view-v6-viewer-identities",
                "inconsistent setup view")
        if option is None:
            proposal = view["pending_proposal"]
            require(proposal["request_id"] == key and proposal["game_id"] == game
                    and proposal == view["pending_decision"]["payload"]["proposal_request"], "wrong deployment")
            submission = p4.setup.placement(actor, proposal)
            scouts[actor] = proposal["model_instance_ids"]
        else:
            submission = dict(submission_kind="finite_option", option_id=option)
        command(session, actor, revision, submission, key)
    return session, scouts


def offer(view):
    p4.check_reaction(view, require_offer=True)
    request, proposal = view["pending_decision"], view["pending_proposal"]
    payload, catalog = request["payload"], proposal["catalog_record"]
    definition, ctx = catalog["definition"], proposal["context"]
    require(catalog["disabled"] is False and definition["handler_id"] == "core:fire-overwatch"
            and type(definition["command_point_cost"]) is int and definition["command_point_cost"] == 1
            and definition["timing"] == dict(phase="movement", trigger_kind="end_phase", timing_window_id=None)
            and type(ctx["battle_round"]) is int, "wrong stratagem or cost")
    descriptor = dict(descriptor_id="core-fire-overwatch-end-opponent-movement", source_rule_id="core:fire-overwatch",
                      phase="movement", source_step=STEP, trigger_kind="end_phase", metadata=ctx["trigger_payload"])
    timing = dict(game_id=view["game_id"], active_player_id=A, battle_round=1, phase="movement",
                  window_id=ctx["timing_window_id"], trigger_event_id=None, descriptor=descriptor)
    reaction = dict(timing_window=timing, eligible_player_ids=[B], blocks_parent=True)
    handler = dict(declinable=True, proposal_request=proposal)
    expected = dict(handler, handler_payload=handler, reaction_window=reaction, interrupts_parent=True,
                    parent=dict(phase="movement", step=STEP))
    require(digest(payload) == digest(expected), "inconsistent reaction or timing")
    ui = request["interaction"]
    limits, variants = ui["constraints"], ui["submission_variants"]
    require(ui["schema_version"] == "interaction-descriptor-v2-variants" and ui["submission_kind"] == "parameterized"
            and ui["proposal_kind"] == KIND and ui["selected_entity_ids"] == [] and len(variants) == 1
            and variants[0]["variant_id"] == KIND and variants[0]["interaction_kind"] == ui["interaction_kind"] == "entity_selection"
            and variants[0]["required_inputs"] == ui["required_inputs"] == ["selected_entities"]
            and variants[0]["proposal_schema_ref"] == limits["proposal_schema_ref"] == SCHEMA
            and limits["submission_schema_ref"] == "parameterized-submission.schema.json"
            and limits["candidate_option_ids"] == [SUBMIT] and limits["entity_kinds"] == ["target"]
            and all(type(limits[k]) is int and limits[k] == 1 for k in ("minimum_selections", "maximum_selections")),
            "wrong parameterized target descriptor")


def decision(request):
    return {k: request[k] for k in ("request_id", "actor_id", "decision_type", "options", "payload")}


def snapshot(session, viewer):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    metadata(meta, session, viewer)
    request, status = view["pending_decision"], meta["lifecycle_status"]
    require(type(revision) is int and meta["session_revision"] == revision and view["game_id"] == meta["game_id"]
            and view["projection_state_hash"] == meta["projection_state_hash"] and view["viewer_player_id"] == viewer
            and view["viewer_role"] == "player" and view["stage"] == status["stage"] == "battle"
            and view["current_setup_step"] is None and type(view["battle_round"]) is int and view["battle_round"] == 1
            and view["active_player_id"] == A and view["nested_interaction_requests"] == []
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and status["status_kind"] == "waiting_for_decision" and status["actor_id"] == request["actor_id"]
            and status["decision_type"] == request["decision_type"] and request["request_id"].strip()
            and status["pending_request_id"] == request["request_id"], "inconsistent player projection")
    ledgers = view["public_command_point_ledgers"]
    require(len(ledgers) == 2 and {row["player_id"] for row in ledgers} == set(PLAYERS)
            and all(type(row["command_points"]) is int and row["command_points"] == 1 for row in ledgers)
            and view["public_stratagem_use_records"] == [], "changed CP or stratagem use")
    row = dict(viewer=viewer, revision=revision, cursor=meta["event_cursor"], request=request["request_id"],
               decision=digest(decision(request)), ledgers=digest(ledgers),
               models=digest(view["battlefield_view"]["authoritative"]["models_by_id"]))
    return row, view


def prepare():
    session, scouts = start()
    baseline = {}
    for viewer in PLAYERS:
        row, view = snapshot(session, viewer)
        p4.normal.check_board(view, scouts, after=False, picked=False)
        offer(view)
        baseline[viewer] = row
    return dict(session_id=session, version=VERSION, build=BUILD, baseline=baseline)


def check_history(events, before, view):
    # Count committed decisions in the public history. The native test checks dispatch.
    require([e["event_type"] for e in events] == EVENTS and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() for e in events), "unexpected decline or phase history")
    recorded, declined, resolved, resumed, end, phase, opened, closed, asked = (e["payload"] for e in events)
    issued, result = recorded["request"], recorded["result"]
    require(recorded["record_id"].strip() and digest(issued) == before["decision"]
            and issued["request_id"] == result["request_id"] == before["request"]
            and issued["actor_id"] == result["actor_id"] == B and issued["decision_type"] == result["decision_type"] == REACTION
            and result["result_id"].strip() and result["selected_option_id"] == SUBMIT
            and result["payload"] == dict(submission_kind="decline_stratagem_window"), "wrong recorded response")
    turn = dict(game_id=view["game_id"], active_player_id=A, battle_round=1)
    reaction = issued["payload"]["reaction_window"]
    window = reaction["timing_window"]["window_id"]
    expected = dict(turn, phase="movement", player_id=B, trigger_kind="end_phase", timing_window_id=window,
                    request_id=before["request"], result_id=result["result_id"], decision_type=REACTION)
    resume = dict(reaction_window=reaction, parent_phase="movement", parent_step=STEP, decision_record=recorded)
    require(digest(declined) == digest(expected) and digest(resolved) == digest(resumed) == digest(resume),
            "wrong decline, reaction or resumed decision")
    transition = dict(turn, completed_phase="movement", next_phase="shooting", phase_body_status="move_units_complete")
    require(digest(phase) == digest(transition) and end["timing_window"]["phase"] == "movement"
            and opened["timing_window"]["phase"] == "shooting" and digest(opened) == digest(closed)
            and asked["request_id"] != before["request"] and digest(asked) == digest(decision(view["pending_decision"])),
            "wrong phase transition or next request")


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(SESSION, session)
            and os.environ.get("WH_P5OW494_DISPOSABLE_SESSION", session) == session
            and saved["version"] == VERSION and saved["build"] == BUILD and set(baseline) == set(PLAYERS),
            "wrong session or receipt")
    for viewer in PLAYERS:
        old = baseline[viewer]
        require(set(old) == {"viewer", "revision", "cursor", "request", "decision", "ledgers", "models"}
                and old["viewer"] == viewer and type(old["revision"]) is int and old["revision"] > 0
                and old["request"].strip() and old["cursor"].strip() and len(old["cursor"]) <= 2048
                and all(re.fullmatch(SHA, old[k]) for k in ("decision", "ledgers", "models")), "invalid viewer receipt")
    for viewer in PLAYERS:
        old = baseline[viewer]
        row, view = snapshot(session, viewer)
        require(row["revision"] > old["revision"] and row["models"] == old["models"] and row["ledgers"] == old["ledgers"],
                "stale projection, model or CP drift")
        shoot.check_offer(view, shoot.UNIT)
        check_history(multi.viewer_events(session, viewer, old, row, view), old, view)


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(PREFIX + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected a private receipt")
    for actor in (PLAYERS if args.verify else (core.ADMIN, *PLAYERS)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Decline Fire Overwatch once as B. Stop at A's Shooting unit selection.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both views confirm one decline, no use, unchanged CP and models, and A's pending Shooting choice.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Fire Overwatch 49.4 failed - {type(error).__name__}") from None
