"""Read both players' public histories on disposable Core 49.4.0, 127.0.0.1:19159.

After --until-order and two GUI choices, use --record-offer once to capture
the first Rapid Ingress snapshot. Use --offer to check the unchanged offer
and --verify after A declines Rapid Ingress once.
Each takes the absolute private .local/p4match494-<32 lowercase hex>.json.
All modes use player GETs only. Only --record-offer creates a private sidecar.
"""

import http.client
import os
import re
import runpy
from collections import deque
from pathlib import Path
from types import SimpleNamespace

root = next(p for p in Path(__file__).resolve().parents if (p / "WarhammerClient.uproject").is_file())
helpers = root / "tests/migration"
matrix = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p5_matrix494.py")))
hero = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p5_heroic494.py")))
match, late, opening, fresh, ow = matrix.match, matrix.late, matrix.opening, matrix.fresh, matrix.ow
same, fields, digest, take = match.same, match.fields, match.digest, match.take
A, B = PLAYERS = match.PLAYERS
LOCAL = match.LOCAL
ORDER = "resolve_sequencing_order"
FIRE = "gw-11e-core-stratagems:core:fire-overwatch"
RAPID = "gw-11e-core-stratagems:core:rapid-ingress"
DECLINE = dict(submission_kind="decline_stratagem_window")


def require(ok, reason):
    if not ok:
        raise SystemExit(f"Rapid Ingress 49.4 failed - {reason}")


def files(path):
    stages = ("moved", "turn", "a2", "rapid-b2", "rapid-order", "rapid")
    paths = {s: path.with_suffix("." + s + ".json") for s in stages}
    require(path.is_absolute() and path.parent == LOCAL == LOCAL.resolve() and LOCAL.is_dir()
            and re.fullmatch(r"p4match494-[0-9a-f]{32}\.json", path.name)
            and all(p.resolve() == p and not p.is_symlink() for p in (path, *paths.values())),
            "invalid private receipt path")
    return paths


def checkpoint(path):
    paths = files(path)
    saved = opening.read(path, 8192)
    session, _ = match.first.baseline_for(saved)
    moved = opening.read(paths["moved"], 20 * 1024 * 1024)
    turn = opening.read(paths["turn"], 256 * 1024)
    require(turn["baseline"] == moved["baseline"] == digest(saved) and turn["movement"] == digest(moved)
            and set(moved["pages"]) == set(turn["pages"]) == set(PLAYERS), "wrong opening chain")
    a2 = opening.read(paths["a2"], 512 * 1024)
    match.validate(saved, turn, a2, "a2")
    return session, a2


def order(issued, game):
    """Return Core's Fire Overwatch option and each rule's own public context."""
    payload = issued["payload"]
    fields(issued, dict(actor_id=A, decision_type=ORDER), "wrong ordering actor")
    fields(payload, dict(sequencing_model="select_next_participant", secret=False, eligible_tier=3,
           sequencing_source_rule_id="gw-11e-core-sequencing:rules-sequencing",
           previously_selected_participant_ids=[]), "wrong ordering tier")
    scope = match.turn(game, "b2")
    conflict = payload["sequencing_conflict"]
    fields(conflict, dict(game_id=game, active_player_id=B, player_ids=list(PLAYERS),
           sequence_exception_source_id=None), "wrong conflict")
    outer = conflict["timing_window"]
    fields(outer, dict(scope, phase="movement", trigger_event_id=None), "wrong Movement timing")
    fields(outer["descriptor"], dict(source_rule_id="core-rules-lifecycle-timing", source_step="movement",
           phase="movement", trigger_kind="end_phase", metadata=None), "wrong outer timing rule")
    participants = payload["participants"]
    ids = [p["participant_id"] for p in participants]
    options = issued["options"]
    keys = [o["option_id"] for o in options]
    require(issued["request_id"].strip() and conflict["conflict_id"].strip() and outer["window_id"].strip()
            and outer["descriptor"]["descriptor_id"].strip() and len(set(ids)) == len(ids) == 2
            and len(set(keys)) == len(keys) == 2 and all(k.strip() for k in ids + keys)
            and {p["source_rule_id"] for p in participants} == {FIRE, RAPID}, "wrong reaction pair")
    by_rule, contexts = {}, {}
    for participant, option in zip(participants, options, strict=True):
        source = participant["source_rule_id"]
        fields(participant, dict(player_id=A, requirement="optional", origin="player", secret=False),
               "wrong optional participant")
        ctx = participant["payload"]["context"]
        window = ctx["timing_window_id"]
        require(window.strip() and participant["payload"]["catalog_record_id"].strip(), "missing reaction identity")
        expected = dict(scope, phase="movement", trigger_kind="end_phase", timing_window_id=window, player_id=A)
        if source == FIRE:
            expected["trigger_payload"] = dict(timing_window_id=window, trigger_window="end_opponent_movement_phase")
        same(ctx, expected, "wrong ordering context")
        same(option["payload"], dict(sequencing_conflict_id=conflict["conflict_id"], deciding_player_id=A,
             previously_selected_participant_ids=[], remaining_participant_ids=ids,
             selected_participant_id=participant["participant_id"], timing_window=outer), "unbound order choice")
        # Validate the declared option shape. Submit the issued ID only.
        require(option["option_id"] == "next:" + participant["participant_id"], "mismatched participant")
        by_rule[source], contexts[source] = option, ctx
    require(len({outer["window_id"], *(c["timing_window_id"] for c in contexts.values())}) == 3,
            "repeated reaction timing")
    return by_rule[FIRE], contexts


def proposal(issued, ctx):
    """Rapid Ingress omits trigger_payload. The reaction descriptor carries null metadata."""
    identity = dict(actor_id=A, request_id=issued["request_id"], decision_type=ow.REACTION)
    p = issued["payload"]["proposal_request"]
    catalog = p["catalog_record"]
    rule = catalog["definition"]
    fields(catalog, dict(availability_kind="core", detachment_id=None, disabled=False), "wrong catalog")
    fields(rule, dict(name="Rapid Ingress", stratagem_id="rapid-ingress", command_point_cost=1,
           source_id=RAPID, handler_id="core:rapid-ingress", category="strategic_ploy",
           timing=dict(phase="movement", trigger_kind="end_phase", timing_window_id=None)), "wrong rule or CP")
    fields(rule["target_spec"], dict(enumerable=False, target_kind="friendly_unit", target_policy_id="reserves_unit"),
           "wrong target policy")
    require(catalog["record_id"].strip() and issued["request_id"].strip(), "missing proposal identity")
    turn = match.turn(ctx["game_id"], "b2")
    timing = ctx["timing_window_id"]
    same(ctx, dict(turn, phase="movement", player_id=A, trigger_kind="end_phase", timing_window_id=timing),
         "unexpected Rapid Ingress context")
    same(p, dict(identity, context=ctx, catalog_record=catalog, proposal_kind=ow.KIND,
         target_binding=None, effect_selection=None), "wrong unbound proposal")
    descriptor = dict(descriptor_id="core-rapid-ingress-end-movement", source_rule_id="core:rapid-ingress",
                      source_step="move_units", phase="movement", trigger_kind="end_phase", metadata=None)
    window = dict(turn, phase="movement", descriptor=descriptor, window_id=timing, trigger_event_id=None)
    reaction = dict(timing_window=window, eligible_player_ids=[A], blocks_parent=True)
    handler = dict(declinable=True, proposal_request=p)
    payload = dict(handler, handler_payload=handler, interrupts_parent=True, reaction_window=reaction,
                   parent=dict(phase="movement", step=ow.STEP))
    option = dict(option_id=ow.SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    same(issued, dict(identity, payload=payload, options=[option]), "inconsistent Rapid Ingress request")
    return dict(reaction_window=reaction, parent_phase="movement", parent_step=ow.STEP)


def board(view, old, *, arriving=False):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    before = rows.copy()
    units = {u: [] for u in (*match.UNITS[A], *match.UNITS[B])}
    require(len(rows) == 14 and set(view["model_display_by_id"]) == set(rows), "wrong model count")
    for key, row in rows.items():
        unit = row["unit_instance_id"]
        require(unit in units and row["rules_unit_instance_id"] == unit and row["model_instance_id"] == key
                and row["owner_player_id"] == (B if unit == match.SCOUT[B] else A), "wrong model membership")
        units[unit].append(key)
        if unit == match.VEHICLE:
            require(row["state"] == "reserves" and row["pose"] is None
                    and row["state_context"]["reserve_kind"] == "strategic_reserves", "vehicle arrived")
        else:
            require(row["state"] == "placed" and row["pose"] is not None, "missing placement")
        if unit == match.DEEP and arriving:
            before[key] = dict(row, state="reserves", pose=None)
        wounds = 12 if unit == match.VEHICLE else 2
        fields(view["model_display_by_id"][key], dict(visible_status="visible", model_instance_id=key, unit_instance_id=unit,
               starting_wounds=wounds, wounds_remaining=wounds), "unexpected wounds")
    for ids in units.values():
        ids.sort()
    require(digest(units) == old["roster"] and digest(before) == old["board"], "board or roster changed")
    return units


def movement(queue, turn, units, view):
    move = dict(turn, phase="movement")
    remaining = match.UNITS[A].copy()
    for index, unit in enumerate(match.UNITS[A]):
        request = take(queue, "decision_requested") if index else queue[0]["payload"]["request"]
        match.movement_offer(request, move, remaining, units)
        remaining.remove(unit)
        payload, = (o["payload"] for o in request["options"] if o["option_id"] == unit)
        result = opening.answer(queue, request, A, fresh.UNIT, unit, payload)["result"]
        ctx = dict(move, unit_instance_id=unit, source_rule_id=match.first.RULE)
        same(take(queue, "movement_unit_selected"), dict(ctx, unit_location=payload["unit_location"],
             request_id=result["request_id"], result_id=result["result_id"], phase_body_status="unit_selected"),
             "wrong Movement selection")
        action = take(queue, "decision_requested")
        same(action["payload"], ctx, "wrong Movement action")
        if unit == match.DEEP:
            match.ingress(queue, move, unit, action, units[unit],
                          view["battlefield_view"]["authoritative"]["models_by_id"], match.POINTS)
            continue
        hold = dict(unit_instance_id=unit, movement_phase_action=match.first.HOLD, movement_inches=0,
                    model_movements=[], witness=None)
        if unit == match.VEHICLE:
            hold["unit_location"] = "strategic_reserves"
        result = opening.answer(queue, action, A, match.first.ACTION, match.first.HOLD, hold)["result"]
        same(take(queue, "movement_activation_completed"), dict(move, **hold, request_id=result["request_id"],
             result_id=result["result_id"], phase_body_status="activation_complete"), "wrong stationary activation")
    same(take(queue, "move_units_completed"), dict(move, step="move_units", unarrived_reserve_count=1,
         phase_body_status="move_units_complete"), "wrong A reserve count")


def boundary(queue, turn):
    fields(take(queue, "end_boundary_objective_control_determined"), dict(game_id=turn["game_id"], battle_round=2,
           phase="movement", source_rule_id=opening.volley.CONTROL_SOURCE), "wrong Movement boundary")


def shooting(queue, turn):
    same(take(queue, "battle_phase_completed"), dict(turn, completed_phase="movement", next_phase="shooting",
         phase_body_status="move_units_complete"), "wrong Shooting transition")
    opening.window(queue, turn, "start_phase", "shooting", set())
    return take(queue, "decision_requested")


def before_b(session, a2):
    pages = {}
    game = session.removeprefix("session-")
    current, following = match.turn(game, "a2"), match.turn(game, "b2")
    for viewer in PLAYERS:
        old = a2["pages"][viewer]
        row, view, events, _ = match.snapshot(session, viewer, old, "b2")
        units = board(view, old, arriving=True)
        require(sum(e["event_type"] == "decision_recorded" for e in events) == 9, "wrong A2 count")
        queue = match.public_events(events, viewer, current, following)
        require(digest(queue[0]["payload"]["request"]) == old["decision"], "wrong first A2 request")
        movement(queue, current, units, view)
        boundary(queue, current)
        opening.window(queue, current, "end_phase", "movement", set(), lambda: match.decline(queue, current))
        request = shooting(queue, current)
        done, choice = match.shooting(request, current)
        require(set(done["skipped_unit_ids"]) == {match.DEEP, match.SCOUT[A]}, "wrong A shooters")
        opening.answer(queue, request, A, late.UNIT, opening.COMPLETE, choice)
        same(take(queue, "shooting_phase_completion_declared"), done, "wrong Shooting completion")
        same(take(queue, "shooting_phase_completed"), dict(done, phase_body_status="complete"), "wrong skipped units")
        pending = matrix.change_turn(queue, current, following, old, view, units)
        same(pending, fresh.decision(view["pending_decision"]), "wrong B Movement offer")
        require(not queue, "extra A2 events")
        pages[viewer] = row
    return dict(stage="rapid-b2", previous=digest(a2), pages=pages)


def reactions(queue, game, final, *, until_order=False):
    turn = match.turn(game, "b2")
    outer = take(queue, "timing_window_opened")
    requested = take(queue, "decision_requested")
    option, contexts = order(requested, game)
    timing = requested["payload"]["sequencing_conflict"]["timing_window"]
    same(outer, dict(timing_window=timing, resolution_order=["non_mission_rules", "mission_rules"]),
         "wrong sequencing window")
    # Core publishes a boundary notice after issuing this finite ordering request.
    same(take(queue, "turn_end_faction_rule_requested"), dict(turn, phase="movement",
         request_id=requested["request_id"], decision_type=ORDER, actor_id=A), "wrong order notice")
    if until_order:
        require(not queue, "expected unanswered reaction order")
        return requested
    opening.answer(queue, requested, A, ORDER, option["option_id"], option["payload"])
    fire = queue[1]["payload"]["payload"]["proposal_request"]
    same(fire["context"], contexts[FIRE], "Overwatch timing drift")
    fields(fire["catalog_record"]["definition"], dict(source_id=FIRE), "wrong Overwatch source")
    match.decline(queue, turn)
    opened = take(queue, "reaction_window_opened")
    issued = take(queue, "decision_requested")
    parent = proposal(issued, contexts[RAPID])
    fields(opened, dict(parent, request_id=issued["request_id"]), "wrong Rapid Ingress parent")
    if not final:
        require(not queue, "extra events after offer")
        return issued
    require([e["event_type"] for e in queue] == ow.EVENTS, "unexpected response or resumed events")
    record = opening.answer(queue, issued, A, ow.REACTION, ow.SUBMIT, DECLINE)
    same(take(queue, "stratagem_window_declined"), dict(contexts[RAPID], decision_type=ow.REACTION,
         request_id=issued["request_id"], result_id=record["result"]["result_id"]), "wrong free decline")
    for kind in ("reaction_window_resolved", "reaction_parent_resumed"):
        same(take(queue, kind), dict(parent, decision_record=record), "wrong resumed reaction")
    same(take(queue, "timing_window_resolved"), outer, "wrong resolved window")
    pending = shooting(queue, turn)
    fields(pending, dict(actor_id=B, decision_type=late.UNIT), "wrong B Shooting request")
    done, _ = match.shooting(pending, turn)
    require(done["skipped_unit_ids"] == [match.SCOUT[B]] and not queue, "unexpected B Shooting units")
    return pending


def observe(session, b2, final, *, until_order=False, original_order=None):
    require(not until_order or (not final and original_order is None), "conflicting observation stages")
    pages, positions = {}, {}
    game = session.removeprefix("session-")
    actor, kind, phase = (B, late.UNIT, "shooting") if final else (A, ow.REACTION, "movement")
    if until_order:
        kind = ORDER
    decisions = 2 if until_order else 4 + int(final)
    for viewer in PLAYERS:
        old = b2["pages"][viewer]
        meta = fresh.get(viewer, f"/sessions/{session}")
        ow.metadata(meta, session, viewer)
        same(meta["visibility"], dict(role="player", player_id=viewer, delay_revisions=0, omniscient=False,
             may_submit_decision=True, may_mutate_lifecycle=False), "wrong viewer permissions")
        data = fresh.get(viewer, f"/sessions/{session}/projection")
        view, status, rev = data["projection"], meta["lifecycle_status"], meta["session_revision"]
        fields(data, dict(schema_version="session-projection-v10-viewer-identities", session_id=session, game_id=game,
               visibility_role="player", session_revision=rev, projection_state_hash=meta["projection_state_hash"],
               event_cursor=meta["event_cursor"]), "wrong projection")
        fields(view, dict(match.turn(game, "b2"), stage="battle", current_battle_phase=phase, current_setup_step=None,
               viewer_player_id=viewer, viewer_role="player", player_ids=list(PLAYERS), nested_interaction_requests=[],
               public_stratagem_use_records=[], projection_schema="game-view-v14-viewer-identities",
               projection_state_hash=meta["projection_state_hash"]), "wrong battle or viewer")
        request = view["pending_decision"]
        fields(request, dict(schema_version="decision-request-view-v6-viewer-identities", actor_id=actor,
               decision_type=kind, is_parameterized=kind == ow.REACTION), "wrong pending choice")
        fields(status, dict(status_kind="waiting_for_decision", stage="battle", actor_id=actor, decision_type=kind,
               pending_request_id=request["request_id"]), "wrong status")
        require(meta["terminal_reason"] is None and request["request_id"].strip() and old["viewer"] == viewer
                and 0 < rev - old["revision"] <= 128 and meta["event_cursor"] != old["cursor"]
                and digest(view["public_command_point_ledgers"]) == old["cp"]
                and digest(view["public_victory_point_ledgers"]) == old["vp"], "wrong revision, CP or VP")
        for ledgers, field, count in ((view["public_command_point_ledgers"], "command_points", 4),
                                      (view["public_victory_point_ledgers"], "victory_points", 0)):
            require(opening.volley.inventory([r["player_id"] for r in ledgers], PLAYERS)
                    and all(type(r[field]) is int and r[field] == count for r in ledgers), "wrong points")
        if final or until_order:
            require(view["pending_proposal"] is None, "unexpected pending proposal")
        else:
            same(view["pending_proposal"], request["payload"]["proposal_request"], "wrong pending proposal")
            hero.check_descriptor(request["interaction"])
        units = board(view, old)
        models = view["battlefield_view"]["authoritative"]["models_by_id"]
        positions[viewer] = {key: (r["unit_instance_id"], r["state"], r["pose"]) for key, r in models.items()}
        row = dict(viewer=viewer, revision=rev, cursor=meta["event_cursor"], projection=view["projection_state_hash"])
        events = late.event_page(session, viewer, old, row, game)
        used = old["used"] + opening.identities(events) + [digest(request["request_id"])]
        require(len(used) == len(set(used)) and digest(events[0]["payload"]["request"]) == old["decision"]
                and sum(e["event_type"] == "decision_recorded" for e in events) == decisions,
                "wrong count, repeated identity or changed first B2 request")
        queue = deque(events)
        turn = match.turn(game, "b2")
        match.movement(queue, turn, units, view)
        boundary(queue, turn)
        pending = reactions(queue, game, final, until_order=until_order)
        same(fresh.decision(request), pending, "wrong pending decision")
        if original_order is not None:
            # The same issued order must precede both GUI answers in this viewer's history.
            # The saved projection includes the notice that follows the request.
            end, = (i for i, event in enumerate(events, 1) if event["event_type"] == "turn_end_faction_rule_requested"
                    and event["payload"]["decision_type"] == ORDER)
            same(original_order["pages"][viewer], dict(prefix=digest(events[:end]),
                 revision=events[end - 1]["sequence_number"]), "reaction order changed")
        # Bind the exact offer prefix independently for each viewer on every reread.
        prefix = events[:-len(ow.EVENTS)] if final else events
        pages[viewer] = dict(prefix=digest(prefix), revision=prefix[-1]["sequence_number"])
        if not final and not until_order:
            pages[viewer].update(snapshot=digest(row))
    same(positions[A], positions[B], "players disagree on the public board")
    return dict(previous=digest(b2), pages=pages)


def main(argv=None):
    parser = opening.Parser(description=__doc__, allow_abbrev=False)
    modes = parser.add_mutually_exclusive_group(required=True)
    for flag in ("--record-offer", "--offer", "--verify"):
        modes.add_argument(flag, type=Path, action="append")
    args = parser.parse_args(argv)
    paths = args.record_offer or args.offer or args.verify
    tokens = [os.environ.get(match.TOKENS[p], "") for p in PLAYERS]
    require(len(paths) == 1 and len(set(tokens)) == 2 and all(re.fullmatch(r"[!-~]{1,256}", t) for t in tokens),
            "expected one receipt and distinct player credentials")
    path, final = paths[0], bool(args.verify)
    sidecars = files(path)
    if args.record_offer:
        require(not sidecars["rapid"].exists(), "Rapid Ingress offer already recorded")
    session, a2 = checkpoint(path)
    b2 = opening.read(sidecars["rapid-b2"], 512 * 1024)
    require(b2["stage"] == "rapid-b2" and b2["previous"] == digest(a2) and set(b2["pages"]) == set(PLAYERS),
            "wrong B2 receipt chain")
    if args.record_offer:
        original = opening.read(sidecars["rapid-order"], 8192)
        require(original["previous"] == digest(b2) and set(original["pages"]) == set(PLAYERS),
                "wrong order receipt chain")
        current = observe(session, b2, False, original_order=original)
        # opening.save uses exclusive creation after both player histories pass.
        opening.save(sidecars["rapid"], current)
        print("38 decisions. Both histories confirm Overwatch first and a free decline. Rapid Ingress is unanswered.")
        return
    saved = opening.read(sidecars["rapid"], 8192)
    require(saved["previous"] == digest(b2) and set(saved["pages"]) == set(PLAYERS), "wrong receipt chain")
    if final:
        for row in saved["pages"].values():
            require(re.fullmatch(fresh.SHA, row.pop("snapshot")), "missing offer snapshot")
    same(observe(session, b2, final), saved, "changed Rapid Ingress offer or history")
    print("39 decisions. A declined Rapid Ingress. B's Shooting is unanswered." if final else
          "38 decisions. A's Rapid Ingress is unanswered.")
    print("Both histories checked. 13 models placed, vehicle in reserve, 4 CP and 0 VP each.")


def run(argv=None):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, KeyError, IndexError, TypeError, AttributeError,
            RuntimeError, ValueError, OverflowError) as error:
        raise SystemExit(f"Rapid Ingress observer failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
