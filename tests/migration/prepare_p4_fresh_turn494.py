"""Read both players of a fresh Unreal Create a game on Core 49.4.0 at 127.0.0.1:19159.

Use --prepare before A chooses Fixed missions, --checkpoint after A's Normal
Move and --verify after A completes Shooting. Leave B's first Movement
selection unanswered. All modes only GET. Keep the movement file private too.
Keep the absolute .local/p4turn494-<32 lowercase hex>.json receipt private.
"""

import getpass
import http.client
import json
import os
import re
import runpy
import warnings
from collections import Counter, deque
from pathlib import Path
from types import SimpleNamespace

here = Path(__file__).resolve().parent
fresh = SimpleNamespace(**runpy.run_path(str(here / "prepare_p4_fresh_match.py")))
skip = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_skip494.py")))
ow, volley, layout = skip.ow, skip.volley, skip.volley.order.use
digest, matches, same = fresh.digest, fresh.matches, volley.same
LOCAL, TOKENS = fresh.LOCAL, fresh.TOKENS
A, B = PLAYERS = fresh.PLAYERS
SCOUT, DEEP, STRATEGIC = fresh.SCOUT, fresh.DEEP, fresh.STRATEGIC
UNIT, ACTION, HOLD = fresh.UNIT, "select_movement_action", "remain_stationary"
RULE = "gw-11e-core-rules:movement-phase:move-units-step"
VARIABLE = "WH_P4TURN494_DISPOSABLE_SESSION"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 fresh turn failed - {reason}")


def final_roster(view):
    # Check the layout here. Deployment below binds every position to a model.
    groups = layout.board(view, moved=True)
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    units = {unit: [] for unit in (*SCOUT.values(), DEEP, STRATEGIC)}
    for model, row in rows.items():
        unit = row["unit_instance_id"]
        require(unit in units and row["rules_unit_instance_id"] == unit and
                row["state_context"] == dict(reserve_kind=fresh.RESERVES.get(unit), transport_unit_instance_id=None),
                "wrong final membership or reserve")
        units[unit].append(model)
    for ids in units.values():
        ids.sort()
    volley.health(view, groups, dict.fromkeys(groups[B], 2))
    return units


def snapshot(session, viewer, *, after):
    meta = fresh.get(viewer, f"/sessions/{session}")
    ow.metadata(meta, session, viewer)
    scope = dict(role="player", player_id=viewer, delay_revisions=0, omniscient=False,
                 may_submit_decision=True, may_mutate_lifecycle=False)
    require(meta["terminal_reason"] is None and digest(meta["visibility"]) == digest(scope),
            "wrong session or permissions")
    data = fresh.get(viewer, f"/sessions/{session}/projection")
    view, revision, cursor = data["projection"], meta["session_revision"], meta["event_cursor"]
    require(data["schema_version"] == "session-projection-v10-viewer-identities"
            and data["session_id"] == session and data["visibility_role"] == "player"
            and data["game_id"] == view["game_id"] == meta["game_id"]
            and type(data["session_revision"]) is int and data["session_revision"] == revision > 0
            and len(cursor) <= 2048 and data["event_cursor"].strip() and len(data["event_cursor"]) <= 2048
            and meta["projection_state_hash"] == data["projection_state_hash"] == view["projection_state_hash"]
            and view["projection_schema"] == "game-view-v14-viewer-identities" and view["viewer_role"] == "player"
            and view["viewer_player_id"] == viewer and view["player_ids"] == list(PLAYERS),
            "wrong player or stale projection")
    request, status = view["pending_decision"], meta["lifecycle_status"]
    hidden = not after and viewer == B
    kind = UNIT if after else "hidden_decision" if hidden else fresh.MISSIONS
    actor = B if after else None if hidden else A
    require(status["status_kind"] == "waiting_for_decision"
            and status["stage"] == view["stage"] == ("battle" if after else "setup")
            and view["current_setup_step"] == (None if after else fresh.MISSIONS)
            and view["current_battle_phase"] == ("movement" if after else None)
            and view["active_player_id"] == (B if after else None)
            and type(view["battle_round"]) is int and view["battle_round"] == int(after)
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is False and request["request_id"].strip()
            and request["actor_id"] == status["actor_id"] == actor
            and request["decision_type"] == status["decision_type"] == kind
            and status["pending_request_id"] == (None if hidden else request["request_id"])
            and view["pending_proposal"] is None and view["nested_interaction_requests"] == [],
            "wrong stage or pending decision")
    options = [option["option_id"] for option in request["options"]]
    if hidden:
        require(request["request_id"] == "hidden-request" and request["interaction"] is None
                and not options and digest(request["payload"]) == digest(dict(hidden=True, secret=True))
                and status["message"] is status["payload"] is None, "unredacted initial choice")
    elif after:
        require(options == [SCOUT[B]], "expected B's unanswered Scout selection")
    else:
        require(options.count(fresh.FIXED) == 1 and request["payload"]["secret"] is True, "missing Fixed choice")
    cp, vp = view["public_command_point_ledgers"], view["public_victory_point_ledgers"]
    for ledgers, key, count in ((cp, "command_points", 2 if after else 0), (vp, "victory_points", 0)):
        require(volley.inventory([row["player_id"] for row in ledgers], PLAYERS)
                and all(type(row[key]) is int and row[key] == count and isinstance(row["transactions"], list)
                        and len(row["transactions"]) == count for row in ledgers), "wrong CP or VP")
    require(view["public_stratagem_use_records"] == [], "unexpected stratagem use")
    units = final_roster(view) if after else fresh.initial_roster(view)
    row = dict(viewer=viewer, revision=revision, cursor=cursor, projection=view["projection_state_hash"],
               decision=digest(fresh.decision(request)), roster=digest(units), vp=digest(vp))
    return row, view, units


def check_decisions(events, old, view):
    viewer = old["viewer"]
    # Secret decisions only appear in their owner's stream. Bind every recorded
    # response to the full issued request in that same stream, including B's first.
    plan = [*fresh.steps(viewer), (A, UNIT, DEEP), (A, ACTION, HOLD),
            (A, UNIT, STRATEGIC), (A, ACTION, HOLD), (B, ow.REACTION, fresh.SUBMIT),
            (A, ow.shoot.UNIT, skip.COMPLETE)]
    decisions = deque(e for e in events if e["event_type"] in ("decision_requested", "decision_recorded"))
    keys = [view["pending_decision"]["request_id"]]
    counts = Counter()
    for i, (player, kind, choice) in enumerate(plan):
        expected = old["decision"] if not i and viewer == A else digest(volley.take(decisions, "decision_requested")["payload"])
        record = volley.take(decisions, "decision_recorded")["payload"]
        request, result = record["request"], record["result"]
        keys.extend((request["request_id"], record["record_id"], result["result_id"]))
        options = {o["option_id"]: o["payload"] for o in request["options"]}
        require(digest(request) == expected and request["request_id"] == result["request_id"]
                and request["actor_id"] == result["actor_id"] == player
                and request["decision_type"] == result["decision_type"] == kind
                and len(options) == len(request["options"]) and choice in options
                and result["selected_option_id"] == choice, "unexpected decision, actor or option")
        if choice == fresh.SUBMIT:
            same(options, {choice: dict(submission_kind="parameterized")}, "wrong parameterized offer")
        else:
            same(result["payload"], options[choice], "wrong finite result")
        counts[player] += 1
    require(len(decisions) == 1 and decisions[0]["event_type"] == "decision_requested"
            and len(set(keys)) == len(keys) and all(key.strip() for key in keys), "duplicate or missing decisions")
    return counts[viewer]


def deployment(record, effect, player, ids, view, selection):
    request, result = record["request"], record["result"]["payload"]
    proposal = request["payload"]["proposal_request"]
    unit, game = SCOUT[player], view["game_id"]
    order = proposal["model_instance_ids"]
    require(volley.inventory(order, ids) and proposal["actor_id"] == player and proposal["decision_type"] == fresh.PLACE
            and proposal["source_decision_request_id"] == selection["request_id"]
            and proposal["source_decision_result_id"] == selection["result_id"], "wrong deployment source")
    identity = dict(player_id=player, game_id=game, setup_step="deploy_armies", placement_kind="deployment",
                    unit_instance_id=unit, proposal_kind="deployment_placement")
    volley.fields(proposal, identity, "wrong deployment request")
    volley.fields(result, identity, "wrong deployment result")
    # Proposal order fixes the layout. The map and the later path witness may
    # enumerate those same models in different orders.
    starts = dict(zip(order, layout.positions(player, False), strict=True))
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    for model, (x, y) in starts.items():
        point = dict(x_inches=x, y_inches=y - 4 if player == A else y, z_inches=0)
        require(matches(rows[model]["pose"]["position"], point), "wrong Scout endpoint")
    places = [dict(army_id=fresh.ARMY[player], player_id=player, unit_instance_id=unit, model_instance_id=model,
                   pose=layout.pose(x, y, 180 if player == B else 0))
              for model, (x, y) in starts.items()]
    require(proposal["request_id"] == request["request_id"] == result["proposal_request_id"]
            and matches(result["model_placements"], places)
            and effect["game_id"] == game and effect["player_id"] == player and effect["unit_instance_id"] == unit
            and effect["source_decision_record_id"] == record["record_id"]
            and effect["resolution"]["is_valid"] is True and matches(effect["resolution"]["proposal"], result),
            "wrong Scout deployment")
    return starts


def setup(events, viewer, units, turn, view):
    # Allow automatic setup and mission evidence between these public milestones.
    milestones = {"decision_recorded", "deployment_unit_placed", "secondary_missions_revealed",
                  "battle_formations_revealed", "command_points_gained", "command_step_started"}
    queue = deque(e for e in events if e["event_type"] in milestones)
    game = turn["game_id"]
    selections, starts = {}, {}
    for player, kind, _ in fresh.steps(viewer):
        if kind == UNIT:
            break
        if player == B and kind == "select_deployment_unit":
            formations = volley.take(queue, "battle_formations_revealed")["payload"]
            require(formations["game_id"] == game and sorted((s["player_id"], s["unit_instance_id"], s["reserve_kind"])
                    for s in formations["reserve_states"]) == sorted((A, unit, k) for unit, k in fresh.RESERVES.items()),
                    "wrong reserve declarations")
        record = volley.take(queue, "decision_recorded")["payload"]
        if kind == fresh.MISSIONS:
            revealed = volley.take(queue, "secondary_missions_revealed")["payload"]
            require(revealed["game_id"] == game and revealed["choices"] == [
                dict(player_id=p, mode="fixed", fixed_mission_ids=["assassination", "bring_it_down"]) for p in PLAYERS],
                "wrong Fixed missions")
        elif kind == "select_deployment_unit":
            selections[player] = record["result"]
        elif kind == fresh.PLACE:
            effect = volley.take(queue, "deployment_unit_placed")["payload"]
            starts[player] = deployment(record, effect, player, units[SCOUT[player]], view, selections[player])
    gains = [volley.take(queue, "command_points_gained")["payload"] for _ in PLAYERS]
    same(volley.take(queue, "command_step_started")["payload"], dict(turn, phase="command", command_point_gains=gains),
         "wrong first Command step")
    require(not queue, "extra setup events")
    for p, gain in zip(PLAYERS, gains, strict=True):
        tx = gain["transaction"]
        source = dict(player_id=p, source_id="gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-a",
                      source_kind="command_phase_start", battle_round=1)
        same(tx, dict(source, transaction_id=tx["transaction_id"], cap_exempt=True, amount=1), "wrong first CP entry")
        same(gain, dict(source, requested_amount=1, applied_amount=1, status="applied", transaction=tx, capped_reason=None),
             "wrong first CP gain")
    transactions = {gain["player_id"]: gain["transaction"] for gain in gains}
    initial = [dict(row, command_points=1, transactions=[transactions[row["player_id"]]])
               for row in view["public_command_point_ledgers"]]
    return digest(initial), starts[A]


def take(queue, kind):
    return volley.take(queue, kind)["payload"]


def normal_move(queue, movement, action, starts):
    unit = SCOUT[A]
    source = dict(source_decision_request_id=action["request_id"], source_decision_result_id=action["result_id"])
    proposal = take(queue, "decision_requested")["payload"]["proposal_request"]
    request = dict(source, unit_instance_id=unit, request_id=proposal["request_id"], game_id=movement["game_id"],
                   battle_round=movement["battle_round"], phase=movement["phase"],
                   proposal_kind="normal_move", movement_phase_action="normal_move")
    volley.fields(proposal, dict(request, actor_id=A, decision_type=fresh.MOVE), "wrong path request")
    notice = dict(request, active_player_id=movement["active_player_id"], phase_body_status="movement_proposal_required")
    same(take(queue, "movement_proposal_requested"), notice, "wrong proposal notice")
    answer = take(queue, "decision_recorded")["result"]
    ids = [p["model_id"] for p in answer["payload"]["witness"]["model_paths"]]
    require(volley.inventory(ids, starts), "missing or duplicated path")
    paths = [dict(model_id=m, poses=[layout.pose(*starts[m], 0), layout.pose(starts[m][0], starts[m][1] - 4, 0)])
             for m in ids]
    path = dict(unit_instance_id=unit, proposal_request_id=proposal["request_id"], movement_phase_action="normal_move",
                movement_mode="normal", witness=dict(model_paths=paths))
    require(answer["request_id"] == proposal["request_id"] and
            matches(answer["payload"], dict(path, proposal_kind="normal_move")), "wrong submitted path")
    activation = take(queue, "movement_activation_completed")
    expected = dict(movement, **path, request_id=action["request_id"], result_id=action["result_id"],
                    displacement_kind="normal_move", phase_body_status="activation_complete")
    require(matches({k: activation[k] for k in expected}, expected), "wrong public movement")
    batch = activation["transition_batch"]
    require(batch["placements"] == batch["removals"] == [], "unexpected placement or removal")
    by_id = {path["model_id"]: path for path in paths}
    for rows in (batch["displacements"], activation["model_movements"]):
        require(volley.inventory([r["model_instance_id"] for r in rows], ids)
                and all(matches([r["start_pose"], r["end_pose"]], by_id[r["model_instance_id"]]["poses"])
                        for r in rows), "wrong displacement")
    for row in batch["displacements"]:
        require(row["displacement_kind"] == "normal_move" and row["source_phase"] == "movement"
                and row["source_step"] == "move_units"
                and matches(row["path_witness"], dict(model_paths=[by_id[row["model_instance_id"]]])),
                "wrong displacement path")


def move_units(queue, turn, units, starts):
    movement = dict(turn, phase="movement")
    same(take(queue, "movement_phase_entered"), movement, "wrong Movement entry")
    context = dict(movement, source_rule_id=RULE)
    options = {u: dict(unit_instance_id=u, component_unit_instance_ids=[u], model_instance_ids=units[u],
                       unit_location="battlefield" if u == SCOUT[A] else "strategic_reserves")
               for u in (SCOUT[A], DEEP, STRATEGIC)}
    for unit in (SCOUT[A], DEEP, STRATEGIC):
        request = take(queue, "decision_requested")
        same(request["payload"], context, "wrong unit selection context")
        offered = {o["option_id"]: o["payload"] for o in request["options"]}
        same({k: dict(v, model_instance_ids=sorted(v["model_instance_ids"])) for k, v in offered.items()},
             options, "wrong remaining units")
        selection = take(queue, "decision_recorded")["result"]
        selected = dict(context, unit_instance_id=unit, unit_location=options.pop(unit)["unit_location"],
                        request_id=selection["request_id"], result_id=selection["result_id"], phase_body_status="unit_selected")
        same(take(queue, "movement_unit_selected"), selected, "wrong unit selected")
        action = take(queue, "decision_requested")
        same(action["payload"], dict(context, unit_instance_id=unit), "wrong movement action context")
        result = take(queue, "decision_recorded")["result"]
        if unit == SCOUT[A]:
            same(result["payload"], dict(unit_instance_id=unit, movement_phase_action="normal_move", movement_mode="normal"),
                 "wrong Normal Move selection")
            normal_move(queue, movement, result, starts)
        else:
            hold = dict(unit_instance_id=unit, unit_location="strategic_reserves", movement_phase_action=HOLD,
                        movement_inches=0, model_movements=[], witness=None)
            reserve_options = {o["option_id"]: o["payload"] for o in action["options"]}
            expected = {HOLD: hold}
            if "ingress" in reserve_options:
                expected["ingress"] = dict(movement_phase_action="ingress", unit_location="strategic_reserves",
                                           unit_instance_id=unit, reserve_kind=fresh.RESERVES[unit],
                                           reserve_origin="declare_battle_formations")
            same(reserve_options, expected, "wrong reserve options")
            same(result["payload"], hold, "wrong Remain Stationary selection")
            same(take(queue, "movement_activation_completed"), dict(movement, **hold, request_id=result["request_id"],
                 result_id=result["result_id"], phase_body_status="activation_complete"), "wrong stationary activation")
    same(take(queue, "move_units_completed"), dict(movement, step="move_units", phase_body_status="move_units_complete",
         unarrived_reserve_count=2), "wrong end of Movement")


def decline(queue, turn):
    control = take(queue, "end_boundary_objective_control_determined")
    volley.fields(control, dict(game_id=turn["game_id"], battle_round=1, phase="movement",
                  source_rule_id=volley.CONTROL_SOURCE), "wrong Movement boundary")
    end = take(queue, "timing_window_opened")
    opened = take(queue, "reaction_window_opened")
    request = take(queue, "decision_requested")
    payload = request["payload"]
    proposal, window = payload["proposal_request"], payload["reaction_window"]
    ctx, catalog = proposal["context"], proposal["catalog_record"]
    rule = catalog["definition"]
    key = ctx["timing_window_id"]
    require(end["timing_window"]["window_id"].strip() and end["timing_window"]["window_id"] != key
            and key.strip() and proposal["request_id"] == request["request_id"] and proposal["actor_id"] == B
            and proposal["decision_type"] == ow.REACTION and proposal["proposal_kind"] == ow.KIND
            and proposal["effect_selection"] is proposal["target_binding"] is None and catalog["disabled"] is False
            and rule["stratagem_id"] == "fire-overwatch" and rule["handler_id"] == "core:fire-overwatch"
            and type(rule["command_point_cost"]) is int and rule["command_point_cost"] == 1
            and rule["timing"] == dict(phase="movement", trigger_kind="end_phase", timing_window_id=None),
            "wrong Fire Overwatch offer")
    trigger = dict(timing_window_id=key, trigger_window="end_opponent_movement_phase")
    volley.fields(ctx, dict(turn, phase="movement", player_id=B, trigger_kind="end_phase", trigger_payload=trigger),
                  "wrong Overwatch trigger")
    descriptor = dict(descriptor_id="core-fire-overwatch-end-opponent-movement", source_rule_id="core:fire-overwatch",
                      phase="movement", source_step=ow.STEP, trigger_kind="end_phase", metadata=trigger)
    timing = dict(turn, phase="movement", window_id=key, trigger_event_id=None, descriptor=descriptor)
    same(window, dict(timing_window=timing, eligible_player_ids=[B], blocks_parent=True), "wrong reaction window")
    handler = dict(declinable=True, proposal_request=proposal)
    same(payload, dict(handler, handler_payload=handler, reaction_window=window, interrupts_parent=True,
         parent=dict(phase="movement", step=ow.STEP)), "wrong reaction copies")
    volley.fields(opened, dict(request_id=request["request_id"], parent_phase="movement", parent_step=ow.STEP,
                  reaction_window=window), "wrong reaction parent")
    # Reuse the decline checks on the exact event interval through A's issued Shooting request.
    events = [volley.take(queue, kind) for kind in ow.EVENTS]
    same(events[4]["payload"], end, "wrong resumed window")
    shooting = events[-1]["payload"]
    ow.check_history(events, dict(request=request["request_id"], decision=digest(request)),
                     dict(game_id=turn["game_id"], pending_decision=shooting))
    return shooting


def check_events(events, old, view, units):
    count = check_decisions(events, old, view)
    turn = dict(game_id=view["game_id"], active_player_id=A, battle_round=1)
    index = next((i for i, e in enumerate(events) if e["event_type"] == "movement_phase_entered"), None)
    require(index is not None and not any(e["event_type"].startswith(("movement_", "attack_", "shooting_", "stratagem_",
            "reaction_", "command_points_spent", "move_units_")) for e in events[:index]), "unexpected setup events")
    ledgers, starts = setup(events[:index], old["viewer"], units, turn, view)
    queue = deque(events[index:])
    move_units(queue, turn, units, starts)
    shooting = decline(queue, turn)
    volley.fields(shooting["payload"], dict(turn, phase="shooting"), "wrong Shooting context")
    done = skip.completion(turn["game_id"])
    choice = dict(done, submission_kind=skip.COMPLETE)
    same({o["option_id"]: o["payload"] for o in shooting["options"]},
         {SCOUT[A]: dict(unit_instance_id=SCOUT[A]), skip.COMPLETE: choice}, "wrong Shooting choices")
    same(take(queue, "decision_recorded")["result"]["payload"], choice, "wrong skip")
    same(take(queue, "shooting_phase_completion_declared"), done, "wrong explicit completion")
    same(take(queue, "shooting_phase_completed"), dict(done, phase_body_status="complete"), "wrong skipped Scouts")
    # This verifies the entire automatic transition, including B's Command gains,
    # the opening ledgers, the exact five surviving models and the unanswered offer.
    volley.movement(queue, view, dict(old, ledgers=ledgers), dict.fromkeys(units[SCOUT[B]], 2))
    return count


def prepare():
    session = os.environ.get(VARIABLE)
    if session is None:
        with warnings.catch_warnings():
            warnings.simplefilter("error", getpass.GetPassWarning)
            session = getpass.getpass("Disposable Unreal session ID (private): ")
    require(re.fullmatch(fresh.SESSION, session), "expected a disposable Unreal session")
    baseline = {viewer: snapshot(session, viewer, after=False)[0] for viewer in PLAYERS}
    return dict(session_id=session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)


def baseline_for(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    hashes = ("projection", "decision", "roster", "vp")
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(fresh.SESSION, session)
            and os.environ.get(VARIABLE, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "mismatched receipt")
    for viewer, row in baseline.items():
        require(set(row) == {"viewer", "revision", "cursor", *hashes} and row["viewer"] == viewer
                and type(row["revision"]) is int and row["revision"] > 0
                and row["cursor"].strip() and len(row["cursor"]) <= 2048
                and all(re.fullmatch(fresh.SHA, row[k]) for k in hashes), "invalid viewer receipt")
    return session, baseline


def checkpoint(saved):
    # A full turn can outlive Core's 128-revision retention window. Capture
    # the opening events while both original viewer cursors still work.
    session, baseline = baseline_for(saved)
    pages = {}
    for viewer, old in baseline.items():
        meta = fresh.get(viewer, f"/sessions/{session}")
        ow.metadata(meta, session, viewer)
        status = meta["lifecycle_status"]
        require(status["status_kind"] == "waiting_for_decision" and status["actor_id"] == A
                and status["decision_type"] == UNIT, "expected A's unit selection after the Normal Move")
        row = dict(revision=meta["session_revision"], cursor=meta["event_cursor"])
        require(0 < row["revision"] - old["revision"] <= 500, "wrong movement revision")
        events = fresh.history(session, viewer, old, row, meta)
        moves = [e["payload"] for e in events if e["event_type"] == "movement_activation_completed"]
        require(len(moves) == 1 and moves[0]["unit_instance_id"] == SCOUT[A]
                and moves[0]["movement_phase_action"] == "normal_move"
                and sum(e["event_type"] == "movement_unit_selected" for e in events) == 1,
                "expected the Normal Move before either reserve selection")
        pages[viewer] = dict(row, viewer=viewer, events=events)
    return dict(baseline=digest(saved), pages=pages)


def verify(saved, moved=None):
    session, baseline = baseline_for(saved)
    counts = {}
    if moved is not None:
        require(moved["baseline"] == digest(saved) and set(moved["pages"]) == set(PLAYERS),
                "movement checkpoint does not match receipt")
    for viewer, old in baseline.items():
        current, view, units = snapshot(session, viewer, after=True)
        require(0 < current["revision"] - old["revision"] <= 500 and current["projection"] != old["projection"]
                and current["roster"] == old["roster"] and current["vp"] == old["vp"],
                "stale projection or changed roster or VP")
        start = old
        events = []
        if moved is not None:
            start = moved["pages"][viewer]
            events = start["events"]
            require(start["viewer"] == viewer and type(start["revision"]) is int
                    and old["revision"] < start["revision"] < current["revision"]
                    and start["cursor"].strip() and len(start["cursor"]) <= 2048
                    and isinstance(events, list) and len(events) == start["revision"] - old["revision"],
                    "wrong movement checkpoint")
        events = events + fresh.history(session, viewer, start, current, view)
        require(len({e["event_id"] for e in events}) == len(events)
                and all(e["event_id"].strip() and type(e["sequence_number"]) is int and e["sequence_number"] == index
                        for index, e in enumerate(events, old["revision"] + 1)), "event gap or duplicate")
        counts[viewer] = check_events(events, old, view, units)
    # Count each committed player decision once. The started baseline and the
    # client's separate receipt cover start, which is not a player decision.
    require(counts == {A: 15, B: 6}, "wrong number of player decisions")


def main(argv=None):
    parser = fresh.PrivateParser(description=__doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--checkpoint", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args(argv)
    path = args.prepare or args.checkpoint or args.verify
    require(path.is_absolute() and re.fullmatch(r"p4turn494-[0-9a-f]{32}\.json", path.name)
            and path.parent == LOCAL == LOCAL.resolve() and path.resolve() == path, "invalid private receipt path")
    for key in TOKENS.values():
        token = os.environ.get(key, "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        require(not path.exists(), "receipt already exists")
        saved = prepare()
        with path.open("x", encoding="utf-8") as stream:
            json.dump(saved, stream, allow_nan=False)
        print("Both initial views recorded after start. A's first choice is unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        saved = json.loads(path.read_bytes())
        boundary = path.with_suffix(".moved.json")
        require(boundary.resolve() == boundary and not boundary.is_symlink(), "invalid movement file")
        if args.checkpoint:
            require(not boundary.exists(), "movement checkpoint already exists")
            pages = checkpoint(saved)
            with boundary.open("x", encoding="utf-8") as stream:
                json.dump(pages, stream, allow_nan=False)
            print("Both movement histories recorded. Both reserve selections are still unanswered.")
            return
        moved = None
        if boundary.exists():
            require(boundary.is_file() and boundary.stat().st_size <= 20 * 1024 * 1024, "invalid movement file")
            moved = json.loads(boundary.read_bytes())
            require(isinstance(moved, dict), "invalid movement checkpoint")
        verify(saved, moved)
        print("PASS - both histories confirm 21 decisions, A's Normal Move, B's decline, skipped Scouts, "
              "2 CP and 0 VP each, and B's unanswered Movement choice.")


def run(argv=None):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, IndexError,
            EOFError, getpass.GetPassWarning, RuntimeError, OverflowError) as error:
        raise SystemExit(f"P4 fresh turn failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
