"""A's first reserve shot on dedicated Core 49.4.0 at 127.0.0.1:19159.

Use --prepare once with a fresh absolute .local/p4match494-<32 lowercase hex>.json
receipt. Keep all eight files private. Reopen as A. Use --offer before confirming
one carbine at (1, 32), then --verify with the first hit offer unanswered. Specify
--bearer-y 34 or 36 on verification for a different bearer. Use --vehicle on all
three commands for a separate game with the cannon. Only --prepare sends commands.
Never resume or retry a mutation.
"""

import hashlib
import http.client
import json
import re
import runpy
from functools import partial
from pathlib import Path
from time import monotonic
from types import SimpleNamespace

split = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_split494.py"))))
setup, matrix, match, late, opening = split.setup, split.matrix, split.match, split.late, split.opening
snap, order, fresh = matrix.snap, matrix.volley.order, matrix.fresh
same, fields, take, digest = matrix.same, matrix.fields, matrix.take, matrix.digest
A, B = PLAYERS = matrix.PLAYERS
DEEP, VEHICLE, TARGET = match.DEEP, match.VEHICLE, match.SCOUT[B]
GEAR = {DEEP: "core-drop-carbine", VEHICLE: "core-heavy-cannon"}
RANGED = {(1, 32): 5, (1, 34): 4, (1, 36): 2, (7, 57): 5}
COUNTS = {"verify": 37, "carbine": 39, "cannon": 39}
PREFIX = "p5reserve494-"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 reserve shooting failed - {reason}")


def phase(view):
    return dict(match.turn(view["game_id"], "a2"), phase="shooting")


def profile_for(unit):
    core = setup.core
    raw = (core.ROOT / "Content/RuntimeData/Core" / core.PIN / "session-create.json").read_bytes()
    require(hashlib.sha256(raw).hexdigest() == core.FIXTURE_SHA256, "wrong creation fixture")
    items = json.loads(raw)["config"]["army_catalog"]["wargear"]
    gear, = (row for row in items if row["wargear_id"] == GEAR[unit])
    profile, = gear["weapon_profiles"]
    return profile


def position(view, model):
    point = view["battlefield_view"]["authoritative"]["models_by_id"][model]["pose"]["position"]
    return point["x_inches"], point["y_inches"]


def inventory(view, units, unit, proposal):
    # Join by each viewer's physical copy. Only public positions and the
    # corresponding target facts are compared between the two histories.
    weapons, candidates = proposal["available_weapons"], proposal["target_candidates"]
    by_copy = {c["weapon_instance_id"]: c for c in candidates}
    points = split.POINTS[unit]
    require(len(weapons) == len(candidates) == len(by_copy) == len(points)
            and {w["weapon_instance_id"] for w in weapons} == set(by_copy)
            and {w["model_instance_id"] for w in weapons} == set(units[unit]), "wrong reserve weapon inventory")
    profile = profile_for(unit)
    facts = {}
    for weapon in weapons:
        model, key = weapon["model_instance_id"], weapon["weapon_instance_id"]
        require(key.strip() and weapon["wargear_id"] == GEAR[unit] and weapon["weapon_profile_id"] == profile["profile_id"]
                and weapon.get("firing_deck_source_model_instance_id") is None
                and weapon.get("firing_deck_source_unit_instance_id") is None, "wrong physical weapon")
        same(weapon["weapon_profile"], profile, "wrong weapon profile")
        candidate = by_copy[key]
        context = dict(source_request_id=proposal["request_id"], weapon_instance_id=key,
                       target_profiles=[dict(target_unit_instance_id=TARGET, weapon_profile=profile)])
        fields(candidate, dict(attacker_unit_instance_id=unit, weapon_profile_id=profile["profile_id"],
               target_unit_instance_id=TARGET, weapon_ability_selection_context=context, hit_roll_modifier=0,
               required_weapon_ability_selections=[], observer_model_id=model, shooting_types=["normal"],
               visibility_cache_key=proposal["visibility_cache_key"], is_legal=True, violation_code=None),
               "wrong reserve candidate")
        seen, ranged = candidate["target_visible_model_ids"], candidate["target_in_range_model_ids"]
        rules = candidate["targeting_rule_ids"]
        require(seen and ranged and rules in ([], ["core-rules:benefit-of-cover"]), "unexpected visibility or rules")
        point = position(view, model)
        snap.sight(proposal, model, candidate, units[TARGET], (len(seen), RANGED[point]))
        same(seen, candidate["line_of_sight_witness"]["visible_model_ids"], "wrong visible models")
        facts[point] = (sorted(position(view, m) for m in seen), sorted(position(view, m) for m in ranged), rules)
    require(set(facts) == set(points), "wrong reserve bearer positions")
    return [facts[point] for point in points]


def declaration(queue, view, units, unit):
    turn = phase(view)
    source, result = late.select_normal(queue, turn, unit)
    request, proposal = view["pending_decision"], view["pending_proposal"]
    if request["decision_type"] == late.UNIT:
        same(take(queue, "shooting_without_attacks_completed"), dict(source, player_id=A, shooting_type="normal",
             type_request_id=result["request_id"], type_result_id=result["result_id"], out_of_phase=False,
             firing_deck_embarked_unit_instance_ids=[]), "wrong automatic completion")
        late.shooters(queue, view, turn, [DEEP if unit == VEHICLE else VEHICLE])
        return None
    same(take(queue, "decision_requested"), fresh.decision(request), "wrong pending declaration")
    same(request["payload"], dict(proposal_request=proposal, request_context=None, nested_interaction_requests=[]),
         "wrong proposal copy")
    offer = dict(source, request_id=request["request_id"], selected_shooting_type="normal")
    fields(proposal, dict(offer, actor_id=A, decision_type=late.DECLARE, proposal_kind="shooting_declaration",
           firing_deck_value=None, shooting_weapon_selection_limits=[]), "wrong reserve declaration")
    option, = request["options"]
    require(option["option_id"] == setup.ow.SUBMIT and option["payload"] == dict(submission_kind="parameterized")
            and proposal["visibility_cache_key"].strip() and proposal["ruleset_descriptor_hash"].strip()
            and proposal.get("targetless_weapon_candidates", []) == [], "wrong declaration option")
    matrix.reply.matrix(request, unit, [setup.ow.SUBMIT], finite=False)
    count = len(split.POINTS[unit])
    same(take(queue, "shooting_declaration_requested"), dict(offer, available_weapon_count=count,
         target_candidate_count=count, visibility_cache_key=proposal["visibility_cache_key"]), "wrong weapon count")
    return inventory(view, units, unit, proposal)


def observe(session, hold, unit, *, selected=None):
    facts, pages, histories = {}, {}, {}
    stage = "carbine" if unit == DEEP else "cannon"
    for viewer in PLAYERS:
        old = hold["pages"][viewer]
        row, view, units, queue = late.snapshot(session, viewer, old, stage, kinds=(late.DECLARE, late.UNIT))
        if viewer == A and selected is not None:
            same(list(queue)[:len(selected)], selected, "changed history before Normal")
        histories[viewer] = digest([row, view, list(queue)])
        facts[viewer] = declaration(queue, view, units, unit)
        require(not queue, "extra events after selecting Normal")
        pages[viewer] = row
    same(facts[A], facts[B], "players disagree on the reserve declaration")
    require(facts[A] is not None, "both histories show automatic completion without attacks after Normal")
    checkpoint = dict(previous=digest(hold), stage=stage, pages=pages)
    late.validate(hold, checkpoint, stage, counts=COUNTS)
    return dict(checkpoint=checkpoint, histories=histories)


def select(session, hold, unit, deadline):
    # Match the checked Hold request before using only A's current authority.
    old = hold["pages"][A]
    revision, view, key = setup.current(session, A, late.UNIT, unit, {}, set())
    request = view["pending_decision"]
    require(revision == old["revision"] and view["projection_state_hash"] == old["projection"]
            and digest(fresh.decision(request)) == old["decision"] and view["pending_proposal"] is None,
            "changed shooter choice")
    selected, = (o for o in request["options"] if o["option_id"] == unit)
    same(selected["payload"], dict(unit_instance_id=unit), "wrong shooter identity")

    def submit(rev, issued, option):
        require(monotonic() < deadline, "setup timed out")
        setup.ow.command(session, A, rev, dict(submission_kind="finite_option", option_id=option["option_id"]),
                         issued, prefix=PREFIX)

    submit(revision, key, selected)
    row, view, _, events = late.snapshot(session, A, old, "type", kinds=(late.TYPE,))
    prefix = list(events)
    source, types = late.normal_offer(events, phase(view), unit)
    same(types, fresh.decision(view["pending_decision"]), "changed Normal choice")
    normal, = types["options"]
    require(not events and types["actor_id"] == A and types["decision_type"] == late.TYPE,
            "unexpected selection history")
    same(normal["payload"], dict(source, shooting_type="normal", submission_kind=late.TYPE), "wrong Normal source")
    submit(row["revision"], types["request_id"], normal)
    return prefix


def accepted(queue, view, unit, bearer):
    record = take(queue, "decision_recorded")
    request, result = record["request"], record["result"]
    proposal = request["payload"]["proposal_request"]
    # The first event's request digest already binds the checked proposal.
    weapon, = (w for w in proposal["available_weapons"] if position(view, w["model_instance_id"]) == bearer)
    key = weapon["weapon_instance_id"]
    target, = (c for c in proposal["target_candidates"] if c["weapon_instance_id"] == key)
    shot = dict(attacker_model_instance_id=weapon["model_instance_id"], weapon_instance_id=key,
                weapon_profile_id=weapon["weapon_profile_id"], wargear_id=weapon["wargear_id"],
                target_unit_instance_id=TARGET, shooting_type="normal", selected_weapon_ability_ids=[],
                firing_deck_source_model_instance_id=None, firing_deck_source_unit_instance_id=None)
    keys = ("proposal_kind", "battle_round", "unit_instance_id", "source_decision_request_id",
            "source_decision_result_id", "visibility_cache_key")
    body = dict({k: proposal[k] for k in keys}, proposal_request_id=request["request_id"], player_id=A,
                firing_deck_selection=None, declarations=[shot])
    ids = dict(request_id=request["request_id"], result_id=result["result_id"])
    same(result, dict(ids, actor_id=A, decision_type=late.DECLARE, selected_option_id=setup.ow.SUBMIT, payload=body),
         "wrong bearer, weapon or target")
    profile = weapon["weapon_profile"]
    facts = ("target_visible_model_ids", "target_in_range_model_ids", "hit_roll_modifier", "targeting_rule_ids")
    pool = dict(shot, **{k: target[k] for k in facts}, attacks=profile["attack_profile"]["fixed_attacks"],
                weapon_profile=profile, weapon_selection_context=target["weapon_ability_selection_context"])
    history = dict(ids, player_id=A, active_player_id=A, phase="shooting", battle_round=2, unit_instance_id=unit)
    same(take(queue, "shooting_declaration_accepted"), dict(phase(view), **ids, unit_instance_id=unit,
         proposal_request_id=request["request_id"], visibility_cache_key=body["visibility_cache_key"],
         phase_body_status="declaration_accepted", attack_pools=[pool], ranged_attack_history_record=history,
         one_shot_weapon_use_records=[], ineligible_unit_instance_ids=[]), "wrong accepted attack pool")
    return shot, pool


def automatic(queue, view, unit, shot, pool):
    sequence = queue[0]["payload"]["payload"]["sequence_id"]
    require(sequence.strip(), "missing attack sequence")
    attacks = pool["attacks"]
    contribution = dict(snap.contribution(shot, 0), attacks=attacks)
    for kind in (snap.RESOLVE, snap.GROUP):
        issued = take(queue, "decision_requested")
        option, = issued["options"]
        key = option["option_id"]
        require(key.strip(), "missing automatic option")
        context = dict(game_id=view["game_id"], battle_round=2, phase="shooting", attacker_player_id=A,
                       attacking_unit_instance_id=unit, submission_kind=kind, sequence_id=sequence)
        selected = dict(submission_kind=kind, sequence_id=sequence, target_unit_instance_id=TARGET)
        if kind == snap.RESOLVE:
            context.update(target_unit_instance_ids=[TARGET])
        else:
            context.update(group_ids=[key], target_unit_instance_id=TARGET)
            signature = late.squad.signature(pool, expected_skill=4 if unit == VEHICLE else 3)
            selected.update(gathered_group=dict(group_id=key, target_unit_instance_id=TARGET, pool_indices=[0],
                            target_has_character=False, contributions=[contribution], total_attacks=attacks,
                            signature=signature))
        same(issued["payload"], context, "wrong automatic request")
        result = opening.answer(queue, issued, A, kind, key, selected)["result"]
        same(take(queue, "attack_sequence_auto_selection_recorded"),
             {k: result[k] for k in ("request_id", "result_id", "decision_type", "selected_option_id")},
             "wrong automatic selection evidence")
    return sequence, contribution


def verify(session, checkpoint, unit, bearer):
    faces = {}
    for viewer in PLAYERS:
        old = checkpoint["pages"][viewer]
        row, view, _, queue = late.snapshot(session, viewer, old, "hit", kinds=("use_stratagem",))
        require(row["display"] == old["display"], "changed model display")
        matrix.volley.second.identities(list(queue))
        shot, pool = accepted(queue, view, unit, bearer)
        sequence, contribution = automatic(queue, view, unit, shot, pool)
        first = queue[0]
        faces[viewer] = [order.hit_roll(matrix.volley.take(queue, "dice_rolled"), sequence, contribution, n)
                         for n in range(1, pool["attacks"] + 1)]
        order.hit_offer(view, take(queue, "decision_requested"), first, battle_round=2, unit=unit)
        require(not queue, "extra events after the first hit offer")
    same(faces[A], faces[B], "players disagree on hit dice")
    return faces[A]


def main(argv=None):
    parser = opening.Parser(description=__doc__, allow_abbrev=False)
    modes = parser.add_mutually_exclusive_group(required=True)
    for name in ("prepare", "offer", "verify"):
        modes.add_argument("--" + name, type=Path, action="append")
    parser.add_argument("--vehicle", action="count", default=0)
    parser.add_argument("--bearer-y", type=int, choices=(32, 34, 36), action="append")
    args = parser.parse_args(argv)
    stage, paths = next((k, v) for k, v in vars(args).items() if k in ("prepare", "offer", "verify") and v is not None)
    require(len(paths) == 1 and args.vehicle <= 1 and
            (args.bearer_y is None or (len(args.bearer_y) == 1 and stage == "verify" and not args.vehicle)),
            "expected one mode, shooter and receipt")
    path, = paths
    unit, name = (VEHICLE, "cannon") if args.vehicle else (DEEP, "carbine")
    if stage == "prepare":
        deadline = monotonic() + setup.SETUP_SECONDS
        readers = dict(shoot=partial(late.main, points=split.POINTS), declaration=partial(late.main, counts=split.A_COUNTS))
        setup.main(["--prepare", str(path)], points=split.POINTS, readers=readers, through_hold=True)
    session, hold, files = matrix.receipts(path, "reply")
    file = files["reply"]
    if stage == "prepare":
        require(not file.exists(), "reserve checkpoint exists")
        selected = select(session, hold, unit, deadline)
        opening.save(file, observe(session, hold, unit, selected=selected))
    else:
        saved = opening.read(file, 512 * 1024)
        checkpoint = saved["checkpoint"]
        require(set(saved) == {"checkpoint", "histories"} and set(saved["histories"]) == set(PLAYERS)
                and all(re.fullmatch(fresh.SHA, h) for h in saved["histories"].values()),
                "invalid reserve checkpoint")
        late.validate(hold, checkpoint, name, counts=COUNTS)
        if stage == "verify":
            bearer = (7, 57) if unit == VEHICLE else (1, (args.bearer_y or [32])[0])
            faces = verify(session, checkpoint, unit, bearer)
            print(f"PASS - both histories confirm 40 player decisions. One {name} at {bearer} against Scouts. "
                  f"Hit dice {', '.join(map(str, faces))}. A's first Command Re-roll is unanswered. "
                  "14 undamaged models, 3 CP and 0 VP each.")
            return
        same(observe(session, hold, unit), saved, "reserve offer changed during review")
    weapons = "1 legal weapon" if unit == VEHICLE else "3 legal weapons"
    print(f"Both histories confirm 39 player decisions. A's {name} declaration is unanswered. "
          f"{weapons} against Scouts.")


def run(argv=None):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, IndexError,
            RuntimeError, OverflowError) as error:
        raise SystemExit(f"P5 reserve shooting failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
