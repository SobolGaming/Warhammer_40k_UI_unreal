"""Decline A's Fixed Cleanse on disposable Core 49.4.0 at 127.0.0.1:19159.

--prepare declines B's Fire Overwatch and stops at A's Cleanse opportunity.
Only Unreal chooses Continue to shooting. --verify uses player reads only.
Keep .local/p5cleanse494-<32 lowercase hex>.json private. Never retry a mutation.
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

ROOT = next(p for p in Path(__file__).resolve().parents if (p / "WarhammerClient.uproject").is_file())
HELPERS = ROOT / "tests/migration"
route = SimpleNamespace(**runpy.run_path(str(HELPERS / "prepare_p5_ow_use494.py")))
single = SimpleNamespace(**runpy.run_path(str(HELPERS / "prepare_p4_ch494.py")))
ow, core, setup, digest = route.ow, route.core, route.setup, route.digest
A, B = PLAYERS = route.PLAYERS
UNIT = setup.UNITS[A]
PREFIX = "p5cleanse494-"
SESSION = "session-" + PREFIX + r"[0-9a-f]{32}"
ENV = "WH_P5CLEANSE494_DISPOSABLE_SESSION"
TARGET = "take-and-hold-vs-purge-the-foe-layout-3-expansion-01"
FIXED = "fixed:assassination:cleanse"
KIND, ACTION, CONTINUE = "start_mission_action", "cleanse-objective", "continue_to_shooting"
START = f"start:{ACTION}:{UNIT}:{TARGET}"
NEXT, COMPLETE = "select_shooting_unit", "complete_shooting_phase"
CHECKPOINT = "primary_mission_boundary_checkpoint_recorded"
DECLINED = "mission_action_opportunity_declined"
EVIDENCE = "mission_action_opportunity_decline_evidence"
FIXED_IDS = ["assassination", "cleanse"]
STABLE = ("ledgers", "models", "mission", "vp")
STEPS = ((A, "select_secondary_missions", FIXED), *route.STEPS[1:])
# Draft formation in inches, translated toward the opening by Expansion 1.
# Core alone validates deployment, movement, control and action availability.
DEPLOY = ((37.6, 43), (37.6, 44.8), (37.6, 46.6), (35.8, 43), (35.8, 44.8))
END = {start: (start[0], start[1] - 3) for start in DEPLOY}


def require(ok, why):
    if not ok:
        raise SystemExit(f"P5 Cleanse 49.4 failed - {why}")


def create():
    raw = (core.ROOT / "Content/RuntimeData/Core" / core.PIN / "session-create.json").read_bytes()
    require(core.ROOT == ROOT and hashlib.sha256(raw).hexdigest() == core.FIXTURE_SHA256, "wrong fixture")
    body = json.loads(raw)
    game = PREFIX + secrets.token_hex(16)
    session = "session-" + game
    body["config"].update(game_id=game, private_rng_seed=secrets.token_hex(32))
    created = core.request(core.ADMIN, "/sessions", body, expected=201)
    ow.metadata(created, session, core.ADMIN, "created")
    require(created["session_revision"] == 0, "unexpected initial revision")
    ow.command(session, core.ADMIN, created["session_revision"], dict(submission_kind="start_session"), prefix=PREFIX)
    return session, game


def objective(view):
    mission = view["mission_setup"]
    marker, = (m for m in mission["objective_markers"] if m["objective_marker_id"] == TARGET)
    row = view["battlefield_view"]["authoritative"]["objectives_by_id"][TARGET]
    point = {k: marker[k] for k in ("x_inches", "y_inches", "z_inches")}
    require(mission["attacker_player_id"] == A and marker["objective_role"] == row["objective_role"] == "expansion"
            and row["entity_kind"] == "objective" and row["objective_id"] == TARGET
            and row["source_id"] == marker["source_id"] and row["source_id"].strip()
            and marker["name"] == "Expansion Objective 1"
            and all(type(n) in (int, float) for n in (*point.values(), *row["position"].values()))
            and row["position"] == point == dict(x_inches=36.56, y_inches=37.92, z_inches=0),
            "Expansion Objective 1 differs from the current board")


def scouts(view, moved):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    points = {}
    for model, row in rows.items():
        if row["unit_instance_id"] != UNIT:
            continue
        require(row["entity_kind"] == "model" and model == row["model_instance_id"] and model.strip()
                and row["state"] == "placed" and row["owner_player_id"] == A
                and row["rules_unit_instance_id"] == UNIT, "wrong Scout identity")
        pose = row["pose"]
        p = pose["position"]
        numbers = (p["x_inches"], p["y_inches"], p["z_inches"], pose["facing_degrees"])
        require(all(type(x) in (float, int) for x in numbers)
                and p["z_inches"] == 0 and pose["facing_degrees"] == 0, "wrong Scout pose")
        points[model] = (p["x_inches"], p["y_inches"])
    require(sorted(points.values()) == sorted(END.values() if moved else DEPLOY), "unexpected Scout formation")
    return points


def move(view, p, source):
    objective(view)
    context = dict(movement_mode="normal", source_selected_option_id=route.NORMAL,
                   selected_movement_action_grant_hook_ids=[], selected_movement_action_grants=[])
    require(view["active_player_id"] == A and view["current_battle_phase"] == p["phase"] == "movement"
            and p["source_decision_request_id"] == source and p["source_decision_result_id"].strip()
            and p["proposal_kind"] == p["movement_phase_action"] == route.NORMAL
            and p["unit_instance_id"] == UNIT and p["context"] == context
            and re.fullmatch(ow.SHA, p["spatial_context_hash"]), "unexpected Normal Move offer")
    paths = [dict(model_id=model, poses=[route.pose(*start, 0), route.pose(*END[start], 0)])
             for model, start in scouts(view, moved=False).items()]
    payload = dict(proposal_request_id=p["request_id"], proposal_kind=p["proposal_kind"],
                   movement_phase_action=p["movement_phase_action"], movement_mode=p["context"]["movement_mode"],
                   unit_instance_id=p["unit_instance_id"], witness=dict(model_paths=paths))
    return dict(submission_kind="parameterized_payload", payload=payload)


def setup_game(session, game):
    last, seen, source = {}, set(), None
    for actor, kind, choice in STEPS:
        revision, view = core.projection(session, actor)
        key = setup.check_offer(view, actor, kind, choice)
        request = view["pending_decision"]
        require(type(revision) is int and revision > last.get(actor, -1) and view["game_id"] == game
                and view["viewer_player_id"] == actor and key.strip() and (actor, key) not in seen
                and request["schema_version"] == "decision-request-view-v6-viewer-identities",
                "stale or mismatched setup request")
        seen.add((actor, key))
        last[actor] = revision
        if choice is not None:
            option, = (o for o in request["options"] if o["option_id"] == choice)
            require(view["pending_proposal"] is None and kind != KIND and choice != CONTINUE, "unexpected setup choice")
            if choice == FIXED:
                require(option["payload"] == dict(mode="fixed", fixed_mission_ids=FIXED_IDS),
                        "wrong Fixed selection")
            elif choice == route.NORMAL:
                source = key
            answer = dict(submission_kind="finite_option", option_id=option["option_id"])
        else:
            p = view["pending_proposal"]
            require(p["request_id"] == key and p["game_id"] == game and p["actor_id"] == actor
                    and p["decision_type"] == kind and digest(p) == digest(request["payload"]["proposal_request"])
                    and [o["option_id"] for o in request["options"]] == [ow.SUBMIT], "wrong setup proposal")
            if kind == route.MOVE:
                require(actor == A and source, "missing Normal Move selection")
                answer = move(view, p, source)
            else:
                require(kind == "submit_deployment_placement", "unexpected proposal")
                answer = setup.placement(actor, p)
                if actor == A:
                    for row, point in zip(answer["payload"]["model_placements"], DEPLOY, strict=True):
                        row["pose"] = route.pose(*point, 0)
        ow.command(session, actor, revision, answer, key, prefix=PREFIX)

    before = {}
    for viewer in PLAYERS:
        row, view = snapshot(session, viewer)
        ow.offer(view)
        require(row["revision"] > last[viewer] and (viewer, row["request"]) not in seen,
                "stale Overwatch offer")
        before[viewer] = row
    decline = dict(submission_kind="parameterized_payload", payload=dict(submission_kind="decline_stratagem_window"))
    ow.command(session, B, before[B]["revision"], decline, before[B]["request"], prefix=PREFIX)
    return before


def snapshot(session, viewer):
    # The shared 49.4 snapshot verifies this viewer, turn, metadata, A and B at
    # 1 CP each, no stratagem use, and hashes every model, including reserves.
    row, view = ow.snapshot(session, viewer)
    objective(view)
    scouts(view, moved=True)
    cards = view["public_secondary_mission_card_states"]
    active = [c for c in cards if c["player_id"] == A]
    require(sorted(c["secondary_mission_id"] for c in active) == FIXED_IDS
            and all(c["mode"] == "fixed" and c["status"] == "active" and c["hidden"] is False for c in active)
            and all(c["selection_payload"] is None for c in cards if c["player_id"] != viewer), "wrong Fixed cards")
    vp = view["public_victory_point_ledgers"]
    expected = [dict(player_id=p, victory_points=0, transactions=[]) for p in PLAYERS]
    require(digest(vp) == digest(expected), "unexpected VP or scoring transaction")
    mission = [view["mission_setup"], view["battlefield_view"]["authoritative"]["objectives_by_id"], cards]
    return dict(row, vp=digest(vp), mission=digest(mission)), view


def finite(view, kind):
    req = view["pending_decision"]
    require(set(req) == {"request_id", "decision_type", "actor_id", "payload", "options",
                         "schema_version", "is_parameterized", "interaction"}
            and view["current_battle_phase"] == "shooting" and view["pending_proposal"] is None
            and req["actor_id"] == A and req["decision_type"] == kind and req["is_parameterized"] is False,
            "wrong Shooting decision")
    opportunity = kind == KIND
    ids = [o["option_id"] for o in req["options"]]
    inputs = ["selected_option" if opportunity else "selected_entities"]
    interaction = "opportunity_window" if opportunity else "entity_selection"
    title = "Resolve Opportunity" if opportunity else "Confirm Selection"
    limits = dict(candidate_option_ids=ids, entity_kinds=[] if opportunity else ["unit"], exact_model_count=None,
                  placement_kinds=[], maximum_distance_in=None, minimum_enemy_distance_in=None,
                  may_enter_engagement_range=None, must_preserve_coherency=None, minimum_selections=1,
                  maximum_selections=1, proposal_schema_ref=None, submission_schema_ref="finite-submission.schema.json")
    variant = dict(variant_id="finite_option", display_label=title, interaction_kind=interaction,
                   required_inputs=inputs, proposal_schema_ref=None)
    expected = dict(schema_version="interaction-descriptor-v2-variants", submission_kind="finite", constraints=limits,
                    interaction_kind=interaction, required_inputs=inputs, submission_variants=[variant],
                    proposal_kind=None, selected_entity_ids=[],
                    display_hints=dict(confirm_label=title, decline_label="Decline" if opportunity else None))
    require(digest(req["interaction"]) == digest(expected), "wrong finite interaction or candidate order")
    return ow.decision(req)


def check_offer(issued, game):
    # DecisionRequest sorts finite options by ID. Keep the exact issued order
    # in both the receipt digest and the matching public DecisionRecord.
    scope = issued["payload"]["objective_control_modifier_scope_id"]
    require(scope is None or isinstance(scope, str) and scope.strip(), "malformed modifier scope")
    base = dict(game_id=game, player_id=A, battle_round=1, phase="shooting", mission_action_opportunity=True,
                objective_control_modifier_scope_id=scope, legal_action_option_ids=[START])
    context = dict(base, legal_mission_action_ids=[ACTION], legal_option_ids=[CONTINUE, START])
    details = dict(base, mission_action_id=ACTION, mission_id="cleanse", mission_kind="secondary",
                   unit_instance_id=UNIT, target_id=TARGET, condition_target_id=TARGET,
                   target_policy="objective_marker", target_kind="objective_marker", eligible_unit_instance_ids=[UNIT],
                   start_timing="shooting_phase_action_start", completion_timing="turn_end",
                   interruption_conditions=["unit_destroyed", "unit_left_battlefield", "unit_moved"],
                   scoring_source_id="cleanse", victory_points=0)
    label = f"Cleanse — CORE Intercessor-like Infantry ({UNIT}) — Expansion Objective 1 ({TARGET})"
    options = [dict(option_id=CONTINUE, label="Continue to shooting", payload=base),
               dict(option_id=START, label=label, payload=details)]
    expected = dict(actor_id=A, decision_type=KIND, request_id=issued["request_id"], payload=context, options=options)
    require(digest(issued) == digest(expected), "wrong Cleanse opportunity, Scout, target or continuation")
    return next(option for option in issued["options"] if option["option_id"] == CONTINUE)


def history(session, viewer, before, row, view, expected):
    require(row["revision"] > before["revision"] and row["request"] != before["request"]
            and all(row[k] == before[k] for k in STABLE), "stale decision or changed board, mission, CP or VP")
    events = ow.multi.viewer_events(session, viewer, before, row, view)
    ids = [e["event_id"] for e in events]
    require([e["event_type"] for e in events] == expected and len(set(ids)) == len(ids)
            and all(set(e) == {"sequence_number", "event_id", "event_type", "payload"} for e in events)
            and all(key.strip() for key in ids) and digest(events[-1]["payload"]) == row["decision"],
            "wrong viewer history or pending request")
    return events


def checkpoint(event, view):
    payload = event["payload"]
    require(payload["schema_version"] == "primary-mission-boundary-checkpoint-v1"
            and payload["boundary_kind"] == "action_request" and payload["game_id"] == view["game_id"]
            and payload["active_player_id"] == payload["player_id"] == A and payload["phase"] == "shooting"
            and type(payload["battle_round"]) is int and payload["battle_round"] == 1
            and payload["active_secondary_mission_ids"] == FIXED_IDS and payload["mission_action_prior_use_jsons"] == []
            and payload.get("objective_control_modifier_scope_id")
            == view["pending_decision"]["payload"]["objective_control_modifier_scope_id"], "wrong request checkpoint")
    # Checkpoint content is redacted before projection. Join by A's visible
    # event ID, never by comparing an internal hash with the redacted hash.
    return digest(event["event_id"])


def prepare():
    session, game = create()
    before = setup_game(session, game)
    # No commands beyond B's decline. The extra checkpoint is visible only to A.
    baseline = {}
    for viewer in PLAYERS:
        row, view = snapshot(session, viewer)
        option = check_offer(finite(view, KIND), game)
        expected = [*ow.EVENTS[:-1], *([CHECKPOINT] if viewer == A else []), "decision_requested"]
        events = history(session, viewer, before[viewer], row, view, expected)
        if viewer == A:
            row["checkpoint"] = checkpoint(events[-2], view)
            events = events[:-2] + events[-1:]
        ow.check_history(events, before[viewer], view)
        baseline[viewer] = dict(row, option=option["option_id"])
    saved = dict(session_id=session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)
    check_receipt(saved)
    return saved


def check_receipt(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(SESSION, session)
            and os.environ.get(ENV, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong receipt or session")
    for viewer in PLAYERS:
        row = baseline[viewer]
        hashes = {"decision", *STABLE}
        if viewer == A:
            hashes.add("checkpoint")
        require(set(row) == {"viewer", "revision", "cursor", "request", "option", *hashes}
                and row["viewer"] == viewer and type(row["revision"]) is int and row["revision"] > 0
                and row["request"].strip() and row["cursor"].strip() and len(row["cursor"]) <= 2048
                and row["option"] == CONTINUE and all(re.fullmatch(ow.SHA, row[k]) for k in hashes),
                "invalid viewer baseline")


def check_decline(before, issued, result, event):
    evidence = event[EVIDENCE]
    turn = dict(game_id=issued["payload"]["game_id"], player_id=A, battle_round=1, phase="shooting")
    expected = dict(turn, request_id=before["request"], result_id=result["result_id"],
                    selected_option_id=before["option"], **{EVIDENCE: evidence})
    require(digest(event) == digest(expected)
            and evidence["schema_version"] == "mission-action-opportunity-decline-evidence-v1"
            and evidence["active_player_id"] == A and digest({k: evidence[k] for k in turn}) == digest(turn)
            and evidence["prior_uses"] == []
            and digest(evidence["checkpoint_reference"]["checkpoint_event_id"]) == before["checkpoint"],
            "wrong owner, request, result or opportunity checkpoint")
    authority = evidence["request_authority"]
    options = [dict(option_id=o["option_id"], label=o["label"], payload=json.loads(o["payload_json"]))
               for o in authority["options"]]
    require(authority["request_kind"] == "opportunity" and authority["active_secondary_mission_ids"] == FIXED_IDS
            and digest(json.loads(authority["request_payload_json"])) == digest(issued["payload"])
            and digest(options) == digest(issued["options"]), "decline evidence differs from the offered choices")


def check_shooter(view):
    issued = finite(view, NEXT)
    turn = dict(game_id=view["game_id"], battle_round=1, phase="shooting", active_player_id=A)
    complete = dict(turn, submission_kind=COMPLETE, phase_body_status="shooting_phase_complete", skipped_unit_ids=[UNIT])
    choices = [dict(option_id=UNIT, label="CORE Intercessor-like Infantry", payload=dict(unit_instance_id=UNIT)),
               dict(option_id=COMPLETE, label="Complete Shooting Phase", payload=complete)]
    require(digest(issued["payload"]) == digest(turn) and digest(issued["options"]) == digest(choices),
            "wrong unanswered Shooting offer")


def verify(saved):
    check_receipt(saved)
    session = saved["session_id"]
    for viewer in PLAYERS:
        before = saved["baseline"][viewer]
        row, view = snapshot(session, viewer)
        check_shooter(view)
        expected = ["decision_recorded", *([DECLINED] if viewer == A else []), "decision_requested"]
        events = history(session, viewer, before, row, view, expected)
        record = events[0]["payload"]
        issued, result = record["request"], record["result"]
        option = check_offer(issued, view["game_id"])
        require(set(record) == {"record_id", "request", "result"} and record["record_id"].strip()
                and issued["request_id"] == before["request"] and digest(issued) == before["decision"]
                and option["option_id"] == before["option"], "wrong original decision")
        single.fight.choose(record, A, option["option_id"], option["payload"])
        if viewer == A:
            check_decline(before, issued, result, events[1]["payload"])


def main():
    if single.run_cli(__doc__, PREFIX, prepare, verify):
        print("Open as A. Choose Continue to shooting once. Leave the shooting unit unanswered.")
    else:
        print("PASS - both histories confirm A continued to shooting, no action started, positions unchanged, "
              "1 CP and 0 VP each, and A's shooting unit unanswered.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Cleanse 49.4 failed - {type(error).__name__}. Do not retry.") from None
