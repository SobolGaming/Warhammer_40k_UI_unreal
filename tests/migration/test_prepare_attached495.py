"""Synthetic loopback transcripts for the 49.5.0 attached deployment helper.

No Core package, live server, private receipt or workstation credentials required.
"""

import io
import json
import marshal
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

probe = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_attached495.py"))))
A, B = probe.PLAYERS
ADMIN = probe.ADMIN
HARP, CLAWS, ENEMY = probe.HARP, probe.CLAWS, probe.ENEMY
SESSION = "session-attached495-" + "1234abcd" * 4
SEQUENCE = ((A, "select_secondary_missions", 13), (B, "select_secondary_missions", 6),
            (A, "select_reserve_declaration", 25), (B, "select_reserve_declaration", 10),
            (B, "select_deployment_unit", 13), (B, "submit_deployment_placement", 16),
            (A, "select_deployment_unit", 32))
MEMBERS = {HARP: {"leader"}, CLAWS: {f"guard-{i}" for i in range(10)}, ENEMY: {"defender"}}
COMMANDER = "faction-app:chaos-daemons:datasheet:belakor:strategic-commander"
SHADOW, WREATHED, PALL, LORD = (
    "gw-11e-chaos-daemons-datasheet-ir-2026-27:datasheet:000001148:" + n for n in ("6", "8", "9", "10"))
CATALOG = {source: dict(name=name, ability_id="ability-" + name, record_id="record-" + name, ir_hash=str(i) * 64,
                        rule_id="rule-" + name, clauses=[
                            dict(clause_id=f"clause-{i}-{n}", conditions=[dict(kind="aura")], target=dict(kind="aura_units"),
                                 effects=[dict(kind=f"effect-{i}-{n}")], duration=dict(kind="until_timing_endpoint"))
                            for n in (1, 2)])
           for i, (source, name) in enumerate(((SHADOW, "Shadow Form"), (WREATHED, "Wreathed in Shadows"),
                                              (PALL, "Pall of Despair"), (LORD, "Shadow Lord")), 1)}
FORM_CASES = {f"--verify-{order}{name}": (order == "commander", source)
              for order in ("commander", "shadow")
              for name, source in (("wreathed", WREATHED), ("pall", PALL), ("lord", LORD))}
UNIT_CASES = {"--verify-commanderwreathedunit": (True, WREATHED), "--verify-shadowlordunit": (False, LORD)}
HOLD_CASES = {"--verify-commanderwreathedhold": (True, WREATHED), "--verify-shadowlordhold": (False, LORD)}
DECLINE_CASES = {"--verify-commanderwreatheddecline": (True, WREATHED), "--verify-shadowlorddecline": (False, LORD)}
FREE, PAID = "--verify-commanderwreathedpass", "--verify-shadowlorduse"
DRAUGHT_CASES = {FREE: (True, WREATHED, False), PAID: (False, LORD, True)}
SHOOTER_CASES = {mode + "shooter": mode for mode in DRAUGHT_CASES}
NORMAL_CASES = {"--verify-commanderwreathedpassnormal": (True, WREATHED),
                "--verify-shadowlordpassnormal": (False, LORD)}
WARP_CASES = {"--verify-commanderwreathedpasswarp": (True, WREATHED),
              "--verify-shadowlordpasswarp": (False, LORD)}
BINDING_CASES = {"--verify-commanderwreathedpassbinding": (True, WREATHED),
                 "--verify-shadowlordpassbinding": (False, LORD)}
DEATH_CASES = {"--verify-commanderwreathedpassdeath": (True, WREATHED),
               "--verify-shadowlordpassdeath": (False, LORD)}
DEFENDER_CASES = {"--verify-commanderwreatheddefenderunit": (True, WREATHED),
                  "--verify-shadowlorddefenderunit": (False, LORD)}
DEFENDER_HOLD_CASES = {"--verify-commanderwreatheddefenderhold": (True, WREATHED),
                       "--verify-shadowlorddefenderhold": (False, LORD)}
DEFENDER_DECLINE_CASES = {"--verify-commanderwreatheddefenderdecline": (True, WREATHED),
                          "--verify-shadowlorddefenderdecline": (False, LORD)}
DEFENDER_END_CASES = {"--verify-commanderwreatheddefenderend": (True, WREATHED),
                      "--verify-shadowlorddefenderend": (False, LORD)}
SECOND_COMMAND_CASES = {"--verify-commanderwreathedsecondcommand": (False, PALL),
                        "--verify-shadowlordsecondcommand": (True, WREATHED)}
SYNTHETIC_DEATH = dict(stratagem_id="000009979004", name="DEATH DENIED", command_point_cost=1,
                       source_id="synthetic-death-denied", handler_id="generic:rule-ir")
SYNTHETIC_PROVIDERS = dict(provider_binding_inventory=[dict(hook_id="synthetic")], provider_dispositions=[],
                           provider_registry_fingerprint="c" * 64)
SYNTHETIC_FORMATION = [json.dumps(dict(component_unit_instance_ids=[CLAWS, HARP]))]
SYNTHETIC_SURGE = dict(stratagem_id="000008437003", name="Warp Surge", command_point_cost=1,
                       source_id="synthetic-warp-surge", handler_id="generic:rule-ir")
SYNTHETIC_BINDING = dict(stratagem_id="000009979007", name="BINDING SHADOW", command_point_cost=1,
                         source_id="synthetic-binding-shadow", handler_id="generic:rule-ir")
SYNTHETIC_FIRST = dict(sources=[dict(effect_id="synthetic-" + source, source_rule_id=source,
                                     effect_kind="fights_first", unit_instance_id=probe.ATTACHED)
                                for source in ("guards", "leader")])
SYNTHETIC_RULE = dict(rule_id="synthetic-rule", source_id="synthetic-rule", ir_hash="b" * 64, clauses=[
    dict(clause_id="binding", target=dict(kind="friendly_unit"), effects=[]),
    dict(clause_id="first", source_span=dict(start=1), conditions=[], target=None,
         effects=[dict(kind="synthetic-one")], duration=dict(kind="synthetic-duration")),
    dict(clause_id="second", source_span=dict(start=2), conditions=[dict(kind="synthetic-condition")],
         target=dict(kind="synthetic-target"), effects=[dict(kind="synthetic-two")], duration=None),
])
SYNTHETIC_DRAUGHT = dict(stratagem_id="000008437004", name="Draught of Terror", command_point_cost=1,
                         source_id="synthetic-source", handler_id="generic:rule-ir",
                         effect_payload=dict(rule_ir=SYNTHETIC_RULE))
SYNTHETIC_OBJECTIVES = [dict(objective_id=f"synthetic-{i}", status="uncontrolled", controlled_by_player_id=None,
                             contributors=[], scores=[], retained_control_source_id=None, unsupported_reason=None)
                        for i in range(6)]
MISSION = dict(mission_pack_id="pack", deployment_map_id="map", terrain_layout_id=probe.LAYOUT, source_id="source",
               objective_markers=[dict(objective_marker_id=f"synthetic-{i}") for i in reversed(range(6))],
               deployment_zones=[dict(deployment_zone_id="zone-" + p, player_id=p) for p in (A, B)])
FIXTURE = probe.Fixture(SESSION, "1" * 64, dict(version="rules"),
                        dict(catalog_id="catalog", source_package_id="source", source_hash="2" * 64,
                             ruleset_id=dict(version="catalog")),
                        MISSION, [dict(player_id=A, attachment_declarations=["leader"]),
                                  dict(player_id=B, attachment_declarations=[])], MEMBERS, CATALOG)


def models(placed):
    rows = {}
    for component, members in MEMBERS.items():
        owner = B if component == ENEMY else A
        shape = (dict(kind="ellipse", length_inches=60 / 25.4, width_inches=35.5 / 25.4, radius_inches=None)
                 if component == HARP else dict(kind="circle", length_inches=None, width_inches=None,
                                               radius_inches=(50 if owner == B else 12.5) / 25.4))
        pose = (dict(position=dict(x_inches=40.8, y_inches=2.4, z_inches=0), facing_degrees=0)
                if placed and owner == B else None)
        for model in members:
            rows[model] = dict(entity_kind="model", model_instance_id=model, owner_player_id=owner,
                               unit_instance_id=component, rules_unit_instance_id=ENEMY if owner == B else probe.ATTACHED,
                               pose=pose, geometry=dict(support_shape=deepcopy(shape)),
                               state="placed" if pose else "undeployed",
                               state_context=dict(reserve_kind=None, transport_unit_instance_id=None))
    return rows


def request_id(viewer, step):
    return f"view-request-{step + (10 if viewer == A else 20):064x}"


def cursor(viewer, revision):
    return f"private-{viewer}-{revision}".ljust(64, "_")


def metadata(viewer, revision, state="active"):
    admin = viewer == ADMIN
    scope = dict(role=ADMIN if admin else "player", player_id=None if admin else viewer,
                 delay_revisions=0, omniscient=admin, may_submit_decision=not admin, may_mutate_lifecycle=admin)
    return dict(FIXTURE.catalog, ruleset_id=FIXTURE.ruleset_id, rules_overlay_ids=[], game_id=FIXTURE.game,
                session_id=SESSION, session_state=state, schema_version="session-metadata-v47-contract",
                engine_build_id=probe.BUILD, server_contract_version="49.5.0", session_revision=revision,
                visibility=scope, ruleset_descriptor_hash=FIXTURE.rules, projection_state_hash="3" * 64,
                terminal_reason=None, last_activity_at=None, event_cursor=cursor(viewer, revision))


def decision(viewer, step, actor, kind, view):
    placement = kind == probe.PLACE
    key = request_id(viewer, step)
    req = dict(schema_version="decision-request-view-v6-viewer-identities", actor_id=actor, request_id=key,
               decision_type=kind, is_parameterized=placement)
    if step < 2:
        view["current_setup_step"] = kind
        req.update(payload=dict(game_id=FIXTURE.game, setup_step=kind, fixed_choices_required=2, secret=True),
                   options=[dict(option_id="tactical"), dict(option_id="fixed:assassination:bring_it_down",
                                payload=dict(mode="fixed", fixed_mission_ids=["assassination", "bring_it_down"]))])
    elif step < 4:
        view["current_setup_step"] = "declare_battle_formations"
        context = dict(game_id=FIXTURE.game, player_id=actor, setup_step=view["current_setup_step"],
                       ruleset_descriptor_hash=FIXTURE.rules, current_strategic_reserves_points=0)
        done = "complete_reserve_declarations"
        req.update(payload=dict(secret=True, reserve_declaration_request=dict(
                       context, request_id=key, actor_id=actor, decision_type=kind)),
                   options=[dict(option_id=done, payload=dict(context, submission_kind=kind, action_kind=done,
                                reserve_kind=None, unit_instance_id=None, points_after_declaration=0))])
    else:
        rule = probe.ATTACHED if actor == A else ENEMY
        components = [CLAWS, HARP] if actor == A else [ENEMY]
        members = [model for unit in components for model in sorted(MEMBERS[unit])]
        zone = deepcopy(MISSION["deployment_zones"][int(actor == B)])
        context = dict(game_id=FIXTURE.game, player_id=actor, setup_step="deploy_armies",
                       ruleset_descriptor_hash=FIXTURE.rules, deployment_zone_ids=[zone["deployment_zone_id"]],
                       mission_pack_id="pack", deployment_map_id="map", terrain_layout_id=probe.LAYOUT)
        payload = dict(context, unit_instance_id=rule, component_unit_instance_ids=components, model_instance_ids=members)
        option = "submit_parameterized_payload" if placement else "deploy:" + rule
        constraints = dict(candidate_option_ids=[option])
        ui = dict(schema_version="interaction-descriptor-v2-variants", constraints=constraints)
        view.update(current_setup_step="deploy_armies", active_player_id=None, current_battle_phase=None,
                    battle_round=0, nested_interaction_requests=[], public_army_rosters=deepcopy(FIXTURE.rosters),
                    public_secondary_mission_choices=[dict(probe.FIXED, player_id=p, hidden=False, selected=True)
                                                      for p in (A, B)],
                    battlefield_view=dict(battlefield_id="board", authoritative=dict(models_by_id=models(actor == A)),
                                          interaction=dict(request_id=key, selected_or_acting_entity_ids=[rule])))
        if actor == A:
            defender = dict(army_id="army-beta", player_id=B, unit_instance_id=ENEMY)
            row = dict(defender, model_instance_id="defender",
                       pose=dict(position=dict(x=40.8, y=2.4, z=0), facing=dict(degrees=0)))
            view["battlefield_state"] = dict(battlefield_id="board", removed_model_ids=[], placed_armies=[
                dict(army_id="army-beta", player_id=B, unit_placements=[dict(defender, model_placements=[row])])])
        if placement:
            count = len(members)
            constraints.update(exact_model_count=count, minimum_selections=count, maximum_selections=count,
                               placement_kinds=["deployment"])
            ui.update(interaction_kind="multi_model_placement", submission_kind="parameterized",
                      proposal_kind="deployment_placement", selected_entity_ids=[rule], required_inputs=["model_poses"])
            payload.update(request_id=key, actor_id=actor, decision_type=kind, source_id="source",
                           proposal_kind="deployment_placement", placement_kind="deployment",
                           mission_setup=deepcopy(MISSION), legal_deployment_zones=[zone],
                           source_decision_request_id=request_id(viewer, step - 1),
                           source_decision_result_id=f"view-result-{step + (10 if viewer == A else 20):064x}",
                           context=dict(source_rule_id="core_rules_deploy_armies", is_attached_rules_unit=actor == A))
            view["pending_proposal"] = payload
            req.update(payload=dict(proposal_request=payload), interaction=ui,
                       options=[dict(option_id=option, payload=dict(submission_kind="parameterized"))])
        else:
            payload.update(submission_kind=kind, is_attached_rules_unit=actor == A)
            req.update(payload=dict(context, deployment_order_policy="defender_first_alternating",
                                    deployment_zones=[zone]), interaction=ui, options=[dict(option_id=option, payload=payload)])
    return req


def frame(viewer, step):
    actor, kind, revision = SEQUENCE[step] if step < 7 else (A, probe.PLACE, 37 if viewer == A else 25)
    meta = metadata(viewer, revision)
    view = dict(projection_schema="game-view-v14-viewer-identities", viewer_role="player",
                viewer_player_id=viewer, game_id=FIXTURE.game, stage="setup", player_ids=[A, B],
                public_command_point_ledgers=[dict(player_id=p, command_points=0, transactions=[]) for p in (A, B)],
                mission_setup=deepcopy(MISSION), pending_proposal=None,
                rules_catalog=dict(FIXTURE.catalog, projection_schema="rules-catalog-view-v2"))
    req = view["pending_decision"] = decision(viewer, step, actor, kind, view)
    meta["lifecycle_status"] = dict(stage="setup", status_kind="waiting_for_decision", actor_id=actor,
                                    decision_type=kind, pending_request_id=req["request_id"], message=None, payload=None)
    data = dict(schema_version="session-projection-v10-viewer-identities", session_id=SESSION, game_id=FIXTURE.game,
                session_revision=revision, event_cursor=meta["event_cursor"], visibility_role="player", projection=view)
    seal(meta, data)
    return meta, data


def seal(meta, data):
    view = data["projection"]
    view.pop("projection_state_hash", None)
    meta["projection_state_hash"] = data["projection_state_hash"] = view["projection_state_hash"] = probe.digest(view)


def finite_request(request, kind, field, count):
    ui = dict(schema_version="interaction-descriptor-v2-variants", submission_kind="finite", interaction_kind=kind,
              submission_variants=[dict(variant_id="finite_option", interaction_kind=kind,
                                        required_inputs=[field], proposal_schema_ref=None)],
              required_inputs=[field], proposal_kind=None, selected_entity_ids=[], constraints=dict(
                  candidate_option_ids=[o["option_id"] for o in request["options"]], minimum_selections=count,
                  maximum_selections=count, submission_schema_ref="finite-submission.schema.json"))
    return dict(request, schema_version="decision-request-view-v6-viewer-identities",
                is_parameterized=False, interaction=ui)


def round_order(number, key, ref):
    descriptor = dict(descriptor_id=f"timing-window:{FIXTURE.game}:round-{number:02d}:battle-round:start:descriptor",
                      trigger_kind="start_battle_round", metadata=None, phase=None, source_step="battle_round",
                      source_rule_id="core-rules-lifecycle-timing")
    window = dict(game_id=FIXTURE.game, active_player_id=A, phase=None, battle_round=number, trigger_event_id=None,
                  window_id=f"view-window-{ref:064x}", descriptor=descriptor)
    ids = [f"{COMMANDER}:{B}:defender:round:{number}", f"{SHADOW}:record-Shadow Form:{ENEMY}"]
    conflict = f"timing-batch:battle-round-start:{FIXTURE.game}:{number}:generation-0:tier-2"
    commander = dict(battle_round=number, source_model_id="defender")
    payload = dict(secret=False, sequencing_model="select_next_participant", previously_selected_participant_ids=[],
                   eligible_tier=2, sequencing_source_rule_id="gw-11e-core-sequencing:rules-sequencing",
                   sequencing_conflict=dict(conflict_id=conflict, game_id=FIXTURE.game, player_ids=[A, B],
                                           active_player_id=A, timing_window=window, sequence_exception_source_id=None),
                   participants=[dict(player_id=B, participant_id=p, secret=False, requirement="mandatory",
                                      label=None, origin="player", source_rule_id=source, payload=effect)
                                 for p, source, effect in ((ids[0], COMMANDER, commander), (ids[1], SHADOW, None))])
    options = [dict(option_id="next:" + p, label=p, payload=dict(deciding_player_id=B, sequencing_conflict_id=conflict,
                    timing_window=window, previously_selected_participant_ids=[], remaining_participant_ids=ids,
                    selected_participant_id=p)) for p in ids]
    req = dict(actor_id=B, request_id=key, decision_type="resolve_sequencing_order", options=options, payload=payload)
    return window, req


def final_frame(viewer, before):
    meta, data = deepcopy(before)
    view = data["projection"]
    issued = deepcopy(probe.reader.decision(view["pending_decision"]))
    models = issued["payload"]["proposal_request"]["model_instance_ids"]
    placements = []
    for i, model in enumerate(models):
        x = (27, 28.1, 29.2, 30.3, 31.4)[i % 5] if i < 10 else 25
        y = 56.06 if 5 <= i < 10 else 55
        pose = dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=0))
        placements.append(dict(model_instance_id=model, player_id=A, army_id="army-alpha",
                               unit_instance_id=CLAWS if i < 10 else HARP, pose=pose))
        row = view["battlefield_view"]["authoritative"]["models_by_id"][model]
        row.update(state="placed", pose=dict(position=dict(x_inches=x, y_inches=y, z_inches=0), facing_degrees=0))
    view["battlefield_state"]["placed_armies"].insert(0, dict(army_id="army-alpha", player_id=A, unit_placements=[
        dict(army_id="army-alpha", player_id=A, unit_instance_id=component, model_placements=deepcopy(group))
        for component, group in ((CLAWS, placements[:10]), (HARP, placements[10:]))]))
    ref = 101 if viewer == A else 202
    key, kind = request_id(viewer, 8), "resolve_sequencing_order"
    window, req = round_order(1, key, ref)
    view.update(stage="battle", current_setup_step=None, active_player_id=A, battle_round=1,
                current_battle_phase="command", pending_proposal=None,
                pending_decision=finite_request(req, "ordered_sequencing", "ordered_options", None))
    view["battlefield_view"]["interaction"] = dict(request_id=key)
    meta["lifecycle_status"].update(stage="battle", actor_id=B, pending_request_id=key, decision_type=kind)
    sent = dict(proposal_request_id=issued["request_id"], proposal_kind="deployment_placement",
                game_id=FIXTURE.game, ruleset_descriptor_hash=FIXTURE.rules, setup_step="deploy_armies",
                player_id=A, unit_instance_id=probe.ATTACHED, placement_kind="deployment", model_placements=placements,
                context=dict(source_rule_id="core_rules_deploy_armies", is_attached_rules_unit=True))
    result = dict(actor_id=A, decision_type=probe.PLACE, request_id=issued["request_id"],
                  result_id=f"view-result-{ref:064x}", selected_option_id="submit_parameterized_payload", payload=sent)
    record = dict(record_id=f"view-record-{ref:064x}", request=issued, result=result)
    batch = dict(placements=[dict(model_instance_id=m["model_instance_id"], placement_kind="deployment",
                                  source_step="deploy_armies", source_phase=None, source_rule_id="core_rules_deploy_armies",
                                  source_event_id=f"view-event-{ref:064x}", pose=deepcopy(m["pose"])) for m in placements],
                 removals=[], displacements=[])
    common = dict(game_id=FIXTURE.game, setup_step="deploy_armies", battlefield_id="board",
                  placement_kind="deployment", placed_model_count=11)
    effect = dict(common, player_id=A, unit_instance_id=probe.ATTACHED, deployment_order_policy="defender_first_alternating",
                  source_decision_record_id=record["record_id"], resolution=dict(
                      is_valid=True, violations=[], coherency_result=dict(status="coherent"), proposal=deepcopy(sent),
                      transition_batch=deepcopy(batch)))
    start = dict(game_id=FIXTURE.game, ruleset_descriptor_hash=FIXTURE.rules, active_player_id=A,
                 battle_round=1, first_battle_phase="command", turn_order=[A, B])
    notice = dict(actor_id=B, decision_type=kind, request_id=key, game_id=FIXTURE.game, battle_round=1)
    sequence = [
        ("decision_recorded", record), ("deployment_unit_placed", effect),
        ("battlefield_models_placed", dict(common, transition_batch=batch)), ("setup_step_completed", {}),
        ("setup_step_completed", {}), ("setup_step_completed", {}), ("primary_turn_start_evidence_recorded", {}),
        ("setup_completion_gate_passed", {}), ("battle_started", start), ("setup_step_completed", {}),
        ("timing_window_opened", dict(timing_window=deepcopy(window), resolution_order=[])),
        ("decision_requested", deepcopy(req)),
        ("battle_round_start_faction_rule_requested", notice)]
    old = meta["session_revision"]
    revision = old + len(sequence)
    for obj in meta, data:
        obj.update(session_revision=revision, event_cursor=cursor(viewer, revision))
    seal(meta, data)
    delta = dict(schema_version="event-delta-v6-viewer-identities", session_id=SESSION, game_id=FIXTURE.game,
                 visibility_role="player", command_id=None, supplied_cursor=cursor(viewer, old),
                 next_cursor=meta["event_cursor"], from_revision=old, to_revision=revision,
                 projection_state_hash=meta["projection_state_hash"], has_more=False, resync_required=False,
                 resync_reason=None, retention_limit=4096, revision_retention_limit=128, events=[
                     dict(event_id=f"view-event-{ref + i:064x}", sequence_number=i, event_type=t, payload=p)
                     for i, (t, p) in enumerate(sequence, old + 1)])
    return meta, data, delta


def ordered_frame(viewer, before, commander):
    meta, data, delta = final_frame(viewer, before)
    return append_order(viewer, meta, data, delta, commander, 1, 300 if viewer == A else 400)


def append_order(viewer, meta, data, delta, commander, number, ref):
    view = data["projection"]
    order = deepcopy(probe.reader.decision(view["pending_decision"]))
    option = order["options"][0 if commander else 1]
    result = dict(actor_id=B, request_id=order["request_id"], decision_type="resolve_sequencing_order",
                  result_id=f"view-result-{ref:064x}", selected_option_id=option["option_id"],
                  payload=deepcopy(option["payload"]))
    sequence = [("decision_recorded", dict(record_id=f"view-record-{ref:064x}", request=order, result=result))]
    if commander:
        ledger = view["public_command_point_ledgers"][1]
        source = dict(player_id=B, battle_round=number, source_kind="other", source_id=COMMANDER)
        index = len(ledger["transactions"]) + 1
        tx = dict(source, transaction_id=f"command-point:player-b:round-{number:02d}:{index:06d}", cap_exempt=False,
                  amount=1)
        sequence.append(("command_points_gained", dict(source, applied_amount=1, requested_amount=1, status="applied",
                                                       capped_reason=None, transaction=tx)))
        ledger["command_points"] += 1
        ledger["transactions"].append(deepcopy(tx))
    key = request_id(viewer, 9) if number == 1 else f"view-request-{ref:064x}"
    kind = "select_faction_rule_battle_round_option"
    common = dict(submission_kind="catalog_shadow_form_selection", battle_round=number, source_unit_instance_id=ENEMY,
                  hook_id="catalog-ir:shadow-form-choice")
    payload = dict(common, game_id=FIXTURE.game, active_player_id=A, player_id=B, phase="command",
                   available_shadow_form_source_ids=[WREATHED, PALL, LORD], catalog_record_id="record-Shadow Form",
                   source_ability_id="ability-Shadow Form", source_rule_id=SHADOW, source_rule_ir_hash="1" * 64)
    options = [dict(option_id="catalog-shadow-form:" + probe.digest(source)[:16], label=CATALOG[source]["name"],
                    payload=dict(common, selected_shadow_form_source_id=source,
                                 selected_shadow_form_rule_ir_hash=CATALOG[source]["ir_hash"],
                                 selected_ability_id=CATALOG[source]["ability_id"],
                                 selected_catalog_record_id=CATALOG[source]["record_id"]))
               for source in (WREATHED, PALL, LORD)]
    req = dict(actor_id=B, decision_type=kind, request_id=key, payload=payload, options=options)
    sequence.extend([("decision_requested", deepcopy(req)), ("battle_round_start_faction_rule_requested",
                     dict(actor_id=B, decision_type=kind, request_id=key, game_id=FIXTURE.game, battle_round=number))])
    meta["lifecycle_status"].update(pending_request_id=key, decision_type=kind)
    view["pending_decision"] = finite_request(req, "opportunity_window", "selected_option", 1)
    view["battlefield_view"]["interaction"]["request_id"] = key
    return append_events(viewer, meta, data, delta, sequence, ref)


def append_events(viewer, meta, data, delta, sequence, ref):
    first = meta["session_revision"] + 1
    delta["events"].extend(dict(event_id=f"view-event-{ref + i:064x}", sequence_number=i, event_type=t, payload=p)
                           for i, (t, p) in enumerate(sequence, first))
    revision = delta["events"][-1]["sequence_number"]
    for obj in (meta, data):
        obj.update(session_revision=revision, event_cursor=cursor(viewer, revision))
    delta.update(next_cursor=meta["event_cursor"], to_revision=revision)
    reseal(meta, data, delta)
    return meta, data, delta


def reseal(meta, data, delta):
    seal(meta, data)
    delta["projection_state_hash"] = meta["projection_state_hash"]


def form_selection(issued, source, ref, first_sequence, *, aura_window):
    number = issued["payload"]["battle_round"]
    option = next(o for o in issued["options"] if o["payload"]["selected_shadow_form_source_id"] == source)
    result = dict(actor_id=B, request_id=issued["request_id"], decision_type="select_faction_rule_battle_round_option",
                  result_id=f"view-result-{ref:064x}", selected_option_id=option["option_id"],
                  payload=deepcopy(option["payload"]))
    record = dict(record_id=f"view-record-{ref:064x}", request=issued, result=result)
    entry = CATALOG[source]
    link = dict(request_id=issued["request_id"], result_id=result["result_id"], selected_shadow_form_source_id=source)
    common = dict(link, hook_id="catalog-ir:shadow-form-choice", source_rule_id=SHADOW,
                  selected_shadow_form_rule_ir_hash=entry["ir_hash"])
    selection = dict(common, effect_kind="catalog_shadow_form_selection", source_rule_ir_hash="1" * 64,
                     source_catalog_record_id="record-Shadow Form", selected_catalog_record_id=entry["record_id"],
                     selected_option_id=result["selected_option_id"])
    effect = dict(effect_id=f"opaque-form-effect-{number}", source_rule_id=SHADOW, owner_player_id=B,
                  target_unit_instance_ids=[ENEMY], started_battle_round=number, started_phase="command",
                  expiration=dict(expiration_kind="end_battle_round", battle_round=number, phase=None, player_id=None),
                  effect_payload=selection)
    auras, effects, records = [], [], []
    targets = [] if source == PALL else [ENEMY]
    for index, clause in enumerate(deepcopy(entry["clauses"]), 1):
        rule = dict(source_id=source, rule_id=entry["rule_id"], clause_id=clause["clause_id"],
                    conditions=clause["conditions"])
        aura = dict(rule, core_rule_source_id="gw-11e-core-aura-psychic:aura-abilities",
                    source_unit_instance_id=ENEMY, affected_unit_instance_ids=list(targets))
        auras.append(aura)
        records.append(dict(event_id=f"view-event-{ref + first_sequence + index:064x}",
                            event_type="rule_execution_aura_evaluated", payload=deepcopy(aura)))
        context = dict(game_id=FIXTURE.game, player_id=B, active_player_id=A, battle_round=number, phase="command",
                       source_unit_instance_id=ENEMY, source_model_instance_id="defender",
                       timing_window_id=aura_window,
                       target_player_id=None, target_unit_instance_ids=[],
                       trigger_payload=dict(link, source="catalog_shadow_form_selection"), record_persisting_effects=False)
        effects.append(dict(rule, effect_kind="generic_rule_execution", rule_ir_hash=entry["ir_hash"], effect_index=0,
                            target_unit_instance_ids=list(targets), target=clause["target"], duration=clause["duration"],
                            effect=clause["effects"][0], context=context))
    execution = dict(rule_id=entry["rule_id"], source_id=source, rule_ir_hash=entry["ir_hash"], status="applied",
                     reason=None, applied_clause_ids=[aura["clause_id"] for aura in auras],
                     victory_point_transactions=[], command_point_transactions=[], aura_evaluations=deepcopy(auras),
                     created_persisting_effects=[], target_bindings=[],
                     effect_payloads=effects, event_records=records, replay_payload=dict(event_count=2, executed_clause_count=2))
    selected = dict(common, game_id=FIXTURE.game, player_id=B, source_unit_instance_id=ENEMY, phase="command",
                    battle_round=number, selection_effect=effect, rule_execution=execution,
                    created_persisting_effect_ids=[f"opaque-aura-{number}-{i}" for i in (1, 2)] if targets else [])
    return [("decision_recorded", record), ("rule_execution_aura_evaluated", auras[0]),
            ("rule_execution_aura_evaluated", auras[1]), ("catalog_shadow_form_selected", selected)]


def move_frame(viewer, before, commander, source):
    meta, data, delta = ordered_frame(viewer, before, commander)
    view = data["projection"]
    issued = deepcopy(probe.reader.decision(view["pending_decision"]))
    ref = 600 if viewer == A else 700
    turn = dict(game_id=FIXTURE.game, active_player_id=A, battle_round=1)
    sequence = form_selection(issued, source, ref, meta["session_revision"] + 1,
                              aura_window=f"view-window-{ref:064x}")
    ledgers = view["public_command_point_ledgers"]

    def gain(player, kind, origin, count):
        common = dict(player_id=player, battle_round=1, source_kind=kind, source_id=origin)
        tx = dict(common, transaction_id=f"command-point:{player}:round-01:00000{count}",
                  amount=1, cap_exempt=kind != "other")
        award = dict(common, applied_amount=1, requested_amount=1, status="applied", capped_reason=None, transaction=tx)
        sequence.append(("command_points_gained", award))
        ledger = ledgers[int(player == B)]
        ledger["command_points"] = count
        ledger["transactions"].append(deepcopy(tx))
        return deepcopy(award)

    def window(number):
        item = dict(timing_window=dict(turn, window_id=f"view-window-{ref + number:064x}"), resolution_order=[])
        sequence.extend([("timing_window_opened", item), ("timing_window_resolved", deepcopy(item))])

    if not commander:
        gain(B, "other", COMMANDER, 1)
    sequence.append(("timing_window_resolved", deepcopy(delta["events"][10]["payload"])))
    window(1)
    sequence.append(("objective_marker_phase_start_proximity_snapshot", {}))
    window(2)
    sequence.extend([("command_phase_start_synchronous_hooks_completed", {}),
                     ("command_phase_start_effect_pass_completed", {}), ("command_phase_start_boundary_completed", {})])
    origin = "gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-a"
    gains = [gain(A, "command_phase_start", origin, 1), gain(B, "command_phase_start", origin, 2)]
    sequence.extend([("command_step_started", dict(turn, phase="command", command_point_gains=gains)),
                     ("command_phase_scoring_hooks_resolved", {}), ("battle_shock_step_snapshot_created", {}),
                     ("battle_shock_step_completed", {})])
    window(3)
    control = f"view-record-{ref + 90:064x}"
    sequence.append(("end_boundary_objective_control_determined",
                     dict(game_id=FIXTURE.game, battle_round=1, phase="command", record_ids=[control])))
    window(4)
    if viewer == A:
        checkpoint = dict(turn, player_id=A, phase="command", boundary_kind="primary_scoring_commit",
                          schema_version="primary-mission-boundary-checkpoint-v1")
        sequence.append(("primary_scoring_commit_checkpoint_recorded",
                         dict(checkpoint=checkpoint, scoring_player_id=A, scoring_boundary_kind="ordinary",
                              objective_control_record_id=control)))
    sequence.append(("battle_phase_completed", dict(turn, completed_phase="command", next_phase="movement")))
    window(5)
    key = request_id(viewer, 10)
    payload = dict(unit_instance_id=probe.ATTACHED, component_unit_instance_ids=[CLAWS, HARP],
                   model_instance_ids=[f"guard-{i}" for i in range(10)] + ["leader"], unit_location="battlefield")
    option = dict(option_id=probe.ATTACHED, label="Daemonettes + Infernal Enrapturess", payload=payload)
    req = dict(actor_id=A, request_id=key, decision_type="select_movement_unit", options=[option],
               payload=dict(turn, phase="movement", source_rule_id="gw-11e-core-rules:movement-phase:move-units-step"))
    sequence.extend([("objective_marker_phase_start_proximity_snapshot", {}),
                     ("movement_phase_entered", dict(turn, phase="movement")), ("decision_requested", deepcopy(req))])
    meta["lifecycle_status"].update(actor_id=A, pending_request_id=key, decision_type="select_movement_unit")
    view.update(current_battle_phase="movement", pending_decision=finite_request(req, "entity_selection", "selected_entities", 1),
                public_victory_point_ledgers=[dict(player_id=p, victory_points=0, transactions=[]) for p in (A, B)])
    view["pending_decision"]["interaction"]["constraints"]["entity_kinds"] = ["unit"]
    view["battlefield_view"]["interaction"].update(
        request_id=key, selected_or_acting_entity_ids=[], measurement_overlays=[], path_overlays=[],
        legal_candidate_refs=[dict(reference_kind="decision_option", reference_id=probe.ATTACHED)])
    return append_events(viewer, meta, data, delta, sequence, ref)


def unit_frame(viewer, before, commander, source):
    meta, data, delta = move_frame(viewer, before, commander, source)
    view = data["projection"]
    issued = deepcopy(probe.reader.decision(view["pending_decision"]))
    ref = 800 if viewer == A else 900
    result = dict(actor_id=A, request_id=issued["request_id"], decision_type="select_movement_unit",
                  result_id=f"view-result-{ref:064x}", selected_option_id=probe.ATTACHED,
                  payload=deepcopy(issued["options"][0]["payload"]))
    record = dict(record_id=f"view-record-{ref:064x}", request=issued, result=result)
    payload = dict(issued["payload"], unit_instance_id=probe.ATTACHED)
    effect = dict(payload, request_id=issued["request_id"], result_id=result["result_id"],
                  unit_location="battlefield", phase_body_status="unit_selected")
    options = [
        dict(option_id="advance", label="Advance", payload=dict(
            movement_phase_action="advance", unit_instance_id=probe.ATTACHED, movement_mode="advance")),
        dict(option_id="normal_move", label="Normal Move", payload=dict(
            movement_phase_action="normal_move", unit_instance_id=probe.ATTACHED, movement_mode="normal")),
        dict(option_id="remain_stationary", label="Remain Stationary", payload=dict(
            movement_phase_action="remain_stationary", unit_instance_id=probe.ATTACHED,
            model_movements=[], movement_inches=0, witness=None))]
    key = request_id(viewer, 11)
    req = dict(actor_id=A, request_id=key, decision_type="select_movement_action", payload=payload, options=options)
    sequence = [("decision_recorded", record), ("movement_unit_selected", effect), ("decision_requested", deepcopy(req))]
    meta["lifecycle_status"].update(pending_request_id=key, decision_type="select_movement_action")
    view["pending_decision"] = finite_request(req, "finite_option_list", "selected_option", 1)
    ui = view["pending_decision"]["interaction"]
    ui.update(selected_entity_ids=[probe.ATTACHED], display_hints=dict(confirm_label="Confirm Option", decline_label=None))
    ui["submission_variants"][0]["display_label"] = "Confirm Option"
    ui["constraints"]["entity_kinds"] = []
    view["battlefield_view"]["interaction"].update(request_id=key, selected_or_acting_entity_ids=[probe.ATTACHED],
                                                  legal_candidate_refs=[])
    return append_events(viewer, meta, data, delta, sequence, ref)


def overwatch_request(phase, ref, actor, viewer):
    step = "end_movement_phase_reactions"
    window = f"view-window-{ref:064x}"
    trigger = dict(trigger_window="end_opponent_movement_phase", timing_window_id=window)
    descriptor = dict(descriptor_id="core-fire-overwatch-end-opponent-movement", trigger_kind="end_phase",
                      source_step=step, phase="movement", source_rule_id="core:fire-overwatch", metadata=trigger)
    timing = dict(phase, window_id=window, descriptor=descriptor, trigger_event_id=None)
    reaction = dict(timing_window=timing, blocks_parent=True, eligible_player_ids=[actor])
    key = f"view-request-{ref:064x}"
    rule = dict(name="Fire Overwatch", stratagem_id="fire-overwatch", handler_id="core:fire-overwatch",
                source_id="gw-11e-core-stratagems:core:fire-overwatch", category="strategic_ploy", command_point_cost=1,
                target_descriptor="One friendly unengaged unit (excluding TITANIC units).",
                when_descriptor="End of your opponent\u2019s Movement phase.",
                effect_descriptor="Your unit shoots using Snap Shooting (15.09).",
                restrictions_descriptor="matched play same stratagem per phase",
                timing=dict(trigger_kind="end_phase", timing_window_id=None, phase="movement"),
                target_spec=dict(enumerable=False, target_kind="friendly_unit", required_keywords=[],
                                 required_keywords_any=[], required_faction_keywords=[], excluded_keywords=[],
                                 excluded_faction_keywords=[], target_policy_id="out_of_phase_shooting_unit"),
                restriction_policy=dict(once_per_turn=False, once_per_battle=False, same_stratagem_per_phase=True,
                                        same_unit_target_per_phase=True, once_per_target_per_phase=False,
                                        allow_battle_shocked_targets=False), eligible_roll_types=[], effect_payload=None)
    catalog_ref = 1202 if viewer == A else 1402
    catalog = dict(record_id=f"view-record-{catalog_ref:064x}", availability_kind="core", disabled=False,
                   detachment_id=None, definition=rule)
    context = dict(phase, player_id=actor, trigger_kind="end_phase", timing_window_id=window, trigger_payload=trigger.copy())
    identity = dict(request_id=key, actor_id=actor, decision_type="submit_stratagem_target_proposal")
    target = dict(identity, proposal_kind="stratagem_target_binding", context=context, catalog_record=catalog,
                  target_binding=None, effect_selection=None)
    handler = dict(declinable=True, proposal_request=target)
    payload = dict(handler, handler_payload=deepcopy(handler), interrupts_parent=True, reaction_window=reaction,
                   parent=dict(phase="movement", step=step))
    option = dict(option_id="submit_parameterized_payload", label="Submit Parameterized Payload",
                  payload=dict(submission_kind="parameterized"))
    return dict(identity, payload=payload, options=[option])


def overwatch_interaction():
    schema = "proposal-payload.schema.json#/$defs/stratagem_target_submission"
    constraints = dict(candidate_option_ids=["submit_parameterized_payload"], minimum_selections=1,
                       maximum_selections=1, entity_kinds=["target"], placement_kinds=[], maximum_distance_in=None,
                       minimum_enemy_distance_in=None, must_preserve_coherency=None, may_enter_engagement_range=None,
                       exact_model_count=None, submission_schema_ref="parameterized-submission.schema.json",
                       proposal_schema_ref=schema)
    variant = dict(variant_id="stratagem_target_binding", interaction_kind="entity_selection",
                   required_inputs=["selected_entities"], display_label="Confirm Selection", proposal_schema_ref=schema)
    return dict(schema_version="interaction-descriptor-v2-variants", submission_kind="parameterized",
                interaction_kind="entity_selection", proposal_kind="stratagem_target_binding",
                required_inputs=["selected_entities"], selected_entity_ids=[], constraints=constraints,
                submission_variants=[variant], display_hints=dict(confirm_label="Confirm Selection", decline_label=None))


def hold_frame(viewer, before, commander, source):
    return append_hold(viewer, *unit_frame(viewer, before, commander, source), owner=A, ref=1200 if viewer == A else 1400)


def append_hold(viewer, meta, data, delta, *, owner, ref):
    view = data["projection"]
    issued = deepcopy(probe.reader.decision(view["pending_decision"]))
    actor = B if owner == A else A
    phase = dict(game_id=FIXTURE.game, active_player_id=owner, battle_round=1, phase="movement")
    result = dict(actor_id=owner, request_id=issued["request_id"], decision_type="select_movement_action",
                  result_id=f"view-result-{ref:064x}", selected_option_id="remain_stationary",
                  payload=deepcopy(issued["options"][-1]["payload"]))
    record = dict(record_id=f"view-record-{ref:064x}", request=issued, result=result)
    activation = dict(phase, **deepcopy(result["payload"]), request_id=issued["request_id"],
                      result_id=result["result_id"], phase_body_status="activation_complete")
    completed = dict(phase, step="move_units", phase_body_status="move_units_complete", unarrived_reserve_count=0)
    control = dict(game_id=FIXTURE.game, battle_round=1, phase="movement", record_ids=[f"view-record-{ref + 1:064x}"],
                   source_rule_id="gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first")
    if owner == B:
        movement = next(e["payload"] for e in reversed(delta["events"])
                        if e["event_type"] == "objective_marker_phase_start_proximity_snapshot")
        control["record_ids"] = [movement["source_objective_control_record"]["record_id"]]
    descriptor = dict(descriptor_id=f"timing-window:{FIXTURE.game}:round-01:turn:{owner}:phase:movement:end:descriptor",
                      trigger_kind="end_phase", phase="movement", source_rule_id="core-rules-lifecycle-timing",
                      source_step="movement", metadata=None)
    end = dict(timing_window=dict(phase, window_id=f"view-window-{ref + 1:064x}", descriptor=descriptor,
                                  trigger_event_id=None), resolution_order=["non_mission_rules", "mission_rules"])
    req = overwatch_request(phase, ref, actor, viewer)
    key = req["request_id"]
    opened = dict(request_id=key, parent_phase="movement", parent_step="end_movement_phase_reactions",
                  reaction_window=deepcopy(req["payload"]["reaction_window"]))
    sequence = [("decision_recorded", record), ("movement_activation_completed", activation),
                ("move_units_completed", completed), ("end_boundary_objective_control_determined", control),
                ("timing_window_opened", end), ("reaction_window_opened", opened), ("decision_requested", deepcopy(req))]
    meta["lifecycle_status"].update(actor_id=actor, pending_request_id=key, decision_type=req["decision_type"])
    view.update(pending_proposal=deepcopy(req["payload"]["proposal_request"]), public_stratagem_use_records=[],
                pending_decision=dict(req, interaction=overwatch_interaction(), is_parameterized=True,
                                      schema_version="decision-request-view-v6-viewer-identities"))
    refs = [dict(reference_kind="decision_option", reference_id="submit_parameterized_payload")]
    view["battlefield_view"]["interaction"] = dict(request_id=key, selected_or_acting_entity_ids=[],
                                                   legal_candidate_refs=refs, path_overlays=[], measurement_overlays=[])
    return append_events(viewer, meta, data, delta, sequence, ref)


def draught_request(phase, ref):
    trigger = dict(selected_unit_instance_ids=[], shot_unit_instance_ids=[], skipped_unit_instance_ids=[])
    context = dict(phase, player_id=A, timing_window_id=f"view-window-{ref:064x}",
                   trigger_kind="during_phase", trigger_payload=trigger)
    catalog = dict(record_id=f"view-record-{ref + 1:064x}", availability_kind="detachment",
                   detachment_id="daemonic-incursion", disabled=False, definition=deepcopy(SYNTHETIC_DRAUGHT))
    binding = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=probe.ATTACHED)
    options = [
        dict(option_id="decline_stratagem_window", label="Decline Stratagem Window",
             payload=dict(submission_kind="decline_stratagem_window")),
        dict(option_id="use-stratagem:000008437004:target:attached-unit:army-alpha:claws", label="Draught of Terror",
             payload=dict(submission_kind="use_stratagem", context=deepcopy(context),
                          catalog_record=catalog, target_binding=binding, effect_selection=None)),
    ]
    return dict(actor_id=A, decision_type="use_stratagem", request_id=f"view-request-{ref:064x}",
                payload=dict(finite=True, stratagem_context=context), options=options)


def decline_frame(viewer, before, commander, source):
    return append_decline(viewer, *hold_frame(viewer, before, commander, source), owner=A,
                          ref=1600 if viewer == A else 1800)


def append_decline(viewer, meta, data, delta, *, owner, ref):
    view = data["projection"]
    issued = deepcopy(probe.reader.decision(view["pending_decision"]))
    actor = B if owner == A else A
    turn = dict(game_id=FIXTURE.game, active_player_id=owner, battle_round=1)
    result = dict(actor_id=actor, request_id=issued["request_id"], decision_type="submit_stratagem_target_proposal",
                  result_id=f"view-result-{ref:064x}", selected_option_id="submit_parameterized_payload",
                  payload=dict(submission_kind="decline_stratagem_window"))
    record = dict(record_id=f"view-record-{ref:064x}", request=issued, result=result)
    reaction = issued["payload"]["reaction_window"]
    decline = dict(turn, phase="movement", player_id=actor, trigger_kind="end_phase",
                   decision_type=result["decision_type"], timing_window_id=reaction["timing_window"]["window_id"],
                   request_id=result["request_id"], result_id=result["result_id"])
    resumed = dict(parent_phase="movement", parent_step="end_movement_phase_reactions",
                   decision_record=deepcopy(record), reaction_window=deepcopy(reaction))
    end = deepcopy(delta["events"][-3]["payload"])
    transition = dict(turn, completed_phase="movement", next_phase="shooting", phase_body_status="move_units_complete")
    phase = dict(turn, phase="shooting")
    # Populate the earlier Movement snapshot only for the history comparison on this route.
    previous = next(e["payload"] for e in reversed(delta["events"])
                    if e["event_type"] == "objective_marker_phase_start_proximity_snapshot")
    if owner == A:
        objectives = deepcopy(SYNTHETIC_OBJECTIVES)
        boundary = next(e["payload"] for e in reversed(delta["events"])
                        if e["event_type"] == "end_boundary_objective_control_determined")
        previous.update(source_objective_control_record=dict(record_id=boundary["record_ids"][0], results=objectives),
                        objective_ids_by_unit_instance_id={})
    control = dict(phase, record_id=f"view-record-{ref + 2:064x}", timing="phase_end", battlefield_id="board",
                   results=deepcopy(previous["source_objective_control_record"]["results"]))
    snapshot_id = f"objective-proximity:{FIXTURE.game}:round-01:turn:{owner}:phase:shooting:start"
    proximity = dict(phase, snapshot_id=snapshot_id, source_objective_control_record=control, removed_model_ids=[],
                     objective_ids_by_unit_instance_id=deepcopy(previous["objective_ids_by_unit_instance_id"]))
    start = phase_window(turn, "shooting", "start", ref + 1)
    sequence = [
        ("decision_recorded", record), ("stratagem_window_declined", decline), ("reaction_window_resolved", resumed),
        ("reaction_parent_resumed", deepcopy(resumed)), ("timing_window_resolved", end),
        ("battle_phase_completed", transition), ("objective_marker_phase_start_proximity_snapshot", proximity),
        ("timing_window_opened", start), ("timing_window_resolved", deepcopy(start)),
    ]
    view.update(current_battle_phase="shooting", pending_proposal=None)
    key = f"view-request-{ref:064x}"
    if owner == A:
        req = draught_request(phase, ref)
        opened = dict(phase, player_id=A, request_id=key, phase_body_status="active_shooting_phase_stratagem_pending",
                      stratagem_context=deepcopy(req["payload"]["stratagem_context"]))
        sequence.extend([("decision_requested", deepcopy(req)),
                         ("active_shooting_phase_stratagem_window_opened", opened)])
        view["pending_decision"] = stratagem_request(req)
        view["battlefield_view"]["interaction"].update(request_id=key, legal_candidate_refs=[])
    else:
        options = [
            dict(option_id=ENEMY, label="Be'lakor", payload=dict(unit_instance_id=ENEMY)),
            dict(option_id="complete_shooting_phase", label="Complete Shooting Phase", payload=dict(
                phase, submission_kind="complete_shooting_phase", phase_body_status="shooting_phase_complete",
                skipped_unit_ids=[ENEMY])),
        ]
        req = dict(actor_id=B, decision_type="select_shooting_unit", request_id=key, payload=phase, options=options)
        sequence.append(("decision_requested", deepcopy(req)))
        unit_selection(view, req)
    meta["lifecycle_status"].update(actor_id=owner, pending_request_id=key, decision_type=req["decision_type"])
    return append_events(viewer, meta, data, delta, sequence, ref)


def stratagem_request(req):
    pending = finite_request(req, "opportunity_window", "selected_option", 1)
    ui = pending["interaction"]
    ui["display_hints"] = dict(confirm_label="Resolve Opportunity", decline_label="Decline")
    ui["submission_variants"][0]["display_label"] = "Resolve Opportunity"
    ui["constraints"].update(entity_kinds=[], placement_kinds=[], maximum_distance_in=None,
                             minimum_enemy_distance_in=None, must_preserve_coherency=None,
                             may_enter_engagement_range=None, exact_model_count=None, proposal_schema_ref=None)
    return pending


def paid_events(view, phase, result, context):
    use_id = "stratagem-use:player-a:round-01:000001"
    tx_id = "command-point:player-a:round-01:000002"
    source = dict(player_id=A, battle_round=1, source_kind="stratagem_spend", source_id=use_id)
    tx = dict(source, transaction_id=tx_id, amount=-1, cap_exempt=False)
    spend = dict(source, transaction=tx, requested_amount=1, applied_amount=1, status="applied", insufficient_reason=None)
    ledger = view["public_command_point_ledgers"][0]
    ledger["command_points"] = 0
    ledger["transactions"].append(deepcopy(tx))
    use = dict(player_id=A, active_player_id=A, phase="shooting", battle_round=1, use_id=use_id,
               stratagem_id="000008437004", source_id="synthetic-source", handler_id="generic:rule-ir",
               request_id=result["request_id"], result_id=result["result_id"], selected_option_id=result["selected_option_id"],
               timing_window_id=context["timing_window_id"], target_binding=deepcopy(result["payload"]["target_binding"]),
               targeted_unit_instance_ids=[probe.ATTACHED], affected_unit_instance_ids=[probe.ATTACHED],
               command_point_cost=1, command_point_transaction_id=tx_id, command_point_modifier_ids=[],
               command_point_modifier_source_ids=[], effects_resolved=True, unresolved_reason=None,
               effect_selection=None, effect_payload=dict(rule_ir=deepcopy(SYNTHETIC_RULE)))
    view["public_stratagem_use_records"] = [deepcopy(use)]
    binding = dict(rule_id="synthetic-rule", source_id="synthetic-rule", clause_id="binding",
                   target_kind="friendly_unit", target_unit_instance_ids=[probe.ATTACHED], target_player_id=A)
    events = [("command_points_spent", spend), ("stratagem_used", use), ("rule_execution_target_bound", binding)]
    trigger = dict(selected_unit_instance_ids=[], shot_unit_instance_ids=[], skipped_unit_instance_ids=[],
                   stratagem_id="000008437004", stratagem_use_id=use_id, effect_selection=None, stratagem_context=context)
    scope = dict(phase, player_id=A, timing_window_id=context["timing_window_id"], source_unit_instance_id=probe.ATTACHED,
                 source_model_instance_id=None, source_keywords=[], target_unit_instance_ids=[probe.ATTACHED],
                 target_player_id=A, trigger_payload=trigger, record_persisting_effects=True)
    for clause in deepcopy(SYNTHETIC_RULE["clauses"][1:]):
        effect = dict(rule_id="synthetic-rule", source_id="synthetic-rule", rule_ir_hash="b" * 64,
                      clause_id=clause["clause_id"], effect_kind="generic_rule_execution", effect_index=0,
                      source_span=clause["source_span"], target_unit_instance_ids=[probe.ATTACHED],
                      effect=clause["effects"][0], target=clause["target"], duration=clause["duration"],
                      context=deepcopy(scope))
        if clause["conditions"]:
            effect["conditions"] = clause["conditions"]
        events.append(("rule_execution_effect_applied", effect))
    return events


def unit_selection(view, request):
    pending = view["pending_decision"] = finite_request(request, "entity_selection", "selected_entities", 1)
    ui = pending["interaction"]
    ui["display_hints"] = dict(confirm_label="Confirm Selection", decline_label=None)
    ui["submission_variants"][0]["display_label"] = "Confirm Selection"
    ui["constraints"].update(entity_kinds=["unit"], placement_kinds=[], maximum_distance_in=None,
                             minimum_enemy_distance_in=None, must_preserve_coherency=None,
                             may_enter_engagement_range=None, exact_model_count=None, proposal_schema_ref=None)
    refs = [dict(reference_kind="decision_option", reference_id=o["option_id"]) for o in request["options"]]
    view["battlefield_view"]["interaction"].update(request_id=request["request_id"], legal_candidate_refs=refs)


def shooting_frame(viewer, before, commander, form, paid):
    meta, data, delta = decline_frame(viewer, before, commander, form)
    view = data["projection"]
    issued = deepcopy(probe.reader.decision(view["pending_decision"]))
    ref = 2000 if viewer == A else 2200
    phase = dict(game_id=FIXTURE.game, active_player_id=A, battle_round=1, phase="shooting")
    option = issued["options"][1 if paid else 0]
    context = issued["payload"]["stratagem_context"]
    result = dict(actor_id=A, request_id=issued["request_id"], decision_type="use_stratagem",
                  result_id=f"view-result-{ref:064x}", selected_option_id=option["option_id"], payload=deepcopy(option["payload"]))
    record = dict(record_id=f"view-record-{ref:064x}", request=issued, result=result)
    sequence = [("decision_recorded", record)]
    if paid:
        sequence.extend(paid_events(view, phase, result, context))
    else:
        declined = dict(phase, player_id=A, trigger_kind="during_phase", decision_type="use_stratagem",
                        request_id=issued["request_id"], result_id=result["result_id"],
                        timing_window_id=context["timing_window_id"])
        sequence.append(("stratagem_window_declined", declined))
    key = f"view-request-{ref:064x}"
    options = [
        dict(option_id=probe.ATTACHED, label="Attached Unit: Daemonettes / Infernal Enrapturess",
             payload=dict(unit_instance_id=probe.ATTACHED)),
        dict(option_id="complete_shooting_phase", label="Complete Shooting Phase", payload=dict(
            phase, submission_kind="complete_shooting_phase", phase_body_status="shooting_phase_complete",
            skipped_unit_ids=[probe.ATTACHED])),
    ]
    request = dict(actor_id=A, decision_type="select_shooting_unit", request_id=key, payload=phase, options=options)
    sequence.append(("decision_requested", deepcopy(request)))
    meta["lifecycle_status"].update(pending_request_id=key, decision_type="select_shooting_unit")
    unit_selection(view, request)
    return append_events(viewer, meta, data, delta, sequence, ref)


def shooter_frame(viewer, before, commander, form, paid):
    meta, data, delta = shooting_frame(viewer, before, commander, form, paid)
    view = data["projection"]
    issued = deepcopy(probe.reader.decision(view["pending_decision"]))
    ref = 2400 if viewer == A else 2600
    result = dict(actor_id=A, request_id=issued["request_id"], decision_type="select_shooting_unit",
                  result_id=f"view-result-{ref:064x}", selected_option_id=probe.ATTACHED,
                  payload=dict(unit_instance_id=probe.ATTACHED))
    record = dict(record_id=f"view-record-{ref:064x}", request=issued, result=result)
    unit = dict(game_id=FIXTURE.game, active_player_id=A, phase="shooting", battle_round=1,
                unit_instance_id=probe.ATTACHED)
    selected = dict(unit, request_id=issued["request_id"], result_id=result["result_id"],
                    phase_body_status="unit_selected")
    key = f"view-request-{ref:064x}"
    source = dict(unit, source_decision_request_id=issued["request_id"], source_decision_result_id=result["result_id"])
    normal = dict(option_id="normal", label="Normal Shooting",
                  payload=dict(source, submission_kind="select_shooting_type", shooting_type="normal"))
    offer = dict(source, legal_shooting_types=["normal"])
    request = dict(actor_id=A, decision_type="select_shooting_type", request_id=key, payload=offer, options=[normal])
    sequence = [("decision_recorded", record), ("shooting_unit_selected", selected),
                ("decision_requested", deepcopy(request)),
                ("shooting_type_selection_requested", deepcopy(dict(offer, request_id=key)))]
    meta["lifecycle_status"].update(pending_request_id=key, decision_type="select_shooting_type")
    pending = view["pending_decision"] = finite_request(request, "finite_option_list", "selected_option", 1)
    ui = pending["interaction"]
    ui.update(selected_entity_ids=[probe.ATTACHED], display_hints=dict(confirm_label="Confirm Option", decline_label=None))
    ui["submission_variants"][0]["display_label"] = "Confirm Option"
    ui["constraints"].update(entity_kinds=[], placement_kinds=[], maximum_distance_in=None,
                             minimum_enemy_distance_in=None, must_preserve_coherency=None,
                             may_enter_engagement_range=None, exact_model_count=None, proposal_schema_ref=None)
    view["battlefield_view"]["interaction"].update(request_id=key, selected_or_acting_entity_ids=[probe.ATTACHED],
                                                   legal_candidate_refs=[])
    view["model_display_by_id"] = {
        model: dict(model_instance_id=model, unit_instance_id=unit, visible_status="visible",
                    starting_wounds=2, wounds_remaining=2)
        for unit, members in MEMBERS.items() for model in members}
    return append_events(viewer, meta, data, delta, sequence, ref)


def phase_window(turn, phase, edge, number):
    prefix = f"timing-window:{FIXTURE.game}:round-{turn['battle_round']:02d}:turn:{turn['active_player_id']}"
    if phase:
        prefix += ":phase:" + phase
    descriptor = dict(descriptor_id=f"{prefix}:{edge}:descriptor", phase=phase,
                      trigger_kind=edge + ("_phase" if phase else "_turn"),
                      source_rule_id="core-rules-lifecycle-timing", source_step=phase or "player_turn", metadata=None)
    timing = dict(turn, phase=phase, window_id=f"view-window-{number:064x}", descriptor=descriptor,
                  trigger_event_id=None)
    return dict(timing_window=timing, resolution_order=["non_mission_rules", "mission_rules"] if edge == "end" else [])


def normal_frame(viewer, before, commander, form, *, paid=False):
    meta, data, delta = shooter_frame(viewer, before, commander, form, paid)
    view = data["projection"]
    issued = deepcopy(probe.reader.decision(view["pending_decision"]))
    ref = 2800 if viewer == A else 3000
    result = dict(actor_id=A, request_id=issued["request_id"], decision_type="select_shooting_type",
                  result_id=f"view-result-{ref:064x}", selected_option_id="normal",
                  payload=deepcopy(issued["options"][0]["payload"]))
    record = dict(record_id=f"view-record-{ref:064x}", request=issued, result=result)
    turn = dict(game_id=FIXTURE.game, active_player_id=A, battle_round=1)
    shooting = dict(turn, phase="shooting")
    selected = dict(shooting, unit_instance_id=probe.ATTACHED, shooting_type="normal",
                    request_id=issued["request_id"], result_id=result["result_id"],
                    phase_body_status="shooting_type_selected")
    shooter = delta["events"][-3]["payload"]
    completion = dict(shooting, player_id=A, unit_instance_id=probe.ATTACHED, shooting_type="normal",
                      source_decision_request_id=shooter["request_id"], source_decision_result_id=shooter["result_id"],
                      type_request_id=issued["request_id"], type_result_id=result["result_id"],
                      out_of_phase=False, firing_deck_embarked_unit_instance_ids=[])
    closed = dict(shooting, phase_body_status="shooting_phase_complete", skipped_unit_ids=[])
    opening = next(e["payload"] for e in reversed(delta["events"])
                   if e["event_type"] == "objective_marker_phase_start_proximity_snapshot")
    control = dict(game_id=FIXTURE.game, battle_round=1, phase="shooting",
                   record_ids=[opening["source_objective_control_record"]["record_id"]],
                   source_rule_id="gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first")

    end = phase_window(turn, "shooting", "end", ref)
    transition = dict(turn, completed_phase="shooting", next_phase="charge", phase_body_status="shooting_phase_complete")
    start = phase_window(turn, "charge", "start", ref + 1)
    charge = dict(turn, phase="charge")
    snapshot = dict(charge, snapshot_id=f"objective-proximity:{FIXTURE.game}:round-01:turn:player-a:phase:charge:start",
                    removed_model_ids=[], objective_ids_by_unit_instance_id={},
                    source_objective_control_record=dict(charge, record_id=f"view-record-{ref + 2:064x}",
                        timing="phase_end", battlefield_id="board",
                        results=deepcopy(SYNTHETIC_OBJECTIVES)))
    key = f"view-request-{ref:064x}"
    context = dict(charge, player_id=A, trigger_kind="during_phase", timing_window_id=f"view-window-{ref + 2:064x}")
    catalog = dict(record_id=f"view-record-{ref + 3:064x}", definition=SYNTHETIC_SURGE, disabled=False,
                   availability_kind="detachment", detachment_id="daemonic-incursion")
    options = [dict(option_id="decline_stratagem_window", label="Decline Stratagem Window",
                    payload=dict(submission_kind="decline_stratagem_window"))]
    for unit in (CLAWS, HARP):
        target = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=unit)
        options.append(dict(option_id="use-stratagem:000008437003:target:" + unit, label="Warp Surge",
                            payload=dict(submission_kind="use_stratagem", context=deepcopy(context),
                                         catalog_record=deepcopy(catalog), target_binding=target, effect_selection=None)))
    request = dict(request_id=key, actor_id=A, decision_type="use_stratagem", options=options,
                   payload=dict(finite=True, stratagem_context=context))
    sequence = [
        ("decision_recorded", record), ("shooting_type_selected", selected),
        ("shooting_without_attacks_completed", completion), ("shooting_phase_completed", closed),
        ("end_boundary_objective_control_determined", control),
        ("timing_window_opened", end), ("timing_window_resolved", deepcopy(end)),
        ("battle_phase_completed", transition), ("timing_window_opened", start),
        ("timing_window_resolved", deepcopy(start)), ("objective_marker_phase_start_proximity_snapshot", snapshot),
        ("decision_requested", deepcopy(request)),
    ]
    meta["lifecycle_status"].update(pending_request_id=key, decision_type="use_stratagem")
    view.update(current_battle_phase="charge", pending_decision=stratagem_request(request))
    view["battlefield_view"]["interaction"].update(request_id=key, selected_or_acting_entity_ids=[])
    for card in view["model_display_by_id"].values():
        wounds = {CLAWS: 1, HARP: 3, ENEMY: 20}[card["unit_instance_id"]]
        card.update(starting_wounds=wounds, wounds_remaining=wounds)
    return append_events(viewer, meta, data, delta, sequence, ref)


def fight_events(fight):
    stages = ("start", "pile_in", "fight", "consolidate", "end")
    owner = fight["active_player_id"]
    other = A if owner == B else B
    for kind, step, band, next_actor, piled, consolidated in (
            ("fight_phase_started", "pile_in", 0, owner, [], []),
            ("pile_in_step_completed", "fight", 0, owner, [A, B], []),
            ("fight_step_completed", "consolidate", 1, other, [A, B], []),
            ("consolidate_step_completed", "end", 1, other, [A, B], [A, B])):
        statuses = ["complete"] * stages.index(step) + ["active"] + ["pending"] * (4 - stages.index(step))
        state = dict(
            battle_round=1, active_player_id=owner, current_step=step, phase_complete=False, active_activation=None,
            allocated_model_ids_this_phase=[], attack_sequence=None, overrun_pile_in_completed_activation_result_ids=[],
            step_states=[dict(step=s, status=v) for s, v in zip(stages, statuses, strict=True)],
            pile_in_state=dict(completed_player_ids=piled, completed_unit_ids=[], next_player_id=owner, step="pile_in"),
            consolidate_state=dict(completed_player_ids=consolidated, completed_unit_ids=[], next_player_id=owner,
                                   step="consolidate"),
            fight_order_state=dict(
                activation_selections=[], current_band_index=band, eligible_passes=[], next_player_id=next_actor,
                engaged_at_fight_step_start_unit_ids=[], fights_first_registry=deepcopy(SYNTHETIC_FIRST),
                ordering_bands=["fights_first", "remaining_combats"], passed_player_ids=[], resolved_interrupts=[],
                remaining_combats_activation_since_band_entry=False, selected_to_fight_unit_ids=[]))
        yield kind, dict(fight, phase_body_status=kind, fight_phase_state=state)


def warp_frame(viewer, before, commander, form, *, paid=False):
    meta, data, delta = normal_frame(viewer, before, commander, form, paid=paid)
    view = data["projection"]
    ref = 3200 if viewer == A else 3400
    issued = deepcopy(probe.reader.decision(view["pending_decision"]))
    result = dict(actor_id=A, request_id=issued["request_id"], decision_type="use_stratagem",
                  result_id=f"view-result-{ref:064x}", selected_option_id="decline_stratagem_window",
                  payload=dict(submission_kind="decline_stratagem_window"))
    record = dict(record_id=f"view-record-{ref:064x}", request=issued, result=result)
    turn = dict(game_id=FIXTURE.game, active_player_id=A, battle_round=1)
    charge = dict(turn, phase="charge")
    decline = dict(charge, player_id=A, request_id=issued["request_id"], result_id=result["result_id"],
                   trigger_kind="during_phase", decision_type="use_stratagem",
                   timing_window_id=issued["payload"]["stratagem_context"]["timing_window_id"])
    complete = dict(charge, phase_body_status="charge_phase_complete", skipped_unit_ids=[])
    control = delta["events"][-2]["payload"]["source_objective_control_record"]
    boundary = dict(game_id=FIXTURE.game, battle_round=1, phase="charge", record_ids=[control["record_id"]],
                    source_rule_id="gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first")
    end = phase_window(turn, "charge", "end", ref)
    transition = dict(turn, completed_phase="charge", next_phase="fight", phase_body_status="charge_phase_complete")
    fight = dict(turn, phase="fight")
    source = dict(deepcopy(control), phase="fight", record_id=f"view-record-{ref + 1:064x}")
    snapshot = dict(fight, removed_model_ids=[], objective_ids_by_unit_instance_id={},
                    snapshot_id=f"objective-proximity:{FIXTURE.game}:round-01:turn:player-a:phase:fight:start",
                    source_objective_control_record=source)
    start = phase_window(turn, "fight", "start", ref + 1)
    finish = phase_window(turn, "fight", "end", ref + 2)
    key = f"view-request-{ref:064x}"
    context = dict(fight, player_id=B, trigger_kind="end_phase", timing_window_id=f"view-window-{ref + 3:064x}")
    participant = ("stratagem:end-fight:1:player-a:player-b:player-b:gw-11e-phase17s-faction-stratagem-activation-"
                   "2026-27:phase17s:stratagem:chaos-daemons:shadow-legion:000009979007:phase:fight")
    catalog = dict(record_id=f"view-record-{ref + 2:064x}", definition=deepcopy(SYNTHETIC_BINDING),
                   availability_kind="detachment", detachment_id="shadow-legion", disabled=False)
    options = [
        dict(option_id="decline_stratagem_window", label="Decline Stratagem Window",
             payload=dict(submission_kind="decline_stratagem_window")),
        dict(option_id="use-stratagem:000009979007:target:" + ENEMY, label="BINDING SHADOW", payload=dict(
            submission_kind="use_stratagem", context=deepcopy(context), catalog_record=catalog, effect_selection=None,
            target_binding=dict(target_kind="friendly_unit", target_player_id=B, target_unit_instance_id=ENEMY))),
    ]
    request = dict(request_id=key, actor_id=B, decision_type="use_stratagem", options=options,
                   payload=dict(finite=True, stratagem_context=context, timing_participant_id=participant))
    notice = dict(fight, player_id=B, request_id=key, stratagem_context=deepcopy(context),
                  timing_participant_id=participant)
    sequence = [
        ("decision_recorded", record), ("stratagem_window_declined", decline), ("charge_phase_completed", complete),
        ("end_boundary_objective_control_determined", boundary),
        ("timing_window_opened", end), ("timing_window_resolved", deepcopy(end)),
        ("battle_phase_completed", transition), ("objective_marker_phase_start_proximity_snapshot", snapshot),
        ("timing_window_opened", start), ("timing_window_resolved", deepcopy(start)), *fight_events(fight),
        ("end_boundary_objective_control_determined", dict(boundary, phase="fight", record_ids=[source["record_id"]])),
        ("timing_window_opened", finish), ("decision_requested", deepcopy(request)),
        ("end_fight_stratagem_requested", notice),
    ]
    meta["lifecycle_status"].update(pending_request_id=key, actor_id=B)
    view.update(current_battle_phase="fight", pending_decision=stratagem_request(request))
    view["battlefield_view"]["interaction"].update(request_id=key)
    return append_events(viewer, meta, data, delta, sequence, ref)


def scoring_event(view, turn, control, *, phase="fight"):
    states = []
    for army in view["battlefield_state"]["placed_armies"]:
        for unit in army["unit_placements"]:
            key = unit["unit_instance_id"]
            points = {HARP: 1, CLAWS: 2, ENEMY: 5}[key]
            oc = json.dumps(dict(applied_modifier_ids=[], base=points, raw=points, final=points,
                                 characteristic="objective_control", value_kind="numeric"),
                            sort_keys=True, separators=(",", ":"))
            for pose in unit["model_placements"]:
                states.append(dict(alive=True, presence="battlefield", component_unit_instance_id=key,
                                   rules_unit_instance_id=probe.ATTACHED if key != ENEMY else ENEMY,
                                   owner_player_id=army["player_id"], model_instance_id=pose["model_instance_id"],
                                   logical_terrain_area_ids=[], wounds_remaining={HARP: 3, CLAWS: 1, ENEMY: 20}[key],
                                   model_placement_json=json.dumps(pose, sort_keys=True, separators=(",", ":")),
                                   source_objective_control_json=oc, resolved_objective_control_json=oc))
    checkpoint = dict(turn, phase=phase, player_id=turn["active_player_id"], boundary_kind="primary_scoring_commit",
                      battlefield_id="board",
                      schema_version="primary-mission-boundary-checkpoint-v1", active_primary_marker_jsons=[],
                      active_secondary_mission_ids=["assassination", "bring-it-down"], mission_action_prior_use_jsons=[],
                      attached_unit_formation_jsons=deepcopy(SYNTHETIC_FORMATION), shot_unit_instance_ids=[],
                      advanced_unit_state_jsons=[], battle_shocked_unit_instance_ids=[], fell_back_unit_state_jsons=[],
                      objective_control_modifier_sources=[], model_states=sorted(states, key=lambda m: m["model_instance_id"]))
    key = probe.digest(checkpoint)
    checkpoint.update(checkpoint_hash=key, checkpoint_id="primary-mission-boundary:" + key)
    return dict(checkpoint=checkpoint, scoring_player_id=turn["active_player_id"], scoring_boundary_kind="ordinary",
                objective_control_record_id=control)


def binding_frame(viewer, before, commander, form):
    meta, data, delta = warp_frame(viewer, before, commander, form)
    view = data["projection"]
    ref = 3600 if viewer == A else 3800
    issued = deepcopy(probe.reader.decision(view["pending_decision"]))
    result = dict(actor_id=B, decision_type="use_stratagem", request_id=issued["request_id"],
                  result_id=f"view-result-{ref:064x}", selected_option_id="decline_stratagem_window",
                  payload=dict(submission_kind="decline_stratagem_window"))
    record = dict(record_id=f"view-record-{ref:064x}", request=issued, result=result)
    prior = dict(game_id=FIXTURE.game, battle_round=1, active_player_id=A)
    turn = dict(prior, active_player_id=B)
    decline = dict(prior, player_id=B, phase="fight", result_id=result["result_id"], decision_type="use_stratagem",
                   request_id=issued["request_id"], trigger_kind="end_phase",
                   timing_window_id=issued["payload"]["stratagem_context"]["timing_window_id"])
    events = delta["events"]
    complete = deepcopy(events[-5]["payload"])
    complete["phase_body_status"] = "fight_phase_complete"
    complete["fight_phase_state"]["phase_complete"] = True
    complete["fight_phase_state"]["step_states"][-1]["status"] = "complete"
    control = f"view-record-{ref + 1:064x}"
    boundary = dict(events[-4]["payload"], record_ids=[control])

    end = phase_window(prior, None, "end", ref)
    start = phase_window(turn, None, "start", ref + 1)
    command = dict(turn, phase="command")
    opened = phase_window(turn, "command", "start", ref + 2)
    snapshot = deepcopy(events[-11]["payload"])
    snapshot.update(command, snapshot_id=f"objective-proximity:{FIXTURE.game}:round-01:turn:player-b:phase:command:start")
    source = snapshot["source_objective_control_record"]
    source.update(command, record_id=f"view-record-{ref + 2:064x}")
    objective = dict(turn, player_id=B, controlled_objective_ids=[],
                     source_id=f"{FIXTURE.game}:primary-turn-start:round-01:player-b",
                     state_id=f"primary-turn-start:{FIXTURE.game}:round-01:player-b",
                     source_objective_control_record=dict(deepcopy(source), timing="turn_start",
                                                          record_id=f"view-record-{ref + 3:064x}"))
    units = [dict(rules_unit_instance_id=rule, component_memberships=[
        dict(unit_instance_id=key, evaluated_model_instance_ids=sorted(MEMBERS[key]), logical_terrain_area_ids=[],
             objective_marker_witnesses=[]) for key in members])
        for rule, members in ((ENEMY, [ENEMY]), (probe.ATTACHED, [CLAWS, HARP]))]
    snapshots = [dict(turn, active_player_id=p, rules_unit_memberships=deepcopy(units),
                      snapshot_id=f"primary-rules-unit-turn-start:{FIXTURE.game}:round-01:{p}",
                      source_id=f"{FIXTURE.game}:primary-rules-unit-turn-start:round-01:{p}") for p in (A, B)]
    first = deepcopy(objective)
    first.update(active_player_id=A, player_id=A, source_id=f"{FIXTURE.game}:primary-turn-start:round-01:player-a",
                 state_id=f"primary-turn-start:{FIXTURE.game}:round-01:player-a")
    first["source_objective_control_record"].update(active_player_id=A, record_id=f"view-record-{ref + 5:064x}")
    # A's opening phases refer to the viewer's own phase-end records. The unit held.
    phases = (e["payload"] for e in events if e["event_type"] == "objective_marker_phase_start_proximity_snapshot")
    controls = (e["payload"] for e in events if e["event_type"] == "end_boundary_objective_control_determined")
    for name in ("command", "movement"):
        phase = dict(prior, phase=name)
        key = f"objective-proximity:{FIXTURE.game}:round-01:turn:player-a:phase:{name}:start"
        phase_record = dict(deepcopy(source), **phase, record_id=next(controls)["record_ids"][0])
        next(phases).update(phase, snapshot_id=key, source_objective_control_record=phase_record, removed_model_ids=[],
                            objective_ids_by_unit_instance_id={})
    events[6]["payload"] = dict(prior, primary_objective_turn_start_state=first,
                                primary_rules_unit_turn_start_snapshot=deepcopy(snapshots[0]))
    evidence = dict(turn, primary_objective_turn_start_state=objective,
                    primary_rules_unit_turn_start_snapshot=deepcopy(snapshots[1]))
    transition = dict(turn, completed_phase="fight", next_phase="command", phase_body_status="fight_phase_complete")
    hooks = dict(command, **deepcopy(SYNTHETIC_PROVIDERS))
    effect = dict(command, effect_pass_index=1, provider_dispositions=[], provider_registry_fingerprint="c" * 64)
    gains = []
    for i, row in enumerate(view["public_command_point_ledgers"], 2):
        actor = row["player_id"]
        origin = dict(player_id=actor, battle_round=1, source_kind="command_phase_start",
                      source_id="gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-b")
        tx = dict(origin, transaction_id=f"command-point:{actor}:round-01:{i:06d}", amount=1, cap_exempt=True)
        gains.append(dict(origin, status="applied", applied_amount=1, requested_amount=1, capped_reason=None,
                          transaction=deepcopy(tx)))
        row["command_points"] += 1
        row["transactions"].append(tx)
    key = f"view-request-{ref:064x}"
    context = dict(command, player_id=B, trigger_kind="during_phase", timing_window_id=f"view-window-{ref + 3:064x}")
    participant = (f"stratagem:command-stratagems:{FIXTURE.game}:1:player-b:player-b:"
                   "gw-11e-phase17s-faction-stratagem-activation-2026-27:"
                   "phase17s:stratagem:chaos-daemons:shadow-legion:000009979004:phase:command")
    options = deepcopy(issued["options"])
    options[1].update(option_id="use-stratagem:000009979004:target:" + ENEMY, label="DEATH DENIED")
    options[1]["payload"].update(context=deepcopy(context))
    options[1]["payload"]["catalog_record"].update(record_id=f"view-record-{ref + 4:064x}",
                                                   definition=deepcopy(SYNTHETIC_DEATH))
    req = dict(actor_id=B, request_id=key, decision_type="use_stratagem", options=options,
               payload=dict(finite=True, stratagem_context=context, timing_participant_id=participant))
    notice = dict(command, player_id=B, request_id=key, stratagem_context=deepcopy(context),
                  timing_participant_id=participant)
    sequence = [
        ("decision_recorded", record), ("stratagem_window_declined", decline), ("fight_phase_completed", complete),
        ("timing_window_resolved", deepcopy(events[-3]["payload"])),
        ("end_boundary_objective_control_determined", boundary), ("timing_window_opened", end)]
    if viewer == A:
        sequence.append(("primary_scoring_commit_checkpoint_recorded", scoring_event(view, prior, control)))
    sequence.extend([
        ("timing_window_resolved", deepcopy(end)), ("primary_turn_start_evidence_recorded", evidence),
        ("battle_phase_completed", transition), ("timing_window_opened", start),
        ("timing_window_resolved", deepcopy(start)), ("objective_marker_phase_start_proximity_snapshot", snapshot),
        ("timing_window_opened", opened), ("timing_window_resolved", deepcopy(opened)),
        ("command_phase_start_synchronous_hooks_completed", hooks), ("command_phase_start_effect_pass_completed", effect),
        ("command_phase_start_boundary_completed", deepcopy(hooks)), ("command_points_gained", gains[0]),
        ("command_points_gained", gains[1]), ("command_step_started", dict(command, command_point_gains=deepcopy(gains))),
        ("command_phase_scoring_hooks_resolved", dict(command, timing="command_step_after_cp_before_battle_shock")),
        ("decision_requested", deepcopy(req)), ("command_phase_stratagem_requested", notice)])
    meta["lifecycle_status"].update(pending_request_id=key)
    view.update(current_battle_phase="command", active_player_id=B, primary_rules_unit_turn_start_snapshots=snapshots,
                pending_decision=stratagem_request(req))
    view["battlefield_view"]["interaction"].update(request_id=key)
    return append_events(viewer, meta, data, delta, sequence, ref)


def death_frame(viewer, before, commander, form):
    meta, data, delta = binding_frame(viewer, before, commander, form)
    view = data["projection"]
    ref = 4200 if viewer == A else 4500
    turn = dict(game_id=FIXTURE.game, active_player_id=B, battle_round=1)
    command = dict(turn, phase="command")
    snapshot = deepcopy(delta["events"][-12]["payload"])
    issued = deepcopy(probe.reader.decision(view["pending_decision"]))
    sequence = []

    def decline(request, number):
        result = dict(actor_id=B, decision_type="use_stratagem", request_id=request["request_id"],
                      result_id=f"view-result-{number:064x}", selected_option_id="decline_stratagem_window",
                      payload=dict(submission_kind="decline_stratagem_window"))
        record = dict(record_id=f"view-record-{number:064x}", request=deepcopy(request), result=result)
        effect = dict(command, player_id=B, trigger_kind="during_phase", decision_type="use_stratagem",
                      timing_window_id=request["payload"]["stratagem_context"]["timing_window_id"],
                      request_id=request["request_id"], result_id=result["result_id"])
        sequence.extend([("decision_recorded", record), ("stratagem_window_declined", effect)])

    def offer(number):
        options = deepcopy(issued["options"])
        context = options[1]["payload"]["context"]
        context["timing_window_id"] = f"view-window-{number:064x}"
        request = dict(actor_id=B, decision_type="use_stratagem", request_id=f"view-request-{number:064x}",
                       options=options, payload=dict(finite=True, stratagem_context=deepcopy(context)))
        sequence.append(("decision_requested", request))
        return request

    decline(issued, ref)
    decline(offer(ref + 1), ref + 1)
    strength = dict(player_id=B, unit_instance_id=ENEMY, current_model_count=1, starting_model_count=1,
                    single_model_starting_wounds=20, single_model_wounds_remaining=20,
                    is_at_half_strength=False, is_below_half_strength=False, is_below_starting_strength=False)
    unit = dict(unit_instance_id=ENEMY, component_unit_instance_ids=[ENEMY], below_half_strength_context=strength,
                eligibility_reasons=[], forced_test_applications=[], is_battle_shocked=False)
    shock = dict(command, battle_shock_phase_start_unit_ids=[], battle_shock_candidate_inventory=[unit])
    done = dict(command, battle_shock_results=[], battle_shock_test_count=0, completed_battle_shock_test_request_ids=[])
    abilities = phase_window(turn, "command", "abilities", ref + 2)
    abilities["timing_window"]["descriptor"].update(trigger_kind="during_phase", source_step="command_abilities",
                                                     source_rule_id="rule:08:08.04:1")
    sequence.extend([("battle_shock_step_snapshot_created", shock), ("battle_shock_step_completed", done),
                     ("timing_window_opened", abilities), ("timing_window_resolved", deepcopy(abilities))])
    decline(offer(ref + 3), ref + 3)
    movement = dict(turn, phase="movement")
    source = snapshot["source_objective_control_record"]
    control = dict(game_id=FIXTURE.game, battle_round=1, phase="command", record_ids=[source["record_id"]],
                   source_rule_id="gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first")
    end = phase_window(turn, "command", "end", ref + 4)
    transition = dict(turn, completed_phase="command", next_phase="movement", phase_body_status="command_phase_complete")
    start = phase_window(turn, "movement", "start", ref + 5)
    snapshot.update(movement, snapshot_id=f"objective-proximity:{FIXTURE.game}:round-01:turn:player-b:phase:movement:start")
    source.update(movement, record_id=f"view-record-{ref + 4:064x}")
    key = f"view-request-{ref + 4:064x}"
    mover = dict(unit_instance_id=ENEMY, component_unit_instance_ids=[ENEMY], model_instance_ids=["defender"],
                 unit_location="battlefield")
    request = dict(actor_id=B, decision_type="select_movement_unit", request_id=key,
                   payload=dict(movement, source_rule_id="gw-11e-core-rules:movement-phase:move-units-step"),
                   options=[dict(option_id=ENEMY, label="Be'lakor", payload=mover)])
    sequence.extend([
        ("end_boundary_objective_control_determined", control), ("timing_window_opened", end),
        ("timing_window_resolved", deepcopy(end)), ("battle_phase_completed", transition),
        ("timing_window_opened", start), ("timing_window_resolved", deepcopy(start)),
        ("objective_marker_phase_start_proximity_snapshot", snapshot), ("movement_phase_entered", movement),
        ("decision_requested", deepcopy(request))])
    meta["lifecycle_status"].update(pending_request_id=key, decision_type="select_movement_unit")
    view.update(current_battle_phase="movement")
    unit_selection(view, request)
    return append_events(viewer, meta, data, delta, sequence, ref)


def defender_unit_frame(viewer, before, commander, form):
    meta, data, delta = death_frame(viewer, before, commander, form)
    view = data["projection"]
    issued = deepcopy(probe.reader.decision(view["pending_decision"]))
    ref = 4800 if viewer == A else 5000
    result = dict(actor_id=B, decision_type="select_movement_unit", request_id=issued["request_id"],
                  result_id=f"view-result-{ref:064x}", selected_option_id=ENEMY,
                  payload=deepcopy(issued["options"][0]["payload"]))
    record = dict(record_id=f"view-record-{ref:064x}", request=issued, result=result)
    payload = dict(issued["payload"], unit_instance_id=ENEMY)
    effect = dict(payload, request_id=issued["request_id"], result_id=result["result_id"],
                  unit_location="battlefield", phase_body_status="unit_selected")
    moves = [
        ("advance", "Advance", "advance", "advance"),
        ("advance:fly_take_to_skies", "Advance - Take To Skies", "advance", "fly_take_to_skies"),
        ("normal_move", "Normal Move", "normal_move", "normal"),
        ("normal_move:fly_take_to_skies", "Normal Move - Take To Skies", "normal_move", "fly_take_to_skies"),
    ]
    options = [dict(option_id=key, label=label, payload=dict(
        unit_instance_id=ENEMY, movement_phase_action=kind, movement_mode=mode)) for key, label, kind, mode in moves]
    options.append(dict(option_id="remain_stationary", label="Remain Stationary", payload=dict(
        movement_phase_action="remain_stationary", unit_instance_id=ENEMY, model_movements=[], movement_inches=0, witness=None)))
    key = f"view-request-{ref:064x}"
    request = dict(actor_id=B, request_id=key, decision_type="select_movement_action", payload=payload, options=options)
    sequence = [("decision_recorded", record), ("movement_unit_selected", effect), ("decision_requested", deepcopy(request))]
    meta["lifecycle_status"].update(pending_request_id=key, decision_type="select_movement_action")
    pending = view["pending_decision"] = finite_request(request, "finite_option_list", "selected_option", 1)
    ui = pending["interaction"]
    ui.update(selected_entity_ids=[ENEMY], display_hints=dict(confirm_label="Confirm Option", decline_label=None))
    ui["submission_variants"][0]["display_label"] = "Confirm Option"
    ui["constraints"].update(entity_kinds=[], placement_kinds=[], maximum_distance_in=None,
                             minimum_enemy_distance_in=None, must_preserve_coherency=None,
                             may_enter_engagement_range=None, exact_model_count=None, proposal_schema_ref=None)
    view["battlefield_view"]["interaction"].update(request_id=key, selected_or_acting_entity_ids=[ENEMY],
                                                  legal_candidate_refs=[])
    return append_events(viewer, meta, data, delta, sequence, ref)


def append_defender_end(viewer, meta, data, delta):
    view = data["projection"]
    issued = deepcopy(probe.reader.decision(view["pending_decision"]))
    ref = 7200 if viewer == A else 7500
    turn = dict(game_id=FIXTURE.game, active_player_id=B, battle_round=1)
    result = dict(actor_id=B, request_id=issued["request_id"], result_id=f"view-result-{ref:064x}",
                  decision_type="select_shooting_unit", selected_option_id="complete_shooting_phase",
                  payload=deepcopy(issued["options"][1]["payload"]))
    record = dict(record_id=f"view-record-{ref:064x}", request=issued, result=result)
    declared = dict(turn, phase="shooting", phase_body_status="shooting_phase_complete", skipped_unit_ids=[ENEMY])
    shooting = delta["events"][-4]["payload"]["source_objective_control_record"]
    sequence = [
        ("decision_recorded", record), ("shooting_phase_completion_declared", declared),
        ("shooting_phase_completed", dict(declared, phase_body_status="complete", skipped_unit_ids=[ENEMY])),
    ]

    def boundary(phase, key):
        sequence.append(("end_boundary_objective_control_determined", dict(
            game_id=FIXTURE.game, battle_round=1, phase=phase, record_ids=[key],
            source_rule_id="gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first")))

    def window(phase, edge, i):
        item = phase_window(turn, phase, edge, ref + i)
        sequence.extend([("timing_window_opened", item), ("timing_window_resolved", deepcopy(item))])

    def proximity(phase, i):
        key = f"view-record-{ref + i:064x}"
        obj = dict(turn, phase=phase, removed_model_ids=[], objective_ids_by_unit_instance_id={},
                   snapshot_id=f"objective-proximity:{FIXTURE.game}:round-01:turn:player-b:phase:{phase}:start",
                   source_objective_control_record=dict(deepcopy(shooting), phase=phase, record_id=key))
        sequence.append(("objective_marker_phase_start_proximity_snapshot", obj))
        return key

    boundary("shooting", shooting["record_id"])
    window("shooting", "end", 0)
    sequence.append(("battle_phase_completed", dict(turn, completed_phase="shooting", next_phase="charge",
                                                   phase_body_status="shooting_phase_complete")))
    window("charge", "start", 1)
    charge = proximity("charge", 1)
    sequence.append(("charge_phase_completed", dict(turn, phase="charge", phase_body_status="charge_phase_complete",
                                                   skipped_unit_ids=[])))
    boundary("charge", charge)
    window("charge", "end", 2)
    sequence.append(("battle_phase_completed", dict(turn, completed_phase="charge", next_phase="fight",
                                                   phase_body_status="charge_phase_complete")))
    fight = proximity("fight", 2)
    window("fight", "start", 3)
    sequence.extend(fight_events(dict(turn, phase="fight")))
    complete = deepcopy(sequence[-1][1])
    complete["phase_body_status"] = "fight_phase_complete"
    complete["fight_phase_state"]["phase_complete"] = True
    complete["fight_phase_state"]["step_states"][-1]["status"] = "complete"
    boundary("fight", fight)
    finish = phase_window(turn, "fight", "end", ref + 4)
    sequence.extend([("timing_window_opened", finish), ("fight_phase_completed", complete),
                     ("timing_window_resolved", deepcopy(finish))])
    control = f"view-record-{ref + 3:064x}"
    boundary("fight", control)
    end = phase_window(turn, None, "end", ref + 5)
    sequence.append(("timing_window_opened", end))
    if viewer == B:
        sequence.append(("primary_scoring_commit_checkpoint_recorded", scoring_event(view, turn, control)))
    sequence.append(("timing_window_resolved", deepcopy(end)))
    descriptor = dict(descriptor_id=f"timing-window:{FIXTURE.game}:round-01:battle-round:end:descriptor",
                      phase=None, source_rule_id="core-rules-lifecycle-timing", source_step="battle_round",
                      trigger_kind="end_battle_round", metadata=None)
    closed = dict(timing_window=dict(turn, active_player_id=A, window_id=f"view-window-{ref + 6:064x}",
                                     trigger_event_id=None, phase=None, descriptor=descriptor),
                  resolution_order=["non_mission_rules", "mission_rules"])
    following = dict(turn, active_player_id=A, battle_round=2)
    snapshots = view["primary_rules_unit_turn_start_snapshots"]
    snapshots.append(dict(deepcopy(snapshots[0]), battle_round=2,
                          snapshot_id=f"primary-rules-unit-turn-start:{FIXTURE.game}:round-02:player-a",
                          source_id=f"{FIXTURE.game}:primary-rules-unit-turn-start:round-02:player-a"))
    source = dict(deepcopy(shooting), **following, phase="command", timing="turn_start",
                  record_id=f"view-record-{ref + 4:064x}")
    objective = dict(following, player_id=A, controlled_objective_ids=[], source_objective_control_record=source,
                     state_id=f"primary-turn-start:{FIXTURE.game}:round-02:player-a",
                     source_id=f"{FIXTURE.game}:primary-turn-start:round-02:player-a")
    evidence = dict(following, primary_rules_unit_turn_start_snapshot=deepcopy(snapshots[-1]),
                    primary_objective_turn_start_state=objective)
    key = f"view-request-{ref:064x}"
    opened, req = round_order(2, key, ref + 7)
    notice = dict(actor_id=B, decision_type="resolve_sequencing_order", game_id=FIXTURE.game,
                  battle_round=2, request_id=key)
    sequence.extend([
        ("timing_window_opened", closed), ("timing_window_resolved", deepcopy(closed)),
        ("primary_turn_start_evidence_recorded", evidence),
        ("battle_phase_completed", dict(following, completed_phase="fight", next_phase="command",
                                        phase_body_status="fight_phase_complete")),
        ("timing_window_opened", dict(timing_window=deepcopy(opened), resolution_order=[])),
        ("decision_requested", deepcopy(req)), ("battle_round_start_faction_rule_requested", notice),
    ])
    meta["lifecycle_status"].update(pending_request_id=key, decision_type="resolve_sequencing_order")
    pending = finite_request(req, "ordered_sequencing", "ordered_options", None)
    ui = pending["interaction"]
    ui["display_hints"] = dict(confirm_label="Confirm Order", decline_label=None)
    ui["submission_variants"][0]["display_label"] = "Confirm Order"
    ui["constraints"].update(entity_kinds=[], placement_kinds=[], maximum_distance_in=None,
                             minimum_enemy_distance_in=None, must_preserve_coherency=None,
                             may_enter_engagement_range=None, exact_model_count=None, proposal_schema_ref=None)
    view.update(following, current_battle_phase="command", pending_decision=pending)
    view["battlefield_view"]["interaction"].update(request_id=key, legal_candidate_refs=[])
    return append_events(viewer, meta, data, delta, sequence, ref)


def append_second_form(viewer, meta, data, delta, commander, source):
    view = data["projection"]
    turn = dict(game_id=FIXTURE.game, battle_round=2, active_player_id=A)
    command = dict(turn, phase="command")
    ref = 9000 if viewer == A else 9300
    issued = deepcopy(probe.reader.decision(view["pending_decision"]))
    first = next(e["payload"] for e in delta["events"] if e["event_type"] == "catalog_shadow_form_selected")
    window = first["rule_execution"]["effect_payloads"][0]["context"]["timing_window_id"]
    sequence = form_selection(issued, source, ref, meta["session_revision"] + 1, aura_window=window)

    def award(player, kind, origin):
        ledger = view["public_command_point_ledgers"][int(player == B)]
        number = len(ledger["transactions"]) + 1
        common = dict(player_id=player, battle_round=2, source_kind=kind, source_id=origin)
        tx = dict(common, amount=1, transaction_id=f"command-point:{player}:round-02:{number:06d}",
                  cap_exempt=kind == "command_phase_start")
        ledger["transactions"].append(deepcopy(tx))
        ledger["command_points"] += 1
        gain = dict(common, status="applied", transaction=tx, applied_amount=1, requested_amount=1, capped_reason=None)
        sequence.append(("command_points_gained", gain))
        return deepcopy(gain)

    def window(phase, edge, index):
        event = phase_window(turn, phase, edge, ref + index)
        if edge == "abilities":
            event["timing_window"]["descriptor"].update(trigger_kind="during_phase", source_step="command_abilities",
                                                        source_rule_id="rule:08:08.04:1")
        sequence.extend([("timing_window_opened", event), ("timing_window_resolved", deepcopy(event))])

    def snapshot(phase, index):
        key = f"view-record-{ref + index:064x}"
        control = dict(turn, phase=phase, timing="phase_end", battlefield_id="board", record_id=key,
                       results=deepcopy(SYNTHETIC_OBJECTIVES))
        event = dict(turn, phase=phase, source_objective_control_record=control, removed_model_ids=[],
                     objective_ids_by_unit_instance_id={},
                     snapshot_id=f"objective-proximity:{FIXTURE.game}:round-02:turn:player-a:phase:{phase}:start")
        sequence.append(("objective_marker_phase_start_proximity_snapshot", event))
        return key

    if not commander:
        award(B, "other", COMMANDER)
    opened = next(e["payload"] for e in reversed(delta["events"]) if e["event_type"] == "timing_window_opened")
    sequence.append(("timing_window_resolved", deepcopy(opened)))
    window(None, "start", 1)
    control = snapshot("command", 1)
    window("command", "start", 2)
    hooks = dict(command, **deepcopy(SYNTHETIC_PROVIDERS))
    effect = dict(command, effect_pass_index=1, provider_dispositions=[], provider_registry_fingerprint="c" * 64)
    sequence.extend([("command_phase_start_synchronous_hooks_completed", hooks),
                     ("command_phase_start_effect_pass_completed", effect),
                     ("command_phase_start_boundary_completed", deepcopy(hooks))])
    origin = "gw-11e-core-rules:command-phase:gain-core-cp:round-02:active-player-a"
    gains = [award(p, "command_phase_start", origin) for p in (A, B)]
    strength = dict(player_id=A, unit_instance_id=probe.ATTACHED, current_model_count=11, starting_model_count=11,
                    single_model_starting_wounds=None, single_model_wounds_remaining=None, is_at_half_strength=False,
                    is_below_half_strength=False, is_below_starting_strength=False)
    unit = dict(unit_instance_id=probe.ATTACHED, component_unit_instance_ids=[CLAWS, HARP], is_battle_shocked=False,
                eligibility_reasons=[], forced_test_applications=[], below_half_strength_context=strength)
    shock = dict(command, battle_shock_phase_start_unit_ids=[], battle_shock_candidate_inventory=[unit])
    done = dict(command, battle_shock_results=[], battle_shock_test_count=0, completed_battle_shock_test_request_ids=[])
    sequence.extend([
        ("command_step_started", dict(command, command_point_gains=gains)),
        ("command_phase_scoring_hooks_resolved", dict(command, timing="command_step_after_cp_before_battle_shock")),
        ("battle_shock_step_snapshot_created", shock), ("battle_shock_step_completed", done),
    ])
    window("command", "abilities", 3)
    sequence.append(("end_boundary_objective_control_determined", dict(
        game_id=FIXTURE.game, battle_round=2, phase="command", record_ids=[control],
        source_rule_id="gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first")))
    window("command", "end", 4)
    if viewer == A:
        sequence.append(("primary_scoring_commit_checkpoint_recorded", scoring_event(view, turn, control, phase="command")))
    sequence.append(("battle_phase_completed", dict(turn, completed_phase="command", next_phase="movement",
                                                   phase_body_status="command_phase_complete")))
    window("movement", "start", 5)
    snapshot("movement", 2)
    key = f"view-request-{ref:064x}"
    original = next(e["payload"] for e in delta["events"] if e["event_type"] == "decision_requested"
                    and e["payload"]["decision_type"] == "select_movement_unit")
    request = dict(deepcopy(original), request_id=key, payload=dict(original["payload"], battle_round=2))
    sequence.extend([("movement_phase_entered", dict(turn, phase="movement")), ("decision_requested", deepcopy(request))])
    meta["lifecycle_status"].update(actor_id=A, pending_request_id=key, decision_type="select_movement_unit")
    view["current_battle_phase"] = "movement"
    unit_selection(view, request)
    return append_events(viewer, meta, data, delta, sequence, ref)


class Attached495(unittest.TestCase):
    def setUp(self):
        self.local = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.path = self.local / ("attached495-" + "a" * 32 + ".json")
        self.fresh = [probe.FRESH, str(self.path)]
        self.verify = [probe.VERIFY, str(self.path)]
        self.verify_placement = ["--verify-placement", str(self.path)]
        self.commander = ["--verify-commander", str(self.path)]
        self.shadow = ["--verify-shadow", str(self.path)]
        self.before = [frame(actor, step) for step, (actor, _, _) in enumerate(SEQUENCE)]
        self.after = {viewer: frame(viewer, 7) for viewer in (A, B)}
        self.step = -1
        self.posts = []
        self.reads = []
        self.output = io.StringIO()
        self.enterContext(redirect_stdout(self.output))
        self.enterContext(redirect_stderr(self.output))
        self.enterContext(patch.dict(os.environ, {v: "synthetic-only" for v in probe.http_setup.TOKENS.values()},
                                     clear=True))
        self.enterContext(patch.dict(probe.main.__globals__, LOCAL=self.local, identity=lambda: None, setup=lambda: {},
                                     fixture=self.fixture, creation=self.create, validate_command=lambda _: None))
        self.enterContext(patch.object(probe.secrets, "token_hex", side_effect=self.entropy))
        self.get = self.enterContext(patch.object(probe.reader, "get", side_effect=self.read))
        self.post = self.enterContext(patch.object(probe.http_setup, "request", side_effect=self.write))
        self.created = 0
        self.serial = 0

    def entropy(self, size):
        self.assertEqual(size, 16)
        self.serial += 1
        return "1234abcd" * 4 if self.serial == 1 else f"{self.serial:032x}"

    def fixture(self, inputs, session):
        self.assertEqual(session, SESSION)
        return FIXTURE

    def create(self, inputs, game):
        self.created += 1
        self.assertEqual(game, FIXTURE.game)
        return dict(config=dict(game_id=game, private_rng_seed="synthetic-seed"))

    def read(self, viewer, path):
        self.assertIn(viewer, (A, B))
        self.reads.append((viewer, path))
        if self.step == 8:
            suffixes = ("", "/projection", f"/events?cursor={self.after[viewer][0]['event_cursor']}&limit=500")
            paths = [f"/sessions/{SESSION}" + suffix for suffix in suffixes]
            return deepcopy(self.final[viewer][paths.index(path)])
        self.assertIn(path, (f"/sessions/{SESSION}", f"/sessions/{SESSION}/projection"))
        self.assertTrue(0 <= self.step <= 7)
        meta, data = self.before[self.step] if self.step < 7 else self.after[viewer]
        return deepcopy(data if path.endswith("/projection") else meta)

    def write(self, viewer, path, body, expected=200):
        self.posts.append((viewer, body))
        if path == "/sessions":
            self.assertEqual((len(self.posts), viewer, expected), (1, ADMIN, 201))
            return metadata(ADMIN, 0, "created")
        self.assertEqual(path, f"/sessions/{SESSION}/commands")
        self.assertEqual(body["session_id"], SESSION)
        if self.step == -1:
            self.assertEqual(viewer, ADMIN)
            self.assertIsNone(body["request_id"])
            self.assertIsNone(body["result_id"])
            self.assertEqual(body["expected_session_revision"], 0)
            self.assertEqual(body["submission"], dict(submission_kind="start_session"))
            operation = "start_session"
            meta = metadata(viewer, 1)
        else:
            actor, _, revision = SEQUENCE[self.step]
            self.assertEqual((viewer, body["expected_session_revision"]), (actor, revision))
            self.assertEqual(body["request_id"], request_id(actor, self.step))
            self.assertEqual(body["result_id"], body["command_id"] + "-result")
            if self.step == 5:
                operation = "submit_parameterized_decision"
                self.assertEqual(body["submission"]["submission_kind"], "parameterized_payload")
                payload = body["submission"]["payload"]
                self.assertEqual(payload["proposal_request_id"], body["request_id"])
                self.assertEqual(payload["model_placements"], [dict(
                    army_id="army-beta", player_id=B, unit_instance_id=ENEMY, model_instance_id="defender",
                    pose=dict(position=dict(x=40.8, y=2.4, z=0), facing=dict(degrees=0)))])
            else:
                operation = "submit_finite_decision"
                option = (["fixed:assassination:bring_it_down"] * 2 + ["complete_reserve_declarations"] * 2
                          + ["deploy:" + ENEMY, None, "deploy:" + probe.ATTACHED])[self.step]
                self.assertEqual(body["submission"], dict(submission_kind="finite_option", option_id=option))
            if self.step == 4:
                meta = self.before[5][0]
            elif self.step == 6:
                meta = self.after[A][0]
            else:
                meta = metadata(actor, revision + 2)
        self.step += 1
        checkpoint = dict(session_revision=meta["session_revision"], event_cursor=meta["event_cursor"],
                          viewer_player_id=meta["visibility"]["player_id"], visibility_role=meta["visibility"]["role"],
                          projection_state_hash=meta["projection_state_hash"])
        return dict(schema_version="session-command-outcome-v47-contract", command_id=body["command_id"],
                    operation=operation, outcome_code="command_committed", committed=True, accepted=True,
                    checkpoint=checkpoint, session=deepcopy(meta))

    def test_no_arguments_are_offline(self):
        os.environ.clear()
        probe.run([])
        self.assertEqual(self.created, 1)
        self.get.assert_not_called()
        self.post.assert_not_called()
        self.assertEqual(list(self.local.iterdir()), [])

    def test_prepare_then_verify_both_viewers_without_admin(self):
        probe.run(self.fresh)
        self.assertEqual(self.step, 7)
        self.assertEqual(len(self.posts), 9)
        self.assertEqual(len({body["command_id"] for _, body in self.posts[1:]}), 8)
        saved = self.path.read_text(encoding="utf-8")
        receipt = json.loads(saved)
        self.assertEqual(receipt["session_id"], SESSION)
        self.assertEqual(receipt["checkpoints"], {p: probe.digest(self.after[p][0]) for p in (A, B)})
        self.assertEqual({p: receipt["baseline"][p]["cursor"] for p in (A, B)},
                         {p: self.after[p][0]["event_cursor"] for p in (A, B)})
        self.reads.clear()
        del os.environ[probe.http_setup.TOKENS[ADMIN]]
        self.post.reset_mock()
        self.post.side_effect = AssertionError("verify must never post")
        probe.run(self.verify)
        self.post.assert_not_called()
        self.assertEqual(self.reads, [(p, f"/sessions/{SESSION}" + suffix)
                                     for p in (A, B) for suffix in ("", "/projection")])
        self.assertEqual(self.path.read_text(encoding="utf-8"), saved)
        self.assertEqual((self.created, self.serial), (1, 9))
        for private in (SESSION, FIXTURE.game, "synthetic-only", "synthetic-seed", "private-", "view-request-"):
            self.assertNotIn(private, self.output.getvalue())

    def test_malformed_modes_paths_and_existing_receipts_stop_before_http(self):
        self.path.write_text("keep", encoding="utf-8")
        for args in ([probe.FRESH], ["--fresh", str(self.path)], self.fresh, self.verify,
                     [probe.FRESH, str(self.local / "private.json")], [probe.FRESH, self.path.name],
                     [probe.VERIFY, str(self.local.parent / self.path.name)], [probe.VERIFY, str(self.path), "extra"]):
            with self.subTest(args=args), self.assertRaises(SystemExit):
                probe.run(args)
        self.assertEqual(self.path.read_text(encoding="utf-8"), "keep")
        self.assertNotIn(str(self.path), self.output.getvalue())
        self.post.assert_not_called()
        self.get.assert_not_called()

    def placed(self):
        probe.run(self.fresh)
        self.step = 8
        self.final = {p: final_frame(p, self.after[p]) for p in (A, B)}
        self.reads.clear()
        self.post.reset_mock()
        self.post.side_effect = AssertionError("verify must never post")
        del os.environ[probe.http_setup.TOKENS[ADMIN]]

    def ordered(self, args):
        self.final = {p: ordered_frame(p, self.after[p], args == self.commander) for p in (A, B)}

    def test_legacy_receipt_only_supports_unchanged_verify(self):
        probe.run(self.fresh)
        saved = json.loads(self.path.read_bytes())
        del saved["baseline"]
        self.path.write_text(json.dumps(saved), encoding="utf-8")
        probe.run(self.verify)
        self.get.reset_mock()
        for args in (self.verify_placement, self.commander, self.shadow, ["--verify-shadowlord", str(self.path)],
                     ["--verify-shadowlordunit", str(self.path)]):
            with self.assertRaises(SystemExit):
                probe.run(args)
        self.get.assert_not_called()

    def test_verify_placement_reads_both_player_histories_without_mutation_or_private_output(self):
        self.placed()
        saved = self.path.read_bytes()
        probe.run(self.verify_placement)
        self.assertEqual(self.path.read_bytes(), saved)
        self.assertEqual([viewer for viewer, _ in self.reads], [A] * 3 + [B] * 3)
        self.assertIn("both histories confirm one attached deployment", self.output.getvalue())
        for private in (SESSION, FIXTURE.game, "synthetic-only", "private-", "view-request-", "view-event-"):
            self.assertNotIn(private, self.output.getvalue())
        self.post.assert_not_called()

    def test_verify_placement_rejects_bad_baselines_before_reads(self):
        self.placed()
        saved = json.loads(self.path.read_bytes())
        for key, value in (("cursor", "bad&limit=1"), ("revision", True), ("projection", "invalid"),
                           ("deployment", 1), ("extra", False)):
            with self.subTest(key=key), patch.dict(saved["baseline"][B], {key: value}):
                self.path.write_text(json.dumps(saved), encoding="utf-8")
                with self.assertRaises(SystemExit):
                    probe.run(self.verify_placement)
        self.assertFalse(self.reads)
        self.post.assert_not_called()

    def test_verify_placement_rejects_crossed_or_changed_checkpoints(self):
        self.placed()
        saved = json.loads(self.path.read_bytes())
        for obj, key, value in ((saved["checkpoints"], B, saved["checkpoints"][A]),
                                (saved["baseline"][A], "projection", "0" * 64),
                                (saved["baseline"][B], "deployment", saved["baseline"][A]["deployment"])):
            with self.subTest(key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                self.path.write_text(json.dumps(saved), encoding="utf-8")
                probe.run(self.verify_placement)

    def test_individually_consistent_player_histories_cannot_share_aliases(self):
        self.placed()
        first, second = (self.final[player][2]["events"] for player in (A, B))
        copied = first[0]["payload"]["record_id"]
        with patch.dict(second[0]["payload"], record_id=copied), patch.dict(
                second[1]["payload"], source_decision_record_id=copied), self.assertRaisesRegex(
                    SystemExit, "inconsistent player histories"):
            probe.run(self.verify_placement)
        with patch.dict(second[4], event_id=first[4]["event_id"]), self.assertRaisesRegex(
                SystemExit, "inconsistent player histories"):
            probe.run(self.verify_placement)

    def test_consistently_reissued_later_sequencing_choice_fails(self):
        self.placed()
        meta, data, delta = self.final[B]
        req = data["projection"]["pending_decision"]
        req["payload"]["previously_selected_participant_ids"] = ["earlier"]
        delta["events"][-2]["payload"] = deepcopy(probe.reader.decision(req))
        seal(meta, data)
        delta["projection_state_hash"] = meta["projection_state_hash"]
        with self.assertRaisesRegex(SystemExit, "wrong sequencing window"):
            probe.run(self.verify_placement)

    def test_verify_placement_requires_complete_single_decision_from_each_player(self):
        self.placed()
        for player in (A, B):
            delta = self.final[player][2]
            events = delta["events"]
            record, effect, placed = (event["payload"] for event in events[:3])
            submitted = record["result"]["payload"]["model_placements"]
            for obj, key, value in (
                    (delta, "has_more", True), (delta, "resync_required", True),
                    (delta, "supplied_cursor", cursor(B, 99)), (delta, "next_cursor", cursor(A, 99)),
                    (delta, "projection_state_hash", "1" * 64), (delta, "from_revision", 7),
                    (delta, "events", events[:-1]), (events[1], "event_id", events[0]["event_id"]),
                    (events[3], "sequence_number", events[4]["sequence_number"]),
                    (events[5], "event_type", "decision_recorded"), (events[6], "event_type", "decision_requested"),
                    (record["request"], "request_id", request_id(B, 94)), (record["result"], "actor_id", B),
                    (record["result"], "selected_option_id", "other"), (submitted[0], "unit_instance_id", HARP),
                    (submitted[0]["pose"]["position"], "x", 27.01), (submitted[-1]["pose"]["facing"], "degrees", False),
                    (effect, "source_decision_record_id", "other"), (effect["resolution"], "is_valid", False),
                    (effect["resolution"]["proposal"], "model_placements", submitted[::-1]),
                    (placed, "placed_model_count", 12), (placed["transition_batch"], "displacements", [{}]),
                    (placed["transition_batch"]["placements"][0], "model_instance_id", "leader"),
                    (events[8]["payload"], "battle_round", 2), (events[-2]["payload"], "actor_id", A),
                    (events[-1]["payload"], "request_id", request_id(B, 99))):
                with self.subTest(player=player, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                    probe.run(self.verify_placement)
        self.post.assert_not_called()

    def test_verify_placement_checks_both_board_representations_and_command_phase(self):
        self.placed()
        for player in (A, B):
            meta, data, delta = self.final[player]
            view = data["projection"]
            rows = view["battlefield_view"]["authoritative"]["models_by_id"]
            own, enemy = view["battlefield_state"]["placed_armies"]
            guards, leader = own["unit_placements"]
            defender = enemy["unit_placements"][0]["model_placements"][0]
            for obj, key, value in (
                    (view, "active_player_id", B), (view, "battle_round", True),
                    (view, "current_battle_phase", "movement"), (view, "pending_proposal", {}),
                    (view["pending_decision"], "actor_id", A), (view["pending_decision"], "is_parameterized", True),
                    (own, "unit_placements", [guards, leader, leader]), (leader, "unit_instance_id", probe.ATTACHED),
                    (guards["model_placements"][0], "unit_instance_id", HARP),
                    (guards["model_placements"][9]["pose"]["position"], "y", 56),
                    (defender["pose"]["position"], "x", 40.81), (rows["defender"]["pose"], "facing_degrees", 1),
                    (rows["leader"], "unit_instance_id", CLAWS), (rows["guard-0"], "rules_unit_instance_id", CLAWS),
                    (rows["leader"]["pose"]["position"], "x_inches", 24.99),
                    (rows["guard-4"]["pose"]["position"], "z_inches", False),
                    (rows["leader"]["geometry"]["support_shape"], "kind", "circle")):
                with self.subTest(player=player, key=key), patch.dict(obj, {key: value}):
                    seal(meta, data)
                    delta["projection_state_hash"] = meta["projection_state_hash"]
                    with self.assertRaises(SystemExit):
                        probe.run(self.verify_placement)
                seal(meta, data)
                delta["projection_state_hash"] = meta["projection_state_hash"]
        self.post.assert_not_called()

    def test_shadow_catalog_requires_all_sources_and_unambiguous_rule_hashes(self):
        records = []
        for source, entry in CATALOG.items():
            rule = dict(ir_hash=entry["ir_hash"], source_id=source, rule_id=entry["rule_id"], clauses=entry["clauses"])
            definition = SimpleNamespace(name=entry["name"], ability_id=entry["ability_id"],
                                         replay_payload=dict(rule_ir=rule))
            records.append(SimpleNamespace(definition=definition, record_id=entry["record_id"], datasheet_id="000001148"))
        earlier = deepcopy(records[1])
        earlier.record_id = "earlier-clause"
        self.assertEqual(probe.shadow_catalog([earlier, *records]), CATALOG)
        with self.assertRaisesRegex(SystemExit, "missing Shadow Form catalog entry"):
            probe.shadow_catalog(records[:-1])
        earlier.definition.replay_payload["rule_ir"]["ir_hash"] = "0" * 64
        with self.assertRaisesRegex(SystemExit, "ambiguous Shadow Form source"):
            probe.shadow_catalog([earlier, *records])

    def test_verify_orders_use_original_cursors_without_writes_or_private_output(self):
        self.placed()
        saved = self.path.read_bytes()
        for args, outcome in ((self.commander, "Strategic Commander first, B at 1 CP"),
                              (self.shadow, "Shadow Form first, B at 0 CP")):
            with self.subTest(mode=args[0]):
                self.ordered(args)
                self.reads.clear()
                probe.run(args)
                self.assertIn(outcome, self.output.getvalue())
                self.assertEqual(self.reads, [
                    (p, f"/sessions/{SESSION}" + suffix) for p in (A, B)
                    for suffix in ("", "/projection", f"/events?cursor={self.after[p][0]['event_cursor']}&limit=500")])
                self.assertEqual(self.path.read_bytes(), saved)
        for private in (SESSION, FIXTURE.game, "synthetic-only", "private-", "view-request-", "view-event-",
                        "view-record-", "view-result-", "view-window-", "next:", "catalog-shadow-form:"):
            self.assertNotIn(private, self.output.getvalue())
        self.post.assert_not_called()

    def test_verify_orders_rejects_shared_final_cursor_even_with_matching_envelopes(self):
        self.placed()
        self.ordered(self.shadow)
        shared = self.final[A][0]["event_cursor"]
        meta, data, delta = self.final[B]
        meta["event_cursor"] = data["event_cursor"] = delta["next_cursor"] = shared
        with self.assertRaisesRegex(SystemExit, "inconsistent player histories"):
            probe.run(self.shadow)

    def test_verify_orders_rejects_wrong_route_missing_extra_or_stale_history(self):
        self.placed()
        for args in (self.commander, self.shadow):
            with self.assertRaises(SystemExit):
                probe.run(args)
        for args, wrong in ((self.commander, self.shadow), (self.shadow, self.commander)):
            self.ordered(args)
            for other in (wrong, self.verify_placement, self.verify):
                with self.assertRaises(SystemExit):
                    probe.run(other)
            for p in (A, B):
                meta, data, delta = self.final[p]
                events = delta["events"]
                for obj, key, value in (
                        (delta, "has_more", True), (delta, "resync_required", True),
                        (delta, "next_cursor", cursor(p, 999)), (delta, "supplied_cursor", cursor(p, 999)),
                        (events[-1], "sequence_number", 1), (events[-1], "event_id", events[0]["event_id"]),
                        (events[-1], "event_type", "decision_recorded"), (events[-1]["payload"], "actor_id", A),
                        (events[0]["payload"]["result"], "request_id", request_id(p, 8)),
                        (events[1]["payload"]["resolution"], "is_valid", False),
                        (events[10]["payload"], "resolution_order", ["stale"]),
                        (events[12]["payload"], "request_id", request_id(p, 9)),
                        (delta, "events", events[:-1]), (delta, "events", [*events, events[13]]),
                        (meta["lifecycle_status"], "decision_type", probe.ORDER), (data, "session_revision", 1)):
                    with self.subTest(mode=args[0], player=p, key=key), patch.dict(obj, {key: value}):
                        with self.assertRaises(SystemExit):
                            probe.run(args)
        self.post.assert_not_called()

    def test_substituted_order_cannot_be_accepted_even_when_repeated_in_the_record(self):
        self.placed()
        for args in (self.commander, self.shadow):
            self.ordered(args)
            for player in (A, B):
                events = self.final[player][2]["events"]
                issued, record = events[11]["payload"], events[13]["payload"]
                payload = issued["payload"]
                first, second = payload["participants"]
                options = issued["options"]
                for obj, key, value in (
                        (issued, "actor_id", A), (payload, "eligible_tier", 0),
                        (payload, "previously_selected_participant_ids", ["later"]),
                        (payload, "sequencing_source_rule_id", COMMANDER),
                        (payload["sequencing_conflict"], "active_player_id", B),
                        (payload["sequencing_conflict"], "sequence_exception_source_id", SHADOW),
                        (payload["sequencing_conflict"], "conflict_id", "wrong"),
                        (first, "source_rule_id", SHADOW), (first["payload"], "source_model_id", "leader"),
                        (first, "secret", True), (second, "player_id", A), (second, "origin", "mission"),
                        (second, "requirement", "optional"), (second, "payload", {}), (second, "source_rule_id", COMMANDER),
                        (second, "participant_id", first["participant_id"]), (issued, "options", options[:1]),
                        (options[1], "option_id", options[0]["option_id"]), (options[0], "label", options[1]["label"]),
                        (options[1]["payload"], "selected_participant_id", first["participant_id"]),
                        (options[0]["payload"], "deciding_player_id", A), (options[1]["payload"], "extra", True)):
                    with self.subTest(mode=args[0], player=player, key=key), patch.dict(obj, {key: value}):
                        with patch.dict(record, request=deepcopy(issued)), self.assertRaises(SystemExit):
                            probe.run(args)
        self.post.assert_not_called()

    def test_order_result_must_match_exact_issued_option_and_actor_with_distinct_player_aliases(self):
        self.placed()
        for args in (self.commander, self.shadow):
            self.ordered(args)
            for p, other in ((A, B), (B, A)):
                events = self.final[p][2]["events"]
                record = events[13]["payload"]
                crossed = self.final[other][2]["events"][13]["payload"]
                result = record["result"]
                opposite = record["request"]["options"][int(args == self.commander)]
                for obj, key, value in (
                        (record, "record_id", crossed["record_id"]),
                        (record, "record_id", events[0]["payload"]["record_id"]),
                        (result, "result_id", events[0]["payload"]["result"]["result_id"]),
                        (result, "result_id", crossed["result"]["result_id"]),
                        (record["request"], "actor_id", A), (result, "actor_id", A),
                        (result, "decision_type", probe.PLACE), (result, "request_id", request_id(p, 7)),
                        (result, "selected_option_id", opposite["option_id"]), (result, "payload", opposite["payload"]),
                        (result["payload"]["timing_window"], "window_id", "view-window-" + "7" * 64),
                        (result["payload"], "previously_selected_participant_ids", ["earlier"]),
                        (result["payload"], "remaining_participant_ids", [])):
                    with self.subTest(mode=args[0], player=p, key=key), patch.dict(obj, {key: value}):
                        with self.assertRaises(SystemExit):
                            probe.run(args)
                with patch.dict(result, selected_option_id=opposite["option_id"], payload=opposite["payload"]):
                    with self.assertRaisesRegex(SystemExit, "wrong recorded sequencing choice"):
                        probe.run(args)
        self.post.assert_not_called()

    def test_verify_orders_requires_exact_cp_event_transaction_and_both_ledgers(self):
        self.placed()
        self.ordered(self.commander)
        for player in (A, B):
            meta, data, delta = self.final[player]
            ledger = data["projection"]["public_command_point_ledgers"][1]
            event = delta["events"][14]
            gain = event["payload"]
            tx = gain["transaction"]
            for obj, key, value in (
                    (event, "event_type", "command_points_gain_capped"), (event, "payload", None),
                    (gain, "status", "capped"), (gain, "source_id", SHADOW), (gain, "player_id", A),
                    (gain, "applied_amount", True), (gain, "requested_amount", 2), (gain, "battle_round", 2),
                    (tx, "source_id", SHADOW), (tx, "player_id", A), (tx, "amount", 1.0),
                    (tx, "transaction_id", "other"), (tx, "cap_exempt", True)):
                with self.subTest(player=player, key=key), patch.dict(obj, {key: value}):
                    with patch.dict(ledger, transactions=[deepcopy(tx)]):
                        reseal(meta, data, delta)
                        with self.assertRaises(SystemExit):
                            probe.run(self.commander)
            reseal(meta, data, delta)
        for args in (self.commander, self.shadow):
            self.ordered(args)
            for p in (A, B):
                meta, data, delta = self.final[p]
                first, second = data["projection"]["public_command_point_ledgers"]
                for obj, key, value in (
                        (first, "command_points", 1), (first, "transactions", [tx]),
                        (second, "command_points", int(args == self.shadow)), (second, "player_id", A),
                        (second, "transactions", [tx] if args == self.shadow else [])):
                    with self.subTest(mode=args[0], player=p, key=key), patch.dict(obj, {key: value}):
                        reseal(meta, data, delta)
                        with self.assertRaisesRegex(SystemExit, "wrong command point history"):
                            probe.run(args)
                reseal(meta, data, delta)

    def test_verify_orders_rejects_consistently_substituted_forms_and_changed_board(self):
        self.placed()
        for args in (self.commander, self.shadow):
            self.ordered(args)
            for player in (A, B):
                meta, data, delta = self.final[player]
                view = data["projection"]
                req = view["pending_decision"]
                options, payload, ui = req["options"], req["payload"], req["interaction"]
                rows = view["battlefield_view"]["authoritative"]["models_by_id"]
                leader = view["battlefield_state"]["placed_armies"][0]["unit_placements"][1]["model_placements"][0]
                for obj, key, value in (
                        (req, "actor_id", A), (req, "is_parameterized", True), (payload, "source_rule_id", COMMANDER),
                        (payload, "active_player_id", B), (payload, "player_id", A), (payload, "phase", "movement"),
                        (payload, "source_unit_instance_id", HARP), (payload, "source_rule_ir_hash", "8" * 64),
                        (payload, "catalog_record_id", "other"), (payload, "available_shadow_form_source_ids", [PALL]),
                        (req, "options", options[:2]), (options[1], "option_id", options[0]["option_id"]),
                        (options[0], "label", "wrong"), (options[1]["payload"], "selected_shadow_form_source_id", LORD),
                        (options[2]["payload"], "selected_catalog_record_id", "other"),
                        (options[2]["payload"], "selected_shadow_form_rule_ir_hash", "9" * 64),
                        (ui, "submission_kind", "parameterized"), (ui["constraints"], "candidate_option_ids", []),
                        (ui["submission_variants"][0], "variant_id", "parameterized_payload"),
                        (view["battlefield_view"]["interaction"], "request_id", request_id(player, 8)),
                        (rows["guard-1"]["pose"]["position"], "y_inches", 56),
                        (leader["pose"]["position"], "x", 26), (rows["defender"]["pose"], "facing_degrees", 1)):
                    with self.subTest(mode=args[0], player=player, key=key), patch.dict(obj, {key: value}):
                        reseal(meta, data, delta)
                        with patch.dict(delta["events"][-2], payload=deepcopy(probe.reader.decision(req))):
                            with self.assertRaises(SystemExit):
                                probe.run(args)
                reseal(meta, data, delta)
        self.post.assert_not_called()

    def moved(self, mode):
        self.final = {p: move_frame(p, self.after[p], *FORM_CASES[mode]) for p in (A, B)}
        return [mode, str(self.path)]

    def test_verify_forms_uses_two_read_only_histories_for_every_order_and_form(self):
        self.placed()
        saved = self.path.read_bytes()
        for mode, (_, source) in FORM_CASES.items():
            with self.subTest(mode=mode):
                args = self.moved(mode)
                self.reads.clear()
                probe.run(args)
                self.assertEqual(self.reads, [
                    (p, f"/sessions/{SESSION}" + suffix) for p in (A, B)
                    for suffix in ("", "/projection", f"/events?cursor={self.after[p][0]['event_cursor']}&limit=500")])
                self.assertEqual(self.path.read_bytes(), saved)
                self.assertIn(CATALOG[source]["name"], self.output.getvalue())
                self.assertIn("A at 1 CP, B at 2 CP", self.output.getvalue())
                for other in (*FORM_CASES, *UNIT_CASES, "--verify-shadow", "--verify-commander", "--verify-placement"):
                    if other != mode:
                        with self.assertRaises(SystemExit):
                            probe.run([other, str(self.path)])
        for private in (SESSION, FIXTURE.game, "synthetic-only", "private-", "view-", "opaque-", "catalog-shadow-form:"):
            self.assertNotIn(private, self.output.getvalue())
        self.post.assert_not_called()

    def test_form_requires_the_issued_result_and_linked_effect_in_each_view(self):
        self.placed()
        for mode in ("--verify-commanderwreathed", "--verify-shadowlord"):
            args = self.moved(mode)
            for p, other in ((A, B), (B, A)):
                events = self.final[p][2]["events"]
                i = next(i for i, e in enumerate(events) if e["event_type"] == "catalog_shadow_form_selected")
                issued, record, selected = (events[j]["payload"] for j in (i - 5, i - 3, i))
                crossed = self.final[other][2]["events"][i - 3]["payload"]
                result = record["result"]
                selection = selected["selection_effect"]
                payload = selection["effect_payload"]
                wrong = issued["options"][1]
                for obj, key, value in (
                        (record["request"], "request_id", request_id(p, 8)), (record["request"], "actor_id", A),
                        (record, "record_id", events[13]["payload"]["record_id"]), (result, "actor_id", A),
                        (record, "record_id", crossed["record_id"]), (result, "request_id", request_id(other, 9)),
                        (result, "decision_type", probe.ORDER), (result, "selected_option_id", wrong["option_id"]),
                        (result, "payload", wrong["payload"]), (selected, "request_id", request_id(other, 9)),
                        (selected, "result_id", events[13]["payload"]["result"]["result_id"]),
                        (selected, "selected_shadow_form_source_id", PALL), (selected, "source_rule_id", COMMANDER),
                        (selected, "battle_round", True), (selected, "player_id", A), (selected, "phase", "movement"),
                        (selected, "source_unit_instance_id", HARP), (selection, "owner_player_id", A),
                        (selection, "target_unit_instance_ids", [probe.ATTACHED]), (selection, "started_battle_round", 2),
                        (selection["expiration"], "expiration_kind", "end_phase"), (payload, "request_id", request_id(p, 8)),
                        (payload, "result_id", crossed["result"]["result_id"]), (payload, "selected_option_id", "other"),
                        (payload, "source_catalog_record_id", "other"), (payload, "selected_catalog_record_id", "other"),
                        (payload, "source_rule_ir_hash", "0" * 64), (payload, "selected_shadow_form_rule_ir_hash", "0" * 64)):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                        probe.run(args)
                with patch.dict(issued["options"][1], label="substituted"), patch.dict(record, request=deepcopy(issued)):
                    with self.assertRaisesRegex(SystemExit, "wrong Shadow Form request"):
                        probe.run(args)
                # Changing every reference consistently still cannot authorize an alias from the other viewer.
                copied = crossed["result"]["result_id"]
                first, second = selected["rule_execution"]["effect_payloads"]
                with (patch.dict(result, result_id=copied), patch.dict(selected, result_id=copied),
                      patch.dict(payload, result_id=copied),
                      patch.dict(first["context"]["trigger_payload"], result_id=copied),
                      patch.dict(second["context"]["trigger_payload"], result_id=copied),
                      self.assertRaisesRegex(SystemExit, "inconsistent player histories")):
                    probe.run(args)
        self.post.assert_not_called()

    def test_both_auras_must_match_the_chosen_catalog_rule_and_visible_events(self):
        self.placed()
        for mode in ("--verify-shadowpall", "--verify-commanderlord"):
            args = self.moved(mode)
            for p in (A, B):
                events = self.final[p][2]["events"]
                i = next(i for i, e in enumerate(events) if e["event_type"] == "catalog_shadow_form_selected")
                selected = events[i]["payload"]
                execution = selected["rule_execution"]
                effects = execution["effect_payloads"]
                records = execution["event_records"]
                for obj, key, value in (
                        (selected, "created_persisting_effect_ids", ["unexpected"]),
                        (execution, "created_persisting_effects", [selected["selection_effect"]]),
                        (execution, "target_bindings", [dict(unit_instance_id=HARP)]),
                        (effects[0]["context"], "target_player_id", A),
                        (effects[1]["context"], "target_unit_instance_ids", [HARP]),
                        (execution, "status", "invalid"), (execution, "source_id", WREATHED),
                        (execution, "rule_ir_hash", "1" * 64), (execution, "applied_clause_ids", []),
                        (execution, "aura_evaluations", execution["aura_evaluations"][::-1]),
                        (execution, "event_records", records[:1]), (execution, "command_point_transactions", [{}]),
                        (execution["replay_payload"], "executed_clause_count", 3),
                        (execution["replay_payload"], "event_count", 2.0),
                        (records[1], "event_id", records[0]["event_id"]), (events[i - 1], "event_id", events[4]["event_id"]),
                        (execution, "effect_payloads", effects * 2), (effects[1], "effect", effects[0]["effect"]),
                        (effects[0], "clause_id", effects[1]["clause_id"]), (effects[1], "effect_index", False),
                        (effects[1], "target_unit_instance_ids", [HARP]), (effects[0]["context"], "player_id", A),
                        (effects[1]["context"], "source_model_instance_id", "leader"),
                        (effects[0]["context"], "timing_window_id", "view-window-" + "c" * 64),
                        (effects[0]["context"]["trigger_payload"], "request_id", request_id(p, 8)),
                        (effects[1]["context"]["trigger_payload"], "result_id", "view-result-" + "9" * 64),
                        (effects[1]["context"]["trigger_payload"], "selected_shadow_form_source_id", WREATHED)):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                        probe.run(args)
                for index in (0, 1):
                    aura = events[i - 2 + index]["payload"]
                    for key, value in (("clause_id", "other"), ("source_id", WREATHED), ("conditions", []),
                                       ("affected_unit_instance_ids", [HARP]), ("source_unit_instance_id", CLAWS)):
                        with (self.subTest(mode=mode, p=p, index=index, key=key), patch.dict(aura, {key: value}),
                              patch.dict(execution["aura_evaluations"][index], {key: value}),
                              patch.dict(records[index]["payload"], {key: value}),
                              self.assertRaisesRegex(SystemExit, "wrong aura evaluation")):
                            probe.run(args)
        self.post.assert_not_called()

    def test_commander_award_cannot_move_across_the_form_even_with_the_same_final_balances(self):
        self.placed()
        for mode in ("--verify-shadowwreathed", "--verify-commanderwreathed"):
            args = self.moved(mode)
            for p in (A, B):
                delta = self.final[p][2]
                events = deepcopy(delta["events"])
                award = events.pop(next(i for i, e in enumerate(events) if e["event_type"] == "command_points_gained"))
                resolved = next(i for i, e in enumerate(events) if e["event_type"] == "timing_window_resolved")
                events.insert(resolved if FORM_CASES[mode][0] else 14, award)
                for j, event in enumerate(events, delta["from_revision"] + 1):
                    event["sequence_number"] = j
                with self.subTest(mode=mode, p=p), patch.dict(delta, events=events), self.assertRaisesRegex(
                        SystemExit, "incomplete or unexpected placement history"):
                    probe.run(args)
        self.post.assert_not_called()

    def test_scoring_checkpoint_is_private_to_a_and_binds_the_command_boundary(self):
        self.placed()
        for mode in ("--verify-shadowlord", "--verify-commanderpall"):
            args = self.moved(mode)
            a, b = (self.final[p][2]["events"] for p in (A, B))
            event = next(e for e in a if e["event_type"] == "primary_scoring_commit_checkpoint_recorded")
            payload = event["payload"]
            check = payload["checkpoint"]
            for obj, key, value in (
                    (event, "event_type", "battle_phase_completed"), (b[-7], "event_type", event["event_type"]),
                    (payload, "scoring_player_id", B), (payload, "scoring_boundary_kind", "final"),
                    (payload, "objective_control_record_id", "view-record-" + "b" * 64),
                    (check, "player_id", B), (check, "active_player_id", B), (check, "game_id", "foreign"),
                    (check, "phase", "movement"), (check, "battle_round", True), (check, "boundary_kind", "other"),
                    (event, "event_id", b[-7]["event_id"])):
                with self.subTest(mode=mode, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                    probe.run(args)
        self.post.assert_not_called()

    def test_each_viewer_must_receive_a_distinct_objective_control_id(self):
        self.placed()
        args = self.moved("--verify-commanderwreathed")
        a, b = (next(e["payload"] for e in self.final[p][2]["events"]
                     if e["event_type"] == "end_boundary_objective_control_determined") for p in (A, B))
        with (patch.dict(b, record_ids=a["record_ids"]),
              self.assertRaisesRegex(SystemExit, "inconsistent player histories")):
            probe.run(args)
        for obj in (a, b):
            for key, value in (("game_id", "foreign"), ("battle_round", True), ("phase", "movement"),
                               ("record_ids", []), ("record_ids", ["foreign"]), ("record_ids", obj["record_ids"] * 2)):
                with self.subTest(key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                    probe.run(args)
        self.post.assert_not_called()

    def test_form_requires_all_three_gains_and_unchanged_scores(self):
        self.placed()
        for mode in ("--verify-shadowlord", "--verify-commanderpall"):
            args = self.moved(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                view = data["projection"]
                ledgers = view["public_command_point_ledgers"]
                scores = view["public_victory_point_ledgers"]
                commander, first, second = [e["payload"] for e in delta["events"] if e["event_type"] == "command_points_gained"]
                step, = [e["payload"] for e in delta["events"] if e["event_type"] == "command_step_started"]
                for obj, key, value in (
                        (commander, "player_id", A), (commander, "applied_amount", True), (first, "status", "capped"),
                        (second, "requested_amount", 2), (second, "source_kind", "other"),
                        (step, "command_point_gains", [second, first]), (step, "active_player_id", B),
                        (step["command_point_gains"][0], "source_id", COMMANDER), (ledgers[0], "command_points", True),
                        (ledgers[1], "command_points", 1), (ledgers[1], "transactions", ledgers[1]["transactions"][::-1]),
                        (scores[0], "victory_points", False), (scores[1], "victory_points", 1),
                        (scores[1], "transactions", [{}])):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}):
                        reseal(meta, data, delta)
                        with self.assertRaises(SystemExit):
                            probe.run(args)
                for event, ledger, i in ((commander, ledgers[1], 0), (first, ledgers[0], 0), (second, ledgers[1], 1)):
                    for key, value in (("amount", 1.0), ("transaction_id", "other"),
                                       ("cap_exempt", event is commander), ("source_id", "other")):
                        with (self.subTest(mode=mode, p=p, key=key), patch.dict(event["transaction"], {key: value}),
                              patch.dict(ledger["transactions"][i], {key: value}),
                              patch.dict(step, command_point_gains=[first, second])):
                            reseal(meta, data, delta)
                            with self.assertRaises(SystemExit):
                                probe.run(args)
                reseal(meta, data, delta)
        self.post.assert_not_called()

    def test_form_stops_at_the_exact_unanswered_attached_movement_and_unchanged_board(self):
        self.placed()
        args = self.moved("--verify-shadowpall")
        for p in (A, B):
            meta, data, delta = self.final[p]
            view = data["projection"]
            events = delta["events"]
            req = view["pending_decision"]
            option, = req["options"]
            unit = option["payload"]
            ui = req["interaction"]
            rows = view["battlefield_view"]["authoritative"]["models_by_id"]
            leader = view["battlefield_state"]["placed_armies"][0]["unit_placements"][1]["model_placements"][0]
            for obj, key, value in (
                    (meta["lifecycle_status"], "actor_id", B), (view, "current_battle_phase", "command"),
                    (view, "nested_interaction_requests", [{}]), (req, "is_parameterized", True),
                    (req, "actor_id", B), (req, "options", [option, option]), (req["payload"], "active_player_id", B),
                    (req["payload"], "source_rule_id", SHADOW), (req["payload"], "battle_round", True),
                    (option, "option_id", CLAWS), (option, "label", "Bodyguards"), (unit, "unit_instance_id", HARP),
                    (unit, "component_unit_instance_ids", [CLAWS]), (unit, "unit_location", "strategic_reserves"),
                    (unit, "model_instance_ids", unit["model_instance_ids"][:-1] + ["defender"]),
                    (ui, "interaction_kind", "opportunity_window"), (ui, "required_inputs", ["selected_option"]),
                    (ui["constraints"], "entity_kinds", ["model"]), (ui["constraints"], "candidate_option_ids", []),
                    (view["battlefield_view"]["interaction"], "request_id", request_id(p, 9)),
                    (view["battlefield_view"]["interaction"], "selected_or_acting_entity_ids", [HARP]),
                    (view["battlefield_view"]["interaction"], "legal_candidate_refs",
                     [dict(reference_kind="decision_option", reference_id=HARP)]),
                    (view["battlefield_view"]["interaction"], "measurement_overlays", [{}]),
                    (view["battlefield_view"]["interaction"], "path_overlays", [{}]),
                    (rows["guard-1"]["pose"]["position"], "y_inches", 56),
                    (rows["defender"]["pose"], "facing_degrees", 1), (leader["pose"]["position"], "x", 26)):
                with self.subTest(p=p, key=key), patch.dict(obj, {key: value}):
                    reseal(meta, data, delta)
                    with patch.dict(events[-1], payload=deepcopy(probe.reader.decision(req))), self.assertRaises(SystemExit):
                        probe.run(args)
            reseal(meta, data, delta)
            for obj, key, value in (
                    (delta, "events", events[:-1]), (delta, "has_more", True), (delta, "next_cursor", cursor(p, 1)),
                    (events[-1], "event_type", "decision_recorded"), (events[-1]["payload"], "request_id", request_id(p, 99)),
                    (events[-2]["payload"], "active_player_id", B), (events[-6]["payload"], "completed_phase", "movement"),
                    (events[-4]["payload"]["timing_window"], "window_id", "view-window-" + "b" * 64)):
                with self.subTest(p=p, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                    probe.run(args)
            copied = self.final[A if p == B else B][2]["events"][-5]["payload"]["timing_window"]["window_id"]
            with (patch.dict(events[-5]["payload"]["timing_window"], window_id=copied),
                  patch.dict(events[-4]["payload"]["timing_window"], window_id=copied),
                  self.assertRaisesRegex(SystemExit, "inconsistent player histories")):
                probe.run(args)
        self.post.assert_not_called()

    def selected_unit(self, mode):
        self.final = {p: unit_frame(p, self.after[p], *UNIT_CASES[mode]) for p in (A, B)}
        return [mode, str(self.path)]

    def test_verify_unit_selection_reads_both_histories_only_for_the_two_routes(self):
        self.placed()
        saved = self.path.read_bytes()
        for mode in FORM_CASES:
            if mode + "unit" not in UNIT_CASES:
                with self.subTest(unsupported=mode), self.assertRaises(SystemExit):
                    probe.run([mode + "unit", str(self.path)])
        self.assertEqual(self.reads, [])
        for mode, (_, source) in UNIT_CASES.items():
            with self.subTest(mode=mode):
                args = self.selected_unit(mode)
                self.reads.clear()
                probe.run(args)
                self.assertEqual(self.reads, [
                    (p, f"/sessions/{SESSION}" + suffix) for p in (A, B)
                    for suffix in ("", "/projection", f"/events?cursor={self.after[p][0]['event_cursor']}&limit=500")])
                self.assertEqual(self.path.read_bytes(), saved)
                self.assertIn(CATALOG[source]["name"], self.output.getvalue())
                self.assertIn("A's attached unit selection and unanswered Movement action", self.output.getvalue())
                for other in (*UNIT_CASES, *FORM_CASES, "--verify-shadow", "--verify-commander", "--verify-placement"):
                    if other != mode:
                        with self.assertRaises(SystemExit):
                            probe.run([other, str(self.path)])
        for private in (SESSION, FIXTURE.game, "synthetic-only", "private-", "view-", "opaque-", probe.ATTACHED):
            self.assertNotIn(private, self.output.getvalue())
        self.post.assert_not_called()

    def test_unit_selection_requires_one_issued_option_and_linked_effect_in_each_history(self):
        self.placed()
        for mode in UNIT_CASES:
            args = self.selected_unit(mode)
            for p in (A, B):
                events = self.final[p][2]["events"]
                issued, record, effect, action = (e["payload"] for e in events[-4:])
                result = record["result"]
                for obj, key, value in (
                        (events[-3], "event_type", "decision_requested"),
                        (events[-2], "event_type", "movement_activation_completed"),
                        (events[-1], "event_type", "decision_recorded"), (action, "request_id", request_id(p, 99)),
                        (record["request"], "request_id", request_id(p, 9)), (record["request"], "actor_id", B),
                        (record, "record_id", "foreign"), (result, "actor_id", B), (result, "request_id", request_id(p, 9)),
                        (result, "decision_type", "select_movement_action"), (result, "selected_option_id", CLAWS),
                        (result["payload"], "component_unit_instance_ids", [CLAWS]),
                        (result["payload"], "model_instance_ids", sorted(MEMBERS[CLAWS])),
                        (effect, "game_id", "foreign"), (effect, "active_player_id", B), (effect, "battle_round", True),
                        (effect, "source_rule_id", SHADOW), (effect, "phase", "command"), (effect, "unit_instance_id", HARP),
                        (effect, "phase_body_status", "activation_complete"),
                        (effect, "unit_location", "strategic_reserves"),
                        (effect, "request_id", action["request_id"]), (effect, "result_id", "view-result-" + "b" * 64)):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                        probe.run(args)
                unit = issued["options"][0]["payload"]
                with (patch.dict(unit, model_instance_ids=sorted(MEMBERS[CLAWS])),
                      patch.dict(record, request=deepcopy(issued)), patch.dict(result, payload=deepcopy(unit)),
                      self.assertRaisesRegex(SystemExit, "wrong attached Movement request")):
                    probe.run(args)
                extra = append_events(p, *deepcopy(self.final[p]), [("decision_recorded", record)], 1000)
                with (patch.dict(self.final, {p: extra}),
                      self.assertRaisesRegex(SystemExit, "incomplete or unexpected placement history")):
                    probe.run(args)
        self.post.assert_not_called()

    def test_unit_selection_rejects_consistently_reused_or_crossed_aliases(self):
        self.placed()
        args = self.selected_unit("--verify-shadowlordunit")
        for p, other in ((A, B), (B, A)):
            meta, data, delta = self.final[p]
            view = data["projection"]
            record, effect, action = (e["payload"] for e in delta["events"][-3:])
            crossed = self.final[other][2]["events"]
            objective = next(e["payload"]["record_ids"][0] for e in delta["events"]
                             if e["event_type"] == "end_boundary_objective_control_determined")
            for previous, message in ((delta["events"][0]["payload"], "reused player alias"),
                                      (crossed[-3]["payload"], "inconsistent player histories")):
                with patch.dict(record, record_id=previous["record_id"]), self.assertRaisesRegex(SystemExit, message):
                    probe.run(args)
                result_id = previous["result"]["result_id"]
                with (patch.dict(record["result"], result_id=result_id), patch.dict(effect, result_id=result_id),
                      self.assertRaisesRegex(SystemExit, message)):
                    probe.run(args)
            with patch.dict(record, record_id=objective), self.assertRaisesRegex(SystemExit, "reused player alias"):
                probe.run(args)
            for key, message in ((effect["request_id"], "reused player alias"),
                                 (crossed[-1]["payload"]["request_id"], "inconsistent player histories")):
                with (patch.dict(action, request_id=key), patch.dict(meta["lifecycle_status"], pending_request_id=key),
                      patch.dict(view["pending_decision"], request_id=key),
                      patch.dict(view["battlefield_view"]["interaction"], request_id=key)):
                    reseal(meta, data, delta)
                    with self.assertRaisesRegex(SystemExit, message):
                        probe.run(args)
            reseal(meta, data, delta)
        self.post.assert_not_called()

    def test_attached_action_rejects_substitutions_even_when_history_and_projection_agree(self):
        self.placed()
        args = self.selected_unit("--verify-commanderwreathedunit")
        for p in (A, B):
            meta, data, delta = self.final[p]
            req = data["projection"]["pending_decision"]
            advance, normal, hold = req["options"]
            constraints = req["interaction"]["constraints"]
            for obj, key, value in (
                    (req["payload"], "unit_instance_id", CLAWS), (req["payload"], "source_rule_id", SHADOW),
                    (req["payload"], "active_player_id", B), (req["payload"], "battle_round", 1.0),
                    (req, "options", [normal, advance, hold]), (req, "options", [advance, normal]),
                    (req, "options", [advance, normal, hold, hold]), (advance, "option_id", "other"),
                    (advance["payload"], "movement_mode", "normal"), (normal, "label", "Move"),
                    (normal["payload"], "movement_phase_action", "advance"),
                    (normal["payload"], "unit_instance_id", HARP), (hold["payload"], "model_movements", [{}]),
                    (hold["payload"], "movement_inches", False), (hold["payload"], "witness", {})):
                with (self.subTest(p=p, key=key), patch.dict(obj, {key: value}),
                      patch.dict(constraints, candidate_option_ids=[o["option_id"] for o in req["options"]]),
                      patch.dict(delta["events"][-1], payload=deepcopy(probe.reader.decision(req)))):
                    reseal(meta, data, delta)
                    with self.assertRaisesRegex(SystemExit, "wrong attached Movement action"):
                        probe.run(args)
            reseal(meta, data, delta)
        self.post.assert_not_called()

    def test_attached_action_requires_the_same_selected_unit_poses_and_points_in_both_views(self):
        self.placed()
        args = self.selected_unit("--verify-shadowlordunit")
        for p in (A, B):
            meta, data, delta = self.final[p]
            view = data["projection"]
            req = view["pending_decision"]
            ui = req["interaction"]
            constraints = ui["constraints"]
            variant, = ui["submission_variants"]
            board = view["battlefield_view"]["interaction"]
            models = view["battlefield_view"]["authoritative"]["models_by_id"]
            leader = view["battlefield_state"]["placed_armies"][0]["unit_placements"][1]["model_placements"][0]
            for obj, key, value in (
                    (meta["lifecycle_status"], "actor_id", B), (req, "actor_id", B), (req, "is_parameterized", True),
                    (view, "pending_proposal", {}), (ui, "selected_entity_ids", [CLAWS, HARP]),
                    (ui, "interaction_kind", "entity_selection"), (ui, "required_inputs", ["selected_entities"]),
                    (ui["display_hints"], "confirm_label", "Move"), (ui["display_hints"], "decline_label", "Decline"),
                    (variant, "display_label", "Move"), (variant, "variant_id", "other"),
                    (constraints, "candidate_option_ids", constraints["candidate_option_ids"][::-1]),
                    (constraints, "entity_kinds", ["unit"]), (constraints, "minimum_selections", 0),
                    (constraints, "maximum_selections", 1.0), (board, "request_id", request_id(p, 10)),
                    (board, "selected_or_acting_entity_ids", [HARP]), (board, "legal_candidate_refs", [{}]),
                    (models["guard-0"]["pose"]["position"], "y_inches", 56),
                    (models["defender"]["pose"], "facing_degrees", 1),
                    (leader["pose"]["position"], "x", 26), (view["public_command_point_ledgers"][0], "command_points", 0),
                    (view["public_command_point_ledgers"][1], "command_points", 1),
                    (view["public_victory_point_ledgers"][0], "victory_points", 1)):
                with self.subTest(p=p, key=key), patch.dict(obj, {key: value}):
                    reseal(meta, data, delta)
                    with self.assertRaises(SystemExit):
                        probe.run(args)
            reseal(meta, data, delta)
        self.post.assert_not_called()

    def held(self, mode):
        self.final = {p: hold_frame(p, self.after[p], *HOLD_CASES[mode]) for p in (A, B)}
        return [mode, str(self.path)]

    def test_verify_hold_reads_both_histories_only_for_the_two_routes(self):
        self.placed()
        saved = self.path.read_bytes()
        for mode in FORM_CASES:
            if mode + "hold" not in HOLD_CASES:
                with self.subTest(mode=mode), self.assertRaises(SystemExit):
                    probe.run([mode + "hold", str(self.path)])
        self.assertEqual(self.reads, [])
        for mode, (_, source) in HOLD_CASES.items():
            with self.subTest(mode=mode):
                self.selected_unit(mode.removesuffix("hold") + "unit")
                with self.assertRaises(SystemExit):
                    probe.run([mode, str(self.path)])
                args = self.held(mode)
                self.reads.clear()
                probe.run(args)
                self.assertEqual(self.reads, [
                    (p, f"/sessions/{SESSION}" + suffix) for p in (A, B)
                    for suffix in ("", "/projection", f"/events?cursor={self.after[p][0]['event_cursor']}&limit=500")])
                self.assertEqual(self.path.read_bytes(), saved)
                self.assertIn(CATALOG[source]["name"], self.output.getvalue())
                self.assertIn("Remain Stationary", self.output.getvalue())
                self.assertIn("B's unanswered Fire Overwatch", self.output.getvalue())
                for other in (*HOLD_CASES, *UNIT_CASES, *FORM_CASES, "--verify-commander", "--verify-shadow",
                              "--verify-placement"):
                    if other != mode:
                        with self.assertRaises(SystemExit):
                            probe.run([other, str(self.path)])
        for private in (SESSION, FIXTURE.game, "synthetic-only", "private-", "view-", "opaque-", probe.ATTACHED):
            self.assertNotIn(private, self.output.getvalue())
        self.post.assert_not_called()

    def test_hold_requires_zero_movement_in_the_issued_option_answer_and_completed_activation(self):
        self.placed()
        args = self.held("--verify-commanderwreathedhold")
        for p in (A, B):
            events = self.final[p][2]["events"]
            issued, record, activation, completed = (e["payload"] for e in events[-8:-4])
            result = record["result"]
            for obj, key, value in (
                    (events[-7], "event_type", "decision_requested"),
                    (events[-6], "event_type", "movement_proposal_invalid"),
                    (record, "record_id", "foreign"), (record, "extra", True), (record["request"], "actor_id", B),
                    (result, "request_id", request_id(p, 10)), (result, "result_id", "foreign"),
                    (result, "decision_type", "select_movement_unit"), (result, "actor_id", B),
                    (result, "selected_option_id", "normal_move"), (result["payload"], "unit_instance_id", HARP),
                    (result["payload"], "movement_inches", 0.0), (result["payload"], "witness", {}),
                    (activation, "request_id", request_id(p, 10)), (activation, "result_id", "view-result-" + "f" * 64),
                    (activation, "unit_instance_id", CLAWS), (activation, "movement_phase_action", "advance"),
                    (activation, "game_id", "foreign"), (activation, "phase", "command"), (activation, "battle_round", True),
                    (activation, "active_player_id", B), (activation, "phase_body_status", "unit_selected"),
                    (activation, "model_movements", [{}]), (activation, "movement_inches", False),
                    (activation, "witness", {}), (activation, "transition_batch", {}),
                    (completed, "phase_body_status", "activation_complete"), (completed, "active_player_id", B),
                    (completed, "step", "reinforcements"), (completed, "unarrived_reserve_count", 1),
                    (completed, "unarrived_reserve_count", False)):
                with self.subTest(p=p, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                    probe.run(args)
            hold = issued["options"][2]["payload"]
            for key, value in (("movement_inches", 1), ("model_movements", [{}]), ("witness", {}),
                               ("unit_instance_id", HARP)):
                with (self.subTest(p=p, key=key), patch.dict(hold, {key: value}),
                      patch.dict(record, request=deepcopy(issued)), patch.dict(result, payload=deepcopy(hold)),
                      patch.dict(activation, {key: value}),
                      self.assertRaisesRegex(SystemExit, "wrong attached Movement action")):
                    probe.run(args)
            extra = append_events(p, *deepcopy(self.final[p]), [("decision_recorded", record)], 2000)
            with (patch.dict(self.final, {p: extra}),
                  self.assertRaisesRegex(SystemExit, "incomplete or unexpected placement history")):
                probe.run(args)
        self.post.assert_not_called()

    def test_movement_end_requires_fresh_control_and_both_linked_windows(self):
        self.placed()
        args = self.held("--verify-shadowlordhold")
        for p, other in ((A, B), (B, A)):
            events = self.final[p][2]["events"]
            record, activation, _, control, end, opened, request = (e["payload"] for e in events[-7:])
            window = end["timing_window"]
            reaction = opened["reaction_window"]
            foreign = self.final[other][2]["events"]
            for obj, key, value in (
                    (events[-4], "event_type", "timing_window_resolved"), (control, "record_ids", []),
                    (control, "record_ids", ["foreign"]), (control, "record_ids", [record["record_id"]]),
                    (control, "source_rule_id", SHADOW), (control, "phase", "command"), (control, "battle_round", 1.0),
                    (end, "resolution_order", end["resolution_order"][::-1]), (window, "window_id", "foreign"),
                    (window, "active_player_id", B), (window["descriptor"], "trigger_kind", "start_phase"),
                    (window["descriptor"], "descriptor_id", "foreign"), (opened, "parent_phase", "shooting"),
                    (opened, "parent_step", "move_units"), (opened, "request_id", activation["request_id"]),
                    (reaction, "blocks_parent", False), (reaction, "eligible_player_ids", [A]),
                    (reaction["timing_window"], "window_id", window["window_id"]),
                    (request["payload"], "interrupts_parent", False), (request, "actor_id", A)):
                with self.subTest(p=p, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                    probe.run(args)
            for obj, key, value in (
                    (record, "record_id", foreign[-7]["payload"]["record_id"]),
                    (control, "record_ids", foreign[-4]["payload"]["record_ids"]),
                    (window, "window_id", foreign[-3]["payload"]["timing_window"]["window_id"])):
                with (self.subTest(p=p, key=key), patch.dict(obj, {key: value}),
                      self.assertRaisesRegex(SystemExit, "inconsistent player histories")):
                    probe.run(args)
            with (patch.dict(window, window_id=reaction["timing_window"]["window_id"]),
                  self.assertRaisesRegex(SystemExit, "reused player alias")):
                probe.run(args)
        self.post.assert_not_called()

    def test_hold_aliases_must_be_fresh_and_local_even_when_every_copy_agrees(self):
        self.placed()
        args = self.held("--verify-shadowlordhold")

        def aliases(viewer):
            proposal = self.final[viewer][1]["projection"]["pending_proposal"]
            return [proposal["request_id"], proposal["context"]["timing_window_id"],
                    proposal["catalog_record"]["record_id"]]

        for p, other in ((A, B), (B, A)):
            events = self.final[p][2]["events"]
            reused = [events[-8]["payload"]["request_id"], events[-3]["payload"]["timing_window"]["window_id"],
                      events[-7]["payload"]["record_id"]]
            for replacements, reason in ((reused, "reused player alias"), (aliases(other), "inconsistent player histories")):
                for original, replacement in zip(aliases(p), replacements, strict=True):
                    changed = json.loads(json.dumps(self.final[p]).replace(original, replacement))
                    reseal(*changed)
                    with (self.subTest(p=p, reason=reason), patch.dict(self.final, {p: changed}),
                          self.assertRaisesRegex(SystemExit, reason)):
                        probe.run(args)
        self.post.assert_not_called()

    def test_hold_rejects_substituted_proposals_even_when_all_copies_match(self):
        self.placed()
        args = self.held("--verify-commanderwreathedhold")
        for p, other in ((A, B), (B, A)):
            meta, data, delta = self.final[p]
            view = data["projection"]
            proposal = view["pending_proposal"]
            payload = view["pending_decision"]["payload"]
            catalog = proposal["catalog_record"]
            context = proposal["context"]
            foreign = self.final[other][1]["projection"]["pending_proposal"]
            for obj, key, value in (
                    (proposal, "actor_id", A), (proposal, "target_binding", {}), (proposal, "effect_selection", {}),
                    (proposal, "request_id", request_id(p, 11)), (context, "active_player_id", B),
                    (context, "player_id", A), (context, "timing_window_id", "view-window-" + "e" * 64),
                    (context["trigger_payload"], "trigger_window", "end_phase"), (catalog, "disabled", True),
                    (catalog, "record_id", "foreign"), (catalog, "record_id", foreign["catalog_record"]["record_id"]),
                    (catalog, "record_id", delta["events"][-4]["payload"]["record_ids"][0]),
                    (catalog["definition"], "stratagem_id", "other"), (catalog["definition"], "command_point_cost", 0)):
                with (self.subTest(p=p, key=key), patch.dict(obj, {key: value}),
                      patch.dict(payload, proposal_request=deepcopy(proposal)),
                      patch.dict(payload["handler_payload"], proposal_request=deepcopy(proposal)),
                      patch.dict(delta["events"][-1]["payload"], payload=deepcopy(payload))):
                    reseal(meta, data, delta)
                    with self.assertRaises(SystemExit):
                        probe.run(args)
            reseal(meta, data, delta)
        self.post.assert_not_called()

    def test_hold_stops_at_unanswered_overwatch_on_the_unchanged_battlefield(self):
        self.placed()
        args = self.held("--verify-shadowlordhold")
        for p in (A, B):
            meta, data, delta = self.final[p]
            view = data["projection"]
            req = view["pending_decision"]
            ui = req["interaction"]
            limits = ui["constraints"]
            variant, = ui["submission_variants"]
            board = view["battlefield_view"]["interaction"]
            rows = view["battlefield_view"]["authoritative"]["models_by_id"]
            guards = view["battlefield_state"]["placed_armies"][0]["unit_placements"][0]["model_placements"]
            for obj, key, value in (
                    (meta["lifecycle_status"], "actor_id", A), (view, "active_player_id", B),
                    (view, "current_battle_phase", "shooting"), (view, "public_stratagem_use_records", [{}]),
                    (view, "pending_proposal", None), (view, "nested_interaction_requests", [{}]),
                    (req, "is_parameterized", False), (req, "actor_id", A), (req, "options", []),
                    (req["payload"]["handler_payload"], "declinable", False),
                    (req["payload"]["proposal_request"], "target_binding", {}),
                    (ui, "selected_entity_ids", [ENEMY]), (ui, "submission_kind", "finite"),
                    (ui, "proposal_kind", "deployment_placement"), (variant, "proposal_schema_ref", None),
                    (limits, "entity_kinds", ["unit"]), (limits, "minimum_selections", 0),
                    (limits, "candidate_option_ids", ["remain_stationary"]), (board, "request_id", request_id(p, 11)),
                    (board, "selected_or_acting_entity_ids", [probe.ATTACHED]), (board, "legal_candidate_refs", []),
                    (board["legal_candidate_refs"][0], "reference_id", "remain_stationary"), (board, "path_overlays", [{}]),
                    (rows["leader"]["pose"], "facing_degrees", 1), (rows["defender"]["pose"]["position"], "x_inches", 42),
                    (rows["guard-0"]["state_context"], "reserve_kind", "strategic_reserves"),
                    (rows["guard-9"], "rules_unit_instance_id", CLAWS), (guards[0]["pose"]["position"], "x", 26),
                    (view["public_command_point_ledgers"][0], "command_points", 0),
                    (view["public_command_point_ledgers"][1], "command_points", 1),
                    (view["public_victory_point_ledgers"][1], "victory_points", 1)):
                with self.subTest(p=p, key=key), patch.dict(obj, {key: value}):
                    reseal(meta, data, delta)
                    with self.assertRaises(SystemExit):
                        probe.run(args)
            reseal(meta, data, delta)
        self.post.assert_not_called()

    def decline_setup(self):
        self.placed()
        # Keep the real digest function and exercise it on a small synthetic catalog entry.
        self.enterContext(patch.dict(probe.main.__globals__, DRAUGHT_DEFINITION_HASH=probe.digest(SYNTHETIC_DRAUGHT)))

    def declined(self, mode):
        self.final = {p: decline_frame(p, self.after[p], *DECLINE_CASES[mode]) for p in (A, B)}
        return [mode, str(self.path)]

    def test_verify_decline_reads_both_histories_only_for_the_two_routes(self):
        self.decline_setup()
        saved = self.path.read_bytes()
        for mode in FORM_CASES:
            if mode + "decline" not in DECLINE_CASES:
                with self.subTest(mode=mode), self.assertRaises(SystemExit):
                    probe.run([mode + "decline", str(self.path)])
        self.assertEqual(self.reads, [])
        for mode, (_, source) in DECLINE_CASES.items():
            with self.subTest(mode=mode):
                self.held(mode.removesuffix("decline") + "hold")
                with self.assertRaises(SystemExit):
                    probe.run([mode, str(self.path)])
                args = self.declined(mode)
                self.reads.clear()
                probe.run(args)
                self.assertEqual(self.reads, [
                    (p, f"/sessions/{SESSION}" + suffix) for p in (A, B)
                    for suffix in ("", "/projection", f"/events?cursor={self.after[p][0]['event_cursor']}&limit=500")])
                self.assertEqual(self.path.read_bytes(), saved)
                self.assertIn(CATALOG[source]["name"], self.output.getvalue())
                self.assertIn("B declining Fire Overwatch once for free", self.output.getvalue())
                self.assertIn("A's unanswered Draught of Terror in Shooting", self.output.getvalue())
                for other in (*DECLINE_CASES, *HOLD_CASES, *UNIT_CASES, *FORM_CASES, "--verify-commander",
                              "--verify-shadow", "--verify-placement", "--verify"):
                    if other != mode:
                        with self.assertRaises(SystemExit):
                            probe.run([other, str(self.path)])
        for private in (SESSION, FIXTURE.game, "synthetic-only", "private-", "view-", "opaque-", probe.ATTACHED):
            self.assertNotIn(private, self.output.getvalue())
        self.post.assert_not_called()

    def test_real_draught_definition_pin_rejects_a_matching_name_id_and_cost_alone(self):
        self.placed()
        args = self.declined("--verify-shadowlorddecline")
        with self.assertRaisesRegex(SystemExit, "wrong Draught of Terror definition"):
            probe.run(args)
        self.post.assert_not_called()

    def test_decline_requires_the_single_free_answer_to_the_issued_reaction(self):
        self.decline_setup()
        args = self.declined("--verify-commanderwreatheddecline")
        for p in (A, B):
            events = self.final[p][2]["events"]
            hold = events[-18]["payload"]
            offer, record, declined, resolved, resumed = (e["payload"] for e in events[-12:-7])
            result = record["result"]
            for obj, key, value in (
                    (hold["result"], "selected_option_id", "advance"), (offer, "actor_id", A),
                    (record["request"], "request_id", request_id(p, 11)), (record, "record_id", "foreign"),
                    (result, "result_id", "foreign"), (result, "request_id", request_id(p, 10)),
                    (result, "actor_id", A), (result, "decision_type", "use_stratagem"),
                    (result, "selected_option_id", "decline_stratagem_window"),
                    (result["payload"], "submission_kind", "use_stratagem"),
                    (result["payload"], "target_binding", {}), (result["payload"], "command_point_cost", 1),
                    (declined, "player_id", A), (declined, "trigger_kind", "during_phase"),
                    (declined, "request_id", request_id(p, 11)), (declined, "result_id", hold["result"]["result_id"]),
                    (declined, "timing_window_id", events[-14]["payload"]["timing_window"]["window_id"]),
                    (resolved, "parent_step", "move_units"), (resolved["reaction_window"], "blocks_parent", False),
                    (resumed, "parent_phase", "shooting"), (resumed["decision_record"], "record_id", hold["record_id"]),
                    (resumed["decision_record"]["result"], "payload", {})):
                with self.subTest(p=p, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                    probe.run(args)
            # Even if the whole transcript agrees on a different, non-declinable offer, it must fail.
            changed = json.loads(json.dumps(self.final[p]).replace('"declinable": true', '"declinable": false'))
            with (patch.dict(self.final, {p: changed}),
                  self.assertRaisesRegex(SystemExit, "expected the opponent's Fire Overwatch offer")):
                probe.run(args)
            for kind, payload in (("decision_recorded", record), ("stratagem_window_declined", declined),
                                  ("command_points_spent", {}), ("decision_recorded", dict(request=events[-2]["payload"]))):
                changed = append_events(p, *deepcopy(self.final[p]), [(kind, payload)], 2300)
                with (self.subTest(p=p, kind=kind), patch.dict(self.final, {p: changed}),
                      self.assertRaisesRegex(SystemExit, "incomplete or unexpected placement history")):
                    probe.run(args)
        self.post.assert_not_called()

    def test_decline_links_both_resolutions_proximity_snapshot_and_shooting_opening(self):
        self.decline_setup()
        args = self.declined("--verify-shadowlorddecline")
        for p in (A, B):
            events = self.final[p][2]["events"]
            end, transition, proximity, start, resolved, request, opened = (e["payload"] for e in events[-7:])
            control = proximity["source_objective_control_record"]
            movement = next(e["payload"] for e in reversed(events[:-11])
                            if e["event_type"] == "objective_marker_phase_start_proximity_snapshot")
            source = movement["source_objective_control_record"]
            with (self.subTest(p=p, case="cross-phase alias"),
                  patch.dict(source, record_id=control["record_id"]),
                  self.assertRaisesRegex(SystemExit, "wrong Movement control reference")):
                probe.run(args)
            # Both snapshots may agree locally while disagreeing with the other player's public evidence.
            for left, right, key, value in (
                    (source, control, "results", [{"objective_id": "different"}]),
                    (movement, proximity, "objective_ids_by_unit_instance_id", {ENEMY: ["different"]})):
                with (self.subTest(p=p, public=key), patch.dict(left, {key: value}), patch.dict(right, {key: value}),
                      self.assertRaisesRegex(SystemExit, "inconsistent player histories")):
                    probe.run(args)
            for obj, key, value in (
                    (events[-8], "event_type", "reaction_window_resolved"),
                    (events[-5], "event_type", "timing_window_opened"), (end, "resolution_order", []),
                    (end["timing_window"], "window_id", start["timing_window"]["window_id"]),
                    (transition, "completed_phase", "command"), (transition, "next_phase", "fight"),
                    (transition, "active_player_id", B), (transition, "phase_body_status", "activation_complete"),
                    (proximity, "snapshot_id", "foreign"), (proximity, "phase", "movement"),
                    (proximity, "removed_model_ids", ["defender"]), (proximity, "battle_round", True),
                    (proximity, "objective_ids_by_unit_instance_id", {ENEMY: ["synthetic"]}),
                    (control, "timing", "phase_start"), (control, "battlefield_id", "different"),
                    (control, "record_id", "foreign"), (control, "results", []),
                    (start["timing_window"]["descriptor"], "trigger_kind", "end_phase"),
                    (resolved["timing_window"], "window_id", end["timing_window"]["window_id"]),
                    (opened, "request_id", request_id(p, 11)), (opened, "phase_body_status", "unit_selected"),
                    (opened, "active_player_id", B), (opened, "player_id", B), (opened, "battle_round", 1.0),
                    (opened["stratagem_context"], "timing_window_id", start["timing_window"]["window_id"]),
                    (request, "actor_id", B), (request, "decision_type", "select_shooting_unit")):
                with self.subTest(p=p, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                    probe.run(args)
        self.post.assert_not_called()

    def test_decline_aliases_must_be_fresh_and_viewer_local_across_all_copies(self):
        self.decline_setup()
        args = self.declined("--verify-shadowlorddecline")

        def aliases(viewer):
            events = self.final[viewer][2]["events"]
            record, proximity, start, offer = (events[i]["payload"] for i in (-11, -5, -4, -2))
            return [record["record_id"], record["result"]["result_id"],
                    proximity["source_objective_control_record"]["record_id"], start["timing_window"]["window_id"],
                    offer["request_id"], offer["payload"]["stratagem_context"]["timing_window_id"],
                    offer["options"][1]["payload"]["catalog_record"]["record_id"]]

        for p, other in ((A, B), (B, A)):
            events = self.final[p][2]["events"]
            hold, reaction = (events[i]["payload"] for i in (-18, -12))
            current = aliases(p)
            reused = [hold["record_id"], hold["result"]["result_id"], current[0],
                      events[-14]["payload"]["timing_window"]["window_id"], reaction["request_id"], current[3],
                      reaction["payload"]["proposal_request"]["catalog_record"]["record_id"]]
            for replacements, reason in ((reused, "reused player alias"), (aliases(other), "inconsistent player histories")):
                for original, replacement in zip(current, replacements, strict=True):
                    changed = json.loads(json.dumps(self.final[p]).replace(original, replacement))
                    reseal(*changed)
                    with (self.subTest(p=p, reason=reason), patch.dict(self.final, {p: changed}),
                          self.assertRaisesRegex(SystemExit, reason)):
                        probe.run(args)
        self.post.assert_not_called()

    def test_decline_rejects_consistently_substituted_draught_options_and_contexts(self):
        self.decline_setup()
        args = self.declined("--verify-commanderwreatheddecline")
        for p in (A, B):
            meta, data, delta = self.final[p]
            req = data["projection"]["pending_decision"]
            notice = delta["events"][-1]["payload"]
            event = delta["events"][-2]
            decline, use = req["options"]
            payload = use["payload"]
            binding = payload["target_binding"]
            catalog = payload["catalog_record"]
            context = req["payload"]["stratagem_context"]
            for obj, key, value in (
                    (req["payload"], "finite", 1), (context, "game_id", "other"), (context, "phase", "movement"),
                    (context, "active_player_id", B), (context, "player_id", B), (context, "battle_round", 1.0),
                    (context, "trigger_kind", "start_phase"), (context, "timing_window_id", "foreign"),
                    (context["trigger_payload"], "selected_unit_instance_ids", [probe.ATTACHED]),
                    (context["trigger_payload"], "shot_unit_instance_ids", [CLAWS]),
                    (context["trigger_payload"], "skipped_unit_instance_ids", [HARP]),
                    (req, "options", req["options"][::-1]), (req, "options", [decline, use, use]),
                    (decline, "label", "Skip"), (decline["payload"], "submission_kind", "use_stratagem"),
                    (use, "option_id", "use-stratagem:000008437004:target:" + CLAWS), (use, "label", "Other"),
                    (payload, "submission_kind", "decline_stratagem_window"), (payload, "effect_selection", {}),
                    (binding, "target_kind", "enemy_unit"), (binding, "target_unit_instance_id", HARP),
                    (binding, "target_player_id", B), (catalog, "record_id", "foreign"),
                    (catalog, "availability_kind", "core"), (catalog, "detachment_id", None),
                    (catalog, "disabled", True), (catalog["definition"], "command_point_cost", 0)):
                with (self.subTest(p=p, key=key), patch.dict(obj, {key: value}),
                      patch.dict(payload, context=deepcopy(context)), patch.dict(notice, stratagem_context=deepcopy(context)),
                      patch.dict(event, payload=deepcopy(probe.reader.decision(req)))):
                    reseal(meta, data, delta)
                    with self.assertRaises(SystemExit):
                        probe.run(args)
            reseal(meta, data, delta)
        self.post.assert_not_called()

    def test_decline_stops_at_the_unanswered_finite_opportunity_with_no_spend_or_movement(self):
        self.decline_setup()
        args = self.declined("--verify-shadowlorddecline")
        for p in (A, B):
            meta, data, delta = self.final[p]
            view = data["projection"]
            req = view["pending_decision"]
            ui = req["interaction"]
            variant, = ui["submission_variants"]
            board = view["battlefield_view"]["interaction"]
            rows = view["battlefield_view"]["authoritative"]["models_by_id"]
            guards = view["battlefield_state"]["placed_armies"][0]["unit_placements"][0]["model_placements"]
            for obj, key, value in (
                    (meta["lifecycle_status"], "actor_id", B), (view, "active_player_id", B),
                    (view, "current_battle_phase", "movement"), (view, "public_stratagem_use_records", [{}]),
                    (view, "pending_proposal", {}), (view, "nested_interaction_requests", [{}]),
                    (req, "is_parameterized", True), (req, "actor_id", B), (req, "options", []),
                    (req["options"][1]["payload"], "context", {}), (req, "extra", "foreign"),
                    (ui, "selected_entity_ids", [probe.ATTACHED]), (ui, "submission_kind", "parameterized"),
                    (ui, "interaction_kind", "entity_selection"), (variant, "proposal_schema_ref", "foreign"),
                    (variant, "display_label", "Confirm"), (ui["display_hints"], "decline_label", None),
                    (ui["constraints"], "minimum_selections", True), (ui["constraints"], "candidate_option_ids", []),
                    (board, "request_id", request_id(p, 11)), (board, "selected_or_acting_entity_ids", [CLAWS]),
                    (board, "legal_candidate_refs", [{}]), (board, "path_overlays", [{}]),
                    (rows["leader"]["pose"], "facing_degrees", 1), (rows["defender"]["pose"]["position"], "x_inches", 42),
                    (rows["guard-0"]["state_context"], "reserve_kind", "strategic_reserves"),
                    (guards[0]["pose"]["position"], "x", 26), (view["public_command_point_ledgers"][0], "command_points", 0),
                    (view["public_command_point_ledgers"][1], "command_points", 1),
                    (view["public_command_point_ledgers"][1], "transactions", []),
                    (view["public_victory_point_ledgers"][0], "victory_points", 1)):
                with self.subTest(p=p, key=key), patch.dict(obj, {key: value}):
                    reseal(meta, data, delta)
                    with self.assertRaises(SystemExit):
                        probe.run(args)
            reseal(meta, data, delta)
        self.post.assert_not_called()

    def shooting(self, mode):
        self.final = {p: shooting_frame(p, self.after[p], *DRAUGHT_CASES[mode]) for p in (A, B)}
        return [mode, str(self.path)]

    def test_draught_verification_only_reads_the_two_matching_histories(self):
        self.decline_setup()
        saved = self.path.read_bytes()
        for form in FORM_CASES:
            for suffix in ("pass", "use"):
                if form + suffix not in DRAUGHT_CASES:
                    with self.subTest(form=form, suffix=suffix), self.assertRaises(SystemExit):
                        probe.run([form + suffix, str(self.path)])
        self.assertEqual(self.reads, [])
        for mode, (_, source, paid) in DRAUGHT_CASES.items():
            prior = mode.removesuffix("use" if paid else "pass") + "decline"
            self.declined(prior)
            with self.assertRaises(SystemExit):
                probe.run([mode, str(self.path)])
            args = self.shooting(mode)
            self.reads.clear()
            start = self.output.tell()
            probe.run(args)
            self.assertEqual(self.reads, [
                (p, f"/sessions/{SESSION}" + suffix) for p in (A, B)
                for suffix in ("", "/projection", f"/events?cursor={self.after[p][0]['event_cursor']}&limit=500")])
            self.assertEqual(self.path.read_bytes(), saved)
            output = self.output.getvalue()[start:]
            for expected in (CATALOG[source]["name"], "B declining Fire Overwatch once for free",
                             "two resolved effects" if paid else "declining Draught of Terror for free",
                             "A at 0 CP" if paid else "A at 1 CP", "B at 2 CP", "no score change",
                             "twelve unchanged poses", "A's unanswered Shooting unit selection"):
                self.assertIn(expected, output)
            for other in (*DRAUGHT_CASES, *DECLINE_CASES, *HOLD_CASES, *UNIT_CASES, *FORM_CASES,
                          "--verify-commander", "--verify-shadow", "--verify-placement", "--verify"):
                if other != mode:
                    with self.subTest(mode=mode, other=other), self.assertRaises(SystemExit):
                        probe.run([other, str(self.path)])
        for private in (SESSION, FIXTURE.game, "synthetic-", "private-", "view-", "opaque-", probe.ATTACHED):
            self.assertNotIn(private, self.output.getvalue())
        self.post.assert_not_called()

    def test_draught_requires_a_single_record_of_the_exact_issued_answer_in_each_history(self):
        self.decline_setup()
        for mode, (commander, form, paid) in DRAUGHT_CASES.items():
            args = self.shooting(mode)
            for p in (A, B):
                changed = shooting_frame(p, self.after[p], commander, form, not paid)
                with patch.dict(self.final, {p: changed}), self.assertRaisesRegex(SystemExit, "unexpected placement history"):
                    probe.run(args)
                delta = self.final[p][2]
                events = delta["events"]
                index = -7 if paid else -3
                record = events[index]["payload"]
                result = record["result"]
                other = record["request"]["options"][0 if paid else 1]
                for obj, key, replacement in (
                        (record, "record_id", "foreign"), (record, "extra", True), (record["request"], "options", []),
                        (result, "actor_id", B), (result, "decision_type", "submit_stratagem_target_proposal"),
                        (result, "result_id", "foreign"), (result, "request_id", events[-1]["payload"]["request_id"]),
                        (result, "selected_option_id", other["option_id"]), (result, "payload", other["payload"]),
                        (events[index + 1], "event_type", "decision_recorded"), (delta, "has_more", True),
                        (delta, "events", events[:index] + events[index + 1:])):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: replacement}), self.assertRaises(SystemExit):
                        probe.run(args)
                with (patch.dict(result, selected_option_id=other["option_id"], payload=other["payload"]),
                      self.assertRaisesRegex(SystemExit, "wrong Draught answer")):
                    probe.run(args)
        self.post.assert_not_called()

    def test_draught_rejects_consistent_reuse_or_sharing_of_result_record_and_next_request(self):
        self.decline_setup()
        for mode in DRAUGHT_CASES:
            args = self.shooting(mode)
            index = -7 if mode == PAID else -3

            def aliases(viewer, position):
                events = self.final[viewer][2]["events"]
                record = events[position]["payload"]
                return record["record_id"], record["result"]["result_id"], record["request"]["request_id"]

            for p, other in ((A, B), (B, A)):
                previous = aliases(p, index - 11)
                original = aliases(p, index)
                foreign = aliases(other, index)
                current = self.final[p][0]["lifecycle_status"]["pending_request_id"]
                crossed = self.final[other][0]["lifecycle_status"]["pending_request_id"]
                for old, reused, shared in zip((*original, current), (*previous, original[2]), (*foreign, crossed), strict=True):
                    for value, reason in ((reused, "reused player alias"), (shared, "inconsistent player histories")):
                        data = json.loads(json.dumps(self.final[p]).replace(old, value))
                        reseal(*data)
                        with (self.subTest(mode=mode, p=p, reason=reason), patch.dict(self.final, {p: data}),
                              self.assertRaisesRegex(SystemExit, reason)):
                            probe.run(args)
        self.post.assert_not_called()

    def test_free_draught_decline_must_close_the_issued_window_without_spend_or_use(self):
        self.decline_setup()
        args = self.shooting(FREE)
        for p in (A, B):
            meta, data, delta = self.final[p]
            view = data["projection"]
            declined = delta["events"][-2]["payload"]
            overwatch = delta["events"][-13]["payload"]
            for key, value in (
                    ("player_id", B), ("active_player_id", B), ("battle_round", True), ("game_id", "foreign"),
                    ("phase", "movement"), ("trigger_kind", "end_phase"), ("decision_type", "select_shooting_unit"),
                    ("timing_window_id", overwatch["timing_window_id"]), ("request_id", overwatch["request_id"]),
                    ("result_id", overwatch["result_id"]), ("extra", 0)):
                with (self.subTest(p=p, key=key), patch.dict(declined, {key: value}),
                      self.assertRaisesRegex(SystemExit, "wrong free Draught decline")):
                    probe.run(args)
            ledger = view["public_command_point_ledgers"][0]
            for obj, key, value in ((view, "public_stratagem_use_records", [{}]), (ledger, "command_points", 0),
                                    (ledger, "transactions", ledger["transactions"] + [dict(amount=-1)])):
                with self.subTest(p=p, key=key), patch.dict(obj, {key: value}):
                    reseal(meta, data, delta)
                    with self.assertRaises(SystemExit):
                        probe.run(args)
            reseal(meta, data, delta)
        self.post.assert_not_called()

    def test_paid_draught_requires_one_linked_debit_and_one_matching_public_use(self):
        self.decline_setup()
        args = self.shooting(PAID)
        for p in (A, B):
            meta, data, delta = self.final[p]
            view = data["projection"]
            spend, use = (delta["events"][i]["payload"] for i in (-6, -5))
            ledger = view["public_command_point_ledgers"][0]
            for obj, key, value in (
                    (spend, "status", "insufficient"), (spend, "requested_amount", True),
                    (spend, "applied_amount", 0), (spend, "insufficient_reason", "foreign"),
                    (spend, "source_id", "foreign"), (spend, "source_kind", "other"),
                    (spend["transaction"], "transaction_id", ledger["transactions"][0]["transaction_id"]),
                    (spend["transaction"], "player_id", B), (spend["transaction"], "battle_round", 1.0),
                    (spend["transaction"], "amount", 1), (spend["transaction"], "cap_exempt", 0),
                    (spend["transaction"], "source_id", "foreign")):
                with (self.subTest(p=p, key=key), patch.dict(obj, {key: value}),
                      patch.dict(ledger, transactions=[ledger["transactions"][0], deepcopy(spend["transaction"])])):
                    reseal(meta, data, delta)
                    with self.assertRaisesRegex(SystemExit, "wrong Draught payment"):
                        probe.run(args)
            for obj, key, value in (
                    (use, "use_id", "other"), (use, "player_id", B), (use, "command_point_transaction_id", "foreign"),
                    (use, "command_point_cost", 1.0), (use, "command_point_modifier_ids", ["extra"]),
                    (use, "effects_resolved", False), (use, "unresolved_reason", "unresolved"),
                    (use, "request_id", delta["events"][-1]["payload"]["request_id"]), (use, "result_id", "other"),
                    (use, "timing_window_id", "other"), (use, "selected_option_id", "decline_stratagem_window"),
                    (use, "stratagem_id", "other"), (use, "source_id", "other"), (use, "handler_id", "other"),
                    (use, "targeted_unit_instance_ids", [CLAWS]), (use, "affected_unit_instance_ids", [HARP]),
                    (use["target_binding"], "target_unit_instance_id", ENEMY), (use, "effect_selection", {}),
                    (use["effect_payload"]["rule_ir"], "clauses", [])):
                with (self.subTest(p=p, key=key), patch.dict(obj, {key: value}),
                      patch.dict(view, public_stratagem_use_records=[deepcopy(use)])):
                    reseal(meta, data, delta)
                    with self.assertRaisesRegex(SystemExit, "wrong public Draught use"):
                        probe.run(args)
            for obj, key, value in (
                    (view, "public_stratagem_use_records", []), (view, "public_stratagem_use_records", [use, use]),
                    (view["public_stratagem_use_records"][0], "effects_resolved", False), (ledger, "command_points", 1),
                    (ledger, "transactions", ledger["transactions"][:1]),
                    (ledger, "transactions", ledger["transactions"] + [spend["transaction"]]),
                    (ledger["transactions"][0], "source_id", "other"), (ledger["transactions"][1], "amount", -2)):
                with self.subTest(p=p, key=key), patch.dict(obj, {key: value}):
                    reseal(meta, data, delta)
                    with self.assertRaises(SystemExit):
                        probe.run(args)
            reseal(meta, data, delta)
        self.post.assert_not_called()

    def test_draught_effects_require_the_bound_unit_and_both_issued_clauses_in_order(self):
        self.decline_setup()
        args = self.shooting(PAID)
        for p in (A, B):
            events = self.final[p][2]["events"]
            bound, first, second = (e["payload"] for e in events[-4:-1])
            for key, value in (("source_id", "synthetic-source"), ("clause_id", "first"), ("target_kind", "enemy_unit"),
                               ("target_player_id", B), ("target_unit_instance_ids", [CLAWS])):
                with (self.subTest(p=p, key=key), patch.dict(bound, {key: value}),
                      self.assertRaisesRegex(SystemExit, "wrong Draught target binding")):
                    probe.run(args)
            for event, other in ((first, second), (second, first)):
                context = event["context"]
                trigger = context["trigger_payload"]
                for obj, key, value in (
                        (event, "source_id", "synthetic-source"), (event, "rule_id", "other"),
                        (event, "rule_ir_hash", "d" * 64), (event, "clause_id", other["clause_id"]),
                        (event, "effect_index", False), (event, "target_unit_instance_ids", [HARP]),
                        (event, "effect", other["effect"]), (event, "source_span", other["source_span"]),
                        (event, "target", other["target"]), (event, "duration", other["duration"]),
                        (event, "conditions", []), (context, "timing_window_id", "other"),
                        (context, "source_unit_instance_id", CLAWS), (context, "target_unit_instance_ids", [ENEMY]),
                        (context, "target_player_id", B), (context, "record_persisting_effects", False),
                        (trigger, "stratagem_use_id", "other"), (trigger, "stratagem_context", {})):
                    with (self.subTest(p=p, key=key), patch.dict(obj, {key: value}),
                          self.assertRaisesRegex(SystemExit, "wrong Draught effect")):
                        probe.run(args)
            with (patch.dict(events[-3], payload=second), patch.dict(events[-2], payload=first),
                  self.assertRaisesRegex(SystemExit, "wrong Draught effect")):
                probe.run(args)
        self.post.assert_not_called()

    def test_draught_stops_before_the_exact_attached_shooting_choice_in_both_views(self):
        self.decline_setup()
        for mode in DRAUGHT_CASES:
            args = self.shooting(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                view = data["projection"]
                req = view["pending_decision"]
                select, complete = req["options"]
                for obj, key, value in (
                        (req["payload"], "active_player_id", B), (req["payload"], "battle_round", True),
                        (req, "options", [complete, select]), (req, "options", [select, complete, complete]),
                        (select, "option_id", HARP), (select, "label", "other"), (select["payload"], "unit_instance_id", CLAWS),
                        (complete, "option_id", "other"), (complete["payload"], "submission_kind", "other"),
                        (complete["payload"], "phase_body_status", "other"), (complete["payload"], "skipped_unit_ids", [])):
                    with (self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}),
                          patch.dict(delta["events"][-1], payload=deepcopy(probe.reader.decision(req)))):
                        reseal(meta, data, delta)
                        with self.assertRaisesRegex(SystemExit, "wrong attached Shooting selection"):
                            probe.run(args)
                ui = req["interaction"]
                board = view["battlefield_view"]["interaction"]
                models = view["battlefield_view"]["authoritative"]["models_by_id"]
                for obj, key, value in (
                        (meta["lifecycle_status"], "actor_id", B), (req, "actor_id", B), (req, "is_parameterized", True),
                        (req, "payload", {}), (view, "pending_proposal", {}), (view, "nested_interaction_requests", [{}]),
                        (ui, "interaction_kind", "finite_option_list"), (ui, "selected_entity_ids", [probe.ATTACHED]),
                        (ui["constraints"], "entity_kinds", []), (ui["constraints"], "candidate_option_ids", [probe.ATTACHED]),
                        (ui["constraints"], "minimum_selections", True), (board, "request_id", "other"),
                        (board, "legal_candidate_refs", board["legal_candidate_refs"][:1]),
                        (board["legal_candidate_refs"][0], "reference_id", CLAWS), (board, "measurement_overlays", [{}]),
                        (models["leader"]["pose"], "facing_degrees", 1), (models["defender"]["pose"]["position"], "x_inches", 38),
                        (models["guard-1"]["state_context"], "reserve_kind", "strategic_reserves"),
                        (view["public_command_point_ledgers"][1], "command_points", 1),
                        (view["public_victory_point_ledgers"][0], "victory_points", 1)):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}):
                        reseal(meta, data, delta)
                        with self.assertRaises(SystemExit):
                            probe.run(args)
                reseal(meta, data, delta)
        self.post.assert_not_called()

    def shooter(self, mode):
        route = DRAUGHT_CASES[SHOOTER_CASES[mode]]
        self.final = {p: shooter_frame(p, self.after[p], *route) for p in (A, B)}
        return [mode, str(self.path)]

    def test_shooter_verification_reads_only_two_histories_and_keeps_both_earlier_stops(self):
        self.decline_setup()
        saved = self.path.read_bytes()
        for invalid in (FREE + "-shooter", PAID + "shooters", "--verify-commanderwreatheduseshooter",
                        "--verify-shadowlordpassshooter", "--verify-shadowlordshooter"):
            with self.subTest(invalid=invalid), self.assertRaises(SystemExit):
                probe.run([invalid, str(self.path)])
        self.assertEqual(self.reads, [])
        for mode, earlier in SHOOTER_CASES.items():
            probe.run(self.shooting(earlier))
            with self.assertRaises(SystemExit):
                probe.run([mode, str(self.path)])
            args = self.shooter(mode)
            self.reads.clear()
            start = self.output.tell()
            probe.run(args)
            self.assertEqual(self.reads, [
                (p, f"/sessions/{SESSION}" + suffix) for p in (A, B)
                for suffix in ("", "/projection", f"/events?cursor={self.after[p][0]['event_cursor']}&limit=500")])
            self.assertEqual(self.path.read_bytes(), saved)
            output = self.output.getvalue()[start:]
            for expected in ("selecting the attached shooter once", "leaving Normal Shooting unanswered",
                             "two resolved effects" if earlier == PAID else "declining Draught of Terror for free",
                             "A at 0 CP" if earlier == PAID else "A at 1 CP", "B at 2 CP", "twelve unchanged poses"):
                self.assertIn(expected, output)
            for other in (*DRAUGHT_CASES, *SHOOTER_CASES):
                if other != mode:
                    with self.subTest(mode=mode, other=other), self.assertRaises(SystemExit):
                        probe.run([other, str(self.path)])
        for private in (SESSION, FIXTURE.game, "private-", "synthetic-", "view-", probe.ATTACHED):
            self.assertNotIn(private, self.output.getvalue())
        self.post.assert_not_called()

    def test_shooter_requires_one_issued_attached_answer_and_exact_event_order(self):
        self.decline_setup()
        for mode in SHOOTER_CASES:
            args = self.shooter(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                events = delta["events"]
                record, selected, request, notice = [e["payload"] for e in events[-4:]]
                result = record["result"]
                complete = record["request"]["options"][1]
                with (patch.dict(result, selected_option_id=complete["option_id"], payload=complete["payload"]),
                      self.assertRaisesRegex(SystemExit, "wrong attached shooter answer")):
                    probe.run(args)
                for obj, key, value in (
                        (record, "record_id", "invalid"), (record, "extra", True), (record["request"], "options", []),
                        (result, "result_id", "invalid"), (result, "actor_id", B), (result, "selected_option_id", HARP),
                        (result, "request_id", request["request_id"]), (result["payload"], "unit_instance_id", CLAWS),
                        (selected, "unit_instance_id", ENEMY), (selected, "request_id", request["request_id"]),
                        (selected, "result_id", "foreign"), (selected, "phase_body_status", "shooting_phase_complete"),
                        (selected, "battle_round", True), (selected, "active_player_id", B),
                        (notice, "request_id", result["request_id"]), (notice, "legal_shooting_types", []),
                        (notice, "source_decision_request_id", request["request_id"]),
                        (events[-3], "event_type", "shooting_phase_completion_declared"),
                        (events[-1], "event_type", "decision_recorded"), (delta, "events", events[:-1])):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                        probe.run(args)
                for kind in ("decision_recorded", "movement_activation_completed", "shooting_type_selected"):
                    changed = append_events(p, *deepcopy((meta, data, delta)), [(kind, {})], 3000)
                    with (self.subTest(mode=mode, p=p, kind=kind), patch.dict(self.final, {p: changed}),
                          self.assertRaisesRegex(SystemExit, "unexpected placement history")):
                        probe.run(args)
        self.post.assert_not_called()

    def test_shooter_rejects_shared_and_reused_aliases_even_if_all_copies_agree(self):
        self.decline_setup()
        for mode, earlier in SHOOTER_CASES.items():
            args = self.shooter(mode)

            def aliases(viewer, index):
                record = self.final[viewer][2]["events"][index]["payload"]
                return record["record_id"], record["result"]["result_id"], record["request"]["request_id"]

            for p, other in ((A, B), (B, A)):
                before = aliases(p, -11 if earlier == PAID else -7)
                local = aliases(p, -4)
                current = self.final[p][0]["lifecycle_status"]["pending_request_id"]
                crossed = self.final[other][0]["lifecycle_status"]["pending_request_id"]
                for old, reused, shared in zip((*local, current), (*before, local[2]),
                                               (*aliases(other, -4), crossed), strict=True):
                    for value, reason in ((reused, "reused player alias"), (shared, "inconsistent player histories")):
                        changed = json.loads(json.dumps(self.final[p]).replace(old, value))
                        reseal(*changed)
                        with (self.subTest(mode=mode, p=p, reason=reason), patch.dict(self.final, {p: changed}),
                              self.assertRaisesRegex(SystemExit, reason)):
                            probe.run(args)
        self.post.assert_not_called()

    def test_shooter_pins_normal_to_each_viewers_own_selection_across_the_offer_option_and_notice(self):
        self.decline_setup()
        for mode in SHOOTER_CASES:
            args = self.shooter(mode)
            for p, other in ((A, B), (B, A)):
                meta, data, delta = self.final[p]
                req = data["projection"]["pending_decision"]
                offer = req["payload"]
                normal, = req["options"]
                foreign = self.final[other][1]["projection"]["pending_decision"]["payload"]
                for key, value in (
                        ("source_decision_request_id", foreign["source_decision_request_id"]),
                        ("source_decision_result_id", foreign["source_decision_result_id"]),
                        ("unit_instance_id", CLAWS), ("battle_round", 1.0), ("active_player_id", B),
                        ("phase", "movement")):
                    with (self.subTest(mode=mode, p=p, key=key), patch.dict(offer, {key: value}),
                          patch.dict(normal["payload"], {key: value}),
                          patch.dict(delta["events"][-2], payload=deepcopy(probe.reader.decision(req))),
                          patch.dict(delta["events"][-1]["payload"], {key: value})):
                        reseal(meta, data, delta)
                        with self.assertRaisesRegex(SystemExit, "wrong attached Normal Shooting request"):
                            probe.run(args)
                for obj, key, value in (
                        (offer, "legal_shooting_types", ["normal", "assault"]), (req, "options", [normal, normal]),
                        (normal, "option_id", "assault"), (normal, "label", "other"),
                        (normal["payload"], "submission_kind", "select_shooting_unit"),
                        (normal["payload"], "source_decision_result_id", foreign["source_decision_result_id"]),
                        (normal["payload"], "shooting_type", "assault")):
                    with (self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}),
                          patch.dict(delta["events"][-2], payload=deepcopy(probe.reader.decision(req)))):
                        reseal(meta, data, delta)
                        with self.assertRaisesRegex(SystemExit, "wrong attached Normal Shooting request"):
                            probe.run(args)
                reseal(meta, data, delta)
        self.post.assert_not_called()

    def test_shooter_stops_at_the_unanswered_type_with_intact_models_and_draught_ledgers(self):
        self.decline_setup()
        for mode, earlier in SHOOTER_CASES.items():
            args = self.shooter(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                view = data["projection"]
                req = view["pending_decision"]
                ui = req["interaction"]
                board = view["battlefield_view"]["interaction"]
                models = view["battlefield_view"]["authoritative"]["models_by_id"]
                cards = view["model_display_by_id"]
                ledger = view["public_command_point_ledgers"][0]
                for obj, key, value in (
                        (meta["lifecycle_status"], "actor_id", B), (req, "actor_id", B), (req, "is_parameterized", True),
                        (req, "options", []), (view, "pending_proposal", {}), (view, "nested_interaction_requests", [{}]),
                        (ui, "interaction_kind", "entity_selection"), (ui, "selected_entity_ids", [CLAWS]),
                        (ui["constraints"], "candidate_option_ids", []), (ui["constraints"], "minimum_selections", True),
                        (board, "request_id", "other"), (board, "selected_or_acting_entity_ids", []),
                        (board, "legal_candidate_refs", [dict(reference_kind="decision_option", reference_id="normal")]),
                        (board, "path_overlays", [{}]), (models["leader"]["pose"], "facing_degrees", 1),
                        (models["defender"]["pose"]["position"], "x_inches", 38),
                        (models["guard-1"], "rules_unit_instance_id", CLAWS),
                        (view["battlefield_state"], "removed_model_ids", ["guard-1"]),
                        (cards["leader"], "unit_instance_id", CLAWS), (cards["guard-9"], "wounds_remaining", 1),
                        (cards["defender"], "starting_wounds", 2.0), (ledger, "transactions", []),
                        (ledger, "command_points", 1 if earlier == PAID else 0),
                        (view, "public_stratagem_use_records", [] if earlier == PAID else [{}]),
                        (view["public_victory_point_ledgers"][0], "victory_points", 1)):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}):
                        reseal(meta, data, delta)
                        with self.assertRaises(SystemExit):
                            probe.run(args)
                with patch.dict(cards["guard-1"], starting_wounds=3, wounds_remaining=3):
                    reseal(meta, data, delta)
                    with self.assertRaisesRegex(SystemExit, "inconsistent player histories"):
                        probe.run(args)
                reseal(meta, data, delta)
        self.post.assert_not_called()

    def normal_setup(self):
        self.decline_setup()
        self.enterContext(patch.dict(probe.main.__globals__, WARP_SURGE_DEFINITION_HASH=probe.digest(SYNTHETIC_SURGE)))

    def normal(self, mode, *, paid=False):
        self.final = {p: normal_frame(p, self.after[p], *NORMAL_CASES[mode], paid=paid) for p in (A, B)}
        return [mode, str(self.path)]

    def test_normal_reads_each_viewer_twice_without_advancing_the_game_or_exposing_ids(self):
        self.normal_setup()
        saved = self.path.read_bytes()
        for invalid in (PAID + "normal", "--verify-commanderwreathedusenormal", "--verify-shadowlordpass",
                        "--verify-shadowlordpassshooter", FREE + "shooternormal", "--verify-shadowpallpassnormal"):
            with self.subTest(invalid=invalid), self.assertRaises(SystemExit):
                probe.run([invalid, str(self.path)])
        self.assertEqual(self.reads, [])
        for mode, (commander, form) in NORMAL_CASES.items():
            args = self.normal(mode)
            for _ in range(2):
                self.reads.clear()
                start = self.output.tell()
                probe.run(args)
                self.assertEqual(self.reads, [
                    (p, f"/sessions/{SESSION}" + suffix) for p in (A, B)
                    for suffix in ("", "/projection", f"/events?cursor={self.after[p][0]['event_cursor']}&limit=500")])
                self.assertEqual(self.path.read_bytes(), saved)
                output = self.output.getvalue()[start:]
                for expected in ("Strategic Commander first" if commander else "Shadow Form first",
                                 CATALOG[form]["name"], "A at 1 CP", "B at 2 CP", "twelve unchanged poses",
                                 "declining Draught of Terror for free", "selecting the attached shooter once",
                                 "choosing Normal Shooting without attacks", "leaving Warp Surge unanswered in Charge"):
                    self.assertIn(expected, output)
            for other in (*SHOOTER_CASES, *NORMAL_CASES, *DECLINE_CASES):
                if other != mode:
                    with self.subTest(mode=mode, other=other), self.assertRaises(SystemExit):
                        probe.run([other, str(self.path)])
        for private in (SESSION, FIXTURE.game, "private-", "synthetic-", "view-", probe.ATTACHED, CLAWS, HARP):
            self.assertNotIn(private, self.output.getvalue())
        self.post.assert_not_called()

    def test_normal_requires_free_draught_and_keeps_previous_stops_separate(self):
        self.normal_setup()
        for mode, route in NORMAL_CASES.items():
            with self.subTest(mode=mode), self.assertRaisesRegex(SystemExit, "unexpected placement history"):
                probe.run(self.normal(mode, paid=True))
            self.final = {p: shooter_frame(p, self.after[p], *route, False) for p in (A, B)}
            with self.assertRaises(SystemExit):
                probe.run([mode, str(self.path)])
        for earlier in SHOOTER_CASES:
            args = self.shooter(earlier)
            for mode in NORMAL_CASES:
                with self.assertRaises(SystemExit):
                    probe.run([mode, str(self.path)])
            probe.run(args)
        self.post.assert_not_called()

    def test_normal_requires_the_same_shooter_type_and_no_attack_completion_for_each_viewer(self):
        self.normal_setup()
        for mode in NORMAL_CASES:
            args = self.normal(mode)
            for p, other in ((A, B), (B, A)):
                meta, data, delta = self.final[p]
                events = delta["events"]
                record, selected, completed, closed = [e["payload"] for e in events[-12:-8]]
                result = record["result"]
                foreign = self.final[other][2]["events"][-10]["payload"]
                for obj, key, value in (
                        (record, "extra", True), (record, "record_id", "invalid"),
                        (record["request"], "options", []), (result, "actor_id", B),
                        (result, "selected_option_id", "assault"), (result, "request_id", foreign["type_request_id"]),
                        (result["payload"], "source_decision_request_id", foreign["source_decision_request_id"]),
                        (result["payload"], "source_decision_result_id", foreign["source_decision_result_id"]),
                        (result["payload"], "unit_instance_id", HARP), (result["payload"], "shooting_type", "assault"),
                        (selected, "request_id", completed["source_decision_request_id"]),
                        (selected, "result_id", completed["source_decision_result_id"]),
                        (selected, "shooting_type", "assault"), (selected, "unit_instance_id", CLAWS),
                        (selected, "phase_body_status", "unit_selected"), (selected, "battle_round", True),
                        *((completed, k, foreign[k]) for k in ("source_decision_request_id", "source_decision_result_id",
                                                               "type_request_id", "type_result_id")),
                        (completed, "type_request_id", completed["source_decision_request_id"]),
                        (completed, "type_result_id", completed["source_decision_result_id"]),
                        (completed, "phase", "charge"), (completed, "player_id", B), (completed, "out_of_phase", 0),
                        (completed, "firing_deck_embarked_unit_instance_ids", [CLAWS]), (completed, "shooting_type", None),
                        (completed, "unit_instance_id", HARP), (closed, "skipped_unit_ids", [probe.ATTACHED]),
                        (closed, "phase_body_status", "unit_selected"), (closed, "active_player_id", B),
                        (events[-10], "event_type", "shooting_declaration_accepted"),
                        (events[-9], "event_type", "decision_recorded"), (delta, "events", events[:-1])):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                        probe.run(args)
                for kind in ("decision_recorded", "stratagem_used", "shooting_declaration_accepted"):
                    changed = append_events(p, *deepcopy((meta, data, delta)), [(kind, {})], 4000)
                    with (self.subTest(mode=mode, p=p, kind=kind), patch.dict(self.final, {p: changed}),
                          self.assertRaisesRegex(SystemExit, "unexpected placement history")):
                        probe.run(args)
        self.post.assert_not_called()

    def test_normal_checks_both_boundaries_and_the_new_charge_snapshot(self):
        self.normal_setup()
        for mode in NORMAL_CASES:
            args = self.normal(mode)
            for p in (A, B):
                events = self.final[p][2]["events"]
                control, end, resolved, transition, start, opened, snapshot = [e["payload"] for e in events[-8:-1]]
                source = snapshot["source_objective_control_record"]
                for obj, key, value in (
                        (control, "battle_round", 1.0), (control, "phase", "charge"), (control, "record_ids", []),
                        (end, "resolution_order", []), (resolved["timing_window"], "active_player_id", B),
                        (transition, "next_phase", "fight"), (transition, "completed_phase", "movement"),
                        (transition, "phase_body_status", "unit_selected"), (transition, "battle_round", True),
                        (start["timing_window"], "phase", "shooting"), (opened, "resolution_order", ["mission_rules"]),
                        (snapshot, "snapshot_id", "wrong"), (snapshot, "removed_model_ids", ["guard-1"]),
                        (snapshot, "objective_ids_by_unit_instance_id", {CLAWS: ["synthetic"]}),
                        (source, "battlefield_id", "other"), (source, "results", []), (source, "phase", "shooting"),
                        (events[-6], "event_type", "battle_phase_completed")):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                        probe.run(args)
                shooting = next(e["payload"]["source_objective_control_record"] for e in events
                                if e["event_type"] == "objective_marker_phase_start_proximity_snapshot"
                                and e["payload"].get("phase") == "shooting")
                self.assertEqual(control["record_ids"], [shooting["record_id"]])
                # A fresh well-formed ID is wrong on either side of the same phase boundary.
                fresh = f"view-record-{9001:064x}"
                for obj, key, value in ((control, "record_ids", [fresh]), (shooting, "record_id", fresh),
                                        (control, "record_ids", [source["record_id"]])):
                    with (self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}),
                          self.assertRaisesRegex(SystemExit, "wrong Shooting control reference")):
                        probe.run(args)
                for first, second in ((end, resolved), (start, opened)):
                    with (patch.dict(first["timing_window"]["descriptor"], source_rule_id="substitution"),
                          patch.dict(second["timing_window"]["descriptor"], source_rule_id="substitution"),
                          self.assertRaises(SystemExit)):
                        probe.run(args)
                changed = deepcopy(self.final[p])
                for event in changed[2]["events"]:
                    if event["event_type"] == "objective_marker_phase_start_proximity_snapshot":
                        event["payload"]["objective_ids_by_unit_instance_id"] = {CLAWS: ["synthetic"]}
                with (patch.dict(self.final, {p: changed}),
                      self.assertRaisesRegex(SystemExit, "inconsistent player histories")):
                    probe.run(args)
        self.post.assert_not_called()

    def test_normal_rejects_shared_or_reused_aliases_even_if_every_reference_matches(self):
        self.normal_setup()

        def aliases(viewer):
            events = self.final[viewer][2]["events"]
            step = [e["payload"] for e in events[-12:]]
            decision = step[0]
            request = step[-1]
            return (decision["record_id"], decision["result"]["result_id"], decision["request"]["request_id"],
                    step[4]["record_ids"][0], step[5]["timing_window"]["window_id"],
                    step[8]["timing_window"]["window_id"], step[10]["source_objective_control_record"]["record_id"],
                    request["request_id"], request["payload"]["stratagem_context"]["timing_window_id"],
                    request["options"][1]["payload"]["catalog_record"]["record_id"])

        for mode in NORMAL_CASES:
            args = self.normal(mode)
            for p, other in ((A, B), (B, A)):
                events = self.final[p][2]["events"]
                previous = events[-16]["payload"]
                draught = events[-19]["payload"]["request"]["payload"]["stratagem_context"]["timing_window_id"]
                ids = aliases(p)
                reused = (previous["record_id"], previous["result"]["result_id"], previous["request"]["request_id"],
                          ids[0], draught, ids[4], ids[3], ids[2], ids[5], ids[6])
                for old, local, shared in zip(ids, reused, aliases(other), strict=True):
                    for value, reason in ((local, "reused player alias"), (shared, "inconsistent player histories")):
                        changed = json.loads(json.dumps(self.final[p]).replace(old, value))
                        reseal(*changed)
                        with (self.subTest(mode=mode, p=p, reason=reason), patch.dict(self.final, {p: changed}),
                              self.assertRaisesRegex(SystemExit, reason)):
                            probe.run(args)
        self.post.assert_not_called()

    def test_real_warp_surge_pin_rejects_a_matching_name_id_and_cost_alone(self):
        self.decline_setup()
        with self.assertRaisesRegex(SystemExit, "wrong Warp Surge definition"):
            probe.run(self.normal("--verify-shadowlordpassnormal"))
        self.post.assert_not_called()

    def test_normal_rejects_consistently_substituted_warp_surge_context_catalog_and_targets(self):
        self.normal_setup()
        for mode in NORMAL_CASES:
            args = self.normal(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                req = data["projection"]["pending_decision"]
                decline, guards, leader = req["options"]
                context = req["payload"]["stratagem_context"]
                entry = guards["payload"]["catalog_record"]
                for obj, key, value in (
                        (req["payload"], "finite", 1), (req, "options", [decline, guards]),
                        (req, "options", [decline, leader, guards]), (req, "options", [decline, guards, guards]),
                        (decline, "option_id", "pass"), (decline["payload"], "submission_kind", "use_stratagem"),
                        (context, "trigger_payload", {}), (context, "battle_round", True),
                        (context, "phase", "shooting"), (context, "active_player_id", B),
                        (entry, "detachment_id", "other"), (entry, "disabled", True),
                        (entry["definition"], "command_point_cost", 0), (entry["definition"], "source_id", "other"),
                        (leader["payload"]["catalog_record"], "record_id", "view-record-" + "a" * 64),
                        (guards, "option_id", leader["option_id"]), (leader, "label", "other"),
                        (guards["payload"], "effect_selection", {}), (leader["payload"], "submission_kind", "other"),
                        (guards["payload"]["target_binding"], "target_unit_instance_id", probe.ATTACHED),
                        (leader["payload"]["target_binding"], "target_unit_instance_id", CLAWS),
                        (leader["payload"]["target_binding"], "target_player_id", B),
                        (guards["payload"]["context"], "trigger_kind", "end_phase"),
                        (leader["payload"]["context"], "timing_window_id", "view-window-" + "b" * 64)):
                    with (self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}),
                          patch.dict(delta["events"][-1], payload=deepcopy(probe.reader.decision(req)))):
                        reseal(meta, data, delta)
                        with self.assertRaises(SystemExit):
                            probe.run(args)
                reseal(meta, data, delta)
        self.post.assert_not_called()

    def test_normal_stops_at_warp_surge_with_intact_models_points_and_both_component_options(self):
        self.normal_setup()
        for mode in NORMAL_CASES:
            args = self.normal(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                view = data["projection"]
                req = view["pending_decision"]
                ui = req["interaction"]
                board = view["battlefield_view"]["interaction"]
                models = view["battlefield_view"]["authoritative"]["models_by_id"]
                cards = view["model_display_by_id"]
                ledger_a, ledger_b = view["public_command_point_ledgers"]
                for obj, key, value in (
                        (meta["lifecycle_status"], "actor_id", B), (view, "current_battle_phase", "shooting"),
                        (req, "actor_id", B), (req, "is_parameterized", True), (req, "options", []),
                        (view, "pending_proposal", {}), (view, "nested_interaction_requests", [{}]),
                        (ui, "interaction_kind", "finite_option_list"), (ui, "selected_entity_ids", [probe.ATTACHED]),
                        (ui["constraints"], "candidate_option_ids", []), (ui["constraints"], "minimum_selections", True),
                        (board, "request_id", "other"), (board, "selected_or_acting_entity_ids", [CLAWS]),
                        (board, "legal_candidate_refs", [{}]), (board, "path_overlays", [{}]),
                        (models["leader"]["pose"], "facing_degrees", 1),
                        (models["defender"]["pose"]["position"], "x_inches", 38),
                        (models["guard-1"]["state_context"], "reserve_kind", "strategic"),
                        (view["battlefield_state"], "removed_model_ids", ["guard-1"]),
                        (cards["leader"], "wounds_remaining", 2), (cards["guard-9"], "unit_instance_id", HARP),
                        (cards["defender"], "starting_wounds", 20.0), (ledger_a, "command_points", 0),
                        (ledger_b, "command_points", 1), (ledger_a, "transactions", []),
                        (view, "public_stratagem_use_records", [{}]),
                        (view["public_victory_point_ledgers"][1], "victory_points", 1)):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}):
                        reseal(meta, data, delta)
                        with self.assertRaises(SystemExit):
                            probe.run(args)
                reseal(meta, data, delta)
            for meta, data, delta in self.final.values():
                data["projection"]["model_display_by_id"]["leader"].update(starting_wounds=4, wounds_remaining=4)
                reseal(meta, data, delta)
            with self.assertRaisesRegex(SystemExit, "wrong attached starting wounds"):
                probe.run(args)
        self.post.assert_not_called()

    def warp_setup(self):
        self.normal_setup()
        self.enterContext(patch.dict(probe.main.__globals__, FIGHTS_FIRST_REGISTRY_HASH=probe.digest(SYNTHETIC_FIRST),
                                     BINDING_SHADOW_DEFINITION_HASH=probe.digest(SYNTHETIC_BINDING)))

    def warp(self, mode, *, paid=False):
        self.final = {p: warp_frame(p, self.after[p], *WARP_CASES[mode], paid=paid) for p in (A, B)}
        return [mode, str(self.path)]

    def history_pages(self, mode):
        self.warp(mode)
        baseline = probe.receipt(self.path, mode)["baseline"]
        route, order, form = probe.form_route(mode)
        expected = {p: probe.placement_events(p, order, form, route, shooter=True, normal=True, warp=True)
                    for p in (A, B)}
        pages = {}
        for p in (A, B):
            full, old = self.final[p][2], baseline[p]
            idle = dict(full, events=[], next_cursor=old["cursor"], to_revision=old["revision"],
                        projection_state_hash=old["projection"])
            split = len(probe.PLACEMENT_EVENTS)
            placed = final_frame(p, self.after[p])[0]
            first = dict(full, events=full["events"][:split], next_cursor=placed["event_cursor"],
                         to_revision=placed["session_revision"], projection_state_hash=placed["projection_state_hash"])
            tail = dict(full, events=full["events"][split:], supplied_cursor=placed["event_cursor"],
                        from_revision=placed["session_revision"])
            pages[p] = [idle, first, tail] if p == A else [first, tail]
        return baseline, expected, pages

    def test_history_idle_and_independent_advances_reach_authenticated_final_views(self):
        self.warp_setup()
        saved = self.path.read_bytes()
        for mode in WARP_CASES:
            baseline, expected, pages = self.history_pages(mode)

            def read(p, path):
                delta = pages[p].pop(0)
                self.assertEqual(path, f"/sessions/{SESSION}/events?cursor={delta['supplied_cursor']}&limit=500")
                return delta

            with patch.object(probe.reader, "get", read), patch.object(probe.time, "sleep") as sleep:
                collected = probe.collect_history(FIXTURE, baseline, expected)
            self.assertEqual([args.args for args in sleep.call_args_list], [(3,), (3,)])
            self.assertEqual(pages, {A: [], B: []})
            self.reads.clear()
            probe.verify_placement(FIXTURE, json.loads(saved), mode, collected=collected)
            self.assertEqual(self.reads, [(p, f"/sessions/{SESSION}" + end) for p in (A, B) for end in ("", "/projection")])
            for p in (A, B):
                for key, value in (("cursor", cursor(p, 1)), ("projection", "a" * 64), ("revision", 1)):
                    with patch.dict(collected[p][1], {key: value}), self.assertRaisesRegex(SystemExit, "unexpected placement"):
                        probe.history_events(FIXTURE, p, baseline[p], self.final[p][0], expected[p], collected)
        self.assertEqual(self.path.read_bytes(), saved)
        self.post.assert_not_called()

    def test_history_rejects_idle_drift_resync_and_alias_reuse_across_players_and_pages(self):
        self.warp_setup()
        baseline, expected, pages = self.history_pages(next(iter(WARP_CASES)))
        idle, first, tail = pages[A]
        for row, field, wrong in (
                (idle, "next_cursor", cursor(A, 1)), (idle, "projection_state_hash", "a" * 64),
                (tail, "resync_required", True), (tail, "supplied_cursor", baseline[A]["cursor"]),
                (tail, "next_cursor", pages[B][0]["next_cursor"]), (tail, "revision_retention_limit", 127),
                (tail["events"][0], "event_id", first["events"][0]["event_id"]),
                (tail["events"][0], "event_id", pages[B][0]["events"][0]["event_id"]),
                (tail["events"][0], "event_type", "unexpected")):
            with self.subTest(field=field), patch.dict(row, {field: wrong}):
                pending = {p: iter(v) for p, v in pages.items()}
                with (patch.object(probe.reader, "get", lambda p, _: next(pending[p])),
                      patch.object(probe.time, "sleep"), self.assertRaisesRegex(SystemExit, "unexpected placement")):
                    probe.collect_history(FIXTURE, baseline, expected)
        self.post.assert_not_called()

    def test_history_times_out_without_starting_a_late_read(self):
        self.warp_setup()
        baseline, expected, pages = self.history_pages(next(iter(WARP_CASES)))
        with (patch.object(probe.time, "monotonic", side_effect=[0, 0, 33 * 60]),
              patch.object(probe.reader, "get", return_value=pages[A][0]) as read,
              self.assertRaisesRegex(SystemExit, "timed out")):
            probe.collect_history(FIXTURE, baseline, expected)
        read.assert_called_once()
        self.post.assert_not_called()

    def test_warp_reads_both_histories_without_writing_or_disclosing_private_aliases(self):
        self.warp_setup()
        saved = self.path.read_bytes()
        for invalid in (PAID + "warp", FREE + "normalwarp", "--verify-shadowpallpasswarp",
                        "--verify-commanderwreathedwarp", "--verify-shadowlordwarp"):
            with self.subTest(invalid=invalid), self.assertRaises(SystemExit):
                probe.run([invalid, str(self.path)])
        self.assertEqual(self.reads, [])
        for mode, (commander, form) in WARP_CASES.items():
            args = self.warp(mode)
            for _ in range(2):
                self.reads.clear()
                start = self.output.tell()
                probe.run(args)
                self.assertEqual(self.reads, [
                    (p, f"/sessions/{SESSION}" + suffix) for p in (A, B)
                    for suffix in ("", "/projection", f"/events?cursor={self.after[p][0]['event_cursor']}&limit=500")])
                self.assertEqual(self.path.read_bytes(), saved)
                output = self.output.getvalue()[start:]
                for expected in ("Strategic Commander first" if commander else "Shadow Form first",
                                 CATALOG[form]["name"], "A at 1 CP", "B at 2 CP", "no score change",
                                 "twelve unchanged poses", "declining Draught of Terror for free",
                                 "choosing Normal Shooting without attacks", "declining Warp Surge once for free",
                                 "B's Binding Shadow unanswered at the end of A's Fight phase"):
                    self.assertIn(expected, output)
            for other in (*SHOOTER_CASES, *NORMAL_CASES, *WARP_CASES):
                if other != mode:
                    with self.subTest(mode=mode, other=other), self.assertRaises(SystemExit):
                        probe.run([other, str(self.path)])
            with self.assertRaisesRegex(SystemExit, "unexpected placement history"):
                probe.run(self.warp(mode, paid=True))
        for mode in NORMAL_CASES:
            args = self.normal(mode)
            for later in WARP_CASES:
                with self.assertRaises(SystemExit):
                    probe.run([later, str(self.path)])
            probe.run(args)
        for private in (SESSION, FIXTURE.game, "private-", "synthetic-", "view-", probe.ATTACHED, HARP, CLAWS, ENEMY):
            self.assertNotIn(private, self.output.getvalue())
        self.post.assert_not_called()

    def test_warp_requires_the_exact_free_decline_and_no_further_answer(self):
        self.warp_setup()
        for mode in WARP_CASES:
            args = self.warp(mode)
            for p, other in ((A, B), (B, A)):
                meta, data, delta = self.final[p]
                events = delta["events"]
                record, decline, complete = [e["payload"] for e in events[-18:-15]]
                result = record["result"]
                foreign = self.final[other][2]["events"][-17]["payload"]
                for obj, key, value in (
                        (record, "extra", False), (record, "request", events[-2]["payload"]),
                        (record, "record_id", "invalid"), (result, "actor_id", B), (result, "payload", {}),
                        (result, "request_id", foreign["request_id"]), (result, "decision_type", "select_shooting_type"),
                        (decline, "player_id", B), (decline, "phase", "shooting"), (decline, "battle_round", 1.0),
                        (decline, "active_player_id", B), (decline, "trigger_kind", "end_phase"),
                        *((decline, k, foreign[k]) for k in ("timing_window_id", "result_id", "request_id")),
                        (complete, "skipped_unit_ids", [probe.ATTACHED]), (complete, "phase_body_status", "pending"),
                        (complete, "battle_round", True), (events[-1], "event_type", "phase_end_stratagem_requested"),
                        (events[-17], "event_type", "stratagem_used"), (delta, "events", events[:-1])):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                        probe.run(args)
                for paid in record["request"]["options"][1:]:
                    with (patch.dict(result, selected_option_id=paid["option_id"], payload=paid["payload"]),
                          self.assertRaisesRegex(SystemExit, "wrong Warp Surge answer")):
                        probe.run(args)
                for kind in ("decision_recorded", "timing_window_resolved", "command_points_spent", "stratagem_used"):
                    changed = append_events(p, *deepcopy((meta, data, delta)), [(kind, {})], 4000)
                    with (self.subTest(mode=mode, p=p, kind=kind), patch.dict(self.final, {p: changed}),
                          self.assertRaisesRegex(SystemExit, "unexpected placement history")):
                        probe.run(args)
        self.post.assert_not_called()

    def test_warp_distinguishes_each_timing_window_control_and_proximity_snapshot(self):
        self.warp_setup()
        for mode in WARP_CASES:
            args = self.warp(mode)
            for p in (A, B):
                events = self.final[p][2]["events"][-18:]
                step = [e["payload"] for e in events]
                charge, end, resolved, transition, snapshot, start, opened = step[3:10]
                control, finish = step[14:16]
                source = snapshot["source_objective_control_record"]
                fresh = f"view-record-{9001:064x}"
                for obj, key, value in (
                        (charge, "record_ids", [fresh]), (charge, "battle_round", True), (end, "resolution_order", []),
                        (resolved["timing_window"], "active_player_id", B), (transition, "next_phase", "charge"),
                        (transition, "completed_phase", "shooting"), (transition, "battle_round", 1.0),
                        (snapshot, "removed_model_ids", ["leader"]), (snapshot, "snapshot_id", "other"),
                        (snapshot, "objective_ids_by_unit_instance_id", {ENEMY: ["synthetic"]}),
                        (source, "phase", "charge"), (source, "results", []), (source, "timing", "phase_start"),
                        (source, "record_id", fresh), (start["timing_window"], "battle_round", 1.0),
                        (opened["timing_window"], "phase", "charge"), (control, "record_ids", [fresh]),
                        (control, "source_rule_id", "other"), (control, "battle_round", 1.0),
                        (finish["timing_window"]["descriptor"], "trigger_kind", "start_phase"),
                        (finish["timing_window"], "trigger_event_id", events[10]["event_id"]),
                        (finish, "resolution_order", ["mission_rules", "non_mission_rules"])):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                        probe.run(args)
                # Swapping payloads of like-named events preserves the event types and all aliases.
                for i, j in ((3, 14), (4, 8), (4, 15), (5, 9), (8, 15)):
                    with (self.subTest(mode=mode, p=p, pair=(i, j)), patch.dict(events[i], payload=step[j]),
                          patch.dict(events[j], payload=step[i]), self.assertRaises(SystemExit)):
                        probe.run(args)
                for first, second in ((end, resolved), (start, opened)):
                    with (patch.dict(first["timing_window"]["descriptor"], source_step="shooting"),
                          patch.dict(second["timing_window"]["descriptor"], source_step="shooting"),
                          self.assertRaises(SystemExit)):
                        probe.run(args)
        self.post.assert_not_called()

    def test_warp_requires_each_empty_fight_step_and_rejects_premature_completion(self):
        self.warp_setup()
        for mode in WARP_CASES:
            args = self.warp(mode)
            for p in (A, B):
                events = self.final[p][2]["events"][-8:-4]
                start, pile, fought, consolidate = [e["payload"] for e in events]
                state = consolidate["fight_phase_state"]
                order = state["fight_order_state"]
                for obj, key, value in (
                        (start, "battle_round", True), (start["fight_phase_state"], "current_step", "fight"),
                        (start["fight_phase_state"]["fight_order_state"], "current_band_index", False),
                        (pile, "phase_body_status", "fight_step_completed"),
                        (pile["fight_phase_state"]["pile_in_state"], "completed_unit_ids", [ENEMY]),
                        (fought["fight_phase_state"], "attack_sequence", {}),
                        (fought["fight_phase_state"], "active_activation", {"unit": ENEMY}),
                        (state, "battle_round", 1.0), (state, "allocated_model_ids_this_phase", ["guard-1"]),
                        (state, "phase_complete", True), (state, "phase_complete", 0),
                        (state["step_states"][-1], "status", "complete"),
                        (state["consolidate_state"], "completed_player_ids", [B, A]),
                        (order, "selected_to_fight_unit_ids", [probe.ATTACHED]), (order, "next_player_id", A),
                        (order, "current_band_index", True), (order, "remaining_combats_activation_since_band_entry", 0),
                        (order["fights_first_registry"], "sources", []), (events[2], "event_type", "fight_phase_completed")):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                        probe.run(args)
        self.post.assert_not_called()

    def test_warp_rejects_reused_and_shared_aliases_even_when_every_copy_agrees(self):
        self.warp_setup()

        def aliases(viewer):
            step = [e["payload"] for e in self.final[viewer][2]["events"][-18:]]
            request = step[-2]
            return (step[0]["record_id"], step[1]["result_id"], step[1]["request_id"], step[1]["timing_window_id"],
                    step[3]["record_ids"][0], step[4]["timing_window"]["window_id"],
                    step[7]["source_objective_control_record"]["record_id"], step[8]["timing_window"]["window_id"],
                    step[15]["timing_window"]["window_id"], request["request_id"],
                    request["payload"]["stratagem_context"]["timing_window_id"],
                    request["options"][1]["payload"]["catalog_record"]["record_id"])

        for mode in WARP_CASES:
            args = self.warp(mode)
            for p, other in ((A, B), (B, A)):
                events = self.final[p][2]["events"]
                normal = events[-30]["payload"]
                ids = aliases(p)
                reused = (normal["record_id"], normal["result"]["result_id"], normal["request"]["request_id"],
                          events[-22]["payload"]["timing_window"]["window_id"], ids[0], ids[3],
                          ids[4], ids[5], ids[7], ids[2], ids[8], ids[6])
                for old, local, shared in zip(ids, reused, aliases(other), strict=True):
                    for value, reason in ((local, "reused player alias"), (shared, "inconsistent player histories")):
                        changed = json.loads(json.dumps(self.final[p]).replace(old, value))
                        reseal(*changed)
                        with (self.subTest(mode=mode, p=p, reason=reason), patch.dict(self.final, {p: changed}),
                              self.assertRaisesRegex(SystemExit, reason)):
                            probe.run(args)
        self.post.assert_not_called()

    def test_warp_rejects_synthetic_fights_first_sources_and_partial_binding_definition_with_real_pins(self):
        self.normal_setup()
        args = self.warp("--verify-shadowlordpasswarp")
        with self.assertRaisesRegex(SystemExit, "wrong attached Fights First sources"):
            probe.run(args)
        with (patch.dict(probe.main.__globals__, FIGHTS_FIRST_REGISTRY_HASH=probe.digest(SYNTHETIC_FIRST)),
              self.assertRaisesRegex(SystemExit, "wrong Binding Shadow definition")):
            probe.run(args)
        self.post.assert_not_called()

    def test_warp_binds_the_fight_participant_notice_and_both_issued_options_even_when_copies_agree(self):
        self.warp_setup()
        for mode in WARP_CASES:
            args = self.warp(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                req = data["projection"]["pending_decision"]
                decline, use = req["options"]
                payload = req["payload"]
                context = payload["stratagem_context"]
                entry = use["payload"]["catalog_record"]
                target = use["payload"]["target_binding"]
                notice = delta["events"][-1]["payload"]
                for obj, key, value in (
                        (payload, "finite", 1), (payload, "timing_participant_id", "other"),
                        (req, "options", [decline]), (req, "options", [use, decline]), (req, "options", [decline, use, use]),
                        (decline, "option_id", "pass"), (decline["payload"], "submission_kind", "use_stratagem"),
                        (context, "trigger_kind", "during_phase"), (context, "trigger_payload", {}),
                        (context, "phase", "charge"), (context, "player_id", A), (context, "active_player_id", B),
                        (context, "battle_round", True), (entry, "detachment_id", "daemonic-incursion"),
                        (entry, "disabled", 0), (entry, "availability_kind", "core"), (entry, "record_id", ""),
                        (entry["definition"], "command_point_cost", True), (entry["definition"], "source_id", "other"),
                        (use, "option_id", use["option_id"].replace(ENEMY, CLAWS)), (use, "label", "Warp Surge"),
                        (use["payload"], "effect_selection", {}), (use["payload"], "submission_kind", "other"),
                        (target, "target_player_id", A), (target, "target_kind", "enemy_unit"),
                        (target, "target_unit_instance_id", probe.ATTACHED), (target, "target_unit_instance_id", HARP)):
                    with (self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}),
                          patch.dict(use["payload"], context=deepcopy(context)),
                          patch.dict(notice, stratagem_context=deepcopy(context),
                                     timing_participant_id=payload["timing_participant_id"]),
                          patch.dict(delta["events"][-2], payload=deepcopy(probe.reader.decision(req)))):
                        reseal(meta, data, delta)
                        with self.assertRaises(SystemExit):
                            probe.run(args)
                reseal(meta, data, delta)
                for obj, key, value in (
                        (notice, "request_id", delta["events"][-17]["payload"]["request_id"]),
                        (notice, "player_id", A), (notice, "active_player_id", B), (notice, "battle_round", 1.0),
                        (notice, "timing_participant_id", "other"),
                        (notice["stratagem_context"], "timing_window_id", f"view-window-{9999:064x}"),
                        (delta["events"][-2]["payload"]["options"][1]["payload"]["context"], "phase", "charge")):
                    with (self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}),
                          self.assertRaisesRegex(SystemExit, "wrong end of Fight Binding Shadow offer")):
                        probe.run(args)
        self.post.assert_not_called()

    def test_warp_stops_at_bs_unanswered_fight_offer_and_preserves_board_and_points(self):
        self.warp_setup()
        for mode in WARP_CASES:
            args = self.warp(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                view = data["projection"]
                req = view["pending_decision"]
                ui = req["interaction"]
                board = view["battlefield_view"]["interaction"]
                models = view["battlefield_view"]["authoritative"]["models_by_id"]
                cards = view["model_display_by_id"]
                ledger_a, ledger_b = view["public_command_point_ledgers"]
                for obj, key, value in (
                        (meta["lifecycle_status"], "actor_id", A), (view, "current_battle_phase", "charge"),
                        (view, "active_player_id", B), (view, "battle_round", True),
                        (req, "actor_id", A), (req, "is_parameterized", True), (req, "options", []),
                        (view, "pending_proposal", {}), (view, "nested_interaction_requests", [{}]),
                        (ui, "interaction_kind", "finite_option_list"), (ui, "selected_entity_ids", [ENEMY]),
                        (ui["constraints"], "candidate_option_ids", []), (ui["constraints"], "maximum_selections", 1.0),
                        (board, "request_id", "other"), (board, "selected_or_acting_entity_ids", [ENEMY]),
                        (board, "legal_candidate_refs", [{}]), (board, "measurement_overlays", [{}]),
                        (models["leader"]["pose"], "facing_degrees", 1), (models["guard-1"], "unit_instance_id", HARP),
                        (models["defender"]["pose"]["position"], "x_inches", 38),
                        (view["battlefield_state"], "removed_model_ids", ["guard-1"]),
                        (view["battlefield_state"]["placed_armies"][0], "unit_placements", []),
                        (cards["leader"], "wounds_remaining", 2), (cards["defender"], "starting_wounds", 20.0),
                        (ledger_a, "command_points", True), (ledger_b, "command_points", 1), (ledger_a, "transactions", []),
                        (view, "public_stratagem_use_records", [{}]),
                        (view["public_victory_point_ledgers"][1], "victory_points", 1)):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}):
                        reseal(meta, data, delta)
                        with self.assertRaises(SystemExit):
                            probe.run(args)
                reseal(meta, data, delta)
            probe.run(args)
        self.post.assert_not_called()

    def binding_setup(self):
        self.warp_setup()
        self.enterContext(patch.dict(probe.main.__globals__, DEATH_DENIED_DEFINITION_HASH=probe.digest(SYNTHETIC_DEATH),
                                     COMMAND_PROVIDERS_HASH=probe.digest(SYNTHETIC_PROVIDERS),
                                     ATTACHED_FORMATION_HASH=probe.digest(SYNTHETIC_FORMATION)))
        self.enterContext(patch.object(probe.time, "sleep"))
        self.get.side_effect = self.binding_read

    def binding(self, mode):
        self.final = {p: binding_frame(p, self.after[p], *BINDING_CASES[mode]) for p in (A, B)}
        self.split = {p: warp_frame(p, self.after[p], *BINDING_CASES[mode])[0] for p in (A, B)}
        return [mode, str(self.path)]

    def binding_read(self, p, path):
        if "/events?" not in path:
            return self.read(p, path)
        self.reads.append((p, path))
        delta = self.final[p][2]
        mid = self.split[p]
        base = f"/sessions/{SESSION}/events?cursor="
        split = mid["session_revision"] - delta["from_revision"]
        if path == base + delta["supplied_cursor"] + "&limit=500":
            page = dict(delta, events=delta["events"][:split], next_cursor=mid["event_cursor"],
                        to_revision=mid["session_revision"], projection_state_hash=mid["projection_state_hash"])
        else:
            self.assertEqual(path, base + mid["event_cursor"] + "&limit=500")
            page = dict(delta, events=delta["events"][split:], supplied_cursor=mid["event_cursor"],
                        from_revision=mid["session_revision"])
        # Clone only our current synthetic page. A negative case can mutate it
        # in place between two reads of the same viewer and cursor.
        return marshal.loads(marshal.dumps(page))

    def test_binding_rejects_projection_hashes_reused_across_player_histories(self):
        self.binding_setup()
        for mode in BINDING_CASES:
            args = self.binding(mode)
            for player, other in ((A, B), (B, A)):
                # The final pages still match each authenticated projection. A
                # mixed checkpoint must fail before either final board is read.
                for source in (self.after[other][0], self.split[other], self.final[other][0]):
                    self.reads.clear()
                    with (self.subTest(mode=mode, player=player, revision=source["session_revision"]),
                          patch.dict(self.split[player], projection_state_hash=source["projection_state_hash"]),
                          self.assertRaisesRegex(SystemExit, "unexpected placement history")):
                        probe.run(args)
                    self.assertTrue(all("/events?" in path for _, path in self.reads))
            probe.run(args)
        self.post.assert_not_called()

    def test_binding_streams_both_histories_from_placement_and_stops_at_death_denied(self):
        self.binding_setup()
        saved = self.path.read_bytes()
        for mode, (commander, form) in BINDING_CASES.items():
            self.reads.clear()
            args = self.binding(mode)
            self.assertEqual([len(self.final[p][2]["events"]) for p in (A, B)], [130, 128])
            start = self.output.tell()
            probe.run(args)
            base = f"/sessions/{SESSION}"
            self.assertEqual(self.reads, [
                (p, base + f"/events?cursor={check[p]['event_cursor']}&limit=500")
                for check in ({p: self.after[p][0] for p in (A, B)}, self.split) for p in (A, B)] +
                [(p, base + end) for p in (A, B) for end in ("", "/projection")])
            output = self.output.getvalue()[start:]
            for expected in ("Strategic Commander first" if commander else "Shadow Form first", CATALOG[form]["name"],
                             "A at 2 CP", "B at 3 CP", "no score change", "twelve unchanged poses",
                             "declining Warp Surge once for free", "B declining Binding Shadow once for free",
                             "leaving Death Denied unanswered in B's Command phase"):
                self.assertIn(expected, output)
            for private in (SESSION, FIXTURE.game, "synthetic-", "view-", "private-", ENEMY, CLAWS, HARP):
                self.assertNotIn(private, output)
            self.assertEqual(self.path.read_bytes(), saved)
            for p, path in self.reads[:4]:
                with self.subTest(mode=mode, viewer=p, first=self.after[p][0]["event_cursor"] in path):
                    shared = [p, None]
                    with patch.dict(self.final[p][2], marker=[shared, shared]):
                        page = self.binding_read(p, path)
                        self.assertIs(page["marker"][0], page["marker"][1])
                        page["marker"][0].clear()
                        page["events"][0].clear()
                        self.assertEqual(shared, [p, None])
                        shared.append(True)
                        again = self.binding_read(p, path)
                        self.assertEqual(again["marker"], [shared, shared])
                        self.assertTrue(again["events"][0])
                    self.assertNotIn("marker", self.binding_read(p, path))
        self.post.assert_not_called()

    def test_binding_distinguishes_routes_and_rejects_retention_loss_before_reading_the_board(self):
        self.binding_setup()
        for invalid in ("--verify-shadowlordusebinding", FREE + "warpbinding", "--verify-commanderpallpassbinding"):
            with self.assertRaises(SystemExit):
                probe.run([invalid, str(self.path)])
        self.assertFalse(self.reads)
        for mode in BINDING_CASES:
            args = self.binding(mode)
            for other in (*BINDING_CASES, *WARP_CASES, *NORMAL_CASES):
                if other != mode:
                    with self.subTest(mode=mode, other=other), self.assertRaises(SystemExit):
                        probe.run([other, str(self.path)])
            for p in (A, B):
                delta = self.final[p][2]
                for change in (dict(resync_required=True), dict(has_more=True), dict(revision_retention_limit=100)):
                    self.reads.clear()
                    with patch.dict(delta, change), self.assertRaisesRegex(SystemExit, "unexpected placement history"):
                        probe.run(args)
                    self.assertTrue(all("/events?" in path for _, path in self.reads))
                for kind in ("decision_recorded", "stratagem_used", "command_points_spent", "battle_shock_step_completed"):
                    changed = append_events(p, *deepcopy(self.final[p]), [(kind, {})], 4400)
                    with (patch.dict(self.final, {p: changed}), self.assertRaisesRegex(SystemExit, "unexpected placement")):
                        probe.run(args)
        self.get.side_effect = self.read
        for mode in WARP_CASES:
            with patch.object(probe.main.__globals__["time"], "monotonic", side_effect=AssertionError):
                probe.run(self.warp(mode))
        self.post.assert_not_called()

    def test_binding_requires_bs_exact_free_answer_and_both_ends_of_as_fight_window(self):
        self.binding_setup()
        for mode in BINDING_CASES:
            args = self.binding(mode)
            for p, other in ((A, B), (B, A)):
                events = self.final[p][2]["events"]
                offset = -24 if p == A else -23
                rows = [e["payload"] for e in events[offset:]]
                record, decline, done, resolved, control, end = rows[:6]
                foreign = self.final[other][2]["events"][-22 if p == A else -23]["payload"]
                result = record["result"]
                state = done["fight_phase_state"]
                for obj, key, value in (
                        (record, "extra", {}), (record, "request", rows[-2]), (record, "record_id", ""),
                        (result, "actor_id", A), (result, "payload", {}), (result, "request_id", foreign["request_id"]),
                        (decline, "player_id", A), (decline, "active_player_id", B), (decline, "phase", "command"),
                        (decline, "trigger_kind", "during_phase"), (decline, "battle_round", True),
                        *((decline, key, foreign[key]) for key in ("request_id", "result_id", "timing_window_id")),
                        (done, "phase_body_status", "consolidate_step_completed"), (done, "active_player_id", B),
                        (state, "phase_complete", 1), (state, "attack_sequence", {}), (state, "current_step", "fight"),
                        (state["step_states"][-1], "status", "active"), (resolved, "resolution_order", []),
                        (resolved["timing_window"], "window_id", decline["timing_window_id"]),
                        (control, "battle_round", 1.0), (control, "phase", "command"),
                        (end["timing_window"]["descriptor"], "source_step", "fight"),
                        (events[offset + 1], "event_type", "stratagem_used")):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                        probe.run(args)
                paid = record["request"]["options"][1]
                with (patch.dict(result, selected_option_id=paid["option_id"], payload=paid["payload"]),
                      self.assertRaisesRegex(SystemExit, "wrong Binding Shadow answer")):
                    probe.run(args)
                for i, j in ((offset + 3, -17), (-17, -13), (-14, -11), (-13, -10)):
                    with (self.subTest(mode=mode, p=p, swapped=(i, j)), patch.dict(events[i], payload=rows[j]),
                          patch.dict(events[j], payload=rows[i]), self.assertRaises(SystemExit)):
                        probe.run(args)
        self.post.assert_not_called()

    def test_binding_requires_only_as_private_end_turn_score_and_the_original_model_states(self):
        self.binding_setup()
        for mode in BINDING_CASES:
            args = self.binding(mode)
            events = self.final[A][2]["events"]
            scoring = events[-18]["payload"]
            checkpoint = scoring["checkpoint"]
            for obj, key, value in (
                    (events[-18], "event_type", "timing_window_resolved"), (scoring, "scoring_player_id", B),
                    (scoring, "objective_control_record_id", events[-28]["payload"]["record_ids"][0]),
                    (checkpoint, "checkpoint_hash", "d" * 64), (checkpoint, "checkpoint_id", "other"),
                    (checkpoint, "active_secondary_mission_card_jsons", [])):
                with self.subTest(mode=mode, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                    probe.run(args)
            # A correctly resealed checkpoint still has to agree with the public board.
            models = checkpoint["model_states"]
            for obj, key, value in (
                    (checkpoint, "phase", "command"), (checkpoint, "battle_round", True),
                    (checkpoint, "model_states", models[:-1]), (checkpoint, "attached_unit_formation_jsons", []),
                    (checkpoint, "active_secondary_mission_ids", []), (checkpoint, "shot_unit_instance_ids", [CLAWS]),
                    (models[0], "alive", 1), (models[1], "model_placement_json", models[0]["model_placement_json"]),
                    (models[-1], "wounds_remaining", 2), (models[0], "component_unit_instance_id", HARP)):
                with self.subTest(mode=mode, key=key), patch.dict(obj, {key: value}):
                    hashed = probe.digest({k: v for k, v in checkpoint.items() if k not in ("checkpoint_id", "checkpoint_hash")})
                    with (patch.dict(checkpoint, checkpoint_hash=hashed, checkpoint_id="primary-mission-boundary:" + hashed),
                          self.assertRaises(SystemExit)):
                        probe.run(args)
            with (patch.dict(self.final[B][2]["events"][-17], event_type=events[-18]["event_type"], payload=scoring),
                  self.assertRaisesRegex(SystemExit, "unexpected placement")):
                probe.run(args)
        self.post.assert_not_called()

    def test_binding_checks_both_turn_snapshots_and_command_proximity_before_scoring(self):
        self.binding_setup()
        for mode in BINDING_CASES:
            args = self.binding(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                view = data["projection"]
                step = [e["payload"] for e in delta["events"]]
                first = step[6]
                first_objective = first["primary_objective_turn_start_state"]
                first_source = first_objective["source_objective_control_record"]
                other = self.final[B if p == A else A][2]["events"]
                kind = "objective_marker_phase_start_proximity_snapshot"
                own = (e for e in delta["events"] if e["event_type"] == kind)
                foreign = (e["payload"] for e in other if e["event_type"] == kind)
                for phase in ("Command", "Movement"):
                    event = next(own)
                    with (self.subTest(mode=mode, p=p, phase=phase, origin="other viewer"),
                          patch.dict(event, payload=next(foreign)),
                          self.assertRaisesRegex(SystemExit, f"wrong {phase} control reference")):
                        probe.run(args)
                    with (self.subTest(mode=mode, p=p, phase=phase, origin="wrong active player"),
                          patch.dict(event["payload"], active_player_id=B),
                          self.assertRaisesRegex(SystemExit, f"wrong {phase} proximity snapshot")):
                        probe.run(args)
                with (self.subTest(mode=mode, p=p, origin="other viewer's next turn"),
                      patch.dict(next(e for e in delta["events"] if e["event_type"] == kind),
                                 payload=other[-12]["payload"]),
                      self.assertRaisesRegex(SystemExit, "wrong Command control reference")):
                    probe.run(args)
                # The nested snapshot and record alias can be intact even if the turn has changed.
                with (self.subTest(mode=mode, p=p, opening="event and objective owner"),
                      patch.dict(first, active_player_id=B), patch.dict(first_objective, player_id=B),
                      self.assertRaisesRegex(SystemExit, "wrong A turn-start evidence")):
                    probe.run(args)
                for obj, key, value in (
                        (first, "game_id", "other"), (first, "battle_round", True), (first, "active_player_id", B),
                        (first_objective, "player_id", B), (first_objective, "active_player_id", B),
                        (first_objective, "controlled_objective_ids", ["marker"]),
                        (first_objective, "source_id", "other"), (first_objective, "state_id", "other"),
                        (first_source, "battlefield_id", "other"), (first_source, "timing", "phase_end"),
                        (first_source, "results", [])):
                    section = "event" if obj is first else "objective" if obj is first_objective else "control"
                    with (self.subTest(mode=mode, p=p, opening=section, key=key), patch.dict(obj, {key: value}),
                          self.assertRaisesRegex(SystemExit, "wrong A turn-start evidence")):
                        probe.run(args)
                evidence, transition, start, resolved, snapshot, opening, closed = step[-16:-9]
                objective = evidence["primary_objective_turn_start_state"]
                source = objective["source_objective_control_record"]
                for obj, key, value in (
                        (step[6]["primary_rules_unit_turn_start_snapshot"], "active_player_id", B),
                        (evidence, "active_player_id", A), (objective, "controlled_objective_ids", ["marker"]),
                        (objective, "player_id", A), (source, "timing", "phase_end"), (source, "results", []),
                        (transition, "active_player_id", A), (transition, "completed_phase", "charge"),
                        (start["timing_window"], "active_player_id", A), (resolved["timing_window"], "battle_round", 1.0),
                        (snapshot, "objective_ids_by_unit_instance_id", {ENEMY: ["marker"]}),
                        (snapshot, "removed_model_ids", ["guard-1"]), (snapshot, "snapshot_id", "other"),
                        (snapshot["source_objective_control_record"], "results", []),
                        (opening["timing_window"], "phase", "fight"), (closed, "resolution_order", ["mission_rules"])):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                        probe.run(args)
                snapshots = view["primary_rules_unit_turn_start_snapshots"]
                for i in (0, 1):
                    item = snapshots[i]
                    defender, attached = item["rules_unit_memberships"]
                    guards, leader = attached["component_memberships"]
                    for obj, key, value in (
                            (item, "battle_round", True), (item, "snapshot_id", snapshots[1 - i]["snapshot_id"]),
                            (defender, "rules_unit_instance_id", probe.ATTACHED),
                            (attached, "component_memberships", [guards]),
                            (guards, "evaluated_model_instance_ids", ["guard-1"] * 10),
                            (leader, "unit_instance_id", CLAWS), (leader, "objective_marker_witnesses", [{}])):
                        witness = step[6] if i == 0 else evidence
                        with (self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}),
                              patch.dict(witness, primary_rules_unit_turn_start_snapshot=deepcopy(item))):
                            reseal(meta, data, delta)
                            with self.assertRaisesRegex(SystemExit, "wrong first-round turn memberships"):
                                probe.run(args)
                reseal(meta, data, delta)
        self.post.assert_not_called()

    def test_binding_checks_bs_command_hooks_gains_and_final_ledgers_on_an_intact_board(self):
        self.binding_setup()
        for mode in BINDING_CASES:
            args = self.binding(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                view = data["projection"]
                hooks, effect, boundary, first, second, step, scoring = [e["payload"] for e in delta["events"][-9:-2]]
                for obj, key, value in (
                        (hooks, "provider_dispositions", [{}]), (effect, "effect_pass_index", True),
                        (effect, "provider_registry_fingerprint", "d" * 64), (boundary, "provider_binding_inventory", []),
                        (first, "player_id", B), (first, "applied_amount", True), (second, "requested_amount", 1.0),
                        (second["transaction"], "cap_exempt", 1), (second["transaction"], "source_id", "other"),
                        (step, "command_point_gains", [second, first]), (step, "active_player_id", A),
                        (scoring, "timing", "other"), (scoring, "battle_round", True)):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                        probe.run(args)
                a, b = view["public_command_point_ledgers"]
                models = view["battlefield_view"]["authoritative"]["models_by_id"]
                cards = view["model_display_by_id"]
                for obj, key, value in (
                        (view, "current_battle_phase", "fight"), (view, "active_player_id", A),
                        (a, "command_points", 1), (b, "command_points", 3.0), (a, "transactions", a["transactions"][:-1]),
                        (b["transactions"][-1], "amount", True), (view["public_victory_point_ledgers"][0], "victory_points", 1),
                        (view, "public_stratagem_use_records", [{}]), (cards["leader"], "wounds_remaining", 2),
                        (models["defender"]["pose"]["position"], "x_inches", 41),
                        (models["guard-1"], "unit_instance_id", HARP), (view["battlefield_state"], "removed_model_ids", ["leader"])):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}):
                        reseal(meta, data, delta)
                        with self.assertRaises(SystemExit):
                            probe.run(args)
                reseal(meta, data, delta)
            probe.run(args)
        self.post.assert_not_called()

    def test_binding_requires_the_exact_death_denied_catalog_participant_and_target_in_both_views(self):
        self.binding_setup()
        for mode in BINDING_CASES:
            args = self.binding(mode)
            with (patch.dict(probe.main.__globals__, DEATH_DENIED_DEFINITION_HASH=probe.DEATH_DENIED_DEFINITION_HASH),
                  self.assertRaisesRegex(SystemExit, "wrong Death Denied definition")):
                probe.run(args)
            for p in (A, B):
                meta, data, delta = self.final[p]
                view = data["projection"]
                req = view["pending_decision"]
                payload = req["payload"]
                context = payload["stratagem_context"]
                decline, use = req["options"]
                entry = use["payload"]["catalog_record"]
                target = use["payload"]["target_binding"]
                notice = delta["events"][-1]["payload"]
                previous = delta["events"][-25 if p == A else -24]["payload"]
                for obj, key, value in (
                        (payload, "finite", 1), (payload, "timing_participant_id", previous["timing_participant_id"]),
                        (payload, "timing_participant_id", payload["timing_participant_id"].replace(FIXTURE.game, "other")),
                        (context, "phase", "fight"), (context, "player_id", A), (context, "active_player_id", A),
                        (context, "trigger_kind", "end_phase"), (context, "battle_round", 1.0),
                        (req, "options", [use, decline]), (req, "options", [decline]), (decline, "option_id", "pass"),
                        (use, "label", "BINDING SHADOW"), (use, "option_id", use["option_id"].replace(ENEMY, HARP)),
                        (use["payload"], "effect_selection", {}), (entry, "detachment_id", "other"),
                        (entry, "disabled", 0), (entry["definition"], "command_point_cost", True),
                        (entry["definition"], "source_id", "other"), (target, "target_player_id", A),
                        (target, "target_kind", "enemy_unit"), (target, "target_unit_instance_id", probe.ATTACHED)):
                    with (self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}),
                          patch.dict(use["payload"], context=deepcopy(context)),
                          patch.dict(notice, stratagem_context=deepcopy(context),
                                     timing_participant_id=payload["timing_participant_id"]),
                          patch.dict(delta["events"][-2], payload=deepcopy(probe.reader.decision(req)))):
                        reseal(meta, data, delta)
                        with self.assertRaises(SystemExit):
                            probe.run(args)
                reseal(meta, data, delta)
                for obj, key, value in (
                        (notice, "timing_participant_id", "other"), (notice, "request_id", previous["request_id"]),
                        (notice["stratagem_context"], "timing_window_id", f"view-window-{9999:064x}"),
                        (meta["lifecycle_status"], "actor_id", A), (req, "actor_id", A), (req, "is_parameterized", True),
                        (view, "pending_proposal", {}), (view, "nested_interaction_requests", [{}]),
                        (req["interaction"]["constraints"], "candidate_option_ids", []),
                        (view["battlefield_view"]["interaction"], "selected_or_acting_entity_ids", [ENEMY])):
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}):
                        reseal(meta, data, delta)
                        with self.assertRaises(SystemExit):
                            probe.run(args)
                reseal(meta, data, delta)
        self.post.assert_not_called()

    def test_binding_rejects_aliases_shared_across_turns_viewers_or_pages(self):
        self.binding_setup()

        def aliases(p):
            step = [e["payload"] for e in self.final[p][2]["events"]]
            record = step[-24 if p == A else -23]
            request = step[-2]
            return (record["record_id"], record["result"]["result_id"], step[-20 if p == A else -19]["record_ids"][0],
                    step[-17]["timing_window"]["window_id"],
                    step[-16]["primary_objective_turn_start_state"]["source_objective_control_record"]["record_id"],
                    step[-14]["timing_window"]["window_id"], step[-12]["source_objective_control_record"]["record_id"],
                    step[-11]["timing_window"]["window_id"], request["request_id"],
                    request["payload"]["stratagem_context"]["timing_window_id"],
                    request["options"][1]["payload"]["catalog_record"]["record_id"])

        for mode in BINDING_CASES:
            args = self.binding(mode)
            for p, other in ((A, B), (B, A)):
                events = self.final[p][2]["events"]
                offset = -24 if p == A else -23
                warp = events[offset - 18]["payload"]
                issued = events[offset]["payload"]["request"]
                ids = aliases(p)
                reused = (warp["record_id"], warp["result"]["result_id"], events[offset - 4]["payload"]["record_ids"][0],
                          events[offset - 3]["payload"]["timing_window"]["window_id"], ids[2], ids[3], ids[4], ids[5],
                          issued["request_id"], issued["payload"]["stratagem_context"]["timing_window_id"],
                          issued["options"][1]["payload"]["catalog_record"]["record_id"])
                for old, local, shared in zip(ids, reused, aliases(other), strict=True):
                    for value, reason in ((local, "reused player alias"), (shared, "inconsistent player histories")):
                        changed = json.loads(json.dumps(self.final[p]).replace(old, value))
                        reseal(*changed)
                        with (self.subTest(mode=mode, p=p, reason=reason), patch.dict(self.final, {p: changed}),
                              self.assertRaisesRegex(SystemExit, reason)):
                            probe.run(args)
        self.post.assert_not_called()

    def death(self, mode):
        self.final = {p: death_frame(p, self.after[p], *DEATH_CASES[mode]) for p in (A, B)}
        self.split = {p: warp_frame(p, self.after[p], *DEATH_CASES[mode])[0] for p in (A, B)}
        return [mode, str(self.path)]

    def test_death_reads_both_histories_and_stops_before_b_selects_belakor(self):
        self.binding_setup()
        saved = self.path.read_bytes()
        for mode, (commander, form) in DEATH_CASES.items():
            args = self.death(mode)
            self.assertEqual([len(self.final[p][2]["events"]) for p in (A, B)], [151, 149])
            self.reads.clear()
            start = self.output.tell()
            probe.run(args)
            base = f"/sessions/{SESSION}"
            self.assertEqual(self.reads, [
                (p, base + f"/events?cursor={check[p]['event_cursor']}&limit=500")
                for check in ({p: self.after[p][0] for p in (A, B)}, self.split) for p in (A, B)] +
                [(p, base + end) for p in (A, B) for end in ("", "/projection")])
            output = self.output.getvalue()[start:]
            for expected in ("Strategic Commander first" if commander else "Shadow Form first", CATALOG[form]["name"],
                             "A at 2 CP", "B at 3 CP", "no score change", "twelve unchanged poses",
                             "declining Warp Surge once for free", "B declining Binding Shadow once for free",
                             "declining Death Denied three times for free", "B's Be'lakor Movement choice unanswered"):
                self.assertIn(expected, output)
            for private in (SESSION, FIXTURE.game, "synthetic-", "view-", "private-", ENEMY, CLAWS, HARP):
                self.assertNotIn(private, output)
            self.assertEqual(self.path.read_bytes(), saved)
        self.post.assert_not_called()

    def test_death_rejects_other_routes_lost_events_and_continuations(self):
        self.binding_setup()
        for invalid in (PAID + "death", FREE + "bindingdeath", "--verify-commanderpallpassdeath"):
            with self.assertRaises(SystemExit):
                probe.run([invalid, str(self.path)])
        self.assertFalse(self.reads)
        for mode in DEATH_CASES:
            args = self.death(mode)
            for other in (*DEATH_CASES, *BINDING_CASES):
                if other != mode:
                    with self.subTest(mode=mode, other=other), self.assertRaises(SystemExit):
                        probe.run([other, str(self.path)])
            for p in (A, B):
                delta = self.final[p][2]
                for change in (dict(resync_required=True), dict(revision_retention_limit=100),
                               dict(events=delta["events"][:-18] + delta["events"][-11:])):
                    self.reads.clear()
                    with patch.dict(delta, change), self.assertRaisesRegex(SystemExit, "unexpected placement history"):
                        probe.run(args)
                    self.assertTrue(all("/events?" in path for _, path in self.reads))
                for kind in ("decision_recorded", "stratagem_used", "command_points_spent", "movement_unit_selected"):
                    changed = append_events(p, *deepcopy(self.final[p]), [(kind, {})], 5100)
                    with (patch.dict(self.final, {p: changed}), self.assertRaisesRegex(SystemExit, "unexpected placement")):
                        probe.run(args)
        self.post.assert_not_called()

    def death_mutations(self, args, p, mutations):
        for obj, key, value in mutations:
            with self.subTest(mode=args[0], player=p, field=key), patch.dict(obj, {key: value}):
                reseal(*self.final[p])
                with self.assertRaises(SystemExit):
                    probe.run(args)
        reseal(*self.final[p])

    def test_death_requires_each_issued_free_decline_and_its_effect(self):
        self.binding_setup()
        for mode in DEATH_CASES:
            args = self.death(mode)
            for p in (A, B):
                tail = [e["payload"] for e in self.final[p][2]["events"][-21:]]
                for index in (0, 3, 10):
                    record, decline = tail[index:index + 2]
                    result, request = record["result"], record["request"]
                    paid = request["options"][1]
                    with self.subTest(answer=index):
                        self.death_mutations(args, p, (
                            (record, "request", tail[3 if index == 0 else 0]["request"]),
                            (record, "extra", {}), (result, "actor_id", A),
                            (result, "request_id", tail[-1]["request_id"]),
                            (record, "result", dict(result, selected_option_id=paid["option_id"], payload=paid["payload"])),
                            (result, "payload", dict(submission_kind="decline_stratagem_window", command_point_cost=1)),
                            (decline, "player_id", A), (decline, "active_player_id", A),
                            (decline, "trigger_kind", "end_phase"), (decline, "phase", "fight"),
                            (decline, "result_id", f"view-result-{9998:064x}"),
                            (decline, "timing_window_id", f"view-window-{9998:064x}")))
        self.post.assert_not_called()

    def test_death_requires_only_the_first_participant_and_one_unchanged_catalog(self):
        self.binding_setup()
        for mode in DEATH_CASES:
            args = self.death(mode)
            for p in (A, B):
                tail = [e["payload"] for e in self.final[p][2]["events"][-21:]]
                first = tail[0]["request"]["payload"]
                for index in (2, 9):
                    request = tail[index]
                    payload = request["payload"]
                    option = request["options"][1]
                    paid = option["payload"]
                    entry = paid["catalog_record"]
                    for obj, key, value in (
                            (request, "actor_id", A), (payload, "finite", 1),
                            (payload, "timing_participant_id", first["timing_participant_id"]),
                            (payload, "timing_participant_id", None), (option, "label", "BINDING SHADOW"),
                            (paid["context"], "timing_window_id", first["stratagem_context"]["timing_window_id"]),
                            (paid["target_binding"], "target_unit_instance_id", probe.ATTACHED),
                            (entry, "record_id", f"view-record-{9999:064x}"), (entry, "disabled", True),
                            (entry["definition"], "command_point_cost", 0)):
                        # Mutate the matching record as well so equality with the issued request is insufficient.
                        with (self.subTest(mode=mode, p=p, offer=index, key=key), patch.dict(obj, {key: value}),
                              patch.dict(tail[index + 1], request=deepcopy(request)),
                              self.assertRaisesRegex(SystemExit, "wrong renewed Death Denied offer")):
                            probe.run(args)
        self.post.assert_not_called()

    def test_death_checks_intact_belakor_and_no_battle_shock_test_between_offers(self):
        self.binding_setup()
        for mode in DEATH_CASES:
            args = self.death(mode)
            for p in (A, B):
                snapshot, done = [e["payload"] for e in self.final[p][2]["events"][-16:-14]]
                unit, = snapshot["battle_shock_candidate_inventory"]
                strength = unit["below_half_strength_context"]
                self.death_mutations(args, p, (
                    (snapshot, "active_player_id", A), (snapshot, "battle_shock_phase_start_unit_ids", [ENEMY]),
                    (snapshot, "battle_shock_candidate_inventory", []), (unit, "component_unit_instance_ids", [HARP]),
                    (unit, "forced_test_applications", [{}]), (unit, "is_battle_shocked", True),
                    (strength, "current_model_count", True), (strength, "single_model_wounds_remaining", 19),
                    (strength, "is_below_half_strength", True), (done, "battle_shock_results", [{}]),
                    (done, "completed_battle_shock_test_request_ids", ["other"]), (done, "battle_shock_test_count", 0.0)))
        self.post.assert_not_called()

    def test_death_checks_command_abilities_boundary_and_movement_entry_in_order(self):
        self.binding_setup()
        for mode in DEATH_CASES:
            args = self.death(mode)
            for p in (A, B):
                tail = [e["payload"] for e in self.final[p][2]["events"][-21:]]
                control, transition, snapshot, entry = tail[12], tail[15], tail[18], tail[19]
                source = snapshot["source_objective_control_record"]
                self.death_mutations(args, p, (
                    (tail[7]["timing_window"]["descriptor"], "source_step", "command"),
                    (tail[8]["timing_window"], "window_id", f"view-window-{9999:064x}"),
                    (control, "record_ids", [source["record_id"]]), (control, "phase", "movement"),
                    (tail[13], "resolution_order", []), (tail[14]["timing_window"], "active_player_id", A),
                    (transition, "completed_phase", "fight"), (transition, "phase_body_status", "movement_phase_complete"),
                    (tail[16]["timing_window"]["descriptor"], "trigger_kind", "during_phase"),
                    (tail[17]["timing_window"], "phase", "command"), (source, "results", []),
                    (snapshot, "removed_model_ids", ["defender"]), (snapshot, "objective_ids_by_unit_instance_id", {ENEMY: []}),
                    (entry, "battle_round", 1.0), (entry, "active_player_id", A)))
        self.post.assert_not_called()

    def test_death_requires_bs_only_movement_option_in_the_event_and_projection(self):
        self.binding_setup()
        for mode in DEATH_CASES:
            args = self.death(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                view = data["projection"]
                request = view["pending_decision"]
                option, = request["options"]
                unit = option["payload"]
                for obj, key, value in (
                        (request["payload"], "source_rule_id", "other"), (request["payload"], "active_player_id", A),
                        (request, "options", [option, option]), (option, "option_id", probe.ATTACHED),
                        (option, "label", "other"), (unit, "unit_location", "strategic_reserves"),
                        (unit, "model_instance_ids", ["leader"]), (unit, "component_unit_instance_ids", [CLAWS])):
                    with (self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}),
                          patch.dict(delta["events"][-1], payload=deepcopy(probe.reader.decision(request)))):
                        reseal(meta, data, delta)
                        with self.assertRaisesRegex(SystemExit, "wrong Be'lakor Movement request"):
                            probe.run(args)
                ui = request["interaction"]
                field = view["battlefield_view"]["interaction"]
                self.death_mutations(args, p, (
                    (request, "actor_id", A), (request, "is_parameterized", True),
                    (meta["lifecycle_status"], "actor_id", A), (request, "options", []),
                    (view, "pending_proposal", {}), (view, "nested_interaction_requests", [{}]),
                    (ui["constraints"], "candidate_option_ids", [probe.ATTACHED]),
                    (ui["constraints"], "entity_kinds", ["model"]), (ui["constraints"], "minimum_selections", 1.0),
                    (field, "selected_or_acting_entity_ids", [ENEMY]), (field, "legal_candidate_refs", []),
                    (field, "path_overlays", [{}])))
        self.post.assert_not_called()

    def test_death_requires_no_spend_or_board_change_in_both_views(self):
        self.binding_setup()
        for mode in DEATH_CASES:
            args = self.death(mode)
            for p in (A, B):
                view = self.final[p][1]["projection"]
                a, b = view["public_command_point_ledgers"]
                models = view["battlefield_view"]["authoritative"]["models_by_id"]
                cards = view["model_display_by_id"]
                self.death_mutations(args, p, (
                    (a, "command_points", 1), (b, "command_points", 2), (b, "transactions", b["transactions"][:-1]),
                    (view, "public_stratagem_use_records", [{}]), (view["public_victory_point_ledgers"][1], "victory_points", 1),
                    (models["defender"]["pose"], "facing_degrees", 30), (models["guard-0"], "state", "removed"),
                    (cards["leader"], "wounds_remaining", 2), (cards["defender"], "wounds_remaining", 19),
                    (view, "current_battle_phase", "command"), (view, "active_player_id", A)))
        self.post.assert_not_called()

    def test_death_rejects_aliases_shared_across_offers_or_player_histories(self):
        self.binding_setup()

        def aliases(p, index):
            tail = self.final[p][2]["events"][-21:]
            record = tail[index]["payload"]
            request = record["request"]
            return (record["record_id"], record["result"]["result_id"], request["request_id"],
                    request["payload"]["stratagem_context"]["timing_window_id"])

        for mode in DEATH_CASES:
            self.death(mode)
            for p, other in ((A, B), (B, A)):
                for index in (3, 10):
                    for old, local, shared in zip(aliases(p, index), aliases(p, 0), aliases(other, index), strict=True):
                        for value, reason in ((local, "reused player alias"), (shared, "inconsistent player histories")):
                            changed = json.loads(json.dumps(self.final[p]).replace(old, value))
                            reseal(*changed)
                            with (self.subTest(mode=mode, p=p, index=index, reason=reason),
                                  patch.dict(self.final, {p: changed}), self.assertRaisesRegex(SystemExit, reason)):
                                probe.run([mode, str(self.path)])
        self.post.assert_not_called()

    def defender_unit(self, mode):
        self.final = {p: defender_unit_frame(p, self.after[p], *DEFENDER_CASES[mode]) for p in (A, B)}
        self.split = {p: warp_frame(p, self.after[p], *DEFENDER_CASES[mode])[0] for p in (A, B)}
        return [mode, str(self.path)]

    def test_defender_unit_reads_both_histories_and_leaves_five_actions_unanswered(self):
        self.binding_setup()
        saved = self.path.read_bytes()
        for mode, (commander, form) in DEFENDER_CASES.items():
            args = self.defender_unit(mode)
            self.assertEqual([len(self.final[p][2]["events"]) for p in (A, B)], [154, 152])
            self.reads.clear()
            start = self.output.tell()
            probe.run(args)
            base = f"/sessions/{SESSION}"
            self.assertEqual(self.reads, [
                (p, base + f"/events?cursor={check[p]['event_cursor']}&limit=500")
                for check in ({p: self.after[p][0] for p in (A, B)}, self.split) for p in (A, B)] +
                [(p, base + end) for p in (A, B) for end in ("", "/projection")])
            output = self.output.getvalue()[start:]
            for expected in ("Strategic Commander first" if commander else "Shadow Form first", CATALOG[form]["name"],
                             "A at 2 CP", "B at 3 CP", "no score change", "twelve unchanged poses",
                             "declining Death Denied three times for free", "selecting Be'lakor once",
                             "leaving all five Movement actions unanswered"):
                self.assertIn(expected, output)
            for private in (SESSION, FIXTURE.game, "synthetic-", "view-", "private-", ENEMY, CLAWS, HARP):
                self.assertNotIn(private, output)
            self.assertEqual(self.path.read_bytes(), saved)
        self.post.assert_not_called()

    def test_defender_unit_rejects_other_routes_repeated_selections_and_later_actions(self):
        self.binding_setup()
        for invalid in (PAID + "defenderunit", FREE + "defenderunit", "--verify-commanderpalldefenderunit"):
            with self.assertRaises(SystemExit):
                probe.run([invalid, str(self.path)])
        self.assertFalse(self.reads)
        for mode in DEFENDER_CASES:
            args = self.defender_unit(mode)
            for other in (*DEFENDER_CASES, *DEATH_CASES, *UNIT_CASES):
                if other != mode:
                    with self.subTest(mode=mode, other=other), self.assertRaises(SystemExit):
                        probe.run([other, str(self.path)])
            for p in (A, B):
                events = self.final[p][2]["events"]
                with patch.dict(events[-2], event_type="decision_recorded"), self.assertRaisesRegex(SystemExit, "history"):
                    probe.run(args)
                for kind in ("decision_recorded", "movement_unit_selected", "movement_activation_completed"):
                    changed = append_events(p, *deepcopy(self.final[p]), [(kind, {})], 5600)
                    with patch.dict(self.final, {p: changed}), self.assertRaisesRegex(SystemExit, "unexpected placement"):
                        probe.run(args)
        self.post.assert_not_called()

    def test_defender_unit_requires_the_issued_selection_and_linked_effect_in_each_history(self):
        self.binding_setup()
        for mode in DEFENDER_CASES:
            args = self.defender_unit(mode)
            for p in (A, B):
                issued, record, selected, action = [e["payload"] for e in self.final[p][2]["events"][-4:]]
                result = record["result"]
                self.death_mutations(args, p, (
                    (issued["options"][0]["payload"], "model_instance_ids", ["leader"]),
                    (record, "extra", {}), (record["request"], "actor_id", A), (result, "actor_id", A),
                    (result, "selected_option_id", probe.ATTACHED), (result, "request_id", action["request_id"]),
                    (result["payload"], "component_unit_instance_ids", [HARP]), (result["payload"], "unit_location", "reserve"),
                    (selected, "request_id", action["request_id"]), (selected, "result_id", f"view-result-{9999:064x}"),
                    (selected, "unit_instance_id", probe.ATTACHED), (selected, "active_player_id", A),
                    (selected, "phase_body_status", "activation_complete"), (selected, "unit_location", "reserve"),
                    (selected, "source_rule_id", "foreign"), (selected, "battle_round", True)))
        self.post.assert_not_called()

    def test_defender_unit_rejects_consistent_changes_to_the_five_issued_actions(self):
        self.binding_setup()
        for mode in DEFENDER_CASES:
            args = self.defender_unit(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                pending = data["projection"]["pending_decision"]
                issued = delta["events"][-1]["payload"]
                options = issued["options"]
                limits = pending["interaction"]["constraints"]
                # Change the event and the matching projection together, including the candidate IDs.
                changes = [
                    (issued, "options", options[::2]), (issued, "options", options[::-1]),
                    (issued, "options", options[:2] + options[3:]), (issued, "options", options + [options[-1]]),
                    (issued["payload"], "unit_instance_id", probe.ATTACHED), (issued["payload"], "phase", "command"),
                    (issued["payload"], "active_player_id", A), (issued["payload"], "source_rule_id", "foreign"),
                    (options[1], "label", "Advance"), (options[3], "option_id", "normal_move"),
                    (options[0]["payload"], "movement_mode", "normal"), (options[2]["payload"], "movement_mode", "normal_move"),
                    (options[1]["payload"], "movement_phase_action", "advance:fly_take_to_skies"),
                    (options[3]["payload"], "movement_phase_action", "advance"),
                    (options[1]["payload"], "movement_mode", "advance"), (options[3]["payload"], "movement_mode", "normal"),
                    (options[4]["payload"], "witness", {}), (options[4]["payload"], "movement_inches", False),
                    (options[4]["payload"], "model_movements", [{}])]
                changes.extend((option["payload"], "unit_instance_id", HARP) for option in options)
                for obj, key, value in changes:
                    with self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}), patch.dict(pending, issued):
                        ids = [o["option_id"] for o in issued["options"]]
                        with patch.dict(limits, candidate_option_ids=ids):
                            reseal(meta, data, delta)
                            with self.assertRaisesRegex(SystemExit, "wrong Be'lakor Movement action"):
                                probe.run(args)
                reseal(meta, data, delta)
        self.post.assert_not_called()

    def test_defender_unit_checks_the_unanswered_interaction_and_unchanged_battlefield(self):
        self.binding_setup()
        for mode in DEFENDER_CASES:
            args = self.defender_unit(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                view = data["projection"]
                decision = view["pending_decision"]
                ui = decision["interaction"]
                board = view["battlefield_view"]["interaction"]
                model = view["battlefield_view"]["authoritative"]["models_by_id"]["defender"]
                self.death_mutations(args, p, (
                    (meta["lifecycle_status"], "actor_id", A), (decision, "actor_id", A),
                    (decision, "is_parameterized", True), (decision, "options", decision["options"][:-1]),
                    (view, "pending_proposal", {}), (ui, "selected_entity_ids", [probe.ATTACHED]),
                    (ui, "interaction_kind", "entity_selection"), (ui, "required_inputs", ["selected_entities"]),
                    (ui["constraints"], "candidate_option_ids", ["remain_stationary"]),
                    (ui["constraints"], "maximum_selections", 2), (ui["submission_variants"][0], "display_label", "Move"),
                    (board, "selected_or_acting_entity_ids", []), (board, "legal_candidate_refs", [{}]),
                    (board, "measurement_overlays", [{}]), (board, "path_overlays", [{}]),
                    (board, "request_id", delta["events"][-4]["payload"]["request_id"]),
                    (view, "current_battle_phase", "command"), (view, "public_stratagem_use_records", [{}]),
                    (model["pose"], "facing_degrees", 45), (view["model_display_by_id"]["defender"], "wounds_remaining", 19),
                    (view["public_victory_point_ledgers"][1], "victory_points", 1)))
        self.post.assert_not_called()

    def test_defender_unit_rejects_reused_record_result_and_request_aliases(self):
        self.binding_setup()
        for mode in DEFENDER_CASES:
            args = self.defender_unit(mode)
            for p, other in ((A, B), (B, A)):
                current = self.final[p][2]["events"]
                peer = self.final[other][2]["events"]
                prior = next(e["payload"] for e in current if e["event_type"] == "decision_recorded"
                             and e["payload"]["request"]["decision_type"] == "select_movement_unit")
                record, shared = current[-3]["payload"], peer[-3]["payload"]
                for old, local, foreign in (
                    (record["record_id"], prior["record_id"], shared["record_id"]),
                    (record["result"]["result_id"], prior["result"]["result_id"], shared["result"]["result_id"]),
                    (current[-1]["payload"]["request_id"], prior["request"]["request_id"], peer[-1]["payload"]["request_id"])):
                    for value, reason in ((local, "reused player alias"), (foreign, "inconsistent player histories")):
                        changed = json.loads(json.dumps(self.final[p]).replace(old, value))
                        reseal(*changed)
                        with (self.subTest(mode=mode, p=p, reason=reason), patch.dict(self.final, {p: changed}),
                              self.assertRaisesRegex(SystemExit, reason)):
                            probe.run(args)
        self.post.assert_not_called()

    def defender_hold(self, mode):
        route = DEFENDER_HOLD_CASES[mode]
        self.final = {p: append_hold(p, *defender_unit_frame(p, self.after[p], *route),
                                     owner=B, ref=5300 if p == A else 5600) for p in (A, B)}
        self.split = {p: warp_frame(p, self.after[p], *route)[0] for p in (A, B)}
        return [mode, str(self.path)]

    def test_defender_hold_reads_both_histories_and_stops_at_a_overwatch(self):
        self.binding_setup()
        saved = self.path.read_bytes()
        for mode, (commander, form) in DEFENDER_HOLD_CASES.items():
            args = self.defender_hold(mode)
            self.assertEqual([len(self.final[p][2]["events"]) for p in (A, B)], [161, 159])
            self.reads.clear()
            start = self.output.tell()
            probe.run(args)
            base = f"/sessions/{SESSION}"
            self.assertEqual(self.reads, [
                (p, base + f"/events?cursor={check[p]['event_cursor']}&limit=500")
                for check in ({p: self.after[p][0] for p in (A, B)}, self.split) for p in (A, B)] +
                [(p, base + end) for p in (A, B) for end in ("", "/projection")])
            output = self.output.getvalue()[start:]
            for expected in ("Strategic Commander first" if commander else "Shadow Form first", CATALOG[form]["name"],
                             "A at 2 CP", "B at 3 CP", "no score change", "twelve unchanged poses",
                             "B declining Fire Overwatch once for free", "declining Death Denied three times for free",
                             "selecting Be'lakor once, choosing Remain Stationary once "
                             "and leaving A's Fire Overwatch unanswered"):
                self.assertIn(expected, output)
            for private in (SESSION, FIXTURE.game, "synthetic-", "view-", "private-", ENEMY, CLAWS, HARP):
                self.assertNotIn(private, output)
            self.assertEqual(self.path.read_bytes(), saved)
        self.post.assert_not_called()

    def test_defender_hold_rejects_another_route_missing_events_and_any_answer(self):
        self.binding_setup()
        for invalid in (PAID + "defenderhold", FREE + "defenderhold", "--verify-commanderpalldefenderhold"):
            with self.assertRaises(SystemExit):
                probe.run([invalid, str(self.path)])
        self.assertFalse(self.reads)
        for mode in DEFENDER_HOLD_CASES:
            args = self.defender_hold(mode)
            for other in (*DEFENDER_HOLD_CASES, *DEFENDER_CASES, *HOLD_CASES):
                if other != mode:
                    with self.subTest(mode=mode, other=other), self.assertRaises(SystemExit):
                        probe.run([other, str(self.path)])
            for p in (A, B):
                delta = self.final[p][2]
                events = delta["events"]
                with patch.dict(delta, events=events[:-7] + events[-6:]), self.assertRaisesRegex(SystemExit, "history"):
                    probe.run(args)
                with (patch.dict(events[-6], event_type="movement_unit_selected"),
                      self.assertRaisesRegex(SystemExit, "history")):
                    probe.run(args)
                for kind in ("decision_recorded", "movement_activation_completed", "stratagem_window_declined"):
                    changed = append_events(p, *deepcopy(self.final[p]), [(kind, {})], 6100)
                    with patch.dict(self.final, {p: changed}), self.assertRaisesRegex(SystemExit, "history"):
                        probe.run(args)
        self.post.assert_not_called()

    def test_defender_hold_requires_the_issued_stationary_answer_and_both_completion_events(self):
        self.binding_setup()
        for mode in DEFENDER_HOLD_CASES:
            args = self.defender_hold(mode)
            for p in (A, B):
                events = self.final[p][2]["events"]
                issued, record, activation, completed, control, end, opened, request = [e["payload"] for e in events[-8:]]
                result = record["result"]
                self.death_mutations(args, p, (
                    (events[-9]["payload"], "unit_instance_id", probe.ATTACHED),
                    (record, "extra", {}), (record["request"], "actor_id", A), (result, "actor_id", A),
                    (result, "request_id", request["request_id"]), (result, "selected_option_id", "advance"),
                    (result, "decision_type", "select_movement_unit"),
                    (result["payload"], "unit_instance_id", probe.ATTACHED),
                    (result["payload"], "model_movements", [{}]), (result["payload"], "witness", {}),
                    (activation, "active_player_id", A), (activation, "unit_instance_id", probe.ATTACHED),
                    (activation, "request_id", request["request_id"]), (activation, "result_id", f"view-result-{9999:064x}"),
                    (activation, "phase_body_status", "unit_selected"), (activation, "movement_inches", 0.0),
                    (activation, "movement_phase_action", "normal_move"), (activation, "model_movements", [{}]),
                    (completed, "active_player_id", A), (completed, "unarrived_reserve_count", 1),
                    (completed, "step", "reinforcements"), (control, "battle_round", True), (control, "phase", "command"),
                    (end["timing_window"], "active_player_id", A), (opened, "parent_phase", "shooting"),
                    (opened, "request_id", issued["request_id"]), (opened["reaction_window"], "eligible_player_ids", [B])))
                # Even matching copies of a modified stationary action are invalid.
                for key, value in (("movement_inches", False), ("witness", {}), ("model_movements", [{}]),
                                   ("movement_phase_action", "normal_move"), ("unit_instance_id", probe.ATTACHED)):
                    with (patch.dict(issued["options"][-1]["payload"], {key: value}),
                          patch.dict(record, request=deepcopy(issued)),
                          patch.dict(result["payload"], {key: value}), patch.dict(activation, {key: value}),
                          self.assertRaisesRegex(SystemExit, "wrong Be'lakor Movement action")):
                        probe.run(args)
        self.post.assert_not_called()

    def test_defender_hold_rejects_substituted_overwatch_even_when_every_copy_matches(self):
        self.binding_setup()
        for mode in DEFENDER_HOLD_CASES:
            args = self.defender_hold(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                view = data["projection"]
                payload = view["pending_decision"]["payload"]
                proposal = view["pending_proposal"]
                context = proposal["context"]
                definition = proposal["catalog_record"]["definition"]
                for obj, key, value in (
                        (proposal, "actor_id", B), (proposal, "target_binding", {}), (proposal, "effect_selection", {}),
                        (context, "player_id", B), (context, "active_player_id", A), (context, "battle_round", 2),
                        (context, "timing_window_id", delta["events"][-3]["payload"]["timing_window"]["window_id"]),
                        (definition, "stratagem_id", "other"), (definition, "command_point_cost", 0)):
                    with (self.subTest(mode=mode, player=p, field=key), patch.dict(obj, {key: value}),
                          patch.dict(payload, proposal_request=deepcopy(proposal)),
                          patch.dict(payload["handler_payload"], proposal_request=deepcopy(proposal)),
                          patch.dict(delta["events"][-1]["payload"], payload=deepcopy(payload))):
                        reseal(meta, data, delta)
                        with self.assertRaisesRegex(SystemExit, "Fire Overwatch offer"):
                            probe.run(args)
                reseal(meta, data, delta)
        self.post.assert_not_called()

    def test_defender_hold_requires_a_parameterized_offer_on_the_intact_board(self):
        self.binding_setup()
        for mode in DEFENDER_HOLD_CASES:
            args = self.defender_hold(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                view = data["projection"]
                pending = view["pending_decision"]
                ui = pending["interaction"]
                board = view["battlefield_view"]["interaction"]
                models = view["battlefield_view"]["authoritative"]["models_by_id"]
                self.death_mutations(args, p, (
                    (meta["lifecycle_status"], "actor_id", B), (pending, "actor_id", B),
                    (pending, "is_parameterized", False), (pending, "options", []), (view, "pending_proposal", None),
                    (ui, "submission_kind", "finite"), (ui, "selected_entity_ids", [ENEMY]),
                    (ui["constraints"], "candidate_option_ids", ["remain_stationary"]),
                    (board, "request_id", delta["events"][-8]["payload"]["request_id"]),
                    (board, "selected_or_acting_entity_ids", [ENEMY]), (board, "legal_candidate_refs", []),
                    (view, "active_player_id", A), (view, "current_battle_phase", "shooting"),
                    (view, "public_stratagem_use_records", [{}]), (models["defender"]["pose"], "facing_degrees", 30),
                    (models["guard-0"], "state", "removed"),
                    (view["model_display_by_id"]["defender"], "wounds_remaining", 19),
                    (view["public_command_point_ledgers"][0], "command_points", 1),
                    (view["public_command_point_ledgers"][1], "command_points", 2),
                    (view["public_victory_point_ledgers"][0], "victory_points", 1)))
        self.post.assert_not_called()

    def test_defender_hold_requires_one_overwatch_catalog_record_per_viewer_across_turns(self):
        self.binding_setup()
        for mode in DEFENDER_HOLD_CASES:
            args = self.defender_hold(mode)
            for p, other in ((A, B), (B, A)):
                meta, data, delta = self.final[p]
                view = data["projection"]
                payload = view["pending_decision"]["payload"]
                proposal = view["pending_proposal"]
                local = proposal["catalog_record"]["record_id"]
                foreign = self.final[other][1]["projection"]["pending_proposal"]["catalog_record"]["record_id"]
                offers = [e["payload"] for e in delta["events"] if e["event_type"] == "decision_requested"
                          and e["payload"]["decision_type"] == "submit_stratagem_target_proposal"]
                self.assertEqual([o["payload"]["proposal_request"]["catalog_record"]["record_id"] for o in offers],
                                 [local, local])
                self.assertNotEqual(local, foreign)
                # Change the second window only, including every copy of its proposal.
                for replacement in (f"view-record-{9999:064x}", foreign, delta["events"][-7]["payload"]["record_id"]):
                    with (patch.dict(proposal["catalog_record"], record_id=replacement),
                          patch.dict(payload, proposal_request=deepcopy(proposal)),
                          patch.dict(payload["handler_payload"], proposal_request=deepcopy(proposal)),
                          patch.dict(offers[-1], payload=deepcopy(payload))):
                        reseal(meta, data, delta)
                        with self.assertRaisesRegex(SystemExit, "Fire Overwatch catalog"):
                            probe.run(args)
                reseal(meta, data, delta)
                # Changing both windows together still cannot borrow another viewer's
                # catalog alias or reuse the alias of an unrelated decision record.
                for replacement, reason in ((foreign, "inconsistent player histories"),
                                            (delta["events"][-7]["payload"]["record_id"], "reused player alias")):
                    changed = json.loads(json.dumps(self.final[p]).replace(local, replacement))
                    reseal(*changed)
                    with patch.dict(self.final, {p: changed}), self.assertRaisesRegex(SystemExit, reason):
                        probe.run(args)
        self.post.assert_not_called()

    def test_defender_hold_requires_the_control_record_seen_at_movement_start(self):
        self.binding_setup()
        for mode in DEFENDER_HOLD_CASES:
            args = self.defender_hold(mode)
            for p, other in ((A, B), (B, A)):
                events = self.final[p][2]["events"]
                boundary = events[-4]["payload"]
                earlier = next(e["payload"] for e in reversed(events[:-7])
                               if e["event_type"] == "end_boundary_objective_control_determined")
                peer = self.final[other][2]["events"][-4]["payload"]
                for changed in (["view-record-" + "f" * 64], earlier["record_ids"], peer["record_ids"]):
                    with (self.subTest(mode=mode, viewer=p, record=changed), patch.dict(boundary, record_ids=changed),
                          self.assertRaisesRegex(SystemExit, "wrong Movement control reference")):
                        probe.run(args)
        self.post.assert_not_called()

    def test_defender_hold_rejects_aliases_reused_from_a_hold_or_the_other_history(self):
        self.binding_setup()
        for mode in DEFENDER_HOLD_CASES:
            args = self.defender_hold(mode)
            for p, other in ((A, B), (B, A)):
                def aliases(events):
                    record, _, _, control, end, _, offer = [e["payload"] for e in events]
                    return (record["record_id"], record["result"]["result_id"], control["record_ids"][0],
                            end["timing_window"]["window_id"], offer["request_id"],
                            offer["payload"]["reaction_window"]["timing_window"]["window_id"])

                events = self.final[p][2]["events"]
                first = next(i for i, e in enumerate(events) if e["event_type"] == "movement_activation_completed")
                prior = aliases(events[first - 1:first + 6])
                peer = aliases(self.final[other][2]["events"][-7:])
                for old, local, foreign in zip(aliases(events[-7:]), prior, peer, strict=True):
                    for value, reason in ((local, "reused player alias"), (foreign, "inconsistent player histories")):
                        changed = json.loads(json.dumps(self.final[p]).replace(old, value))
                        reseal(*changed)
                        with (self.subTest(mode=mode, p=p, reason=reason), patch.dict(self.final, {p: changed}),
                              self.assertRaisesRegex(SystemExit, reason)):
                            probe.run(args)
        self.post.assert_not_called()

    def defender_decline(self, mode):
        self.defender_hold(mode.removesuffix("decline") + "hold")
        self.final = {p: append_decline(p, *self.final[p], owner=B, ref=6300 if p == A else 6600) for p in (A, B)}
        return [mode, str(self.path)]

    def test_defender_decline_checks_both_histories_and_stops_at_b_shooting(self):
        self.binding_setup()
        saved = self.path.read_bytes()
        for mode, (commander, form) in DEFENDER_DECLINE_CASES.items():
            args = self.defender_decline(mode)
            self.assertEqual([len(self.final[p][2]["events"]) for p in (A, B)], [171, 169])
            self.reads.clear()
            start = self.output.tell()
            probe.run(args)
            base = f"/sessions/{SESSION}"
            self.assertEqual(self.reads, [
                (p, base + f"/events?cursor={check[p]['event_cursor']}&limit=500")
                for check in ({p: self.after[p][0] for p in (A, B)}, self.split) for p in (A, B)] +
                [(p, base + end) for p in (A, B) for end in ("", "/projection")])
            output = self.output.getvalue()[start:]
            for expected in ("Strategic Commander first" if commander else "Shadow Form first", CATALOG[form]["name"],
                             "A at 2 CP", "B at 3 CP", "no score change", "twelve unchanged poses",
                             "B declining Fire Overwatch once for free", "declining Draught of Terror for free",
                             "selecting Be'lakor once, choosing Remain Stationary once",
                             "A declining Fire Overwatch once for free",
                             "leaving B's choice of Be'lakor or Complete Shooting Phase unanswered"):
                self.assertIn(expected, output)
            for private in (SESSION, FIXTURE.game, "synthetic-", "view-", "private-", ENEMY, CLAWS, HARP):
                self.assertNotIn(private, output)
            self.assertEqual(self.path.read_bytes(), saved)
        self.post.assert_not_called()

    def test_defender_decline_rejects_other_routes_incomplete_history_and_follow_on(self):
        self.binding_setup()
        for invalid in (PAID + "defenderdecline", FREE + "defenderdecline", "--verify-commanderpalldefenderdecline",
                        "--verify-shadowwreatheddefenderdecline"):
            with self.assertRaises(SystemExit):
                probe.run([invalid, str(self.path)])
        self.assertFalse(self.reads)
        for mode in DEFENDER_DECLINE_CASES:
            args = self.defender_decline(mode)
            for other in (*DEFENDER_DECLINE_CASES, *DEFENDER_HOLD_CASES, *SHOOTER_CASES, *DECLINE_CASES):
                if other != mode:
                    with self.subTest(mode=mode, other=other), self.assertRaises(SystemExit):
                        probe.run([other, str(self.path)])
            for p in (A, B):
                delta = self.final[p][2]
                events = delta["events"]
                for index in range(-10, 0):
                    with (self.subTest(mode=mode, p=p, index=index), patch.dict(events[index], event_type="unexpected"),
                          self.assertRaisesRegex(SystemExit, "history")):
                        probe.run(args)
                with (patch.dict(events[-8], event_type="reaction_parent_resumed"),
                      patch.dict(events[-7], event_type="reaction_window_resolved"),
                      self.assertRaisesRegex(SystemExit, "history")):
                    probe.run(args)
                with patch.dict(delta, events=events[:-1]), self.assertRaisesRegex(SystemExit, "history"):
                    probe.run(args)
                for kind in ("decision_recorded", "stratagem_window_declined", "command_points_spent",
                             "active_shooting_phase_stratagem_window_opened", "shooting_unit_selected",
                             "shooting_phase_completed"):
                    changed = append_events(p, *deepcopy(self.final[p]), [(kind, {})], 7100)
                    with patch.dict(self.final, {p: changed}), self.assertRaisesRegex(SystemExit, "history"):
                        probe.run(args)
        self.post.assert_not_called()

    def test_defender_decline_binds_the_free_answer_to_both_resumptions_and_b_shooting(self):
        self.binding_setup()
        for mode in DEFENDER_DECLINE_CASES:
            args = self.defender_decline(mode)
            for p in (A, B):
                events = self.final[p][2]["events"]
                issued, record, declined, resolved, resumed = (e["payload"] for e in events[-11:-6])
                end, transition, snapshot, start, closed, request = (e["payload"] for e in events[-6:])
                result = record["result"]
                source = snapshot["source_objective_control_record"]
                self.death_mutations(args, p, (
                    (events[-17]["payload"]["result"], "selected_option_id", "advance"),
                    (issued, "actor_id", B), (record["request"], "request_id", request["request_id"]),
                    (record, "extra", {}), (result, "actor_id", B), (result, "decision_type", "use_stratagem"),
                    (result, "request_id", request["request_id"]),
                    (result, "selected_option_id", "decline_stratagem_window"),
                    (declined, "player_id", B), (declined, "active_player_id", A), (declined, "result_id", "foreign"),
                    (declined, "timing_window_id", end["timing_window"]["window_id"]),
                    (resolved["reaction_window"], "eligible_player_ids", [B]), (resolved, "parent_phase", "shooting"),
                    (resolved["decision_record"]["result"], "payload", {}), (resumed, "parent_step", "move_units"),
                    (resumed["decision_record"]["request"], "actor_id", B),
                    (resumed["reaction_window"], "blocks_parent", False), (end, "resolution_order", []),
                    (transition, "active_player_id", A), (transition, "next_phase", "charge"),
                    (snapshot, "active_player_id", A), (snapshot, "removed_model_ids", ["defender"]),
                    (snapshot, "objective_ids_by_unit_instance_id", {ENEMY: ["other"]}), (source, "results", []),
                    (source, "timing", "turn_start"), (source, "battle_round", True),
                    (start["timing_window"]["descriptor"], "trigger_kind", "end_phase"),
                    (closed["timing_window"], "window_id", end["timing_window"]["window_id"])))
                # All three copies agree, but only the single-field free answer was issued.
                for key, value in (("submission_kind", "use_stratagem"), ("target_binding", {}),
                                   ("effect_selection", None), ("command_point_cost", 0)):
                    with (patch.dict(result["payload"], {key: value}),
                          patch.dict(resolved, decision_record=deepcopy(record)),
                          patch.dict(resumed, decision_record=deepcopy(record)),
                          self.assertRaisesRegex(SystemExit, "one free decline")):
                        probe.run(args)
        self.post.assert_not_called()

    def test_defender_decline_requires_fresh_local_aliases_across_all_copies(self):
        self.binding_setup()

        def aliases(events):
            issued, record, _, _, _, _, _, snapshot, start, _, request = (e["payload"] for e in events[:11])
            return (issued["request_id"], record["record_id"], record["result"]["result_id"],
                    snapshot["source_objective_control_record"]["record_id"],
                    start["timing_window"]["window_id"], request["request_id"])

        for mode in DEFENDER_DECLINE_CASES:
            args = self.defender_decline(mode)
            for p, other in ((A, B), (B, A)):
                events = self.final[p][2]["events"]
                first = next(i for i, e in enumerate(events) if e["event_type"] == "stratagem_window_declined") - 2
                prior = aliases(events[first:])
                peer = aliases(self.final[other][2]["events"][-11:])
                for old, local, foreign in zip(aliases(events[-11:]), prior, peer, strict=True):
                    for value, reason in ((local, "reused player alias"), (foreign, "inconsistent player histories")):
                        changed = json.loads(json.dumps(self.final[p]).replace(old, value))
                        reseal(*changed)
                        with (self.subTest(mode=mode, p=p, reason=reason), patch.dict(self.final, {p: changed}),
                              self.assertRaisesRegex(SystemExit, reason)):
                            probe.run(args)
        self.post.assert_not_called()

    def test_defender_decline_requires_exact_be_lakor_and_complete_shooting_options(self):
        self.binding_setup()
        for mode in DEFENDER_DECLINE_CASES:
            args = self.defender_decline(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                req = data["projection"]["pending_decision"]
                select, complete = req["options"]
                for obj, key, value in (
                        (req["payload"], "active_player_id", A), (req["payload"], "battle_round", True),
                        (req["payload"], "phase", "movement"), (req, "options", [complete, select]),
                        (req, "options", [select]), (req, "options", [select, select, complete]),
                        (select, "option_id", probe.ATTACHED), (select, "label", "other"),
                        (select["payload"], "unit_instance_id", HARP), (complete, "label", "other"),
                        (complete, "option_id", "other"), (complete["payload"], "submission_kind", "other"),
                        (complete["payload"], "active_player_id", A), (complete["payload"], "battle_round", 1.0),
                        (complete["payload"], "phase_body_status", "other"),
                        (complete["payload"], "skipped_unit_ids", []),
                        (complete["payload"], "skipped_unit_ids", [probe.ATTACHED])):
                    with (self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}),
                          patch.dict(delta["events"][-1], payload=deepcopy(probe.reader.decision(req)))):
                        reseal(meta, data, delta)
                        with self.assertRaisesRegex(SystemExit, "wrong attached Shooting selection"):
                            probe.run(args)
                reseal(meta, data, delta)
        self.post.assert_not_called()

    def test_defender_decline_requires_the_intact_board_and_unanswered_finite_selection(self):
        self.binding_setup()
        for mode in DEFENDER_DECLINE_CASES:
            args = self.defender_decline(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                view = data["projection"]
                req = view["pending_decision"]
                ui = req["interaction"]
                board = view["battlefield_view"]["interaction"]
                models = view["battlefield_view"]["authoritative"]["models_by_id"]
                self.death_mutations(args, p, (
                    (meta["lifecycle_status"], "actor_id", A), (req, "actor_id", A), (req, "is_parameterized", True),
                    (req, "decision_type", "select_movement_unit"), (view, "active_player_id", A),
                    (view, "current_battle_phase", "movement"), (view, "nested_interaction_requests", [{}]),
                    (view, "pending_proposal", {}), (ui, "submission_kind", "parameterized"),
                    (ui, "selected_entity_ids", [ENEMY]), (ui["constraints"], "entity_kinds", ["model"]),
                    (ui["constraints"], "candidate_option_ids", [ENEMY]),
                    (ui["constraints"], "maximum_selections", True),
                    (board, "request_id", delta["events"][-11]["payload"]["request_id"]),
                    (board, "selected_or_acting_entity_ids", [ENEMY]), (board, "path_overlays", [{}]),
                    (board["legal_candidate_refs"][0], "reference_id", probe.ATTACHED),
                    (view, "public_stratagem_use_records", [{}]), (models["defender"]["pose"], "facing_degrees", 30),
                    (models["guard-0"], "state", "removed"),
                    (view["model_display_by_id"]["leader"], "wounds_remaining", 2),
                    (view["model_display_by_id"]["defender"], "wounds_remaining", 19),
                    (view["public_command_point_ledgers"][0], "command_points", 1),
                    (view["public_command_point_ledgers"][1], "command_points", 2),
                    (view["public_victory_point_ledgers"][1], "victory_points", 1)))
        self.post.assert_not_called()

    def defender_end(self, mode):
        self.defender_decline(mode.removesuffix("end") + "decline")
        self.final = {p: append_defender_end(p, *self.final[p]) for p in (A, B)}
        return [mode, str(self.path)]

    def end_payloads(self, p):
        count = 36 if p == A else 37
        return [event["payload"] for event in self.final[p][2]["events"][-count:]]

    def test_defender_end_reads_both_histories_and_leaves_b_order_unanswered_with_a_active(self):
        self.binding_setup()
        saved = self.path.read_bytes()
        for mode, (commander, form) in DEFENDER_END_CASES.items():
            args = self.defender_end(mode)
            self.assertEqual([len(self.final[p][2]["events"]) for p in (A, B)], [171 + 36, 169 + 37])
            self.reads.clear()
            start = self.output.tell()
            probe.run(args)
            base = f"/sessions/{SESSION}"
            self.assertEqual(self.reads, [
                (p, base + f"/events?cursor={check[p]['event_cursor']}&limit=500")
                for check in ({p: self.after[p][0] for p in (A, B)}, self.split) for p in (A, B)] +
                [(p, base + end) for p in (A, B) for end in ("", "/projection")])
            output = self.output.getvalue()[start:]
            for expected in ("Strategic Commander first" if commander else "Shadow Form first", CATALOG[form]["name"],
                             "A at 2 CP", "B at 3 CP", "no score change", "twelve unchanged poses",
                             "declining Draught of Terror for free", "A declining Fire Overwatch once for free",
                             "B skipping Be'lakor once with Complete Shooting Phase",
                             "leaving B's round-two sequencing order unanswered with A active"):
                self.assertIn(expected, output)
            for private in (SESSION, FIXTURE.game, "synthetic-", "view-", "private-", ENEMY, CLAWS, HARP):
                self.assertNotIn(private, output)
            self.assertEqual(saved, self.path.read_bytes())
        self.post.assert_not_called()

    def test_defender_end_rejects_other_routes_missing_events_and_further_commands(self):
        self.binding_setup()
        for invalid in (PAID + "defenderend", FREE + "defenderend", "--verify-commanderpalldefenderend",
                        "--verify-shadowwreatheddefenderend", "--verify-shadowlorddefenderdeclineend"):
            with self.assertRaises(SystemExit):
                probe.run([invalid, str(self.path)])
        self.assertFalse(self.reads)
        for mode in DEFENDER_END_CASES:
            args = self.defender_end(mode)
            for other in (*DEFENDER_END_CASES, *DEFENDER_DECLINE_CASES, *DEFENDER_HOLD_CASES, *SHOOTER_CASES, PAID):
                if other != mode:
                    with self.subTest(mode=mode, other=other), self.assertRaises(SystemExit):
                        probe.run([other, str(self.path)])
            for p, count in ((A, 36), (B, 37)):
                delta = self.final[p][2]
                for i in range(-count, 0):
                    with (self.subTest(mode=mode, p=p, i=i), patch.dict(delta["events"][i], event_type="unexpected"),
                          self.assertRaisesRegex(SystemExit, "history")):
                        probe.run(args)
                with patch.dict(delta, events=delta["events"][:-1]), self.assertRaisesRegex(SystemExit, "history"):
                    probe.run(args)
                for kind in ("decision_recorded", "command_points_gained", "timing_window_resolved",
                             "shooting_unit_selected", "decision_requested"):
                    follow = append_events(p, *deepcopy(self.final[p]), [(kind, {})], 8000)
                    with patch.dict(self.final, {p: follow}), self.assertRaisesRegex(SystemExit, "history"):
                        probe.run(args)
        self.post.assert_not_called()

    def test_defender_end_requires_b_skipping_only_belakor_and_both_completion_statuses(self):
        self.binding_setup()
        for mode in DEFENDER_END_CASES:
            args = self.defender_end(mode)
            for p in (A, B):
                record, declaration, completion = self.end_payloads(p)[:3]
                result = record["result"]
                select, skip = record["request"]["options"]
                self.death_mutations(args, p, (
                    (record, "extra", {}), (record["request"], "actor_id", A),
                    (record["request"], "options", [skip, select]), (result, "actor_id", A),
                    (result, "request_id", "other"), (result, "decision_type", "select_shooting_type"),
                    (result, "selected_option_id", ENEMY), (result["payload"], "submission_kind", "normal"),
                    (result["payload"], "battle_round", True), (result["payload"], "skipped_unit_ids", []),
                    (declaration, "phase_body_status", "complete"), (declaration, "skipped_unit_ids", [probe.ATTACHED]),
                    (completion, "phase_body_status", "shooting_phase_complete"), (completion, "active_player_id", A),
                    (completion, "skipped_unit_ids", [ENEMY, ENEMY]), (completion, "battle_round", 1.0)))
                # The other genuine option is a different workflow, even with an exact copy of its payload.
                with (patch.dict(result, selected_option_id=ENEMY, payload=deepcopy(select["payload"])),
                      self.assertRaisesRegex(SystemExit, "Complete Shooting Phase")):
                    probe.run(args)
                issued = self.final[p][2]["events"][-len(self.end_payloads(p)) - 1]["payload"]
                with (patch.dict(skip["payload"], skipped_unit_ids=[ENEMY, ENEMY]),
                      patch.dict(issued, options=deepcopy(record["request"]["options"])),
                      patch.dict(result, payload=deepcopy(skip["payload"])),
                      patch.dict(declaration, skipped_unit_ids=[ENEMY, ENEMY]),
                      patch.dict(completion, skipped_unit_ids=[ENEMY, ENEMY]),
                      self.assertRaisesRegex(SystemExit, "attached Shooting selection")):
                    probe.run(args)
        self.post.assert_not_called()

    def test_defender_end_checks_each_phase_window_control_snapshot_and_fight_step(self):
        self.binding_setup()
        for mode in DEFENDER_END_CASES:
            args = self.defender_end(mode)
            for p in (A, B):
                tail = self.end_payloads(p)
                self.death_mutations(args, p, (
                    (tail[3], "record_ids", tail[11]["record_ids"]), (tail[3], "battle_round", True),
                    (tail[5], "resolution_order", []), (tail[6], "next_phase", "fight"),
                    (tail[8]["timing_window"], "phase", "shooting"), (tail[9], "removed_model_ids", ["leader"]),
                    (tail[9]["source_objective_control_record"], "timing", "turn_start"),
                    (tail[10], "skipped_unit_ids", [ENEMY]), (tail[10], "phase_body_status", "complete"),
                    (tail[11], "source_rule_id", "other"), (tail[11], "record_ids", tail[22]["record_ids"]),
                    (tail[14], "active_player_id", A), (tail[15], "objective_ids_by_unit_instance_id", {ENEMY: ["x"]}),
                    (tail[15]["source_objective_control_record"], "results", []), (tail[15], "snapshot_id", "x"),
                    (tail[18]["fight_phase_state"], "active_player_id", A),
                    (tail[19]["fight_phase_state"]["pile_in_state"], "completed_player_ids", [B]),
                    (tail[20]["fight_phase_state"]["fight_order_state"], "next_player_id", B),
                    (tail[20]["fight_phase_state"]["fight_order_state"], "selected_to_fight_unit_ids", [ENEMY]),
                    (tail[21]["fight_phase_state"]["consolidate_state"], "completed_unit_ids", [ENEMY]),
                    (tail[22], "record_ids", tail[26]["record_ids"]),
                    (tail[24]["fight_phase_state"], "phase_complete", False),
                    (tail[24]["fight_phase_state"]["step_states"][-1], "status", "active"),
                    (tail[26], "phase", "shooting"), (tail[26], "record_ids", tail[22]["record_ids"]),
                    (tail[-6]["timing_window"], "window_id", tail[27]["timing_window"]["window_id"])))
                for i, j in ((4, 5), (7, 8), (12, 13), (16, 17), (23, 25), (27, -8), (-7, -6)):
                    window = tail[i]["timing_window"]
                    wrong = A if window["active_player_id"] == B else B
                    with (self.subTest(mode=mode, p=p, i=i), patch.dict(window, active_player_id=wrong),
                          patch.dict(tail[j], timing_window=deepcopy(window)),
                          self.assertRaisesRegex(SystemExit, "timing")):
                        probe.run(args)
            # Even matching reports in both histories must agree with this mission's marker inventory.
            changed = json.loads(json.dumps(self.final).replace('"objective_id": "synthetic-0"',
                                                                '"objective_id": "synthetic-1"'))
            with patch.dict(self.final, changed), self.assertRaisesRegex(SystemExit, "attached objective history"):
                probe.run(args)
        self.post.assert_not_called()

    def test_defender_end_checks_b_private_turn_checkpoint_against_control_and_twelve_models(self):
        self.binding_setup()
        for mode in DEFENDER_END_CASES:
            args = self.defender_end(mode)
            tail = self.end_payloads(B)
            score = tail[28]
            checkpoint = score["checkpoint"]
            models = checkpoint["model_states"]
            self.death_mutations(args, B, (
                (score, "scoring_player_id", A), (score, "scoring_boundary_kind", "other"),
                (score, "objective_control_record_id", tail[22]["record_ids"][0]),
                (checkpoint, "checkpoint_hash", "c" * 64), (checkpoint, "checkpoint_id", "other")))
            for obj, key, value in (
                    (checkpoint, "battle_round", 2), (checkpoint, "player_id", A), (checkpoint, "active_player_id", A),
                    (checkpoint, "phase", "command"), (checkpoint, "active_secondary_mission_ids", []),
                    (checkpoint, "shot_unit_instance_ids", [ENEMY]), (checkpoint, "attached_unit_formation_jsons", []),
                    (checkpoint, "model_states", models[:-1]), (models[0], "alive", 1),
                    (models[0], "owner_player_id", A), (models[0], "wounds_remaining", 19),
                    (models[1], "model_placement_json", models[0]["model_placement_json"]),
                    (models[1], "resolved_objective_control_json", models[0]["resolved_objective_control_json"])):
                with self.subTest(mode=mode, key=key), patch.dict(obj, {key: value}):
                    body = {k: v for k, v in checkpoint.items() if k not in ("checkpoint_id", "checkpoint_hash")}
                    hashed = probe.digest(body)
                    key_id = "primary-mission-boundary:" + hashed
                    with (patch.dict(checkpoint, checkpoint_hash=hashed, checkpoint_id=key_id),
                          self.assertRaisesRegex(SystemExit, "end-turn")):
                        probe.run(args)
            event = self.final[B][2]["events"][-9]
            with (patch.dict(self.final[A][2]["events"][-8], event_type=event["event_type"], payload=score),
                  self.assertRaisesRegex(SystemExit, "history")):
                probe.run(args)
            with (patch.dict(event, event_type="timing_window_resolved", payload=tail[29]),
                  self.assertRaisesRegex(SystemExit, "history")):
                probe.run(args)
        self.post.assert_not_called()

    def test_defender_end_binds_turn_start_memberships_and_the_unanswered_board(self):
        self.binding_setup()
        for mode in DEFENDER_END_CASES:
            args = self.defender_end(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                view = data["projection"]
                snapshots = view["primary_rules_unit_turn_start_snapshots"]
                evidence, transition, opened, request, notice = self.end_payloads(p)[-5:]
                objective = evidence["primary_objective_turn_start_state"]
                source = objective["source_objective_control_record"]
                pending = view["pending_decision"]
                ui = pending["interaction"]
                board = view["battlefield_view"]["interaction"]
                self.death_mutations(args, p, (
                    (evidence, "active_player_id", B), (objective, "controlled_objective_ids", ["synthetic-0"]),
                    (objective, "battle_round", 1), (source, "timing", "phase_end"), (source, "results", []),
                    (source, "battlefield_id", "other"),
                    (evidence, "primary_rules_unit_turn_start_snapshot", snapshots[0]),
                    (transition, "active_player_id", B), (transition, "battle_round", 2.0),
                    (transition, "next_phase", "movement"), (opened, "resolution_order", ["non_mission_rules"]),
                    (opened["timing_window"], "active_player_id", B), (notice, "battle_round", 1),
                    (notice, "request_id", "other"), (notice, "actor_id", A), (request, "extra", {}),
                    (meta["lifecycle_status"], "actor_id", A), (pending, "actor_id", A),
                    (pending, "is_parameterized", True), (view, "active_player_id", B),
                    (view, "current_battle_phase", "shooting"), (view, "battle_round", 1), (view, "battle_round", 2.0),
                    (view, "primary_rules_unit_turn_start_snapshots", snapshots[:2]),
                    (view, "nested_interaction_requests", [{}]), (view, "pending_proposal", {}),
                    (ui, "submission_kind", "parameterized"), (ui, "selected_entity_ids", [ENEMY]),
                    (ui["submission_variants"][0], "display_label", "Confirm Option"),
                    (ui["constraints"], "candidate_option_ids", []), (ui["constraints"], "minimum_selections", 1),
                    (board, "request_id", delta["events"][11]["payload"]["request_id"]),
                    (board, "legal_candidate_refs", [{}]), (board, "path_overlays", [{}]),
                    (view, "public_stratagem_use_records", [{}]),
                    (view["battlefield_state"], "removed_model_ids", ["leader"]),
                    (view["model_display_by_id"]["guard-1"], "wounds_remaining", 0),
                    (view["model_display_by_id"]["defender"], "wounds_remaining", 19),
                    (view["public_command_point_ledgers"][0], "command_points", 3),
                    (view["public_command_point_ledgers"][1], "command_points", 4),
                    (view["public_victory_point_ledgers"][0], "victory_points", 1)))
                attached = snapshots[-1]["rules_unit_memberships"][1]
                with (patch.dict(attached, component_memberships=attached["component_memberships"][:1]),
                      patch.dict(evidence, primary_rules_unit_turn_start_snapshot=deepcopy(snapshots[-1]))):
                    reseal(meta, data, delta)
                    with self.assertRaisesRegex(SystemExit, "turn memberships"):
                        probe.run(args)
                reseal(meta, data, delta)
        self.post.assert_not_called()

    def test_defender_end_rejects_consistent_substitutions_of_the_round_two_order(self):
        self.binding_setup()
        for mode in DEFENDER_END_CASES:
            args = self.defender_end(mode)
            for p in (A, B):
                meta, data, delta = self.final[p]
                req = data["projection"]["pending_decision"]
                payload = req["payload"]
                commander, shadow = payload["participants"]
                first, second = req["options"]
                initial = delta["events"][11]["payload"]
                for obj, key, value in (
                        (req, "payload", initial["payload"]), (payload, "previously_selected_participant_ids", ["x"]),
                        (payload, "participants", [shadow, commander]), (payload, "eligible_tier", 2.0),
                        (payload["sequencing_conflict"], "active_player_id", B),
                        (payload["sequencing_conflict"], "timing_window",
                         delta["events"][10]["payload"]["timing_window"]),
                        (commander["payload"], "battle_round", 1), (commander["payload"], "source_model_id", "leader"),
                        (shadow, "requirement", "optional"), (shadow, "player_id", A), (shadow, "secret", True),
                        (req, "options", [second, first]), (req, "options", [first, first]),
                        (first, "option_id", initial["options"][0]["option_id"]),
                        (second["payload"], "deciding_player_id", A),
                        (second["payload"], "remaining_participant_ids", [shadow["participant_id"]])):
                    with (self.subTest(mode=mode, p=p, key=key), patch.dict(obj, {key: value}),
                          patch.dict(delta["events"][-2], payload=deepcopy(probe.reader.decision(req)))):
                        reseal(meta, data, delta)
                        with self.assertRaisesRegex(SystemExit, "sequencing"):
                            probe.run(args)
                reseal(meta, data, delta)
        self.post.assert_not_called()

    def test_defender_end_rejects_local_and_cross_view_alias_reuse_even_when_all_copies_agree(self):
        self.binding_setup()

        def aliases(p):
            tail = self.end_payloads(p)
            return (tail[0]["record_id"], tail[0]["result"]["result_id"], tail[11]["record_ids"][0],
                    tail[22]["record_ids"][0], tail[26]["record_ids"][0],
                    tail[-5]["primary_objective_turn_start_state"]["source_objective_control_record"]["record_id"],
                    *(tail[i]["timing_window"]["window_id"] for i in (4, 7, 12, 16, 23, 27, -7, -3)),
                    tail[-2]["request_id"])

        for mode in DEFENDER_END_CASES:
            args = self.defender_end(mode)
            for p, other in ((A, B), (B, A)):
                events = self.final[p][2]["events"]
                placement, opened, order = (events[i]["payload"] for i in (0, 10, 11))
                prior = dict(record=placement["record_id"], result=placement["result"]["result_id"],
                             window=opened["timing_window"]["window_id"], request=order["request_id"])
                for old, shared in zip(aliases(p), aliases(other), strict=True):
                    local = prior[old.split("-")[1]]
                    for value, reason in ((local, "reused player alias"), (shared, "inconsistent player histories")):
                        changed = json.loads(json.dumps(self.final[p]).replace(old, value))
                        reseal(*changed)
                        with (self.subTest(mode=mode, p=p, reason=reason), patch.dict(self.final, {p: changed}),
                              self.assertRaisesRegex(SystemExit, reason)):
                            probe.run(args)
        self.post.assert_not_called()

    def second_command(self, mode, *, first=None, second=None):
        route = first or mode.removesuffix("secondcommand") + "defenderend"
        self.defender_end(route)
        commander, form = second or SECOND_COMMAND_CASES[mode]
        self.second_split = {}
        for p in (A, B):
            current = append_order(p, *self.final[p], commander, 2, 8100 if p == A else 8400)
            self.second_split[p] = deepcopy(current[0])
            self.final[p] = append_second_form(p, *current, commander, form)
        self.get.side_effect = self.second_read
        return [mode, str(self.path)]

    def second_read(self, p, path):
        # Split again between B's two decisions. Neither the initial placement
        # cursor nor the first page can reach Movement in a single retained page.
        delta = self.final[p][2]
        if "/events?" not in path or delta["supplied_cursor"] in path:
            return self.binding_read(p, path)
        self.reads.append((p, path))
        mid = self.second_split[p]
        begin, end = ((self.split[p], mid) if self.split[p]["event_cursor"] in path else (mid, self.final[p][0]))
        self.assertEqual(path, f"/sessions/{SESSION}/events?cursor={begin['event_cursor']}&limit=500")
        start = begin["session_revision"] - delta["from_revision"]
        stop = end["session_revision"] - delta["from_revision"]
        return deepcopy(dict(delta, events=delta["events"][start:stop], supplied_cursor=begin["event_cursor"],
                             from_revision=begin["session_revision"], next_cursor=end["event_cursor"],
                             to_revision=end["session_revision"], projection_state_hash=end["projection_state_hash"]))

    def second_tail(self, p):
        return [e["payload"] for e in self.final[p][2]["events"][-(35 if p == A else 34):]]

    def test_second_command_checks_three_pages_for_each_viewer_and_stops_at_movement(self):
        self.binding_setup()
        saved = self.path.read_bytes()
        for mode, (commander, form) in SECOND_COMMAND_CASES.items():
            args = self.second_command(mode)
            self.assertEqual([len(self.final[p][2]["events"]) for p in (A, B)], [242, 240])
            self.assertEqual([self.final[p][0]["session_revision"] - self.second_split[p]["session_revision"]
                              for p in (A, B)], [31, 30] if commander else [32, 31])
            self.reads.clear()
            start = self.output.tell()
            probe.run(args)
            base = f"/sessions/{SESSION}"
            self.assertEqual(self.reads, [
                (p, base + f"/events?cursor={check[p]['event_cursor']}&limit=500")
                for check in ({p: self.after[p][0] for p in (A, B)}, self.split, self.second_split) for p in (A, B)] +
                [(p, base + end) for p in (A, B) for end in ("", "/projection")])
            output = self.output.getvalue()[start:]
            for expected in ("Shadow Form first and Shadow Lord in round one" if commander else
                             "Strategic Commander first and Wreathed in Shadows in round one",
                             ("Strategic Commander" if commander else "Shadow Form") + " first and "
                             + CATALOG[form]["name"] + " in round two", "A at 3 CP", "B at 5 CP", "no score change",
                             "three turn snapshots", "twelve unchanged poses and wounds",
                             "A's unanswered round-two Movement unit selection"):
                self.assertIn(expected, output)
            for private in (SESSION, FIXTURE.game, "synthetic-", "view-", "private-", ENEMY, CLAWS, HARP):
                self.assertNotIn(private, output)
        self.assertEqual(saved, self.path.read_bytes())
        self.post.assert_not_called()

    def test_second_command_requires_both_exact_routes_and_the_free_draught(self):
        self.binding_setup()
        for invalid in (FREE + "secondcommand", PAID + "secondcommand", "--verify-commanderpallsecondcommand",
                        "--verify-shadowwreathedsecondcommand", "--verify-commanderwreatheddefenderendsecondcommand"):
            with self.assertRaises(SystemExit):
                probe.run([invalid, str(self.path)])
        self.assertFalse(self.reads)
        for mode, (commander, form) in SECOND_COMMAND_CASES.items():
            other = next(key for key, (first, _) in DEFENDER_END_CASES.items() if first == commander)
            args = self.second_command(mode, first=other)
            with self.assertRaisesRegex(SystemExit, "history"):
                probe.run(args)
            self.second_command(mode, second=(not commander, form))
            with self.assertRaisesRegex(SystemExit, "history"):
                probe.run(args)
            self.second_command(mode, second=(commander, LORD))
            with self.assertRaisesRegex(SystemExit, "recorded Shadow Form"):
                probe.run(args)
            self.second_command(mode)
            for other in (*DEFENDER_END_CASES, PAID, *SHOOTER_CASES):
                with self.assertRaises(SystemExit):
                    probe.run([other, str(self.path)])
        self.post.assert_not_called()

    def test_second_command_rejects_missing_events_swapped_private_history_and_a_later_answer(self):
        self.binding_setup()
        for mode in SECOND_COMMAND_CASES:
            args = self.second_command(mode)
            for p in (A, B):
                delta = self.final[p][2]
                for index in range(-len(self.second_tail(p)), 0):
                    with (self.subTest(mode=mode, p=p, index=index), patch.dict(delta["events"][index], event_type="other"),
                          self.assertRaisesRegex(SystemExit, "history")):
                        probe.run(args)
                with (patch.dict(delta, events=delta["events"][:-1]), self.assertRaisesRegex(SystemExit, "history")):
                    probe.run(args)
                extra = append_events(p, *deepcopy(self.final[p]), [("decision_recorded", {})], 10000)
                with patch.dict(self.final, {p: extra}), self.assertRaisesRegex(SystemExit, "history"):
                    probe.run(args)
                peer = self.second_split[B if p == A else A]["projection_state_hash"]
                with (patch.dict(self.second_split[p], projection_state_hash=peer),
                      self.assertRaisesRegex(SystemExit, "history")):
                    probe.run(args)
            private = self.final[A][2]["events"][-7]
            self.assertEqual(private["event_type"], "primary_scoring_commit_checkpoint_recorded")
            with (patch.dict(self.final[B][2]["events"][-7], event_type=private["event_type"]),
                  self.assertRaisesRegex(SystemExit, "history")):
                probe.run(args)
        self.post.assert_not_called()

    def test_second_command_binds_both_answers_to_their_round_and_matching_conflict(self):
        self.binding_setup()
        for mode, (commander, _) in SECOND_COMMAND_CASES.items():
            args = self.second_command(mode)
            for p in (A, B):
                tail = self.second_tail(p)
                events = self.final[p][2]["events"]
                first_order = events[13]["payload"]
                recorded = tail[0]
                second = 4 if commander else 3
                request, notice, form = tail[second - 2:second + 1]
                option = recorded["request"]["options"][int(commander)]
                first_form = next(e["payload"] for e in events if e["event_type"] == "decision_recorded"
                                  and e["payload"]["request"]["decision_type"] == probe.FORM)
                self.death_mutations(args, p, (
                    (first_order["result"], "actor_id", A), (first_form["result"], "selected_option_id", "wrong"),
                    (recorded, "request", first_order["request"]), (recorded["result"], "actor_id", A),
                    (recorded["result"], "selected_option_id", option["option_id"]),
                    (recorded["result"], "payload", option["payload"]), (recorded, "extra", None),
                    (request, "actor_id", A), (request["payload"], "battle_round", 1),
                    (request["options"][0]["payload"], "battle_round", 1),
                    (notice, "request_id", first_form["request"]["request_id"]), (notice, "battle_round", 2.0),
                    (form, "request", first_form["request"]), (form["result"], "actor_id", A),
                    (form["result"], "payload", first_form["result"]["payload"]),
                    (tail[8], "timing_window", events[10]["payload"]["timing_window"])))
                issued = events[-len(tail) - 2]["payload"]
                conflict = issued["payload"]["sequencing_conflict"]
                for obj, key, value in (
                        (conflict, "active_player_id", B), (conflict, "timing_window", events[10]["payload"]["timing_window"]),
                        (issued["payload"]["participants"][0]["payload"], "battle_round", 1),
                        (issued["payload"]["participants"][1], "requirement", "optional")):
                    with (patch.dict(obj, {key: value}), patch.dict(recorded, request=deepcopy(issued)),
                          self.assertRaisesRegex(SystemExit, "sequencing window or participants")):
                        probe.run(args)
        self.post.assert_not_called()

    def test_second_command_checks_form_expiry_aura_targets_and_both_viewer_event_links(self):
        self.binding_setup()
        for mode, (commander, _) in SECOND_COMMAND_CASES.items():
            args = self.second_command(mode)
            for p in (A, B):
                tail = self.second_tail(p)
                index = 4 if commander else 3
                selected = tail[index + 3]
                effect, execution = selected["selection_effect"], selected["rule_execution"]
                aura, other = execution["effect_payloads"]
                original = next(e["payload"] for e in self.final[p][2]["events"]
                                if e["event_type"] == "catalog_shadow_form_selected")
                self.death_mutations(args, p, (
                    (selected, "battle_round", 1), (selected, "result_id", original["result_id"]),
                    (effect, "owner_player_id", A), (effect, "started_battle_round", 1),
                    (effect["expiration"], "battle_round", 1),
                    (effect["effect_payload"], "request_id", original["request_id"]),
                    (selected, "created_persisting_effect_ids", [] if commander else ["one", "two"]),
                    (tail[index + 1], "affected_unit_instance_ids", [probe.ATTACHED]),
                    (aura, "target_unit_instance_ids", [] if commander else [ENEMY]),
                    (aura["context"], "battle_round", 1), (other["context"], "timing_window_id", "other"),
                    (execution, "victory_point_transactions", [{}]), (execution, "command_point_transactions", [{}]),
                    (execution["event_records"][0], "event_id", execution["event_records"][1]["event_id"]),
                    (execution["event_records"][1], "event_id", original["rule_execution"]["event_records"][1]["event_id"])))
        self.post.assert_not_called()

    def test_second_command_requires_the_same_viewers_catalog_aura_window(self):
        self.binding_setup()
        for mode in SECOND_COMMAND_CASES:
            args = self.second_command(mode)
            forms = {p: [e["payload"]["rule_execution"]["effect_payloads"] for e in self.final[p][2]["events"]
                         if e["event_type"] == "catalog_shadow_form_selected"] for p in (A, B)}
            for p, other in ((A, B), (B, A)):
                first, second = forms[p]
                local = first[0]["context"]["timing_window_id"]
                foreign = forms[other][0][0]["context"]["timing_window_id"]
                self.assertNotEqual(local, foreign)
                self.assertEqual([effect["context"]["timing_window_id"] for effect in second], [local, local])
                for window in (foreign, f"view-window-{98765:064x}"):
                    with (self.subTest(mode=mode, player=p, foreign=window == foreign),
                          patch.dict(second[0]["context"], timing_window_id=window),
                          patch.dict(second[1]["context"], timing_window_id=window),
                          self.assertRaisesRegex(SystemExit, "changed Shadow Form execution window")):
                        probe.run(args)
        self.post.assert_not_called()

    def test_second_command_rejects_consistently_reused_window_request_result_and_record_aliases(self):
        self.binding_setup()

        def aliases(p, index):
            tail = self.second_tail(p)
            command = tail[8:]
            return (tail[0]["record_id"], tail[0]["result"]["result_id"], tail[index]["request"]["request_id"],
                    tail[index]["record_id"], tail[index]["result"]["result_id"],
                    *(command[i]["timing_window"]["window_id"] for i in (1, 4, 15, 18, -5)),
                    *(command[i]["source_objective_control_record"]["record_id"] for i in (3, -3)),
                    command[-1]["request_id"])

        for mode, (commander, _) in SECOND_COMMAND_CASES.items():
            args = self.second_command(mode)
            index = 4 if commander else 3
            for p, other in ((A, B), (B, A)):
                events = self.final[p][2]["events"]
                form = next(e["payload"] for e in events if e["event_type"] == "catalog_shadow_form_selected")
                prior = dict(request=form["request_id"], result=form["result_id"], record=events[13]["payload"]["record_id"],
                             window=form["rule_execution"]["effect_payloads"][0]["context"]["timing_window_id"])
                for current, shared in zip(aliases(p, index), aliases(other, index), strict=True):
                    local = prior[current.split("-")[1]]
                    for value, reason in ((local, "reused player alias"), (shared, "inconsistent player histories")):
                        changed = json.loads(json.dumps(self.final[p]).replace(current, value))
                        reseal(*changed)
                        with (self.subTest(mode=mode, p=p, reason=reason), patch.dict(self.final, {p: changed}),
                              self.assertRaisesRegex(SystemExit, reason)):
                            probe.run(args)
        self.post.assert_not_called()

    def test_second_command_requires_the_commander_gain_in_order_and_all_eight_transactions(self):
        self.binding_setup()
        for mode, (commander, _) in SECOND_COMMAND_CASES.items():
            args = self.second_command(mode)
            for p in (A, B):
                tail = self.second_tail(p)
                gain, command = tail[1 if commander else 7], tail[8:]
                a, b, step = command[9:12]
                view = self.final[p][1]["projection"]
                left, right = view["public_command_point_ledgers"]
                self.death_mutations(args, p, (
                    (gain, "player_id", A), (gain, "applied_amount", True), (gain, "battle_round", 1),
                    (gain["transaction"], "cap_exempt", True), (gain["transaction"], "amount", 1.0),
                    (a, "source_id", COMMANDER), (b, "source_kind", "other"),
                    (step, "command_point_gains", [b, a]), (step, "active_player_id", B),
                    (left, "command_points", 2), (right, "command_points", 5.0),
                    (left, "transactions", left["transactions"][1:]),
                    (right, "transactions", right["transactions"][:-2] + right["transactions"][-2:][::-1]),
                    (view["public_victory_point_ledgers"][0], "victory_points", 1),
                    (view["public_victory_point_ledgers"][1], "transactions", [{}])))
                with (patch.dict(gain["transaction"], transaction_id=right["transactions"][0]["transaction_id"]),
                      patch.dict(right["transactions"][-2], gain["transaction"])):
                    reseal(*self.final[p])
                    with self.assertRaisesRegex(SystemExit, "round-two Strategic Commander gain"):
                        probe.run(args)
                reseal(*self.final[p])
        self.post.assert_not_called()

    def test_second_command_checks_every_phase_window_battle_shock_and_a_private_checkpoint(self):
        self.binding_setup()
        for mode in SECOND_COMMAND_CASES:
            args = self.second_command(mode)
            for p in (A, B):
                command = self.second_tail(p)[8:]
                unit, = command[13]["battle_shock_candidate_inventory"]
                self.death_mutations(args, p, (
                    (command[1]["timing_window"], "active_player_id", B), (command[2], "resolution_order", ["other"]),
                    (command[3], "objective_ids_by_unit_instance_id", {ENEMY: []}),
                    (command[4]["timing_window"]["descriptor"], "trigger_kind", "start_turn"),
                    (command[5]["timing_window"], "battle_round", 1), (command[6], "provider_dispositions", [{}]),
                    (command[7], "effect_pass_index", True), (command[8], "active_player_id", B),
                    (command[12], "timing", "other"), (unit, "component_unit_instance_ids", [CLAWS]),
                    (unit["below_half_strength_context"], "current_model_count", 10),
                    (command[14], "battle_shock_test_count", 1), (command[15]["timing_window"], "phase", "fight"),
                    (command[16], "resolution_order", ["other"]), (command[17], "record_ids", ["other"]),
                    (command[18], "resolution_order", []), (command[19]["timing_window"], "battle_round", 1),
                    (command[-6], "next_phase", "shooting"), (command[-5]["timing_window"], "phase", "command"),
                    (command[-4]["timing_window"], "active_player_id", B), (command[-3], "removed_model_ids", ["leader"]),
                    (command[-3]["source_objective_control_record"], "results", []), (command[-2], "battle_round", 2.0)))
            private = self.second_tail(A)[-7]
            checkpoint = private["checkpoint"]
            self.death_mutations(args, A, (
                (private, "scoring_player_id", B), (private, "objective_control_record_id", "other"),
                (checkpoint, "battle_round", 1), (checkpoint, "phase", "fight"), (checkpoint, "checkpoint_hash", "other"),
                (checkpoint["model_states"][0], "wounds_remaining", 0), (checkpoint, "model_states", [])))
        self.post.assert_not_called()

    def test_second_command_requires_a_single_unanswered_attached_unit_and_unchanged_public_board(self):
        self.binding_setup()
        for mode in SECOND_COMMAND_CASES:
            args = self.second_command(mode)
            for p in (A, B):
                meta, data, _ = self.final[p]
                view = data["projection"]
                pending = view["pending_decision"]
                ui = pending["interaction"]
                board = view["battlefield_view"]
                models = board["authoritative"]["models_by_id"]
                snapshots = view["primary_rules_unit_turn_start_snapshots"]
                cards = view["model_display_by_id"]
                self.death_mutations(args, p, (
                    (meta["lifecycle_status"], "actor_id", B), (view, "active_player_id", B), (view, "battle_round", 1),
                    (view, "current_battle_phase", "command"), (view, "nested_interaction_requests", [{}]),
                    (view, "pending_proposal", {}), (pending, "is_parameterized", True),
                    (ui["constraints"], "candidate_option_ids", [ENEMY]), (ui["constraints"], "entity_kinds", ["model"]),
                    (ui, "selected_entity_ids", [probe.ATTACHED]), (board["interaction"], "path_overlays", [{}]),
                    (board["interaction"], "legal_candidate_refs", []), (view, "public_stratagem_use_records", [{}]),
                    (view, "primary_rules_unit_turn_start_snapshots", snapshots[1:]),
                    *((snapshot, "rules_unit_memberships", []) for snapshot in snapshots),
                    (view["battlefield_state"], "removed_model_ids", ["leader"]),
                    (models["leader"]["pose"]["position"], "x_inches", 20),
                    (models["guard-0"]["pose"], "facing_degrees", 60),
                    (models["defender"]["pose"]["position"], "y_inches", 10),
                    (cards["leader"], "wounds_remaining", 2), (cards["guard-0"], "wounds_remaining", 0),
                    (cards["defender"], "wounds_remaining", 19)))
                request = self.second_tail(p)[-1]
                option, = request["options"]
                for obj, key, value in (
                        (request, "actor_id", B), (request["payload"], "battle_round", 1), (request, "extra", []),
                        (request, "options", [option, option]), (option, "option_id", ENEMY),
                        (option["payload"], "model_instance_ids", ["leader"]),
                        (option["payload"], "component_unit_instance_ids", [CLAWS])):
                    with patch.dict(obj, {key: value}), patch.dict(pending, deepcopy(request)):
                        reseal(*self.final[p])
                        with self.assertRaises(SystemExit):
                            probe.run(args)
                reseal(*self.final[p])
        self.post.assert_not_called()

    def test_untrusted_receipts_are_rejected_before_reads(self):
        valid = dict(session_id=SESSION, checkpoints={A: "a" * 64, B: "b" * 64})
        for bad in (dict(valid, session_id=SESSION + "/commands"), dict(valid, checkpoints={A: "a" * 64}),
                    dict(valid, checkpoints={A: "a" * 64, B: False}), dict(valid, extra="unused"), "x" * 1025):
            self.path.write_text(json.dumps(bad), encoding="utf-8")
            with self.assertRaises(SystemExit):
                probe.run(self.verify)
        self.get.assert_not_called()
        self.post.assert_not_called()

    def test_missing_player_prevents_creation(self):
        del os.environ[probe.http_setup.TOKENS[B]]
        with self.assertRaises(SystemExit):
            probe.run(self.fresh)
        self.assertFalse(self.path.exists())
        self.post.assert_not_called()

    def test_uncertain_command_is_never_retried_or_logged(self):
        def timeout(*args, **kwargs):
            if self.step == 5:
                raise TimeoutError("private-response " + SESSION)
            return self.write(*args, **kwargs)
        self.post.side_effect = timeout
        with self.assertRaises(SystemExit) as failure:
            probe.run(self.fresh)
        self.assertEqual(self.post.call_count, 8)
        self.assertEqual(self.step, 5)
        self.assertEqual(self.path.read_bytes(), b"")
        for private in ("private-response", SESSION):
            self.assertNotIn(private, str(failure.exception) + self.output.getvalue())

    def test_unchanged_player_revision_stops_before_next_choice(self):
        def repeat(*args, **kwargs):
            result = self.write(*args, **kwargs)
            if self.step == 1:
                previous = self.before[0][0]["session_revision"]
                result["session"]["session_revision"] = previous
                result["checkpoint"]["session_revision"] = previous
            return result

        self.post.side_effect = repeat
        with self.assertRaises(SystemExit):
            probe.run(self.fresh)
        self.assertEqual(self.post.call_count, 3)
        self.assertEqual(len(self.reads), 2)
        self.assertEqual(self.path.read_bytes(), b"")

    def test_malformed_command_acknowledgement_does_not_advance(self):
        def malformed(*args, **kwargs):
            result = self.write(*args, **kwargs)
            if self.step == 1:
                result["checkpoint"]["viewer_player_id"] = B
            return result
        self.post.side_effect = malformed
        with self.assertRaises(SystemExit):
            probe.run(self.fresh)
        self.assertEqual(self.post.call_count, 3)
        self.assertEqual(len(self.reads), 2)

    def test_wrong_private_offer_stops_before_that_choice(self):
        meta, data = self.before[2]
        data["projection"]["pending_decision"]["options"][0]["payload"]["player_id"] = B
        seal(meta, data)
        with self.assertRaises(SystemExit):
            probe.run(self.fresh)
        self.assertEqual(self.post.call_count, 4)

    def test_wrong_defender_proposal_never_submitted(self):
        meta, data = self.before[5]
        data["projection"]["pending_proposal"]["source_decision_request_id"] = request_id(A, 4)
        seal(meta, data)
        with self.assertRaises(SystemExit):
            probe.run(self.fresh)
        self.assertEqual(self.post.call_count, 7)

    def test_wrong_build_source_or_checkpoint_fails(self):
        self.step = 7
        for part, key, value in ((0, "engine_build_id", "other"), (0, "server_contract_version", "49.4.0"),
                                 (0, "source_hash", "9" * 64), (0, "catalog_id", "other"),
                                 (0, "ruleset_descriptor_hash", "8" * 64), (0, "session_id", "other"),
                                 (0, "visibility", self.after[A][0]["visibility"]), (1, "session_revision", 24),
                                 (1, "projection_state_hash", "7" * 64), (1, "event_cursor", "stale")):
            with self.subTest(field=key), patch.dict(self.after[B][part], {key: value}), self.assertRaises(SystemExit):
                probe.checkpoints(FIXTURE)
        self.post.assert_not_called()

    def test_b_public_proposal_is_checked_independently(self):
        self.step = 7
        for change in ("actor", "viewer", "wrong public roster", "other mission", "missing proposal", "other zone",
                       "cross-view source", "duplicate member", "missing leader", "source", "count", "copied request",
                       "different order", "foreign bodyguard", "placed leader", "pose", "oval", "circle", "hash"):
            with self.subTest(change=change):
                meta, data = self.after[B] = frame(B, 7)
                view = data["projection"]
                proposal, req = view["pending_proposal"], view["pending_decision"]
                rows = view["battlefield_view"]["authoritative"]["models_by_id"]
                if change == "actor":
                    req["actor_id"] = B
                elif change == "viewer":
                    view["viewer_player_id"] = A
                elif change == "wrong public roster":
                    view["public_army_rosters"][0]["attachment_declarations"] = []
                elif change == "other mission":
                    view["mission_setup"]["terrain_layout_id"] = "other"
                elif change == "missing proposal":
                    view["pending_proposal"] = None
                elif change == "other zone":
                    proposal["legal_deployment_zones"] = MISSION["deployment_zones"][1:]
                elif change == "cross-view source":
                    proposal["source_decision_request_id"] = request_id(A, 6)
                elif change == "duplicate member":
                    proposal["model_instance_ids"][0] = "leader"
                elif change == "missing leader":
                    proposal["component_unit_instance_ids"].remove(HARP)
                elif change == "source":
                    proposal["context"]["is_attached_rules_unit"] = False
                elif change == "count":
                    req["interaction"]["constraints"]["exact_model_count"] = 10
                elif change == "copied request":
                    req["payload"]["proposal_request"] = self.after[A][1]["projection"]["pending_proposal"]
                elif change == "different order":
                    proposal["model_instance_ids"].reverse()
                elif change == "foreign bodyguard":
                    rows["guard-2"]["unit_instance_id"] = HARP
                elif change == "placed leader":
                    rows["leader"]["pose"] = rows["defender"]["pose"]
                elif change == "pose":
                    rows["defender"]["pose"]["position"]["z_inches"] = False
                elif change == "oval":
                    rows["leader"]["geometry"]["support_shape"]["kind"] = "circle"
                elif change == "circle":
                    rows["guard-0"]["geometry"]["support_shape"]["radius_inches"] = 0
                elif change == "hash":
                    view["extra"] = 1
                if change != "hash":
                    seal(meta, data)
                with self.assertRaises(SystemExit):
                    probe.checkpoints(FIXTURE)
        self.post.assert_not_called()

    def test_verify_refuses_even_consistent_later_checkpoints(self):
        probe.run(self.fresh)
        original = self.path.read_bytes()
        for viewer in (A, B):
            with self.subTest(viewer=viewer):
                meta, data = self.after[viewer]
                with patch.dict(meta, session_revision=45), patch.dict(data, session_revision=45):
                    with self.assertRaisesRegex(SystemExit, "player checkpoint changed"):
                        probe.run(self.verify)
        self.assertEqual(self.path.read_bytes(), original)
        self.assertEqual(self.post.call_count, 9)


if __name__ == "__main__":
    unittest.main()
