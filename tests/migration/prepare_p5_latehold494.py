"""Read A's round-two Hold fire in an Unreal-created Fixed game on Core 49.4.0.

Use prepare_p4_match494.py through --a2, then this reader with the same absolute
.local/p4match494-<32 lowercase hex>.json path. Run --shoot before A chooses
a shooter and --declaration before confirming Hold fire. Repeat --declaration
to check a read-only review. Run --verify before another shooter is selected.
Only GET player endpoints at 127.0.0.1:19159. Keep all receipts private.
"""

import http.client
import os
import re
import runpy
from collections import deque
from pathlib import Path
from types import SimpleNamespace
from urllib.parse import urlencode

root = next(p for p in Path(__file__).resolve().parents if (p / "WarhammerClient.uproject").is_file())
match = SimpleNamespace(**runpy.run_path(str(root / "tests/migration/prepare_p4_match494.py")))
opening, fresh, ow = match.opening, match.fresh, match.ow
digest, same, fields, take = match.digest, match.same, match.fields, match.take
squad = opening.volley.squad
LOCAL = match.LOCAL
A, B = PLAYERS = match.PLAYERS
SCOUT, TARGET = match.SCOUT[A], match.SCOUT[B]
UNIT, TYPE, DECLARE = ow.shoot.UNIT, ow.shoot.TYPE, squad.use.DECLARE
COUNTS = dict(a2=25, shoot=34, declaration=36, verify=37)
STAGES = tuple(COUNTS)[1:]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Hold fire failed - {reason}")


def event_page(session, viewer, old, current, game):
    # Each interval ends at the same player's projection, including its opaque cursor.
    query = urlencode(dict(cursor=old["cursor"], limit=500))
    delta = fresh.get(viewer, f"/sessions/{session}/events?{query}")
    fields(delta, dict(schema_version="event-delta-v6-viewer-identities", session_id=session, game_id=game,
           visibility_role="player", supplied_cursor=old["cursor"], next_cursor=current["cursor"],
           from_revision=old["revision"], to_revision=current["revision"], projection_state_hash=current["projection"],
           resync_required=False, resync_reason=None, has_more=False), "wrong or incomplete player history")
    events = delta["events"]
    require(isinstance(events, list) and len(events) == current["revision"] - old["revision"]
            and all(type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, old["revision"] + 1)), "missing or reordered events")
    return events


def snapshot(session, viewer, old, stage, *, kinds=None):
    meta = fresh.get(viewer, f"/sessions/{session}")
    ow.metadata(meta, session, viewer)
    same(meta["visibility"], dict(role="player", player_id=viewer, delay_revisions=0, omniscient=False,
         may_submit_decision=True, may_mutate_lifecycle=False), "wrong player permissions")
    data = fresh.get(viewer, f"/sessions/{session}/projection")
    view, status = data["projection"], meta["lifecycle_status"]
    revision, cursor = meta["session_revision"], meta["event_cursor"]
    require(0 < revision - old["revision"] <= 500 and cursor != old["cursor"] and len(cursor) <= 2048
            and data["schema_version"] == "session-projection-v10-viewer-identities"
            and data["session_id"] == session and data["visibility_role"] == "player"
            and data["game_id"] == view["game_id"] == meta["game_id"]
            and type(data["session_revision"]) is int and data["session_revision"] == revision
            and data["event_cursor"] == cursor and view["projection_state_hash"] != old["projection"]
            and view["projection_state_hash"] == data["projection_state_hash"] == meta["projection_state_hash"]
            and view["projection_schema"] == "game-view-v14-viewer-identities" and view["viewer_role"] == "player"
            and view["viewer_player_id"] == viewer and view["player_ids"] == list(PLAYERS),
            "wrong session, viewer or revision")
    fields(view, dict(stage="battle", battle_round=2, current_battle_phase="shooting", current_setup_step=None,
           active_player_id=A, nested_interaction_requests=[], public_stratagem_use_records=[]), "wrong battle state")
    request = view["pending_decision"]
    if kinds is None:
        kinds = (DECLARE if stage == "declaration" else UNIT,)
    kind = request["decision_type"]
    require(kind in kinds, "wrong pending decision")
    proposing = kind == DECLARE
    require(meta["terminal_reason"] is None and status["status_kind"] == "waiting_for_decision"
            and status["stage"] == "battle" and status["actor_id"] == request["actor_id"] == A
            and status["decision_type"] == request["decision_type"] == kind
            and status["pending_request_id"] == request["request_id"] and request["request_id"].strip()
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is proposing and (view["pending_proposal"] is not None) is proposing,
            "wrong pending decision")
    ui = request["interaction"]
    require(ui["schema_version"] == "interaction-descriptor-v2-variants"
            and ui["constraints"]["candidate_option_ids"] == [o["option_id"] for o in request["options"]],
            "wrong interactive inventory")
    for ledgers, key, field, balance in ((view["public_command_point_ledgers"], "cp", "command_points", 3),
                                         (view["public_victory_point_ledgers"], "vp", "victory_points", 0)):
        require(opening.volley.inventory([r["player_id"] for r in ledgers], PLAYERS)
                and all(type(r[field]) is int and r[field] == balance and len(r["transactions"]) == balance
                        for r in ledgers) and digest(ledgers) == old[key], "changed CP or VP")
    # The match helper's first post-arrival board comparison restores just
    # the reserve states for comparison with the before-Movement checkpoint.
    units = match.board(view, old, "b2" if stage == "shoot" else stage)
    display = view["model_display_by_id"]
    require(len(display) == 14, "wrong model count")
    for unit, models in units.items():
        sheet = {match.VEHICLE: "core-vehicle-monster", match.DEEP: "core-deep-strike-unit"}.get(
            unit, "core-intercessor-like-infantry")
        require(view["unit_display_by_id"][unit]["datasheet_id"] == sheet
                and all(display[m]["datasheet_id"] == sheet for m in models), "wrong datasheet")
    row = dict(viewer=viewer, revision=revision, cursor=cursor, projection=view["projection_state_hash"],
               decision=digest(fresh.decision(request)), board=opening.board(view), display=digest(display),
               roster=old["roster"], cp=old["cp"], vp=old["vp"])
    events = event_page(session, viewer, old, row, view["game_id"])
    used = old["used"] + opening.identities(events)
    require(digest(request["request_id"]) not in used and len(used) == len(set(used)),
            "repeated request, result, record or event")
    require(events[0]["event_type"] == "decision_recorded"
            and digest(events[0]["payload"]["request"]) == old["decision"], "wrong first answer")
    return dict(row, used=used), view, units, deque(events)


def shooters(queue, view, phase, expected):
    issued = take(queue, "decision_requested")
    request = view["pending_decision"]
    same(issued, fresh.decision(request), "wrong outstanding Shooting request")
    ui = request["interaction"]
    require(ui["submission_kind"] == "finite" and ui["interaction_kind"] == "entity_selection"
            and ui["proposal_kind"] is None and ui["selected_entity_ids"] == []
            and ui["constraints"]["entity_kinds"] == ["unit"],
            "wrong shooter selection descriptor")
    same(issued["payload"], phase, "wrong Shooting context")
    choices = {o["option_id"]: o["payload"] for o in issued["options"]}
    finish = choices.pop(opening.COMPLETE)
    require(len(issued["options"]) == len(choices) + 1 and set(choices) == set(expected)
            and all(payload == dict(unit_instance_id=unit) for unit, payload in choices.items()),
            "wrong remaining shooters")
    same(finish, dict(phase, submission_kind=opening.COMPLETE, skipped_unit_ids=list(choices),
         phase_body_status="shooting_phase_complete"), "wrong Shooting completion option")
    return list(choices)


def arrivals(queue, view, units, phase, points):
    turn = match.turn(view["game_id"], "a2")
    match.movement(queue, turn, units, view, points=points)
    fields(take(queue, "end_boundary_objective_control_determined"), dict(game_id=turn["game_id"], phase="movement",
           battle_round=2, source_rule_id=opening.volley.CONTROL_SOURCE), "wrong Movement boundary")
    seen = set()
    opening.window(queue, turn, "end_phase", "movement", seen, lambda: match.decline(queue, turn))
    same(take(queue, "battle_phase_completed"), dict(turn, completed_phase="movement", next_phase="shooting",
         phase_body_status="move_units_complete"), "wrong Movement transition")
    opening.window(queue, turn, "start_phase", "shooting", seen)
    return shooters(queue, view, phase, match.UNITS[A])


def blocked(proposal, model, candidate, targets, counts):
    fields(candidate, dict(is_legal=False, violation_code="not_visible", observer_model_id=model,
           shooting_types=[], targeting_rule_ids=[]), "expected a blocked rifle")
    squad.snap.sight(proposal, model, candidate, targets, counts, visible=False)
    same(candidate["line_of_sight_witness"]["visible_model_ids"], [], "unexpected visible model")


def rifles(p, view, units, counts_by_pose=squad.COUNTS):
    # The opening Scout positions match the four-rifle Normal fixture.
    # Join candidates by each viewer's issued copy, never by array index.
    weapons, candidates = p["available_weapons"], p["target_candidates"]
    by_copy = {c["weapon_instance_id"]: c for c in candidates}
    require(len(weapons) == len(candidates) == len(by_copy) == 5
            and set(by_copy) == {w["weapon_instance_id"] for w in weapons}
            and {w["model_instance_id"] for w in weapons} == set(units[SCOUT]), "wrong Scout inventory")
    public = {}
    for weapon in weapons:
        model, key = weapon["model_instance_id"], weapon["weapon_instance_id"]
        profile, candidate = weapon["weapon_profile"], by_copy[key]
        require(key.strip() and weapon["wargear_id"] == "core-bolt-rifle"
                and weapon["weapon_profile_id"] == profile["profile_id"] == squad.snap.RIFLE
                and weapon.get("firing_deck_source_unit_instance_id") is None
                and weapon.get("firing_deck_source_model_instance_id") is None, "wrong physical rifle")
        fields(profile, dict(attack_profile=dict(fixed_attacks=2, dice_expression=None),
               range_profile=dict(kind="distance", distance_inches=24)), "wrong Scout rifle profile")
        binding = dict(source_request_id=p["request_id"], weapon_instance_id=key,
                       target_profiles=[dict(target_unit_instance_id=TARGET, weapon_profile=profile)])
        fields(candidate, dict(attacker_unit_instance_id=SCOUT, target_unit_instance_id=TARGET,
               weapon_profile_id=squad.snap.RIFLE, visibility_cache_key=p["visibility_cache_key"],
               weapon_ability_selection_context=binding, required_weapon_ability_selections=[], hit_roll_modifier=0),
               "wrong target, weapon context or visibility")
        point = view["battlefield_view"]["authoritative"]["models_by_id"][model]["pose"]["position"]
        counts = counts_by_pose[(point["x_inches"], point["y_inches"])]
        if counts is None:
            fields(candidate, dict(is_legal=False, violation_code="out_of_range", shooting_types=[],
                   observer_model_id=None, line_of_sight_witness=None, target_visible_model_ids=[],
                   target_in_range_model_ids=[]), "wrong unavailable rifle")
        elif not counts[0]:
            blocked(p, model, candidate, units[TARGET], counts)
        else:
            fields(candidate, dict(is_legal=True, violation_code=None, shooting_types=["normal"],
                   observer_model_id=model), "wrong eligible rifle")
            squad.snap.sight(p, model, candidate, units[TARGET], counts)
        public[model] = [profile, candidate["is_legal"], sorted(candidate["target_visible_model_ids"]),
                         sorted(candidate["target_in_range_model_ids"]), candidate["targeting_rule_ids"]]
    expected = sum(bool(counts and counts[0]) for counts in counts_by_pose.values())
    require(sum(row[1] for row in public.values()) == expected, "wrong number of eligible rifles")
    return public


def normal_offer(queue, phase, shooter):
    unit = dict(phase, unit_instance_id=shooter)
    chosen = opening.answer(queue, queue[0]["payload"]["request"], A, UNIT, shooter, dict(unit_instance_id=shooter))["result"]
    same(take(queue, "shooting_unit_selected"), dict(unit, request_id=chosen["request_id"],
         result_id=chosen["result_id"], phase_body_status="unit_selected"), "wrong shooter selection")
    source = dict(unit, source_decision_request_id=chosen["request_id"], source_decision_result_id=chosen["result_id"])
    types = take(queue, "decision_requested")
    context = dict(source, legal_shooting_types=["normal"])
    same(types["payload"], context, "wrong Shooting type context")
    require([o["option_id"] for o in types["options"]] == ["normal"], "wrong Shooting types")
    same(take(queue, "shooting_type_selection_requested"), dict(context, request_id=types["request_id"]),
         "wrong Shooting type request")
    return source, types


def select_normal(queue, phase, shooter):
    unit = dict(phase, unit_instance_id=shooter)
    source, types = normal_offer(queue, phase, shooter)
    answer = opening.answer(queue, types, A, TYPE, "normal", dict(source, shooting_type="normal", submission_kind=TYPE))
    same(take(queue, "shooting_type_selected"), dict(unit, shooting_type="normal", request_id=types["request_id"],
         result_id=answer["result"]["result_id"], phase_body_status="shooting_type_selected"), "wrong Normal selection")
    return source, answer["result"]


def declaration(queue, view, units, phase, counts):
    source, _ = select_normal(queue, phase, SCOUT)
    request, p = view["pending_decision"], view["pending_proposal"]
    same(take(queue, "decision_requested"), fresh.decision(request), "wrong declaration request")
    same(request["payload"], dict(proposal_request=p, request_context=None, nested_interaction_requests=[]),
         "wrong declaration copy")
    offer = dict(source, request_id=request["request_id"], selected_shooting_type="normal")
    fields(p, dict(offer, actor_id=A, decision_type=DECLARE, proposal_kind="shooting_declaration",
           firing_deck_value=None, shooting_weapon_selection_limits=[]), "wrong declaration source")
    option, = request["options"]
    ui = request["interaction"]
    variant, = ui["submission_variants"]
    limits = ui["constraints"]
    require(option["option_id"] == ow.SUBMIT and option["payload"] == dict(submission_kind="parameterized")
            and ui["submission_kind"] == "parameterized" and ui["selected_entity_ids"] == [SCOUT]
            and ui["interaction_kind"] == variant["interaction_kind"] == "weapon_allocation_matrix"
            and ui["proposal_kind"] == variant["variant_id"] == p["proposal_kind"]
            and ui["required_inputs"] == variant["required_inputs"] == ["weapon_allocations", "target_allocations"]
            and limits["entity_kinds"] == ["attacking_model", "weapon_instance", "target_unit"]
            and limits["proposal_schema_ref"] == variant["proposal_schema_ref"] == squad.snap.SCHEMA
            and limits["submission_schema_ref"] == "parameterized-submission.schema.json"
            and p["visibility_cache_key"].strip() and p["ruleset_descriptor_hash"].strip()
            and p.get("targetless_weapon_candidates", []) == [], "wrong Normal allocation matrix")
    same(take(queue, "shooting_declaration_requested"), dict(offer, available_weapon_count=5,
         target_candidate_count=5, visibility_cache_key=p["visibility_cache_key"]), "wrong declaration notice")
    return rifles(p, view, units, counts)


def hold(queue, view, phase):
    require(len(queue) == 5, "expected exactly five events after Hold fire")
    record = take(queue, "decision_recorded")
    request, result = record["request"], record["result"]
    p = request["payload"]["proposal_request"]
    key = request["request_id"]
    keys = ("proposal_kind", "battle_round", "unit_instance_id", "source_decision_request_id",
            "source_decision_result_id", "visibility_cache_key")
    body = dict({k: p[k] for k in keys}, proposal_request_id=key, player_id=A, firing_deck_selection=None, declarations=[])
    ids = dict(request_id=key, result_id=result["result_id"])
    same(result, dict(ids, actor_id=A, decision_type=DECLARE, selected_option_id=ow.SUBMIT, payload=body),
         "expected one empty Scout declaration")
    same(take(queue, "shooting_declaration_accepted"), dict(phase, **ids, unit_instance_id=SCOUT, proposal_request_id=key,
         visibility_cache_key=p["visibility_cache_key"], attack_pools=[], weapons_without_attacks=[],
         one_shot_weapon_use_records=[], ranged_attack_history_record=None, ineligible_unit_instance_ids=[],
         phase_body_status="declaration_accepted"), "unexpected attack, expenditure or declaration identity")
    participants = take(queue, "attack_sequence_models_attacked")
    sequence = dict(sequence_id=participants["sequence_id"], attacking_unit_instance_id=SCOUT)
    require(sequence["sequence_id"].strip(), "missing attack sequence identity")
    same(participants, dict(phase, **sequence, attack_phase="shooting", model_instance_ids=[]), "unexpected participants")
    same(take(queue, "attack_sequence_completed"), dict(sequence, attacker_player_id=A), "wrong empty sequence")
    return shooters(queue, view, phase, [match.VEHICLE, match.DEEP])


def validate(previous, current, stage, *, counts=COUNTS):
    require(set(current) == {"previous", "stage", "pages"} and current["stage"] == stage
            and current["previous"] == digest(previous) and set(current["pages"]) == set(PLAYERS),
            "wrong checkpoint chain")
    count = counts[stage] - counts[previous["stage"]]
    for viewer, row in current["pages"].items():
        old = previous["pages"][viewer]
        hashes = ("decision", "board", "projection", "roster", "display", "cp", "vp")
        require(set(row) == {"viewer", "revision", "cursor", "used", *hashes} and row["viewer"] == viewer
                and type(row["revision"]) is int and 0 < row["revision"] - old["revision"] <= 500
                and row["cursor"].strip() and row["cursor"] != old["cursor"] and len(row["cursor"]) <= 2048
                and all(re.fullmatch(fresh.SHA, row[k]) for k in hashes)
                and row["projection"] != old["projection"] and row["decision"] != old["decision"]
                and all(row[k] == old[k] for k in ("roster", "cp", "vp"))
                and (stage == "shoot" or (row["board"] == old["board"] and row["display"] == old["display"])),
                "wrong viewer, cursor, models or ledgers")
        # Each visible event contributes one identity. Each decision record
        # also contributes its record, request and result identities.
        used = row["used"]
        expected = len(old["used"]) + row["revision"] - old["revision"] + 3 * count
        require(isinstance(used, list) and len(used) == len(set(used)) == expected
                and used[:len(old["used"])] == old["used"] and all(re.fullmatch(fresh.SHA, k) for k in used),
                "wrong decision count or repeated identity")


def observe(session, previous, stage, *, points=match.POINTS, counts=squad.COUNTS):
    pages, facts = {}, {}
    for viewer in PLAYERS:
        row, view, units, queue = snapshot(session, viewer, previous["pages"][viewer], stage)
        phase = dict(match.turn(view["game_id"], "a2"), phase="shooting")
        if stage == "shoot":
            choices = arrivals(queue, view, units, phase, points)
        elif stage == "declaration":
            choices = declaration(queue, view, units, phase, counts)
        else:
            choices = hold(queue, view, phase)
        require(not queue, "extra events after the pending choice")
        pages[viewer] = row
        models = view["battlefield_view"]["authoritative"]["models_by_id"]
        # Compare public physical facts, never two viewers' aliases or cursors.
        facts[viewer] = [choices, {m: [r["unit_instance_id"], r["owner_player_id"], r["pose"]]
                                  for m, r in models.items()}]
    same(facts[A], facts[B], "players disagree on public positions, rifles or shooters")
    current = dict(stage=stage, previous=digest(previous), pages=pages)
    validate(previous, current, stage)
    return current


def main(argv=None, *, points=match.POINTS, counts=squad.COUNTS):
    parser = opening.Parser(description=__doc__, allow_abbrev=False)
    modes = parser.add_mutually_exclusive_group(required=True)
    for name in STAGES:
        modes.add_argument("--" + name, type=Path)
    stage, path = next((k, v) for k, v in vars(parser.parse_args(argv)).items() if v is not None)
    files = {s: path.with_suffix(f".{s}.json") for s in ("moved", "turn", "a2")}
    files.update({s: path.with_suffix(f".late-{s}.json") for s in ("shoot", "declaration")})
    require(path.is_absolute() and path.parent == LOCAL == LOCAL.resolve()
            and re.fullmatch(r"p4match494-[0-9a-f]{32}\.json", path.name)
            and all(p.resolve() == p and not p.is_symlink() for p in (path, *files.values())),
            "invalid private receipt path")
    tokens = [os.environ.get(match.TOKENS[p], "") for p in PLAYERS]
    require(len(set(tokens)) == 2 and all(re.fullmatch(r"[!-~]{1,256}", t) for t in tokens), "invalid credentials")
    if stage == "shoot":
        require(not files["shoot"].exists() and not files["declaration"].exists(), "checkpoint already exists")
    saved = opening.read(path, 8192)
    session, _ = match.first.baseline_for(saved)
    moved = opening.read(files["moved"], 20 * 1024 * 1024)
    turn = opening.read(files["turn"], 256 * 1024)
    require(turn["baseline"] == moved["baseline"] == digest(saved) and turn["movement"] == digest(moved)
            and set(turn["pages"]) == set(moved["pages"]) == set(PLAYERS), "wrong opening receipts")
    previous = opening.read(files["a2"], 512 * 1024)
    match.validate(saved, turn, previous, "a2")
    for name in STAGES[:STAGES.index(stage)]:
        checkpoint = opening.read(files[name], 512 * 1024)
        validate(previous, checkpoint, name)
        previous = checkpoint
    current = observe(session, previous, stage, points=points, counts=counts)
    if stage == "verify":
        print("PASS - both histories confirm 37 decisions, five events after Hold fire, no attacks, "
              "14 undamaged models, 3 CP and 0 VP each. The vehicle and Deep Strike unit can still shoot.")
        return
    if stage == "declaration" and files[stage].exists():
        same(current, opening.read(files[stage], 512 * 1024), "declaration changed during review")
    else:
        opening.save(files[stage], current)
    print(f"Both histories confirm {COUNTS[stage]} decisions. A's choice is unanswered.")


def run(argv=None):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, IndexError,
            RuntimeError, OverflowError) as error:
        raise SystemExit(f"P5 Hold fire failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
