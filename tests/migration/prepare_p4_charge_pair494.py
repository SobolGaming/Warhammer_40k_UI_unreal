"""One two-target Charge Move by B on a disposable Core 49.4.0 game.

--prepare plays the P5 scenario and selects the issued pair once. Only Unreal
submits the path. --verify reads both player histories and leaves B's next
Crushing Impact window unanswered. Never retry a failed submission.
"""

import argparse
import http.client
import json
import math
import os
import re
import runpy
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace

pair = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_multi_charge494.py"))))
core, ow, co, digest = pair.core, pair.ow, pair.co, pair.digest
matches = co.pile.impact.movement.matches_path
A, B = PLAYERS = pair.PLAYERS
CHARGER, PAIR = pair.CHARGER, pair.PAIR
MODEL = pair.MODELS[CHARGER]
START, END = pair.END[CHARGER], (26.25, 57.46, 180)
DISTANCE = 3.25
GAPS = {pair.HERO: 0.91, pair.LORD: 0.50}
PREFIX = "p4chargepair494-"
ENV = "WH_P4CHARGEPAIR494_DISPOSABLE_SESSION"
USE, DECLINE, TRIGGER = "use_stratagem", "decline_stratagem_window", "after_unit_ends_charge_move"
EVENTS = ["decision_recorded", "charge_move_completed", "decision_requested", "move_completed_stratagem_window_opened"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 Charge pair failed - {reason}")


def prepare():
    saved = pair.prepare()
    session, targets = saved["session_id"], saved["baseline"]
    frame = pair.snapshot(session, B, pair.TARGETS)
    choice = pair.choice(frame.issued, frame.view["game_id"])
    frame.row.update(option=choice["option_id"], summary=digest(pair.public_summary(frame.issued["payload"], frame.points)))
    require(digest(frame.row) == digest(targets[B]), "stale B target offer")
    ow.command(session, B, frame.revision, dict(submission_kind="finite_option", option_id=choice["option_id"]),
               frame.row["request"], prefix=PREFIX)
    baseline = {}
    for viewer in PLAYERS:
        before = targets[viewer]
        frame = pair.snapshot(session, viewer, pair.MOVE)
        require(frame.revision > before["revision"] and all(frame.row[k] == before[k] for k in pair.SHARED),
                "unexpected change during selection")
        pair.history(ow.multi.viewer_events(session, viewer, before, frame.row, frame.view), before, frame)
        frame.row["summary"] = before["summary"]
        baseline[viewer] = frame.row
    return dict(session_id=session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)


def after(session, viewer, before):
    frame = co.pending(co.read(session, viewer))
    view, req = frame.view, frame.request
    require(frame.revision > before["revision"] and view["stage"] == "battle"
            and view["current_setup_step"] is None and view["current_battle_phase"] == "charge"
            and type(view["battle_round"]) is int and view["battle_round"] == 1
            and view["active_player_id"] == req["actor_id"] == B and req["decision_type"] == USE
            and req["is_parameterized"] is False and view["pending_proposal"] is None
            and req["request_id"] != before["request"] and view["nested_interaction_requests"] == []
            and view["public_stratagem_use_records"] == [], "wrong Charge phase, spend or pending actor")
    board, display = view["battlefield_view"]["authoritative"], view["model_display_by_id"]
    rows = deepcopy(board["models_by_id"])
    require(set(rows) == set(display) == set(pair.MODELS.values()), "wrong model inventory")
    for unit, model in pair.MODELS.items():
        pair.placed(rows[model], unit, END if unit == CHARGER else pair.END[unit])
        item = display[model]
        require(item["visible_status"] == "visible" and item["unit_instance_id"] == unit
                and item["model_instance_id"] == model and item["starting_wounds"] == item["wounds_remaining"]
                and item["datasheet_id"] == ("000002622" if unit == pair.HERO else "000002642"),
                "unexpected model display")
    # Reconstruct the pre-move board. Only B's x coordinate may change.
    rows[MODEL]["pose"]["position"]["x_inches"] = START[0]
    cp, vp = co.roll.ledger_map(view), view["public_victory_point_ledgers"]
    require(digest(cp) == before["cp"] and digest(vp) == before["vp"]
            and digest(rows) == before["models"] and digest(board["objectives_by_id"]) == before["objectives"]
            and digest({m: d["wounds_remaining"] for m, d in display.items()}) == before["health"],
            "changed CP, VP, objectives, health or other model state")
    frame.points = {p: (cp[p]["command_points"], next(v["victory_points"] for v in vp if v["player_id"] == p))
                    for p in PLAYERS}
    return frame


def movement(completed, poses, witness, limit):
    batch = completed["transition_batch"]
    displacement, = batch["displacements"]
    move, = completed["model_movements"]
    require(batch["placements"] == batch["removals"] == [] and displacement["source_phase"] == "charge"
            and displacement["source_step"] == displacement["displacement_kind"] == "charge_move"
            and matches(displacement["path_witness"], witness)
            and all(row["model_instance_id"] == MODEL and matches([row["start_pose"], row["end_pose"]], poses)
                    for row in (displacement, move)) and move["movement_mode"] == "charge"
            and move["maximum_distance_inches"] == limit, "wrong displacement or movement")
    distance = move["movement_distance_witness"]
    segment = dict(model_id=MODEL, segment_index=0, start_pose=poses[0], end_pose=poses[1],
                   measurement_point="pose_anchor", distance_inches=DISTANCE)
    budget = dict(max_distance_inches=limit, straight_line_distance_inches=DISTANCE, total_distance_inches=DISTANCE,
                  remaining_distance_inches=limit - DISTANCE, exceeded_by_inches=0)
    require(matches(distance, dict(model_id=MODEL, segments=[segment], rotation_events=[], budget=budget)),
            "unexpected path length, pivot or budget")
    path, terrain = move["path_validation_result"], move["terrain_path_legality_result"]
    coherent = completed["coherency_result"]
    require(digest(path["movement_distance_witness"]) == digest(distance)
            and digest(completed["path_validation_results"]) == digest([path])
            and digest(completed["terrain_path_legality_results"]) == digest([terrain])
            and all(r["is_valid"] is True and r["violations"] == [] for r in (path, terrain))
            and coherent["status"] == "coherent" and coherent["unit_instance_id"] == CHARGER
            and coherent["model_instance_ids"] == [MODEL] and coherent["offending_model_instance_ids"] == []
            and coherent["violations"] == [] and completed["fly_charge_policy"]["take_to_the_skies"] is False,
            "invalid path, terrain or coherency")


def endpoints(endpoint, context):
    gaps = endpoint["target_distances_after_inches"]
    start = context["reachable_target_distances_inches"]
    require(endpoint["selected_target_unit_instance_ids"] == PAIR and endpoint["non_target_engaged_unit_instance_ids"] == []
            and set(gaps) == set(PAIR) and all(type(v) in (float, int) and math.isclose(v, GAPS[k], abs_tol=0.01)
                                              for k, v in gaps.items()), "wrong target or final distance")
    model, = endpoint["model_endpoints"]
    satisfied = dict(status="satisfied", distance_lower_bound_inches=None, alternative_witness=None)
    require(model["model_instance_id"] == MODEL and model["component_unit_instance_id"] == CHARGER
            and model["source_rule_id"] == "gw-11e-core-charge:model-endpoints"
            and model["engagement_reachability"] == model["preferred_reachability"] == satisfied
            and all(digest(row["target_distances_before_inches"]) == digest(start)
                    and digest(row["target_distances_after_inches"]) == digest(gaps)
                    and row["engaged_target_unit_instance_ids"] == row["preferred_distance_target_unit_instance_ids"] == PAIR
                    for row in (model, endpoint)), "wrong engagement or endpoint evidence")
    return gaps


def window(asked, opened, frame, trigger):
    ui, options = frame.request["interaction"], asked["options"]
    ids = [o["option_id"] for o in options]
    payload = asked["payload"]
    ctx, participant = payload["stratagem_context"], payload["timing_participant_id"]
    game = frame.view["game_id"]
    require(digest(asked) == digest(frame.issued) and ui["schema_version"] == "interaction-descriptor-v2-variants"
            and ui["submission_kind"] == "finite" and ui["interaction_kind"] == "opportunity_window"
            and ui["constraints"]["candidate_option_ids"] == ids and co.fight.distinct(ids) and len(ids) == 3
            and payload["finite"] is True and participant.strip() and ctx["timing_window_id"].strip()
            and ctx["game_id"] == game and ctx["phase"] == "charge" and ctx["active_player_id"] == ctx["player_id"] == B
            and type(ctx["battle_round"]) is int and ctx["battle_round"] == 1 and ctx["trigger_kind"] == TRIGGER
            and ctx["trigger_payload"]["trigger_event_id"] == trigger
            and ctx["trigger_payload"]["triggering_unit_instance_id"] == CHARGER
            and digest(opened) == digest(dict(game_id=game, battle_round=1, phase="charge", active_player_id=B,
                player_id=B, request_id=asked["request_id"], timing_participant_id=participant, stratagem_context=ctx)),
            "wrong next window, trigger or participant")
    decline, = [o for o in options if o["option_id"] == DECLINE]
    require(decline["label"] == "Decline Stratagem Window" and decline["payload"] == dict(submission_kind=DECLINE),
            "wrong decline")
    enemies, catalogs = [], []
    for option in options:
        if option is decline:
            continue
        choice = option["payload"]
        catalog, selection = choice["catalog_record"], choice["effect_selection"]
        rule = catalog["definition"]
        require(choice["submission_kind"] == USE and digest(choice["context"]) == digest(ctx)
                and choice["target_binding"] == dict(target_kind="friendly_unit", target_player_id=B,
                                                     target_unit_instance_id=CHARGER)
                and selection["model_instance_id"] == MODEL
                and set(selection) == {"model_instance_id", "enemy_target_unit_instance_id"}
                and option["label"] == rule["name"] == "Crushing Impact" and catalog["disabled"] is False
                and catalog["availability_kind"] == "core" and rule["handler_id"] == "core:crushing-impact"
                and rule["stratagem_id"] == "crushing-impact"
                and rule["source_id"] == "gw-11e-core-stratagems:core:crushing-impact"
                and rule["timing"]["phase"] == "charge" and rule["timing"]["trigger_kind"] == TRIGGER
                and type(rule["command_point_cost"]) is int and rule["command_point_cost"] == 1,
                "wrong Crushing Impact rule, cost or charger")
        enemies.append(selection["enemy_target_unit_instance_id"])
        catalogs.append(digest(catalog))
    require(sorted(enemies) == PAIR and len(set(catalogs)) == 1, "wrong Crushing Impact targets or catalogs")


def history(events, before, frame):
    require([e["event_type"] for e in events] == EVENTS and co.fight.distinct([e["event_id"] for e in events]),
            "expected exactly one Charge Move through B's next request")
    recorded, completed, asked, opened = (e["payload"] for e in events)
    issued, result = recorded["request"], recorded["result"]
    proposal = issued["payload"]["proposal_request"]
    context, key = proposal["context"], before["request"]
    limit = context["maximum_distance_inches"]
    require(recorded["record_id"].strip() and digest(issued) == before["decision"]
            and digest(pair.public_summary(context, frame.points)) == before["summary"]
            and issued["actor_id"] == result["actor_id"] == B
            and issued["decision_type"] == result["decision_type"] == pair.MOVE
            and issued["request_id"] == result["request_id"] == proposal["request_id"] == key
            and co.fight.distinct([key, result["result_id"], asked["request_id"]])
            and result["selected_option_id"] == ow.SUBMIT and proposal["unit_instance_id"] == CHARGER
            and context["target_selection"]["target_ids"] == context["reachable_target_unit_instance_ids"] == PAIR
            and context["charge_move_required_target_unit_instance_ids"] == [], "wrong Charge Move or target pair")
    poses = [pair.pose(p) for p in (START, END)]
    witness = dict(model_paths=[dict(model_id=MODEL, poses=poses)])
    expected = dict(proposal_request_id=key, proposal_kind="charge_move", unit_instance_id=CHARGER,
                    movement_phase_action="charge_move", movement_mode="charge", charge_target_unit_instance_ids=PAIR,
                    witness=witness)
    require(matches(result["payload"], expected), "wrong recorded path, target pair or proposal")
    valid = completed["proposal_validation"]
    require(completed["game_id"] == frame.view["game_id"] and completed["active_player_id"] == B
            and type(completed["battle_round"]) is int and completed["battle_round"] == 1
            and completed["phase"] == completed["movement_mode"] == "charge"
            and completed["request_id"] == completed["proposal_request_id"] == valid["proposal_request_id"] == key
            and completed["result_id"] == result["result_id"] and completed["unit_instance_id"] == CHARGER
            and completed["phase_body_status"] == "charge_move_completed" and completed["maximum_distance_inches"] == limit
            and completed["selected_target_unit_instance_ids"] == PAIR and valid["is_valid"] is True
            and valid["status"] == "valid" and valid["proposal_kind"] == "charge_move" and valid["violations"] == [],
            "wrong Charge completion or proposal validation")
    movement(completed, poses, witness, limit)
    gaps = endpoints(completed["endpoint_witness"], context)
    effect = completed["persisting_effect"]
    require(effect["effect_id"].strip() and effect["source_rule_id"] == "core-rules:charge:fights-first"
            and effect["owner_player_id"] == B and effect["target_unit_instance_ids"] == [CHARGER]
            and type(effect["started_battle_round"]) is int and effect["started_battle_round"] == 1
            and effect["started_phase"] == "charge"
            and digest(effect["expiration"]) == digest(dict(expiration_kind="end_turn", battle_round=1,
                                                            phase=None, player_id=B))
            and effect["effect_payload"] == dict(effect_kind="charge_grants_fights_first", proposal_request_id=key,
                                                 decision_result_id=result["result_id"]), "wrong Fights First effect")
    window(asked, opened, frame, events[1]["event_id"])
    return gaps


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(pair.SESSION, session)
            and os.environ.get(ENV, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong receipt or session")
    for viewer in PLAYERS:
        row = baseline[viewer]
        require(set(row) == {"viewer", "revision", "cursor", "request", "decision", "summary", *pair.SHARED}
                and row["viewer"] == viewer and type(row["revision"]) is int and row["revision"] > 0
                and row["cursor"].strip() and len(row["cursor"]) <= 2048 and row["request"].strip()
                and all(re.fullmatch(ow.SHA, row[k]) for k in ("decision", "summary", *pair.SHARED)),
                "invalid viewer receipt")
    require(baseline[A]["summary"] == baseline[B]["summary"], "inconsistent public receipt")
    distances = {}
    for viewer in PLAYERS:
        before = baseline[viewer]
        frame = after(session, viewer, before)
        events = ow.multi.viewer_events(session, viewer, before, dict(revision=frame.revision), frame.view)
        distances[viewer] = history(events, before, frame)
    require(digest(distances[A]) == digest(distances[B]), "inconsistent public distances")
    a, b = frame.points[A], frame.points[B]
    print(f"PASS - B moved 3.25 in. A's Khârn the Betrayer is {distances[B][pair.HERO]:.2f} in away "
          f"and A's Khorne Lord of Skulls is {distances[B][pair.LORD]:.2f} in away. "
          f"A has {a[0]} CP and {a[1]} VP. B has {b[0]} CP and {b[1]} VP. "
          "B gained Fights First until end of turn. B's two 1 CP Crushing Impact choices and decline remain unanswered.")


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
        print("As B, submit one straight Charge Move for both targets from (29.50, 57.46) to (26.25, 57.46) "
              "at ground level, facing 180 degrees throughout. Leave Crushing Impact unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Charge pair failed - {type(error).__name__}") from None
