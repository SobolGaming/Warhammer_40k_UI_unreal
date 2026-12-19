"""Prepare A's Normal shooting declaration with two legal weapons on Core 49.3.0.

Only the client submits the declaration. Verification reads both player histories
and leaves B's first Movement choice unanswered.
"""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

helpers = Path(__file__).resolve().parent
complete = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p5_complete.py")))
multi, core, rect, digest = complete.multi, complete.core, complete.rect, complete.digest
A, B = complete.PLAYERS
UNITS, MODELS = rect.UNITS, rect.MODELS
NEXT = "select_movement_unit"
PREFIX = ["decision_recorded", "shooting_declaration_accepted", "attack_sequence_models_attacked",
          "attack_sequence_completed", "shooting_phase_completed"]
BOUNDARIES = {"battle_phase_completed", "end_boundary_objective_control_determined",
              "timing_window_opened", "timing_window_resolved", "charge_phase_completed", "fight_phase_started",
              "pile_in_step_completed", "fight_step_completed", "consolidate_step_completed", "fight_phase_completed",
              "primary_scoring_commit_checkpoint_recorded", "primary_turn_start_evidence_recorded",
              "command_phase_start_synchronous_hooks_completed", "command_phase_start_effect_pass_completed",
              "command_phase_start_boundary_completed",
              "command_points_gained", "command_step_started", "command_phase_scoring_hooks_resolved",
              "battle_shock_step_snapshot_created", "battle_shock_step_completed"}


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 empty shooting failed - {reason}")


def check_health(view):
    # The battlefield rows record positions. Wounds live in the public display.
    display = view["model_display_by_id"]
    require(set(display) == set(MODELS.values()), "wrong model display")
    for player, model in MODELS.items():
        row = display[model]
        require(row["visible_status"] == "visible" and row["model_instance_id"] == model
                and row["unit_instance_id"] == UNITS[player]
                and all(type(row[k]) is int and row[k] == 24 for k in ("starting_wounds", "wounds_remaining")),
                "expected two undamaged vehicles")


def declaration(view, request):
    check_health(view)
    # Validate both physical copies and their legal target, then select neither.
    return dict(multi.declaration(view, request), declarations=[])


def prepare():
    session = rect.prepare(prefix="p5decl-", equipment=multi.add_ichor)
    return multi.decl.prepare_normal(session, declaration, both_streams=True)


def check_events(events, original, view):
    kinds = [event["event_type"] for event in events]
    require(kinds[:5] == PREFIX and kinds[-2:] == ["movement_phase_entered", "decision_requested"]
            and set(kinds[5:-2]) <= BOUNDARIES
            and len({e["event_id"] for e in events}) == len(events) and all(e["event_id"].strip() for e in events),
            "unexpected declaration, attack or intervening decision")
    record, accepted, attacked, completed, done = (e["payload"] for e in events[:5])
    issued, result = record["request"], record["result"]
    proposal = issued["payload"]["proposal_request"]
    submitted = result["payload"]
    key = original["request"]
    require(record["record_id"].strip() and digest(issued) == original["decision"]
            and proposal["request_id"] == issued["request_id"] == result["request_id"] == submitted["proposal_request_id"] == key
            and issued["actor_id"] == result["actor_id"] == submitted["player_id"] == A
            and issued["decision_type"] == result["decision_type"] == multi.DECLARE
            and proposal["selected_shooting_type"] == "normal" and submitted["unit_instance_id"] == UNITS[A]
            and all(proposal[k] == submitted[k] for k in ("source_decision_request_id", "source_decision_result_id",
                                                          "unit_instance_id", "visibility_cache_key"))
            and result["result_id"].strip() and result["result_id"] != submitted["source_decision_result_id"]
            and result["selected_option_id"] == multi.PARAMETERIZED and digest(submitted) == original["expected"]
            and submitted["declarations"] == [] and submitted["firing_deck_selection"] is None,
            "wrong recorded declaration")
    game = view["game_id"]
    ctx = dict(game_id=game, battle_round=1, active_player_id=A, phase="shooting")
    expected = dict(ctx, unit_instance_id=UNITS[A], request_id=key, proposal_request_id=key,
                    result_id=result["result_id"], visibility_cache_key=submitted["visibility_cache_key"],
                    attack_pools=[], weapons_without_attacks=[], one_shot_weapon_use_records=[],
                    ranged_attack_history_record=None, ineligible_unit_instance_ids=[], phase_body_status="declaration_accepted")
    require(digest(accepted) == digest(expected), "wrong acceptance, expenditure or attack history")
    # Order 95 completes an empty sequence. Only the public participation and
    # completion records carry its viewer-scoped ID.
    sequence = dict(sequence_id=completed["sequence_id"], attacking_unit_instance_id=UNITS[A])
    require(sequence["sequence_id"].strip() and digest(completed) == digest(dict(sequence, attacker_player_id=A))
            and digest(attacked) == digest(dict(ctx, **sequence, attack_phase="shooting", model_instance_ids=[]))
            and digest(done) == digest(dict(ctx, phase_body_status="shooting_phase_complete", skipped_unit_ids=[])),
            "expected an empty sequence and completed Shooting")
    transitions = [e["payload"] for e in events if e["event_type"] == "battle_phase_completed"]
    expected = [dict(game_id=game, battle_round=1, completed_phase=phase, next_phase=following,
                     active_player_id=actor, phase_body_status=phase + "_phase_complete")
                for phase, following, actor in (("shooting", "charge", A), ("charge", "fight", A),
                                                 ("fight", "command", B), ("command", "movement", B))]
    movement = dict(game_id=game, battle_round=1, phase="movement", active_player_id=B)
    require(digest(transitions) == digest(expected) and digest(events[-2]["payload"]) == digest(movement),
            "wrong turn transition")
    request = view["pending_decision"]
    offered = {k: request[k] for k in ("actor_id", "decision_type", "request_id", "options", "payload")}
    require(digest(events[-1]["payload"]) == digest(offered)
            and request["request_id"] not in (key, submitted["source_decision_request_id"]), "wrong next request")


def check_next(meta, view):
    status, request = meta["lifecycle_status"], view["pending_decision"]
    context = dict(game_id=view["game_id"], battle_round=1, phase="movement", active_player_id=B,
                   source_rule_id="gw-11e-core-rules:movement-phase:move-units-step")
    unit = dict(unit_location="battlefield", unit_instance_id=UNITS[B],
                component_unit_instance_ids=[UNITS[B]], model_instance_ids=[MODELS[B]])
    require(meta["session_state"] == "active" and meta["terminal_reason"] is None
            and status["status_kind"] == "waiting_for_decision" and status["stage"] == view["stage"] == "battle"
            and status["actor_id"] == request["actor_id"] == view["active_player_id"] == B
            and status["decision_type"] == request["decision_type"] == NEXT
            and status["pending_request_id"] == request["request_id"] and request["request_id"].strip()
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is False and view["nested_interaction_requests"] == []
            and view["pending_proposal"] is view["current_setup_step"] is None
            and type(view["battle_round"]) is int and view["battle_round"] == 1 and view["current_battle_phase"] == "movement"
            and digest(request["payload"]) == digest(context) and [o["option_id"] for o in request["options"]] == [UNITS[B]]
            and request["options"][0]["payload"] == unit, "expected B's pending Movement selection")


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "baseline"} and re.fullmatch(r"session-p5decl-[0-9a-f]{32}", session)
            and set(baseline) == {A, B} and all(
                set(row) == {"revision", "cursor", "request", "decision", "rows", "expected"}
                and type(row["revision"]) is int and row["revision"] > 0 and row["cursor"].strip()
                and row["request"].strip() and all(re.fullmatch(complete.SHA, row[k]) for k in ("rows", "expected", "decision"))
                for row in baseline.values()), "invalid receipt")
    for player in (A, B):
        original = baseline[player]
        revision, view = core.projection(session, player)
        meta = complete.metadata(session, player, revision, view)
        check_next(meta, view)
        rect.check_models(view)
        check_health(view)
        require(revision > original["revision"]
                and digest(view["battlefield_view"]["authoritative"]["models_by_id"]) == original["rows"],
                "stale snapshot or changed model")
        events = multi.viewer_events(session, player, original, {"revision": revision}, view)
        check_events(events, original, view)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(r"p5empty-[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected a private empty shooting receipt")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Prepared A's pending Normal shooting declaration.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both players saw one empty declaration, no attacks, unchanged vehicles and B's Movement choice.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 empty shooting failed - {type(error).__name__}") from None
