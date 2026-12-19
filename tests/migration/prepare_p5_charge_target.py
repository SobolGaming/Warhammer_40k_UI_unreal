"""Prepare B's Charge target offer on a fresh 49.3.0 host. Verify one choice, no movement."""

import argparse
import http.client
import json
import math
import os
import re
import runpy
from functools import partial
from pathlib import Path
from types import SimpleNamespace

charge = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_charge.py"))))
digest = charge.digest
MOVE = "submit_movement_proposal"
A_START = (10, 57.46, 0)
A_END = (21.5, 57.46, 0)
B_START = (40, 57.46, 180)
core, rect, A, B, units = charge.core, charge.rect, charge.A, charge.B, charge.UNITS
choose = rect.flow.choose
LAYOUT = "disruption-vs-disruption-layout-3"
END = (31.25, 57.46, 180)
TARGETS = "select_charge_targets"
DECLINE = charge.multi.decl.DECLINE


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Charge target failed — {reason}")


def mission(payload):
    # Change only the public creation inputs, before creating the session.
    from warhammer40k_core.engine.mission_setup import MissionSetup
    from warhammer40k_core.engine.missions import current_tournament_mission_pack

    config = payload["config"]
    first, second = config["army_muster_requests"]
    require(first["player_id"] == A and second["player_id"] == B
            and first["force_disposition_id"] == second["force_disposition_id"] == "purge-the-foe",
            "unexpected development roster")
    first["force_disposition_id"] = second["force_disposition_id"] = "disruption"
    config["mission_setup"] = MissionSetup.from_mission_pack(
        mission_pack=current_tournament_mission_pack(), mission_pool_entry_id="mission-" + LAYOUT,
        terrain_layout_id=LAYOUT, attacker_player_id=A, defender_player_id=B,
        attacker_force_disposition_id=first["force_disposition_id"],
        defender_force_disposition_id=second["force_disposition_id"],
    ).to_payload()


def finite(request, choice):
    option = choose(request, (choice,))
    return {"submission_kind": "finite_option", "option_id": option["option_id"]}


def normal_move(view, request):
    proposal = view["pending_proposal"]
    require(request["is_parameterized"] is True and proposal == request["payload"]["proposal_request"]
            and proposal["request_id"] == request["request_id"] and proposal["actor_id"] == B
            and proposal["game_id"] == view["game_id"] and proposal["battle_round"] == 1
            and proposal["phase"] == "movement" and proposal["unit_instance_id"] == units[B]
            and proposal["decision_type"] == "submit_movement_proposal"
            and proposal["proposal_kind"] == proposal["movement_phase_action"] == "normal_move"
            and proposal["context"]["movement_mode"] == "normal"
            and proposal["context"]["source_selected_option_id"] == "normal_move",
            "unexpected B movement proposal")
    row = view["battlefield_view"]["authoritative"]["models_by_id"][rect.MODELS[B]]
    pose = row["pose"]
    start = (pose["position"]["x_inches"], pose["position"]["y_inches"], pose["facing_degrees"])
    require(start == B_START and pose["position"]["z_inches"] == 0, "wrong B start")
    poses = [{"position": {"x": x, "y": y, "z": 0}, "facing": {"degrees": angle}}
             for x, y, angle in (start, END)]
    payload = {key: proposal[key] for key in ("proposal_kind", "unit_instance_id", "movement_phase_action")}
    payload.update(proposal_request_id=proposal["request_id"], movement_mode=proposal["context"]["movement_mode"],
                   witness={"model_paths": [{"model_id": row["model_instance_id"], "poses": poses}]})
    return {"submission_kind": "parameterized_payload", "payload": payload}


def check_targets(request, game, trigger, selection):
    context = request["payload"]
    roll = context["charge_roll"]
    source = roll["request"]
    distances = context["reachable_target_distances_inches"]
    require(request["is_parameterized"] is False and request["actor_id"] == B
            and context["game_id"] == source["game_id"] == game and context["phase"] == "charge"
            and context["battle_round"] == source["battle_round"] == 1 and source["player_id"] == B
            and context["unit_instance_id"] == source["unit_instance_id"] == units[B]
            and context["action_id"].strip() and source["request_id"].strip() and trigger["charge_action_id"] == context["action_id"]
            and source["source_decision_request_id"] == selection and source["roll_modifiers"] == roll["modified_roll"]["modifiers"] == []
            and roll["roll_state"] == trigger["dice_roll_state"] and roll["move_available"] is True
            and context["movement_budget"] == roll["movement_budget"]
            and distances == roll["reachable_target_distances_inches"] and set(distances) == {units[A]}
            and math.isclose(distances[units[A]], 2.25, abs_tol=1e-6), "unexpected target authority")
    options = request["options"]
    require(len(options) == 2 and all(o["payload"]["context"] == context for o in options)
            and choose(request, ("decline_charge_targets",))["payload"]["target_ids"] is None
            and sum(o["payload"]["target_ids"] == [units[A]] for o in options) == 1,
            "expected one target set and a decline")


def start():
    fixture = SimpleNamespace(**(vars(rect) | {"create": partial(rect.create, equipment=mission)}))
    rect.POSES[B] = B_START
    session, revision, request_id, _ = charge.start(fixture, A_START, A_END)
    current, view = core.projection(session, A)
    request = view["pending_decision"]
    require(current == revision and view["game_id"] == session.removeprefix("session-")
            and request["request_id"] == request_id, "stale A Charge")
    charge.offer(rect, view, request)
    core.command(session, A, current, finite(request, charge.SKIP), request_id)

    seen = {(A, request_id)}
    step = "select_movement_unit"
    trigger = selection = None
    for _ in range(30):
        actor, revision, view, request = rect.flow.current(session)
        key = actor, request["request_id"]
        kind = request["decision_type"]
        require(key not in seen and view["stage"] == "battle" and view["battle_round"] == 1
                and view["game_id"] == session.removeprefix("session-")
                and view["active_player_id"] in (A, B) and type(revision) is int and revision >= 0,
                "stale request or outside round one")
        seen.add(key)
        rect.check_models(view)
        if kind == TARGETS:
            require(step == TARGETS and actor == view["active_player_id"] == B
                    and view["current_battle_phase"] == "charge" and view["pending_proposal"] is None,
                    "unexpected Charge target order")
            check_targets(request, view["game_id"], trigger, selection)
            return session, revision, request["request_id"]
        require(step != TARGETS, "expected targets immediately after declining the re-roll")
        if kind == step:
            require(actor == view["active_player_id"] == B, "wrong B turn owner")
            if kind == "select_movement_unit":
                answer, step = finite(request, units[B]), "select_movement_action"
            elif kind == "select_movement_action":
                require(request["payload"]["unit_instance_id"] == units[B], "wrong moving unit")
                answer, step = finite(request, "normal_move"), "submit_movement_proposal"
            elif kind == "submit_movement_proposal":
                answer, step = normal_move(view, request), "select_shooting_unit"
            elif kind == "select_shooting_unit":
                answer, step = finite(request, "complete_shooting_phase"), charge.CHARGE
            elif kind == charge.CHARGE:
                option = choose(request, (units[B],))
                candidate, = option["payload"]["eligibility_context"]["target_candidates"]
                require(candidate["target_unit_instance_id"] == units[A] and candidate["is_legal"] is True
                        and math.isclose(candidate["closest_distance_inches"], 2.25, abs_tol=1e-6),
                        "unexpected B Charge candidate")
                selection = request["request_id"]
                answer, step = finite(request, option["option_id"]), "use_stratagem"
            else:
                context = request["payload"]["stratagem_context"]
                trigger = context["trigger_payload"]
                state = trigger["dice_roll_state"]
                require(context["phase"] == "charge" and context["player_id"] == B
                        and context["trigger_kind"] == "after_dice_roll" and trigger["roll_type"] == "charge_roll"
                        and trigger["affected_unit_instance_id"] == units[B] and state["rerolls"] == []
                        and state["original_result"]["spec"]["expression"] == {"quantity": 2, "sides": 6, "modifier": 0}
                        and any(a.get("source_id") == "core:command-reroll" and a["controller_id"] == B
                                for a in request["payload"]["opportunity_window"]["legal_actions"]),
                        "unexpected B Charge roll opportunity")
                require(state["current_total"] >= 3, "natural 2 cannot reach the 2.25-inch target. Stop this game")
                answer, step = finite(request, DECLINE), TARGETS
        elif kind == "resolve_sequencing_order":
            answer = finite(request, request["options"][0]["option_id"])
        elif kind == "select_fight_activation":
            answer = finite(request, rect.flow.OPTIONS[kind])
        elif kind in {"select_movement_action_grant", "start_mission_action", "use_stratagem",
                      "select_faction_rule_battle_round_option"}:
            answer = finite(request, rect.CHOICES[kind])
        else:
            raise SystemExit("P5 Charge target failed — unexpected decision or reaction")
        core.command(session, actor, revision, answer, request["request_id"])
        if kind == "submit_movement_proposal":
            rect.POSES[B] = END  # Expected next projection, never a write to Core.
            print("B Normal Move accepted")
    raise SystemExit("P5 Charge target failed — decision limit")


def snapshot(session, viewer, kind):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    request = view["pending_decision"]
    require(meta["session_state"] == "active" and meta["game_id"] == view["game_id"] == session.removeprefix("session-")
            and type(revision) is int and revision >= 0 and type(meta["session_revision"]) is int
            and revision == meta["session_revision"] and meta["event_cursor"].strip()
            and re.fullmatch(r"[a-f0-9]{64}", view["projection_state_hash"])
            and meta["projection_state_hash"] == view["projection_state_hash"] and view["viewer_player_id"] == viewer
            and view["stage"] == "battle" and view["current_setup_step"] is None and (view["pending_proposal"] is None) == (kind == TARGETS)
            and view["current_battle_phase"] == "charge" and type(view["battle_round"]) is int and view["battle_round"] == 1
            and view["active_player_id"] == request["actor_id"] == B and request["decision_type"] == kind
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is (kind == MOVE) and request["request_id"].strip(), "wrong Charge view")
    rect.POSES[A], rect.POSES[B] = A_END, END
    rect.check_models(view)
    row = dict(revision=revision, request=request["request_id"], cursor=meta["event_cursor"],
               decision=digest(charge.roll.decision_fields(request)), ledgers=digest(charge.roll.ledger_map(view)),
               rows=digest(view["battlefield_view"]["authoritative"]["models_by_id"]))
    return row, view, request


def summarize(request):
    context = request["payload"]
    roll = context["charge_roll"]
    return dict(roll=roll["value"], limit=context["movement_budget"]["maximum_distance_inches"],
                distance=context["reachable_target_distances_inches"][units[A]])


def prepare():
    session, revision, request_id = start()
    baseline = {}
    for viewer in (A, B):
        row, view, request = snapshot(session, viewer, TARGETS)
        # Revisions and request identifiers are scoped to each player.
        if viewer == B:
            require(row["revision"] == revision and row["request"] == request_id, "stale offer")
        target, = [o for o in request["options"] if o["payload"]["target_ids"] == [units[A]]]
        row.update(summary=summarize(request), option=target["option_id"])
        baseline[viewer] = row
    require(baseline[A]["summary"] == baseline[B]["summary"], "inconsistent Charge values")
    return {"session_id": session, "baseline": baseline}


def check_events(events, game, original, request, proposal):
    kinds = ["decision_recorded", "charge_targets_selected", "decision_requested", "charge_move_proposal_requested"]
    require([e["event_type"] for e in events] == kinds and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() and type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, original["revision"] + 1)), "unexpected Charge history")
    record, selected, asked, move = [e["payload"] for e in events]
    issued, result = record["request"], record["result"]
    option = charge.recorded_option(issued, original["option"])
    context = issued["payload"]
    require(digest(issued) == original["decision"] and issued["actor_id"] == result["actor_id"] == B
            and issued["request_id"] == result["request_id"] == original["request"]
            and issued["decision_type"] == result["decision_type"] == TARGETS and result["result_id"].strip()
            and digest(summarize(issued)) == digest(original["summary"])
            and option["payload"]["target_ids"] == [units[A]] and digest(option["payload"]["context"]) == digest(context)
            and result["selected_option_id"] == option["option_id"] and digest(result["payload"]) == digest(option["payload"]),
            "unexpected recorded target")
    require(selected == dict(unit_instance_id=units[B], request_id=original["request"],
                             result_id=result["result_id"], target_ids=[units[A]]), "wrong selection link")
    require(digest(asked) == digest(charge.roll.decision_fields(request))
            and asked["request_id"] != original["request"] and asked["actor_id"] == proposal["actor_id"] == B
            and asked["decision_type"] == proposal["decision_type"] == MOVE and request["is_parameterized"] is True
            and digest(asked["payload"]["proposal_request"]) == digest(proposal), "wrong movement decision")
    source = context["charge_roll"]["request"]
    for item in (move, proposal):
        require(item["request_id"] == asked["request_id"] and item["game_id"] == game
                and item["phase"] == "charge" and type(item["battle_round"]) is int and item["battle_round"] == 1
                and item["unit_instance_id"] == units[B] and item["proposal_kind"] == item["movement_phase_action"] == "charge_move"
                and all(item[k] == source[k] and source[k].strip() for k in
                        ("source_decision_request_id", "source_decision_result_id")), "stale Charge Move")
    pending = proposal["context"]
    require(move["phase_body_status"] == "charge_move_proposal_required" and move["active_player_id"] == B
            and pending["source_selected_option_id"] == units[B] and pending["target_selection"] == selected
            and move["movement_mode"] == pending["movement_mode"] == "charge"
            and pending["reachable_target_unit_instance_ids"] == move["reachable_target_unit_instance_ids"] == [units[A]]
            and move["maximum_distance_inches"] == pending["maximum_distance_inches"] == original["summary"]["limit"]
            and all(digest(pending[k]) == digest(context[k]) for k in
                    ("charge_roll", "movement_budget", "reachable_target_distances_inches")), "wrong movement authority")


def verify(saved):
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[a-f0-9]{32}", session) and set(before) == {A, B}, "invalid session")
    for viewer in (A, B):
        original = before[viewer]
        require(type(original["revision"]) is int and original["revision"] >= 0 and original["cursor"].strip()
                and original["request"].strip(), "invalid receipt")
        row, view, request = snapshot(session, viewer, MOVE)
        require(original["rows"] == row["rows"] and original["ledgers"] == row["ledgers"],
                "unexpected battlefield change or CP spend")
        events = charge.multi.viewer_events(session, viewer, original, row, view)
        check_events(events, view["game_id"], original, request, view["pending_proposal"])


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
    require(re.fullmatch(r"p5target-[0-9a-f]{32}\.json", path.name) and core.LOCAL.resolve() == core.LOCAL
            and path.resolve() == core.LOCAL / path.name, "expected private Charge receipt")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — one target, pending Charge Move and both viewer histories")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print("Prepared B's pending Charge target selection")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Charge failed — {type(error).__name__}") from None
