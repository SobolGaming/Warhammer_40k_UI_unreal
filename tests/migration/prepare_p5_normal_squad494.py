"""Two Scout rifles on disposable Core 49.4.0 at 127.0.0.1:19159.

--prepare declines B's Fire Overwatch and stops at A's Normal declaration.
Use --assault before --prepare or --verify for Assault after Advance.
Use an absolute .local/p5assault494-<32 lowercase hex>.json receipt for Assault.
Only the client declares. --verify reads both public histories through A's
unanswered weapon groups. Keep receipts private and never retry a mutation.
"""

import http.client
import json
import os
import re
import runpy
import sys
from pathlib import Path
from types import SimpleNamespace

snap = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_snap494.py"))))
use, ow, core, digest = snap.use, snap.ow, snap.core, snap.digest
A, B = PLAYERS = use.PLAYERS
UNIT, TARGET = use.setup.UNITS[A], use.setup.UNITS[B]
PREFIX = "p5squad494-"
VARIABLE = "WH_P5SQUAD494_DISPOSABLE_SESSION"
ASSAULT_PREFIX = "p5assault494-"
ASSAULT_VARIABLE = "WH_P5ASSAULT494_DISPOSABLE_SESSION"
ASSAULT_RULE = "weapon-ability:assault"
EVENTS = ["decision_recorded", "shooting_declaration_accepted", *snap.AUTO, "decision_requested"]
# Public poses in this disposable setup. Core supplies each independent inventory.
COUNTS = {(1, 39): (5, 4), (1, 40.8): (5, 2), (1, 42.6): None, (2.8, 39): (3, 4), (2.8, 40.8): (3, 2)}
SHORT_COUNTS = {(1, 39): (5, 4), (1, 40.8): (5, 2), (1, 42.6): None, (2.8, 39): (3, 4), (2.8, 42.6): None}
SOLO_COUNTS = {(1, 40.8): (5, 2), (1, 42.6): None, (1, 44.4): None, (2.8, 42.6): None, (2.8, 44.4): None}
FULL_COUNTS = {(1, 37.2): (5, 5), (1, 39): (5, 4), (1, 40.8): (5, 2), (2.8, 39): (3, 4), (2.8, 40.8): (3, 2)}
SELECTED = {(1, 39), (1, 40.8)}


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Scout shooting failed - {reason}")


def snapshot(session, viewer, before):
    row, view = ow.snapshot(session, viewer)
    row["vp"] = digest(view["public_victory_point_ledgers"])
    require(before["viewer"] == viewer and row["revision"] > before["revision"]
            and row["request"] != before["request"] and view["current_battle_phase"] == "shooting"
            and all(row[k] == before[k] for k in ("vp", "ledgers", "models")),
            "stale choice, wrong phase or changed VP, CP or models")
    return row, view


def shooting_layout(shooting_type, **formation):
    layout = use.scout_layout(**formation)
    require(shooting_type == "normal" or (layout == "standard" and shooting_type == "assault"), "unexpected shooting type")
    return layout


def inventory(view, *, shooting_type="normal", **formation):
    layout = shooting_layout(shooting_type, **formation)
    p = view["pending_proposal"]
    positions = use.board(view, moved=True, layout=layout)
    counts = {"standard": COUNTS, "short": SHORT_COUNTS, "solo": SOLO_COUNTS, "full": FULL_COUNTS}[layout]
    weapons, candidates = p["available_weapons"], p["target_candidates"]
    by_copy = {c["weapon_instance_id"]: c for c in candidates}
    require(len(weapons) == len(candidates) == len(by_copy) == 5
            and set(by_copy) == {w["weapon_instance_id"] for w in weapons}
            and set(positions[A]) == {w["model_instance_id"] for w in weapons}, "wrong Scout inventory")
    eligible = {}
    for w in weapons:
        key, model, profile = w["weapon_instance_id"], w["model_instance_id"], w["weapon_profile"]
        c = by_copy[key]
        binding = dict(source_request_id=p["request_id"], weapon_instance_id=key,
                       target_profiles=[dict(target_unit_instance_id=TARGET, weapon_profile=profile)])
        require(key.strip() and w["weapon_profile_id"] == profile["profile_id"] == c["weapon_profile_id"] == snap.RIFLE
                and w["wargear_id"] == "core-bolt-rifle" and w.get("firing_deck_source_unit_instance_id") is None
                and w.get("firing_deck_source_model_instance_id") is None
                and digest(profile["attack_profile"]) == digest(dict(fixed_attacks=2, dice_expression=None))
                and digest(profile["range_profile"]) == digest(dict(kind="distance", distance_inches=24))
                and (shooting_type != "assault" or (type(profile["keywords"]) is list
                                                    and profile["keywords"].count("Assault") == 1))
                and c["attacker_unit_instance_id"] == UNIT and c["target_unit_instance_id"] == TARGET
                and c["visibility_cache_key"] == p["visibility_cache_key"] and c["required_weapon_ability_selections"] == []
                and digest(c["weapon_ability_selection_context"]) == digest(binding)
                and type(c["hit_roll_modifier"]) is int and c["hit_roll_modifier"] == 0,
                "wrong rifle, target or selection context")
        position = positions[A][model]
        if layout != "standard":
            require(c["targeting_rule_ids"] == [] or
                    (counts[position] is not None and c["targeting_rule_ids"] == ["core-rules:benefit-of-cover"]),
                    "unexpected targeting rule")
        if counts[position] is None:
            require(c["is_legal"] is False and c["violation_code"] == "out_of_range" and c["shooting_types"] == []
                    and c["observer_model_id"] is c["line_of_sight_witness"] is None
                    and c["target_visible_model_ids"] == c["target_in_range_model_ids"] == [],
                    "wrong unavailable rifle")
            continue
        require(c["is_legal"] is True and c["shooting_types"] == [shooting_type] and c["violation_code"] is None
                and c["observer_model_id"] == model, "wrong shooting type or observer")
        if position in SELECTED:
            require(c["targeting_rule_ids"] == [], "unexpected targeting rule on the selected rifle")
        snap.sight(p, model, c, positions[B], counts[position])
        eligible[position] = dict(attacker_model_instance_id=model, weapon_instance_id=key, wargear_id=w["wargear_id"],
                                  weapon_profile_id=w["weapon_profile_id"], target_unit_instance_id=c["target_unit_instance_id"],
                                  shooting_type=c["shooting_types"][0], selected_weapon_ability_ids=[],
                                  firing_deck_source_unit_instance_id=None, firing_deck_source_model_instance_id=None)
    return eligible


def declaration(view, source, order=None, *, shooting_type="normal", all_five=False, **formation):
    request, p = view["pending_decision"], view["pending_proposal"]
    ow.multi.context(p, view["game_id"])
    ui = request["interaction"]
    limits, variants = ui["constraints"], ui["submission_variants"]
    require(request["actor_id"] == p["actor_id"] == A and request["decision_type"] == p["decision_type"] == use.DECLARE
            and request["is_parameterized"] is True and request["request_id"] == p["request_id"]
            and p["unit_instance_id"] == UNIT and p["selected_shooting_type"] == shooting_type
            and p["visibility_cache_key"].strip() and p["ruleset_descriptor_hash"].strip()
            and all(p[k] == v for k, v in source.items()) and p["request_id"] != source["source_decision_request_id"]
            and digest(request["payload"]) == digest(dict(proposal_request=p, request_context=None, nested_interaction_requests=[]))
            and view["nested_interaction_requests"] == [] and p["firing_deck_value"] is None
            and p["shooting_weapon_selection_limits"] == [] and p.get("targetless_weapon_candidates", []) == [],
            "wrong in-phase declaration or source")
    require([o["option_id"] for o in request["options"]] == limits["candidate_option_ids"] == [ow.SUBMIT]
            and request["options"][0]["payload"] == dict(submission_kind="parameterized")
            and ui["schema_version"] == "interaction-descriptor-v2-variants" and ui["submission_kind"] == "parameterized"
            and ui["selected_entity_ids"] == [UNIT] and len(variants) == 1
            and ui["proposal_kind"] == p["proposal_kind"] == variants[0]["variant_id"] == "shooting_declaration"
            and ui["interaction_kind"] == variants[0]["interaction_kind"] == "weapon_allocation_matrix"
            and ui["required_inputs"] == variants[0]["required_inputs"] == ["weapon_allocations", "target_allocations"]
            and limits["entity_kinds"] == ["attacking_model", "weapon_instance", "target_unit"]
            and limits["submission_schema_ref"] == "parameterized-submission.schema.json"
            and limits["proposal_schema_ref"] == variants[0]["proposal_schema_ref"] == snap.SCHEMA
            and limits["minimum_selections"] is limits["maximum_selections"] is None, "wrong allocation descriptor")
    layout = use.scout_layout(**formation)
    eligible = inventory(view, shooting_type=shooting_type, layout=layout)
    selected = {(1, 40.8)} if layout == "solo" else SELECTED
    if all_five:
        require(layout == "full" and set(eligible) == set(FULL_COUNTS), "expected all five eligible Scout rifles")
        selected = set(FULL_COUNTS)
    # Only A submits. Preserve A's issued order, but use each viewer's own physical IDs.
    if order is None:
        order = tuple(position for position in eligible if position in selected)
    require(len(order) == len(selected) and set(order) == selected, "wrong Scout positions")
    keys = ("proposal_kind", "battle_round", "unit_instance_id", "source_decision_request_id",
            "source_decision_result_id", "visibility_cache_key")
    body = dict({k: p[k] for k in keys}, proposal_request_id=p["request_id"], player_id=A,
                firing_deck_selection=None, declarations=[eligible[position] for position in order])
    return body, order


def prepare(*, assault=False):
    shooting_type = "assault" if assault else "normal"
    prefix = ASSAULT_PREFIX if assault else PREFIX
    saved = use.prepare(advance=True) if assault else use.prepare()
    return begin_shooting(saved, prefix, shooting_type)


def begin_shooting(saved, prefix, shooting_type, *, all_five=False, **formation):
    layout = shooting_layout(shooting_type, **formation)
    require(not all_five or layout == "full", "all five rifles require the full formation")
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(use.SESSION, session) and saved["version"] == ow.VERSION and saved["build"] == ow.BUILD,
            "unexpected setup")
    decline = dict(submission_kind="parameterized_payload", payload=dict(submission_kind="decline_stratagem_window"))
    ow.command(session, B, before[B]["revision"], decline, before[B]["request"], prefix=prefix)
    units, types, sources = {}, {}, {}
    for viewer in PLAYERS:
        row, view = snapshot(session, viewer, before[viewer])
        ow.check_history(ow.multi.viewer_events(session, viewer, before[viewer], row, view), before[viewer], view)
        row["option"] = ow.shoot.check_offer(view, ow.shoot.UNIT)
        units[viewer] = row
    ow.command(session, A, units[A]["revision"], dict(submission_kind="finite_option", option_id=units[A]["option"]),
               units[A]["request"], prefix=prefix)
    for viewer in PLAYERS:
        row, view = snapshot(session, viewer, units[viewer])
        request = view["pending_decision"]
        options = request["options"]
        require(view["pending_proposal"] is None and request["actor_id"] == A
                and request["decision_type"] == ow.shoot.TYPE and request["is_parameterized"] is False
                and [o["option_id"] for o in options] == [shooting_type], "wrong shooting type offer")
        row["option"] = options[0]["option_id"]
        source = dict(source_decision_request_id=units[viewer]["request"],
                      source_decision_result_id=request["payload"]["source_decision_result_id"])
        context = dict(source, game_id=view["game_id"], active_player_id=A, battle_round=1, phase="shooting",
                       unit_instance_id=UNIT)
        require(source["source_decision_result_id"].strip()
                and digest(request["payload"]) == digest(dict(context, legal_shooting_types=[shooting_type]))
                and digest(options[0]["payload"]) == digest(
                    dict(context, submission_kind=ow.shoot.TYPE, shooting_type=row["option"])), "wrong unit selection source")
        types[viewer], sources[viewer] = row, source
    ow.command(session, A, types[A]["revision"], dict(submission_kind="finite_option", option_id=types[A]["option"]),
               types[A]["request"], prefix=prefix)
    baseline, order = {}, None
    for viewer in PLAYERS:
        row, view = snapshot(session, viewer, types[viewer])
        body, order = declaration(view, sources[viewer], order, shooting_type=shooting_type, layout=layout,
                                  all_five=all_five)
        baseline[viewer] = dict(row, expected=digest(body))
    return dict(saved, baseline=baseline)


def acceptance(record, accepted, old, game, *, shooting_type="normal", solo=False, all_five=False):
    issued, result = record["request"], record["result"]
    body = result["payload"]
    shots = body["declarations"]
    require(not all_five or (not solo and shooting_type == "normal"), "unexpected five-rifle declaration")
    count = 5 if all_five else (1 if solo else 2)
    require(digest(issued) == old["decision"] and digest(body) == old["expected"] and len(shots) == count
            and issued["request_id"] == result["request_id"] == body["proposal_request_id"] == old["request"]
            and issued["actor_id"] == result["actor_id"] == A and issued["decision_type"] == result["decision_type"] == use.DECLARE
            and result["selected_option_id"] == ow.SUBMIT, "wrong declaration, physical copies or order")
    ids = dict(request_id=old["request"], result_id=result["result_id"])
    history = dict(ids, player_id=A, active_player_id=A, phase="shooting", battle_round=1, unit_instance_id=UNIT)
    pools = accepted["attack_pools"]
    expected = dict(ids, game_id=game, active_player_id=A, battle_round=1, phase="shooting", unit_instance_id=UNIT,
                    phase_body_status="declaration_accepted", proposal_request_id=old["request"],
                    visibility_cache_key=body["visibility_cache_key"], ranged_attack_history_record=history,
                    one_shot_weapon_use_records=[], ineligible_unit_instance_ids=[], attack_pools=pools)
    require(digest(accepted) == digest(expected) and type(pools) is list and len(pools) == len(shots),
            "wrong acceptance or attack history")
    proposal = issued["payload"]["proposal_request"]
    require(proposal["selected_shooting_type"] == shooting_type, "wrong issued declaration type")
    candidates = {c["weapon_instance_id"]: c for c in proposal["target_candidates"]}
    for shot, pool in zip(shots, pools, strict=True):
        c = candidates[shot["weapon_instance_id"]]
        binding = c["weapon_ability_selection_context"]
        fields = ("target_visible_model_ids", "target_in_range_model_ids", "hit_roll_modifier")
        # Core appends the Assault rule when accepting the pool, after the offered candidate.
        rules = [ASSAULT_RULE] if shooting_type == "assault" else []
        if all_five:
            # Some of the additional rifles have a cover rule. Keep each issued binding.
            rules = c["targeting_rule_ids"]
            require(rules in ([], ["core-rules:benefit-of-cover"]), "unexpected rifle targeting rule")
        else:
            require(c["targeting_rule_ids"] == [], "unexpected rifle targeting rule")
        expected_pool = dict(shot, **{k: c[k] for k in fields}, attacks=2, weapon_selection_context=binding,
                             targeting_rule_ids=rules, weapon_profile=binding["target_profiles"][0]["weapon_profile"])
        require(shot["shooting_type"] == shooting_type and c["shooting_types"] == [shooting_type]
                and digest(pool) == digest(expected_pool), "wrong physical attack pool")
    return shots


def automatic(choice, record, evidence, game):
    # In-phase acceptance has no sequence ID. Core supplies it on the target decision.
    sequence = choice["payload"]["sequence_id"]
    context = dict(game_id=game, battle_round=1, phase="shooting", sequence_id=sequence,
                   attacker_player_id=A, attacking_unit_instance_id=UNIT)
    require(sequence.strip() and digest(record["request"]) == digest(choice)
            and choice["actor_id"] == A and choice["decision_type"] == snap.RESOLVE and len(choice["options"]) == 1
            and digest(choice["payload"]) == digest(dict(context, submission_kind=snap.RESOLVE, target_unit_instance_ids=[TARGET])),
            "wrong automatic target request")
    option, = choice["options"]
    selected = dict(sequence_id=sequence, submission_kind=snap.RESOLVE, target_unit_instance_id=TARGET)
    ids = dict(request_id=choice["request_id"], result_id=record["result"]["result_id"],
               selected_option_id=option["option_id"], decision_type=snap.RESOLVE)
    require(option["option_id"].strip() and digest(option["payload"]) == digest(selected)
            and digest(record["result"]) == digest(dict(ids, actor_id=A, payload=selected))
            and digest(evidence) == digest(ids), "wrong automatic target result or evidence")
    return context


def signature(pool, *, expected_skill=3):
    profile = pool["weapon_profile"]
    skill = profile["skill"]
    require(skill["characteristic"] == "ballistic_skill" and type(skill["final"]) is int and skill["final"] == expected_skill
            and "skill_modifiers" not in profile, "modified weapon")

    def encoded(value):
        return json.dumps(value, sort_keys=True, separators=(",", ":"), allow_nan=False)

    tokens = ["keyword:" + keyword for keyword in profile["keywords"]]
    tokens.extend("ability:" + encoded(ability) for ability in profile["abilities"])
    return dict({k: pool[k] for k in snap.GROUP_POOL_FIELDS}, targeting_rule_ids=pool["targeting_rule_ids"],
                hit_basis=f"hit_target:{expected_skill}", wound_roll_modifiers=[], strength=encoded(profile["strength"]),
                armor_penetration=encoded(profile["armor_penetration"]), damage=encoded(profile["damage_profile"]),
                weapon_rule_tokens=sorted(tokens))


def pending_groups(view, offered, context, shots, pools, *, all_five=False, **formation):
    request = view["pending_decision"]
    ids = [option["option_id"] for option in offered["options"]]
    expected = dict(context, submission_kind=snap.GROUP, target_unit_instance_id=TARGET, group_ids=ids)
    require(view["pending_proposal"] is None and request["is_parameterized"] is False
            and request["actor_id"] == A and request["decision_type"] == snap.GROUP
            and digest(offered) == digest(ow.decision(request)) and digest(offered["payload"]) == digest(expected)
            and len(ids) == len(set(ids)) == len(shots) == len(pools) == (5 if all_five else 2)
            and all(i.strip() for i in ids), "wrong pending weapon groups")
    ui = request["interaction"]
    limits, variants = ui["constraints"], ui["submission_variants"]
    require(ui["schema_version"] == "interaction-descriptor-v2-variants" and ui["submission_kind"] == "finite"
            and ui["selected_entity_ids"] == [TARGET] and ui["proposal_kind"] is None
            and len(variants) == 1 and variants[0]["variant_id"] == "finite_option"
            and variants[0]["interaction_kind"] == ui["interaction_kind"] == "weapon_allocation_matrix"
            and variants[0]["required_inputs"] == ui["required_inputs"] == ["weapon_allocations", "target_allocations"]
            and variants[0]["proposal_schema_ref"] is limits["proposal_schema_ref"] is None
            and limits["submission_schema_ref"] == "finite-submission.schema.json" and limits["candidate_option_ids"] == ids
            and limits["entity_kinds"] == ["weapon_group"], "wrong finite group descriptor")
    positions = use.board(view, moved=True, **formation)
    observed = {}
    for option in offered["options"]:
        selection = option["payload"]
        group = selection["gathered_group"]
        indices = group["pool_indices"]
        require(type(indices) is list and len(indices) == 1 and type(indices[0]) is int
                and 0 <= indices[0] < len(pools) and indices[0] not in observed, "missing or repeated physical pool")
        index = indices[0]
        pool = pools[index]
        group_signature = signature(pool)
        require(option["option_id"] == option["label"] == group["group_id"]
                and selection["submission_kind"] == snap.GROUP and selection["sequence_id"] == context["sequence_id"]
                and selection["target_unit_instance_id"] == group["target_unit_instance_id"] == TARGET
                and group["target_has_character"] is False and "native_snapshots" not in group
                and type(group["total_attacks"]) is int and group["total_attacks"] == pool["attacks"]
                and digest(group["contributions"]) == digest([snap.contribution(shots[index], index)])
                and digest(group["signature"]) == digest(group_signature), "wrong group contribution or signature")
        # Group options may be permuted. Compare by declaration index and public pose.
        observed[index] = (
            positions[A][pool["attacker_model_instance_id"]],
            sorted(positions[B][model] for model in pool["target_visible_model_ids"]),
            sorted(positions[B][model] for model in pool["target_in_range_model_ids"]),
            digest({k: v for k, v in group_signature.items() if k not in snap.GROUP_POOL_FIELDS}),
        )
    if all_five:
        require({group[0] for group in observed.values()} == set(FULL_COUNTS), "wrong five Scout bearers")
    return observed


def check_history(events, old, view, *, shooting_type="normal", all_five=False, **formation):
    require([e["event_type"] for e in events] == EVENTS and len({e["event_id"] for e in events}) == len(EVENTS)
            and all(e["event_id"].strip() for e in events), "unexpected declaration history, extra choice or dice")
    record, accepted, choice, auto, evidence, offered = (e["payload"] for e in events)
    shots = acceptance(record, accepted, old, view["game_id"], shooting_type=shooting_type, all_five=all_five)
    context = automatic(choice, auto, evidence, view["game_id"])
    body = record["result"]["payload"]
    requests = [body["source_decision_request_id"], old["request"], choice["request_id"], offered["request_id"]]
    results = [body["source_decision_result_id"], record["result"]["result_id"], auto["result"]["result_id"]]
    records = [record["record_id"], auto["record_id"]]
    require(all(len(set(keys)) == len(keys) and all(k.strip() for k in keys) for keys in (requests, results, records)),
            "reused decision identity")
    return pending_groups(view, offered, context, shots, accepted["attack_pools"], all_five=all_five, **formation)


def verify(saved, *, assault=False):
    shooting_type = "assault" if assault else "normal"
    variable = ASSAULT_VARIABLE if assault else VARIABLE
    verify_shooting(saved, variable, shooting_type)


def check_receipt(saved, variable):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(use.SESSION, session)
            and os.environ.get(variable, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong session or receipt")
    hashes = ("decision", "expected", "ledgers", "models", "vp")
    for viewer in PLAYERS:
        old = baseline[viewer]
        require(set(old) == {"viewer", "revision", "cursor", "request", *hashes} and old["viewer"] == viewer
                and type(old["revision"]) is int and old["revision"] > 0 and old["request"].strip()
                and old["cursor"].strip() and len(old["cursor"]) <= 2048
                and all(re.fullmatch(ow.SHA, old[key]) for key in hashes), "invalid player receipt")
    return session, baseline


def verify_shooting(saved, variable, shooting_type, **formation):
    layout = shooting_layout(shooting_type, **formation)
    require(layout != "solo", "the solo Scout has no pending group choice")
    session, baseline = check_receipt(saved, variable)
    observed = {}
    for viewer in PLAYERS:
        old = baseline[viewer]
        row, view = snapshot(session, viewer, old)
        events = ow.multi.viewer_events(session, viewer, old, row, view)
        observed[viewer] = check_history(events, old, view, shooting_type=shooting_type, layout=layout)
    require(observed[A] == observed[B], "players disagree on public weapon groups")
    if layout == "full":
        require({group[0] for group in observed[A].values()} == SELECTED, "wrong pair of Scout bearers")


def receipt_path(args, prefix):
    require(len(args) == 2 and args[0] in ("--prepare", "--verify"), "expected a mode and a path")
    preparing = args[0] == "--prepare"
    path = Path(args[1])
    require(path.is_absolute() and re.fullmatch(prefix + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected private receipt")
    for actor in ((core.ADMIN, *PLAYERS) if preparing else PLAYERS):
        require(re.fullmatch(r"[!-~]{1,256}", os.environ.get(core.TOKENS[actor], "")), "invalid credentials")
    if not preparing:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
    return path, preparing


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    assault = args[:1] == ["--assault"]
    if assault:
        args = args[1:]
    label = "Assault" if assault else "Normal"
    path, preparing = receipt_path(args, ASSAULT_PREFIX if assault else PREFIX)
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(assault=assault), stream, allow_nan=False)
        print(f"Declare only A's {label} rifles at (1, 40.8) and (1, 39). Leave A's weapon group choice unanswered.")
    else:
        verify(json.loads(path.read_bytes()), assault=assault)
        print(f"PASS - both histories confirm one {label} declaration, two Scout rifles, unchanged CP and A's unanswered groups.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Scout shooting failed - {type(error).__name__}") from None
