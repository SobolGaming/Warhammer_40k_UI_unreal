"""Build synthetic 49.5 return-fire pages shared by Hold Fire and volley tests."""

import runpy
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace

prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_return495.py"))))
first, end, probe, A, B = prior.first, prior.end, prior.probe, prior.A, prior.B
SHOOTER, SCOUTS, DEEP = prior.SHOOTER, prior.SCOUTS, prior.DEEP
GROUP, RESOLVE = "select_attack_weapon_group", "select_resolve_target_unit"
READS = [A, A, A, B, B, B]
HIT, REPLACEMENT = "use_stratagem", "select_target_replacement"
loop = end.loop
MEMBERS = loop.declare.UNITS[SCOUTS]


def update_offer(page):
    _, data, delta = page
    view = data["projection"]
    issued = delta["events"][2]["payload"]
    view["pending_decision"].update(deepcopy(issued))
    view["pending_proposal"] = deepcopy(issued["payload"]["proposal_request"])


def offer(history, viewer, eligible, alternatives):
    # A sees reversed weapons. B sees reversed candidates. The first copy can
    # fire on either unit, the second only on Deep Strike when excluded.
    issued = history[-1][2]["events"][2]["payload"]
    proposal = issued["payload"]["proposal_request"]
    proposal["visibility_cache_key"] = f"los:{first.BASE[viewer]:016x}"
    history[-1][2]["events"][3]["payload"].update(visibility_cache_key=proposal["visibility_cache_key"])
    profile = history[0][2]["events"][-5]["payload"]["attack_pools"][0]["weapon_profile"]
    ordered = sorted(proposal["available_weapons"], key=lambda w: w["model_instance_id"])
    for i, weapon in enumerate(ordered):
        weapon["weapon_profile"] = deepcopy(profile)
        old = weapon["weapon_instance_id"]
        weapon["weapon_instance_id"] = f"weapon-instance:{first.BASE[viewer] + i:064x}"
        for row in proposal["target_candidates"]:
            if row["weapon_instance_id"] != old:
                continue
            row.update(weapon_instance_id=weapon["weapon_instance_id"],
                       visibility_cache_key=proposal["visibility_cache_key"])
            row["weapon_ability_selection_context"].update(weapon_instance_id=weapon["weapon_instance_id"])
            for binding in row["weapon_ability_selection_context"]["target_profiles"]:
                binding["weapon_profile"] = deepcopy(profile)
            target = row["target_unit_instance_id"]
            legal = i in eligible if target == SCOUTS else alternatives and i < 2
            blocked = target == SCOUTS and not legal and i == 1
            if not (legal or blocked):
                row.update(is_legal=False, shooting_types=[], violation_code="out_of_range", message="Out of range.",
                           observer_model_id=None, line_of_sight_witness=None, target_visible_model_ids=[],
                           target_in_range_model_ids=[])
                continue
            models = end.loop.declare.UNITS[target]
            visible = models[:2] if legal else []
            records = []
            for model in models:
                flags = dict(model_visible=model in visible, model_fully_visible=False)
                records.append(dict(flags, target_model_id=model, evidence=flags))
            sight = dict(context_fingerprint=f"{2 * i + int(target == SCOUTS):064x}",
                         observer_model_id=weapon["model_instance_id"], los_cache_key=proposal["visibility_cache_key"],
                         ruleset_descriptor_hash=first.prior.RULES, target_model_ids=models[:], model_records=records,
                         unit_visible=legal, unit_fully_visible=False, visible_model_ids=visible,
                         fully_visible_model_ids=[])
            if i == 0:
                pairs = [dict(target_model_id=m, input_fingerprint=f"{n:064x}") for n, m in enumerate(models)]
                sight["rng_compatibility_projection"] = dict(context_fingerprint="a" * 64,
                                                             version="unchanged-scalar-los-rng:1", pairs=pairs)
            row.update(is_legal=legal, shooting_types=["normal"] if legal else [],
                       observer_model_id=weapon["model_instance_id"], line_of_sight_witness=sight,
                       target_visible_model_ids=visible, target_in_range_model_ids=models[-1:],
                       targeting_rule_ids=["core-rules:benefit-of-cover"] if i == 0 and target == SCOUTS else [],
                       violation_code=None if legal else "not_visible", message=None if legal else "Blocked.")
    update_offer(history[-1])
    return issued, ordered


def pages(viewer, deep, specs, eligible, alternatives=True, *, selected=None):
    history = end.loop.clone_history(prior.pages(viewer, deep, specs))
    request, weapons = offer(history, viewer, eligible, alternatives)
    if len(eligible) < 2:
        return history
    proposal = request["payload"]["proposal_request"]
    source = history[0][2]["events"]
    template = source[-1]["payload"]["options"][0]["payload"]["gathered_group"]
    events = []

    def alias(family, n):
        return f"view-{family}-{first.BASE[viewer] + 870000 + n:064x}"

    def add(kind, payload):
        events.append(dict(event_id=alias("event", len(events)), event_type=kind, payload=deepcopy(payload)))

    # Use the earlier fixed-profile signature and public literal contribution,
    # replacing each physical identity with the new viewer-specific binding.
    context = dict(game_id=first.GAME, phase="shooting", battle_round=1, attacker_player_id=B,
                   attacking_unit_instance_id=SHOOTER, sequence_id=viewer + "-return-sequence")
    shots, pools, options = [], [], []
    for index, i in enumerate(eligible if selected is None else selected):
        weapon = weapons[i]
        key, model = weapon["weapon_instance_id"], weapon["model_instance_id"]
        candidate, = [row for row in proposal["target_candidates"]
                      if row["weapon_instance_id"] == key and row["target_unit_instance_id"] == SCOUTS]
        physical = dict(weapon_instance_id=key, attacker_model_instance_id=model, wargear_id="core-bolt-rifle",
                        weapon_profile_id="core-bolt-rifle:standard", target_unit_instance_id=SCOUTS,
                        firing_deck_source_model_instance_id=None, firing_deck_source_unit_instance_id=None)
        shot = dict(physical, selected_weapon_ability_ids=[], shooting_type="normal")
        shots.append(shot)
        fields = ("targeting_rule_ids", "target_in_range_model_ids", "target_visible_model_ids")
        facts = {k: candidate[k] for k in fields}
        pools.append(dict(shot, **facts, hit_roll_modifier=0, attacks=2, weapon_profile=weapon["weapon_profile"],
                          weapon_selection_context=candidate["weapon_ability_selection_context"]))
        option_id = f"{viewer}-return-group-{i}"
        signature = dict(template["signature"], **facts, attacker_model_instance_id=model)
        group = dict(group_id=option_id, pool_indices=[index], total_attacks=2, target_has_character=False,
                     target_unit_instance_id=SCOUTS, signature=signature, contributions=[dict(physical, attacks=2,
                                                                                         pool_index=index)])
        selection = dict(submission_kind=GROUP, sequence_id=context["sequence_id"], target_unit_instance_id=SCOUTS,
                         gathered_group=group)
        options.append(dict(option_id=option_id, label=option_id, payload=selection))

    ids = dict(request_id=request["request_id"], result_id=alias("result", 1))
    body = dict(proposal_kind="shooting_declaration", proposal_request_id=request["request_id"], battle_round=1,
                unit_instance_id=SHOOTER, player_id=B, declarations=shots, firing_deck_selection=None,
                source_decision_request_id=proposal["source_decision_request_id"],
                source_decision_result_id=proposal["source_decision_result_id"],
                visibility_cache_key=proposal["visibility_cache_key"])
    answer = dict(ids, decision_type=prior.DECLARE, actor_id=B, payload=body, selected_option_id=prior.SUBMIT)
    add("decision_recorded", dict(record_id=alias("record", 1), request=request, result=answer))
    attack = dict(ids, active_player_id=B, phase="shooting", battle_round=1, unit_instance_id=SHOOTER, player_id=B)
    add("shooting_declaration_accepted", dict(prior.PHASE, **ids, unit_instance_id=SHOOTER,
        proposal_request_id=request["request_id"], phase_body_status="declaration_accepted", attack_pools=pools,
        visibility_cache_key=proposal["visibility_cache_key"], ranged_attack_history_record=attack,
        ineligible_unit_instance_ids=[],
        one_shot_weapon_use_records=[]))
    target = dict(submission_kind=RESOLVE, target_unit_instance_id=SCOUTS, sequence_id=context["sequence_id"])
    option = dict(option_id=viewer + "-return-target", label=SCOUTS, payload=target)
    choice = dict(actor_id=B, request_id=alias("request", 2), decision_type=RESOLVE, options=[option],
                  payload=dict(context, submission_kind=RESOLVE, target_unit_instance_ids=[SCOUTS]))
    add("decision_requested", choice)
    evidence = dict(request_id=choice["request_id"], result_id=alias("result", 2), decision_type=RESOLVE,
                    selected_option_id=option["option_id"])
    add("decision_recorded", dict(record_id=alias("record", 2), request=choice,
                                  result=dict(evidence, actor_id=B, payload=target)))
    add("attack_sequence_auto_selection_recorded", evidence)
    payload = dict(context, submission_kind=GROUP, target_unit_instance_id=SCOUTS,
                   group_ids=[o["option_id"] for o in reversed(options)])
    if viewer == A:
        options.reverse()
    issued = dict(request_id=alias("request", 3), actor_id=B, decision_type=GROUP, options=options, payload=payload)
    add("decision_requested", issued)

    meta, data, delta = deepcopy(history[-1])
    meta["lifecycle_status"].update(pending_request_id=issued["request_id"], decision_type=GROUP)
    view = data["projection"]
    matrix = deepcopy(history[0][1]["projection"]["pending_decision"]["interaction"])
    matrix.update(selected_entity_ids=[SCOUTS])
    matrix["constraints"]["candidate_option_ids"] = [o["option_id"] for o in options]
    view["pending_decision"].update(deepcopy(issued), is_parameterized=False, interaction=matrix)
    view["pending_proposal"] = None
    view["battlefield_view"]["interaction"].update(request_id=issued["request_id"],
                                                  selected_or_acting_entity_ids=[SCOUTS])
    delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=events)
    return [*history, end.finish(meta, data, delta)]


def as_shooter(value):
    # Unlike B's earlier armour windows, the actor and active player are both B.
    if isinstance(value, list):
        return [as_shooter(item) for item in value]
    if isinstance(value, dict):
        return {key: as_shooter(item) for key, item in value.items()}
    if value == A:
        return B
    return value.replace(SCOUTS, SHOOTER) if isinstance(value, str) else value


def group_page(history, viewer, deep, *, pool=None, faces=(2, 6), anchor=0, boundary=0):
    meta, data, delta = deepcopy(history[13])
    view = data["projection"]
    issued = delta["events"][-1]["payload"]
    events = []

    def alias(family, i):
        return f"view-{family}-{first.BASE[viewer] + 880000 + i:064x}"

    def add(kind, payload):
        events.append(dict(event_id=alias("event", len(events)), event_type=kind, payload=deepcopy(payload)))

    # The declaration fixture reverses A's options and reverses group_ids
    # relative to B's displayed order. Pool indices omit ineligible rifles.
    if pool is None:
        pool = len(issued["options"]) - 1 if deep else 0
    selected, = [o for o in issued["options"] if o["payload"]["gathered_group"]["pool_indices"] == [pool]]
    result = dict(actor_id=B, decision_type=GROUP, request_id=issued["request_id"], result_id=alias("result", 0),
                  selected_option_id=selected["option_id"], payload=deepcopy(selected["payload"]))
    add("decision_recorded", dict(record_id=alias("record", 0), request=issued, result=result))
    for index, face in enumerate(faces, 1):
        attack = f"{viewer}-return-sequence:pool-{pool + 1:03d}:attack-{index:03d}"
        spec = dict(actor_id=B, roll_type="attack_sequence.hit", expression=dict(quantity=1, sides=6, modifier=0),
                    reason="Hit roll for core-bolt-rifle:standard attack " + attack, reroll_forbidden_rule_ids=[])
        add("dice_rolled", dict(roll_id=alias("roll", index), source="rng", values=[face], total=face, spec=spec))

    # Keep this viewer's Command Re-roll catalog from A's fifth rifle.
    # The new window binds one die and the sequence after both were rolled.
    template = history[4][1]["projection"]["pending_decision"]
    offer = end.loop.prior.saves.wounds.hits.offer
    pending = as_shooter(offer(template, events[1 + anchor], alias, 91 if viewer == A else 92,
                               delta["to_revision"] + 3 + boundary))
    key = pending["request_id"]
    add("decision_requested", probe.fresh.decision(pending))
    meta["lifecycle_status"].update(pending_request_id=key, decision_type=HIT)
    view["pending_decision"] = pending
    view["battlefield_view"]["interaction"].update(request_id=key, selected_or_acting_entity_ids=[])
    delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=events)
    return end.finish(meta, data, delta)


def contribution(answer):
    shot, = answer["payload"]["gathered_group"]["contributions"]
    return shot


def replacement(history, index, key, alternative):
    group = history[13][1]["projection"]["pending_decision"]
    options, rows = [], []
    body = dict(source_rule_id="gw-11e-core-target-replacement:target-no-longer-eligible-or-viable",
                action_id=group["payload"]["sequence_id"], selection_id=f"weapons:{index}", actor_id=B,
                source_unit_instance_id=SHOOTER, original_target_ids=[SCOUTS], invalid_target_ids=[SCOUTS],
                options=rows)
    if alternative:
        source = history[13][2]["events"][1]["payload"]["attack_pools"][index]
        pool = dict(source, target_unit_instance_id=DEEP, target_visible_model_ids=loop.declare.UNITS[DEEP][:2],
                    target_in_range_model_ids=loop.declare.UNITS[DEEP][-1:], targeting_rule_ids=[])
        plan = dict(pool_indices=[index], replacement_pools=[dict(pool_index=index, attack_pool=pool)],
                    forgone_pool_indices=[])
        choice = dict(option_id="target:" + DEEP, label="Deep Strike")
        rows.append(dict(choice, selection_payload=plan, target_ids=[DEEP]))
        options.append(dict(choice, payload=dict(context=body, target_ids=[DEEP], selection_payload=plan)))
    options.insert(0, dict(option_id="decline_target_replacement", label="Decline replacement",
                           payload=dict(context=body, target_ids=None)))
    ui = deepcopy(history[11][1]["projection"]["pending_decision"]["interaction"])
    ui["selected_entity_ids"] = []
    ui["constraints"]["candidate_option_ids"] = [o["option_id"] for o in options]
    return dict(group, request_id=key, decision_type=REPLACEMENT, payload=body, options=options, interaction=ui)
