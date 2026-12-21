"""Observe one Unreal-created round on dedicated Core 49.4.0 at 127.0.0.1:19159.

Use the same absolute private .local/p4round494-<32 lowercase hex>.json for
--prepare before A chooses missions, --checkpoint after A's Normal Move,
--turn before B selects a unit and --verify before A selects in round two.
Keep both sidecars private. All four operations only GET player views.
"""

import getpass
import http.client
import json
import os
import re
import runpy
from collections import deque
from pathlib import Path
from types import SimpleNamespace

root = next(p for p in Path(__file__).resolve().parents if (p / "WarhammerClient.uproject").is_file())
helpers = root / "tests/migration"
first = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_fresh_turn494.py")))
fresh, ow, volley = first.fresh, first.ow, first.volley
LOCAL, TOKENS, VARIABLE = first.LOCAL, first.TOKENS, first.VARIABLE
digest, take, same, fields = first.digest, first.take, first.same, volley.fields
A, B = PLAYERS = first.PLAYERS
SCOUT, DEEP, STRATEGIC = first.SCOUT, first.DEEP, first.STRATEGIC
UNITS = (SCOUT[A], DEEP, STRATEGIC)
COMPLETE = first.skip.COMPLETE


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 fresh round failed - {reason}")


def identities(events):
    # Detect replay across the page boundary without retaining the second page.
    keys = []
    for event in events:
        keys.append(event["event_id"])
        if event["event_type"] == "decision_recorded":
            record = event["payload"]
            keys.extend((record["record_id"], record["request"]["request_id"], record["result"]["result_id"]))
    require(all(key.strip() for key in keys) and len(keys) == len(set(keys)), "missing or duplicate identity")
    return [digest(key) for key in keys]


def board(view):
    return digest(view["battlefield_view"]["authoritative"]["models_by_id"])


def turn_checkpoint(saved, moved):
    # Run the first-turn checks on these exact two snapshots. A separate read
    # after validation could start the last page at a different decision.
    session, baseline = first.baseline_for(saved)
    require(moved["baseline"] == digest(saved) and set(moved["pages"]) == set(PLAYERS), "wrong movement file")
    pages, counts = {}, {}
    for viewer, old in baseline.items():
        start = moved["pages"][viewer]
        current, view, units = first.snapshot(session, viewer, after=True)
        require(start["viewer"] == viewer and type(start["revision"]) is int and start["cursor"].strip()
                and len(start["cursor"]) <= 2048 and old["revision"] < start["revision"] < current["revision"]
                and current["revision"] - old["revision"] <= 500 and current["projection"] != old["projection"]
                and current["roster"] == old["roster"] and current["vp"] == old["vp"]
                and isinstance(start["events"], list) and len(start["events"]) == start["revision"] - old["revision"],
                "stale or inconsistent opening turn")
        events = start["events"] + fresh.history(session, viewer, start, current, view)
        require(all(type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, old["revision"] + 1)), "opening history gap")
        counts[viewer] = first.check_events(events, old, view, units)
        pages[viewer] = dict(current, board=board(view), cp=digest(view["public_command_point_ledgers"]),
                             used=identities(events))
    require(counts == {A: 15, B: 6}, "wrong opening decision counts")
    return dict(baseline=digest(saved), movement=digest(moved), pages=pages)


def final_snapshot(session, viewer, old):
    meta = fresh.get(viewer, f"/sessions/{session}")
    ow.metadata(meta, session, viewer)
    scope = dict(role="player", player_id=viewer, delay_revisions=0, omniscient=False,
                 may_submit_decision=True, may_mutate_lifecycle=False)
    same(meta["visibility"], scope, "wrong player permissions")
    data = fresh.get(viewer, f"/sessions/{session}/projection")
    view, status = data["projection"], meta["lifecycle_status"]
    require(meta["terminal_reason"] is None and len(meta["event_cursor"]) <= 2048
            and data["schema_version"] == "session-projection-v10-viewer-identities"
            and data["session_id"] == session and data["visibility_role"] == "player"
            and data["game_id"] == view["game_id"] == meta["game_id"]
            and type(data["session_revision"]) is int and data["session_revision"] == meta["session_revision"]
            and 0 < data["session_revision"] - old["revision"] <= 500
            and data["event_cursor"].strip() and len(data["event_cursor"]) <= 2048
            and meta["projection_state_hash"] == data["projection_state_hash"] == view["projection_state_hash"]
            and view["projection_state_hash"] != old["projection"]
            and view["projection_schema"] == "game-view-v14-viewer-identities"
            and view["viewer_role"] == "player" and view["viewer_player_id"] == viewer
            and view["player_ids"] == list(PLAYERS), "wrong session, viewer or revision")
    request = view["pending_decision"]
    require(status["status_kind"] == "waiting_for_decision" and status["stage"] == view["stage"] == "battle"
            and view["current_setup_step"] is None and view["current_battle_phase"] == "movement"
            and view["active_player_id"] == A and type(view["battle_round"]) is int and view["battle_round"] == 2
            and status["actor_id"] == request["actor_id"] == A
            and status["decision_type"] == request["decision_type"] == first.UNIT
            and status["pending_request_id"] == request["request_id"] and request["request_id"].strip()
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is False and view["pending_proposal"] is None
            and view["nested_interaction_requests"] == [], "expected A's unanswered round-two Movement choice")
    units = first.final_roster(view)
    require(board(view) == old["board"] and digest(units) == old["roster"]
            and view["public_stratagem_use_records"] == []
            and digest(view["public_victory_point_ledgers"]) == old["vp"], "changed models, stratagem use or VP")
    options = request["options"]
    require(volley.inventory([o["option_id"] for o in options], UNITS), "wrong Movement units")
    for option in options:
        unit, payload = option["option_id"], option["payload"]
        location = "battlefield" if unit == SCOUT[A] else "strategic_reserves"
        same(dict(payload, model_instance_ids=sorted(payload["model_instance_ids"])),
             dict(unit_instance_id=unit, component_unit_instance_ids=[unit], model_instance_ids=units[unit],
                  unit_location=location), "wrong Movement membership")
    return dict(revision=meta["session_revision"]), view


def answer(queue, request, actor, kind, choice, expected):
    record = take(queue, "decision_recorded")
    issued, result = record["request"], record["result"]
    same(issued, request, "record does not match the issued request")
    require(issued["actor_id"] == actor and issued["decision_type"] == kind, "wrong actor or decision")
    options = {o["option_id"]: o["payload"] for o in issued["options"]}
    require(len(options) == len(issued["options"]) and choice in options, "duplicate or missing option")
    if kind == ow.REACTION:
        same(options, {choice: dict(submission_kind="parameterized")}, "wrong proposal option")
    else:
        same(options[choice], expected, "wrong finite option")
    same(result, dict(actor_id=actor, decision_type=kind, request_id=issued["request_id"],
         selected_option_id=choice, result_id=result["result_id"], payload=expected), "wrong recorded answer")
    return record


def stationary(queue, turn, old):
    move = dict(turn, phase="movement")
    context = dict(move, source_rule_id=first.RULE)
    request = queue[0]["payload"]["request"]
    require(digest(request) == old["decision"], "wrong first choice for B")
    unit = SCOUT[B]
    selected = answer(queue, request, B, first.UNIT, unit, request["options"][0]["payload"])["result"]
    same(take(queue, "movement_unit_selected"), dict(context, unit_instance_id=unit, unit_location="battlefield",
         request_id=selected["request_id"], result_id=selected["result_id"], phase_body_status="unit_selected"),
         "wrong Scout selection")
    action = take(queue, "decision_requested")
    same(action["payload"], dict(context, unit_instance_id=unit), "wrong Movement action context")
    # The on-board option has no reserve location or displacement.
    hold = dict(unit_instance_id=unit, movement_phase_action=first.HOLD, movement_inches=0, model_movements=[], witness=None)
    result = answer(queue, action, B, first.ACTION, first.HOLD, hold)["result"]
    same(take(queue, "movement_activation_completed"), dict(move, **hold, request_id=result["request_id"],
         result_id=result["result_id"], phase_body_status="activation_complete"), "wrong stationary activation")
    same(take(queue, "move_units_completed"), dict(move, step="move_units", unarrived_reserve_count=0,
         phase_body_status="move_units_complete"), "wrong Movement completion")


def window(queue, turn, trigger, phase, seen, body=None):
    opened = take(queue, "timing_window_opened")
    timing = opened["timing_window"]
    key, descriptor = timing["window_id"], timing["descriptor"]["descriptor_id"]
    require(key.strip() and descriptor.strip() and key != descriptor and not seen.intersection((key, descriptor)),
            "missing or repeated timing identity")
    seen.update((key, descriptor))
    abilities = trigger == "during_phase"
    step = phase or ("battle_round" if trigger.endswith("battle_round") else "player_turn")
    details = dict(descriptor_id=descriptor, phase=phase, trigger_kind=trigger, metadata=None,
                   source_step="command_abilities" if abilities else step,
                   source_rule_id="rule:08:08.04:1" if abilities else "core-rules-lifecycle-timing")
    expected = dict(turn, phase=phase, window_id=key, descriptor=details, trigger_event_id=None)
    order = ["non_mission_rules", "mission_rules"] if trigger.startswith("end_") else []
    same(opened, dict(timing_window=expected, resolution_order=order), "wrong timing window")
    if body:
        body()
    same(take(queue, "timing_window_resolved"), opened, "unmatched timing window")


def decline(queue, turn, seen):
    opened = take(queue, "reaction_window_opened")
    request = take(queue, "decision_requested")
    proposal = request["payload"]["proposal_request"]
    context, catalog = proposal["context"], proposal["catalog_record"]
    key = context["timing_window_id"]
    require(key.strip() and key not in seen and catalog["disabled"] is False, "invalid Overwatch window")
    seen.add(key)
    fields(proposal, dict(request_id=request["request_id"], actor_id=A, decision_type=ow.REACTION,
           proposal_kind=ow.KIND, effect_selection=None, target_binding=None), "wrong Overwatch proposal")
    fields(catalog["definition"], dict(stratagem_id="fire-overwatch", handler_id="core:fire-overwatch",
           command_point_cost=1, timing=dict(phase="movement", trigger_kind="end_phase", timing_window_id=None)),
           "wrong Overwatch rule")
    trigger = dict(timing_window_id=key, trigger_window="end_opponent_movement_phase")
    base = dict(turn, phase="movement", player_id=A, trigger_kind="end_phase", timing_window_id=key)
    fields(context, dict(base, trigger_payload=trigger), "wrong Overwatch context")
    descriptor = dict(descriptor_id="core-fire-overwatch-end-opponent-movement", source_rule_id="core:fire-overwatch",
                      phase="movement", source_step=ow.STEP, trigger_kind="end_phase", metadata=trigger)
    timing = dict(turn, phase="movement", window_id=key, trigger_event_id=None, descriptor=descriptor)
    reaction = dict(timing_window=timing, eligible_player_ids=[A], blocks_parent=True)
    handler = dict(declinable=True, proposal_request=proposal)
    same(request["payload"], dict(handler, handler_payload=handler, reaction_window=reaction, interrupts_parent=True,
         parent=dict(phase="movement", step=ow.STEP)), "wrong reaction copies")
    parent = dict(reaction_window=reaction, parent_phase="movement", parent_step=ow.STEP)
    fields(opened, dict(parent, request_id=request["request_id"]), "wrong reaction parent")
    record = answer(queue, request, A, ow.REACTION, ow.SUBMIT, dict(submission_kind="decline_stratagem_window"))
    same(take(queue, "stratagem_window_declined"), dict(base, request_id=request["request_id"],
         result_id=record["result"]["result_id"], decision_type=ow.REACTION), "wrong Overwatch decline")
    for kind in ("reaction_window_resolved", "reaction_parent_resumed"):
        same(take(queue, kind), dict(parent, decision_record=record), "wrong resumed reaction")


def skip_shooting(queue, turn):
    phase = dict(turn, phase="shooting")
    request = take(queue, "decision_requested")
    same(request["payload"], phase, "wrong Shooting context")
    done = dict(phase, phase_body_status="shooting_phase_complete", skipped_unit_ids=[SCOUT[B]])
    choice = dict(done, submission_kind=COMPLETE)
    same({o["option_id"]: o["payload"] for o in request["options"]},
         {SCOUT[B]: dict(unit_instance_id=SCOUT[B]), COMPLETE: choice}, "wrong Shooting options")
    answer(queue, request, B, ow.shoot.UNIT, COMPLETE, choice)
    same(take(queue, "shooting_phase_completion_declared"), done, "wrong declared skip")
    same(take(queue, "shooting_phase_completed"), dict(done, phase_body_status="complete"), "wrong Shooting completion")


def fight(queue, turn, kind, step):
    row = take(queue, kind)
    complete = kind == "fight_phase_completed"
    fields(row, dict(turn, phase="fight", phase_body_status="fight_phase_complete" if complete else kind),
           "wrong Fight phase")
    state = row["fight_phase_state"]
    fields(state, dict(active_player_id=B, battle_round=1, current_step=step, phase_complete=complete,
           active_activation=None, attack_sequence=None), "wrong Fight step")
    fields(state["fight_order_state"], dict(engaged_at_fight_step_start_unit_ids=[], activation_selections=[],
           selected_to_fight_unit_ids=[]), "unexpected Fight activation")
    for key in ("pile_in_state", "consolidate_state"):
        fields(state[key], dict(completed_unit_ids=[]), "unexpected Fight movement")


def command(queue, turn, view, old):
    phase = dict(turn, phase="command")
    for kind in ("command_phase_start_synchronous_hooks_completed", "command_phase_start_effect_pass_completed",
                 "command_phase_start_boundary_completed"):
        fields(take(queue, kind), phase, "wrong Command start")
    gains = [take(queue, "command_points_gained") for _ in PLAYERS]
    same(take(queue, "command_step_started"), dict(phase, command_point_gains=gains), "wrong Command step")
    ledgers = view["public_command_point_ledgers"]
    require(volley.inventory([row["player_id"] for row in ledgers], PLAYERS)
            and [row["player_id"] for row in gains] == list(PLAYERS), "wrong CP players")
    previous, keys = [], []
    for ledger in ledgers:
        player, entries = ledger["player_id"], ledger["transactions"]
        keys.extend(tx["transaction_id"] for tx in entries)
        tx = entries[-1]
        source = dict(player_id=player, battle_round=2, source_kind="command_phase_start",
                      source_id="gw-11e-core-rules:command-phase:gain-core-cp:round-02:active-player-a")
        same(tx, dict(source, amount=1, transaction_id=tx["transaction_id"], cap_exempt=True), "wrong CP transaction")
        same(gains[PLAYERS.index(player)], dict(source, requested_amount=1, applied_amount=1, status="applied",
             transaction=tx, capped_reason=None), "wrong CP gain")
        same(ledger["command_points"], 3, "wrong CP balance")
        previous.append(dict(ledger, transactions=entries[:-1], command_points=2))
    require(len(keys) == len(set(keys)) == 6 and all(k.strip() for k in keys) and digest(previous) == old["cp"],
            "changed or duplicate CP history")
    same(take(queue, "command_phase_scoring_hooks_resolved"),
         dict(phase, timing="command_step_after_cp_before_battle_shock"), "wrong Command scoring")
    # All living A units, including the unplaced single 12-wound vehicle.
    inventory = []
    for unit, size, wounds in ((DEEP, 3, None), (SCOUT[A], 5, None), (STRATEGIC, 1, 12)):
        strength = dict(player_id=A, unit_instance_id=unit, starting_model_count=size, current_model_count=size,
                        single_model_starting_wounds=wounds, single_model_wounds_remaining=wounds,
                        is_below_starting_strength=False, is_at_half_strength=False, is_below_half_strength=False)
        inventory.append(dict(unit_instance_id=unit, component_unit_instance_ids=[unit], is_battle_shocked=False,
                              eligibility_reasons=[], forced_test_applications=[], below_half_strength_context=strength))
    same(take(queue, "battle_shock_step_snapshot_created"),
         dict(phase, battle_shock_phase_start_unit_ids=[], battle_shock_candidate_inventory=inventory),
         "wrong Battle-shock inventory")
    same(take(queue, "battle_shock_step_completed"), dict(phase, battle_shock_test_count=0,
         battle_shock_results=[], completed_battle_shock_test_request_ids=[]), "unexpected Battle-shock test")


def history(events, view, old):
    game = view["game_id"]
    turn = dict(game_id=game, active_player_id=B, battle_round=1)
    following = dict(game_id=game, active_player_id=A, battle_round=2)
    request = view["pending_decision"]
    require(events and events[0]["event_type"] == "decision_recorded"
            and events[-1]["event_type"] == "decision_requested", "unexpected page boundaries")
    ids = identities(events) + old["used"] + [digest(request["request_id"])]
    require(len(set(ids)) == len(ids), "reused opening or pending identity")
    # Private mission checkpoints may be interleaved. Bind each one to its
    # owner and, for scoring, to a control record from this same stream.
    controls, checkpoints, queue = {}, set(), deque()
    for event in events:
        kind, row = event["event_type"], event["payload"]
        if kind in ("primary_scoring_commit_checkpoint_recorded", "primary_mission_boundary_checkpoint_recorded"):
            checkpoint = row
            if kind == "primary_scoring_commit_checkpoint_recorded":
                checkpoint = row["checkpoint"]
                record = row["objective_control_record_id"]
                require(row["scoring_player_id"] == old["viewer"] and record in controls
                        and controls[record] == checkpoint["phase"], "wrong private scoring checkpoint")
            phase = checkpoint["phase"]
            require(phase in ("shooting", "charge", "fight", "command") and digest(row) not in checkpoints,
                    "unexpected mission checkpoint")
            checkpoints.add(digest(row))
            fields(checkpoint, dict(following if phase == "command" else turn, player_id=old["viewer"]),
                   "wrong checkpoint owner or turn")
        else:
            if kind == "end_boundary_objective_control_determined":
                record, = row["record_ids"]
                require(record.strip() and record not in controls, "duplicate control record")
                controls[record] = row["phase"]
            queue.append(event)
    seen = set()

    def transition(phase, after, body=None):
        current = following if phase == "command" else turn
        target = following if after in ("command", "movement") else turn
        fields(take(queue, "end_boundary_objective_control_determined"),
               dict(game_id=game, phase=phase, battle_round=current["battle_round"], source_rule_id=volley.CONTROL_SOURCE),
               "wrong objective boundary")
        window(queue, current, "end_phase", phase, seen, body)
        if phase == "fight":
            control = take(queue, "end_boundary_objective_control_determined")
            fields(control, dict(game_id=game, phase="fight", battle_round=1, source_rule_id=volley.CONTROL_SOURCE),
                   "wrong turn boundary")
            window(queue, turn, "end_turn", None, seen)
            window(queue, dict(turn, active_player_id=A), "end_battle_round", None, seen)
            fields(take(queue, "primary_turn_start_evidence_recorded"), following, "wrong new turn evidence")
        status = "move_units_complete" if phase == "movement" else phase + "_phase_complete"
        same(take(queue, "battle_phase_completed"), dict(target, completed_phase=phase, next_phase=after,
             phase_body_status=status), "wrong phase transition")
        if after == "command":
            window(queue, following, "start_battle_round", None, seen)
            window(queue, following, "start_turn", None, seen)
        window(queue, target, "start_phase", after, seen)

    stationary(queue, turn, old)
    transition("movement", "shooting", lambda: decline(queue, turn, seen))
    skip_shooting(queue, turn)
    transition("shooting", "charge")
    same(take(queue, "charge_phase_completed"), dict(turn, phase="charge", phase_body_status="charge_phase_complete",
         skipped_unit_ids=[]), "unexpected Charge")
    transition("charge", "fight")
    for kind, step in (("fight_phase_started", "pile_in"), ("pile_in_step_completed", "fight"),
                       ("fight_step_completed", "consolidate"), ("consolidate_step_completed", "end")):
        fight(queue, turn, kind, step)
    transition("fight", "command", lambda: fight(queue, turn, "fight_phase_completed", "end"))
    command(queue, following, view, old)
    window(queue, following, "during_phase", "command", seen)
    transition("command", "movement")
    movement = dict(following, phase="movement")
    same(take(queue, "movement_phase_entered"), movement, "wrong round-two Movement entry")
    same(take(queue, "decision_requested"), fresh.decision(request), "wrong final request")
    same(request["payload"], dict(movement, source_rule_id=first.RULE), "wrong final Movement context")
    require(not queue, "extra events after Movement choice")


def verify(saved, moved, turn):
    session, baseline = first.baseline_for(saved)
    require(turn["baseline"] == moved["baseline"] == digest(saved) and turn["movement"] == digest(moved)
            and set(turn["pages"]) == set(moved["pages"]) == set(PLAYERS), "wrong turn file")
    for viewer, start in baseline.items():
        old, middle = turn["pages"][viewer], moved["pages"][viewer]
        hashes = ("projection", "decision", "roster", "vp", "board", "cp")
        # Secret setup choices only appear in their owner's history. Each
        # visible record contributes three IDs in addition to its event ID.
        records = len(list(fresh.steps(viewer))) + 6
        require(set(old) == {"viewer", "revision", "cursor", "used", *hashes}
                and old["viewer"] == middle["viewer"] == viewer
                and type(old["revision"]) is type(middle["revision"]) is int
                and start["revision"] < middle["revision"] < old["revision"] <= start["revision"] + 500
                and old["cursor"].strip() and len(old["cursor"]) <= 2048
                and old["roster"] == start["roster"] and old["vp"] == start["vp"]
                and all(re.fullmatch(fresh.SHA, old[k]) for k in hashes)
                and isinstance(old["used"], list) and len(old["used"]) == old["revision"] - start["revision"] + 3 * records
                and all(re.fullmatch(fresh.SHA, key) for key in old["used"]), "invalid turn checkpoint")
        current, view = final_snapshot(session, viewer, old)
        history(fresh.history(session, viewer, old, current, view), view, old)


def read(path, limit):
    require(path.is_file() and path.stat().st_size <= limit, "missing or oversized private file")
    data = json.loads(path.read_bytes())
    require(isinstance(data, dict), "invalid private file")
    return data


def save(path, data):
    with path.open("x", encoding="utf-8") as stream:
        json.dump(data, stream, allow_nan=False)


class Parser(fresh.PrivateParser):
    def error(self, message):
        raise SystemExit("Expected one mode and a private receipt path.")


def main(argv=None):
    parser = Parser(description=__doc__, allow_abbrev=False)
    modes = parser.add_mutually_exclusive_group(required=True)
    for flag in ("--prepare", "--checkpoint", "--turn", "--verify"):
        modes.add_argument(flag, type=Path)
    args = parser.parse_args(argv)
    path = args.prepare or args.checkpoint or args.turn or args.verify
    moved_file, turn_file = path.with_suffix(".moved.json"), path.with_suffix(".turn.json")
    require(path.is_absolute() and path.parent == LOCAL == LOCAL.resolve()
            and re.fullmatch(r"p4round494-[0-9a-f]{32}\.json", path.name)
            and all(p.resolve() == p and not p.is_symlink() for p in (path, moved_file, turn_file)),
            "invalid private receipt path")
    for key in TOKENS.values():
        token = os.environ.get(key, "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        require(not any(p.exists() for p in (path, moved_file, turn_file)), "receipt already exists")
        save(path, first.prepare())
        print("Both initial views recorded. A's first choice is unanswered.")
        return
    saved = read(path, 8192)
    if args.checkpoint:
        require(not moved_file.exists() and not turn_file.exists(), "movement checkpoint already exists")
        save(moved_file, first.checkpoint(saved))
        print("Both histories recorded after A's Normal Move and before the reserve choices.")
        return
    moved = read(moved_file, 20 * 1024 * 1024)
    if args.turn:
        require(not turn_file.exists(), "turn checkpoint already exists")
        save(turn_file, turn_checkpoint(saved, moved))
        print("Both histories confirm 21 decisions. B's first Movement choice is unanswered.")
        return
    verify(saved, moved, read(turn_file, 256 * 1024))
    print("PASS - both histories confirm 25 decisions, stationary Scouts, two free declines, "
          "both Shooting skips, 3 CP and 0 VP each, and A's unanswered round-two Movement choice.")


def run(argv=None):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, IndexError,
            EOFError, getpass.GetPassWarning, RuntimeError, OverflowError) as error:
        raise SystemExit(f"P4 fresh round failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
