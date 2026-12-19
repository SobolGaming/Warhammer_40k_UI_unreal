"""Prepare B's Crushing Impact offer on Core 49.3.0 and verify one decline before Fight."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

movement = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_charge_move.py"))))
target, roll, digest = movement.target, movement.roll, movement.digest
A, B, core, rect, units = movement.A, movement.B, movement.core, movement.rect, movement.units
USE, DECLINE = "use_stratagem", target.DECLINE
FIGHT = "select_faction_rule_fight_phase_start_option"
TRIGGER = "after_unit_ends_charge_move"
KINDS = ["decision_recorded", "stratagem_window_declined", "charge_phase_completed",
         "end_boundary_objective_control_determined", "timing_window_opened", "timing_window_resolved",
         "battle_phase_completed", "timing_window_opened", "decision_requested", "fight_phase_start_faction_rule_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Crushing Impact failed — {reason}")


def check_phase(row, game, phase):
    require(row["game_id"] == game and row["active_player_id"] == B and row["phase"] == phase
            and type(row["battle_round"]) is int and row["battle_round"] == 1, "wrong game, turn or phase")


def snapshot(session, viewer, phase, actor=B):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    request = view["pending_decision"]
    check_phase({**view, "phase": view["current_battle_phase"]}, session.removeprefix("session-"), phase)
    require(meta["session_state"] == "active" and meta["game_id"] == view["game_id"]
            and type(revision) is int and revision >= 0 and type(meta["session_revision"]) is int
            and revision == meta["session_revision"] and meta["event_cursor"].strip()
            and re.fullmatch(r"[a-f0-9]{64}", view["projection_state_hash"])
            and meta["projection_state_hash"] == view["projection_state_hash"] and view["viewer_player_id"] == viewer
            and view["stage"] == "battle" and view["current_setup_step"] is None and view["pending_proposal"] is None
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is False and request["actor_id"] == actor and request["request_id"].strip(),
            "wrong player projection or pending decision")
    rect.POSES[A], rect.POSES[B] = target.A_END, movement.END
    rect.check_models(view)
    row = dict(revision=revision, cursor=meta["event_cursor"], request=request["request_id"],
               decision=digest(roll.decision_fields(request)), ledgers=digest(roll.ledger_map(view)),
               rows=digest(view["battlefield_view"]["authoritative"]["models_by_id"]))
    return row, view, request


def check_offer(request, game):
    payload = request["payload"]
    ctx = payload["stratagem_context"]
    trigger = ctx["trigger_payload"]
    check_phase(ctx, game, "charge")
    require(request["actor_id"] == ctx["player_id"] == B and request["decision_type"] == USE
            and payload["finite"] is True and payload["timing_participant_id"].strip()
            and ctx["trigger_kind"] == TRIGGER and ctx["timing_window_id"].strip()
            and trigger["trigger_event_id"].strip() and trigger["triggering_unit_instance_id"] == units[B],
            "wrong Charge completion trigger")
    options = request["options"]
    require(len(options) == 2 and sum(o["option_id"] == DECLINE for o in options) == 1, "expected use and decline")
    decline = target.charge.recorded_option(request, DECLINE)
    use, = [o for o in options if o["option_id"] != DECLINE]
    choice = use["payload"]
    catalog = choice["catalog_record"]
    definition = catalog["definition"]
    require(decline["label"] == "Decline Stratagem Window" and decline["payload"] == {"submission_kind": DECLINE}
            and use["option_id"].strip() and use["label"] == definition["name"] == "Crushing Impact"
            and choice["submission_kind"] == USE and digest(choice["context"]) == digest(ctx)
            and choice["target_binding"] == dict(target_kind="friendly_unit", target_player_id=B,
                                                 target_unit_instance_id=units[B])
            and choice["effect_selection"] == dict(model_instance_id=rect.MODELS[B], enemy_target_unit_instance_id=units[A]),
            "wrong Crushing Impact source, model or enemy")
    require(catalog["availability_kind"] == "core" and catalog["disabled"] is False
            and definition["stratagem_id"] == "crushing-impact" and definition["handler_id"] == "core:crushing-impact"
            and definition["source_id"] == "gw-11e-core-stratagems:core:crushing-impact"
            and definition["timing"]["trigger_kind"] == TRIGGER and definition["timing"]["phase"] == "charge"
            and type(definition["command_point_cost"]) is int and definition["command_point_cost"] == 1,
            "wrong Crushing Impact definition or base CP cost")
    return ctx


def prepare():
    saved = movement.prepare()
    session, original = saved["session_id"], saved["baseline"][B]
    row, view, request = target.snapshot(session, B, target.MOVE)
    proposal = view["pending_proposal"]
    require(all(row[k] == original[k] for k in ("revision", "request", "decision", "rows", "ledgers"))
            and digest(proposal) == digest(request["payload"]["proposal_request"]), "stale Charge Move")
    context = proposal["context"]
    poses = [dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=angle)) for x, y, angle in (target.END, movement.END)]
    payload = {k: proposal[k] for k in ("proposal_kind", "unit_instance_id", "movement_phase_action")}
    payload.update(proposal_request_id=proposal["request_id"], movement_mode=context["movement_mode"],
                   charge_target_unit_instance_ids=context["target_selection"]["target_ids"],
                   witness=dict(model_paths=[dict(model_id=rect.MODELS[B], poses=poses)]))
    core.command(session, B, original["revision"], dict(submission_kind="parameterized_payload", payload=payload),
                 original["request"])
    movement.verify(saved)
    baseline = {}
    for viewer in (A, B):
        previous = saved["baseline"][viewer]
        row, view, request = snapshot(session, viewer, "charge")
        # Bind this exact receipt to the verified move and its public timing participant.
        events = movement.multi.viewer_events(session, viewer, previous, row, view)
        movement.check_events(events, view["game_id"], previous, request)
        check_offer(request, view["game_id"])
        require(row["ledgers"] == previous["ledgers"] and events[-1]["payload"]["timing_participant_id"]
                == request["payload"]["timing_participant_id"], "unexpected CP change or timing participant")
        row["summary"] = previous["summary"]
        baseline[viewer] = row
    return {"session_id": session, "baseline": baseline}


def check_fight(asked, opened, request, game, previous, actor=B):
    enemy = B if actor == A else A
    ctx = asked["payload"]
    check_phase(ctx, game, "fight")
    check_phase(opened, game, "fight")
    require(digest(asked) == digest(roll.decision_fields(request)) and request["is_parameterized"] is False
            and asked["decision_type"] == opened["decision_type"] == FIGHT
            and asked["actor_id"] == opened["actor_id"] == ctx["player_id"] == actor
            and asked["request_id"] == opened["request_id"] != previous and asked["request_id"].strip()
            and ctx["submission_kind"] == "catalog_selected_target_fight_start_effect"
            and ctx["hook_id"] == "catalog-ir:selected-target-effect" and ctx["ability_name"] == "Terror of Khorne"
            and ctx["optional"] is True and ctx["source_unit_instance_id"] == units[actor]
            and ctx["source_model_instance_id"] is None and ctx["available_target_unit_instance_ids"] == [units[enemy]],
            "wrong pending Fight ability")
    options = asked["options"]
    require(len(options) == 2 and len({o["option_id"] for o in options}) == 2
            and all(o["option_id"].strip() for o in options)
            and {o["label"] for o in options} == {"Do not use this ability", "Select " + units[enemy]}, "wrong Fight choices")
    common = {k: v for k, v in ctx.items() if k not in ("available_target_unit_instance_ids",
                                                        "available_catalog_selected_target_options")}
    for option in options:
        value = option["payload"]
        select = option["label"] == "Select " + units[enemy]
        selected = dict(option_id=option["option_id"], target_unit_instance_id=units[enemy]) if select else None
        require(digest({k: value[k] for k in common}) == digest(common) and value["use_ability"] is select
                and value["selected_catalog_target_effect"] == selected
                and (not select or ctx["available_catalog_selected_target_options"] == [selected]),
                "inconsistent Fight option")


def check_events(events, game, original, request):
    require([e["event_type"] for e in events] == KINDS and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() and type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, original["revision"] + 1)), "unexpected decline history")
    record, declined, done, control, start, end, advance, fight, asked, opened = (e["payload"] for e in events)
    issued, result = record["request"], record["result"]
    ctx = check_offer(issued, game)
    require(digest(issued) == original["decision"] and result["actor_id"] == B and result["decision_type"] == USE
            and issued["request_id"] == result["request_id"] == original["request"] and result["result_id"].strip()
            and result["selected_option_id"] == DECLINE and result["payload"] == {"submission_kind": DECLINE},
            "wrong recorded decline")
    expected = {k: ctx[k] for k in ("game_id", "phase", "battle_round", "active_player_id", "player_id",
                                    "timing_window_id", "trigger_kind")}
    expected.update({k: result[k] for k in ("decision_type", "request_id", "result_id")})
    require(digest(declined) == digest(expected), "wrong decline result or window")
    check_phase(done, game, "charge")
    require(done["phase_body_status"] == "charge_phase_complete" and done["skipped_unit_ids"] == []
            and control["game_id"] == game and type(control["battle_round"]) is int and control["battle_round"] == 1
            and control["phase"] == "charge" and len(control["record_ids"]) == 1 and control["record_ids"][0].strip()
            and digest(start) == digest(end), "wrong Charge completion or objective boundary")
    for event, phase, trigger in ((start, "charge", "end_phase"), (fight, "fight", "start_phase")):
        window = event["timing_window"]
        check_phase(window, game, phase)
        require(window["window_id"].strip() and window["descriptor"]["phase"] == phase
                and window["descriptor"]["trigger_kind"] == trigger, "wrong phase window")
    require(start["timing_window"]["window_id"] != fight["timing_window"]["window_id"]
            and advance["game_id"] == game and type(advance["battle_round"]) is int and advance["battle_round"] == 1
            and advance["active_player_id"] == B and advance["phase_body_status"] == done["phase_body_status"]
            and advance["completed_phase"] == "charge" and advance["next_phase"] == "fight", "wrong phase change")
    check_fight(asked, opened, request, game, original["request"])


def verify(saved):
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[a-f0-9]{32}", session) and set(before) == {A, B}, "invalid session")
    for viewer in (A, B):
        original = before[viewer]
        require(type(original["revision"]) is int and original["revision"] >= 0 and original["cursor"].strip()
                and original["request"].strip(), "invalid receipt")
        row, view, request = snapshot(session, viewer, "fight")
        require(row["rows"] == original["rows"] and row["ledgers"] == original["ledgers"],
                "unexpected model or CP ledger change")
        events = movement.multi.viewer_events(session, viewer, original, row, view)
        check_events(events, view["game_id"], original, request)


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
    require(re.fullmatch(r"p5impact-[0-9a-f]{32}\.json", path.name) and core.LOCAL.resolve() == core.LOCAL
            and path.resolve() == core.LOCAL / path.name, "expected private Crushing Impact receipt")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — one decline, unchanged vehicles and CP ledgers, both histories and pending Fight ability")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print("Prepared B's pending Crushing Impact")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Crushing Impact failed — {type(error).__name__}") from None
