"""Test only. Validate a strict Core 49.5.0 attached deployment offline by default.

--fresh-empty-loopback-19159 requires a new, verified disposable host. There is
no public session listing. Never retry a mutation. Discard the host on failure.
--verify re-reads each player's checkpoint using only authenticated player GETs.
--verify-placement reads both players' histories and the first Command phase.
--verify-commander and --verify-shadow start from the same setup receipt and
check one additional order choice, stopping at B's unanswered form request.
Append wreathed, pall or lord to either order mode to verify that exact form
and stop at A's first unanswered Movement choice.
--verify-commanderwreathedunit and --verify-shadowlordunit also check A's
selection of the attached unit and leave the Movement action unanswered.
--verify-commanderwreathedhold and --verify-shadowlordhold check A's
Remain Stationary result and stop at B's unanswered Fire Overwatch.
--verify-commanderwreatheddecline and --verify-shadowlorddecline also
check B's free decline and stop at A's unanswered Draught of Terror.
--verify-commanderwreathedpass checks A's free decline of Draught of Terror.
--verify-shadowlorduse checks A's 1 CP use on the attached unit and both effects.
Both stop at A's unanswered Shooting unit selection.
Append shooter to either of those modes to check A's attached shooter
selection and stop at the unanswered Normal Shooting option.
--verify-commanderwreathedpassnormal and --verify-shadowlordpassnormal
check the free decline, selection and Normal Shooting without attacks.
Both stop at A's unanswered Warp Surge in Charge.
--verify-commanderwreathedpasswarp and --verify-shadowlordpasswarp
also check A's free decline of Warp Surge and stop at B's unanswered
Binding Shadow at the end of A's Fight phase.
--verify-commanderwreathedpassbinding and --verify-shadowlordpassbinding
must start at the placement receipt before play. Follow both histories in
memory through B's free decline and stop at Death Denied in B's Command phase.
--verify-commanderwreathedpassdeath and --verify-shadowlordpassdeath start
at the same placement receipt, check B's three free Death Denied declines
and stop at B's unanswered Movement unit selection.
--verify-commanderwreatheddefenderunit and --verify-shadowlorddefenderunit
continue through B selecting Be'lakor and leave all five actions unanswered.
--verify-commanderwreatheddefenderhold and --verify-shadowlorddefenderhold
also check B's Remain Stationary and stop at A's unanswered Fire Overwatch.
--verify-commanderwreatheddefenderdecline and --verify-shadowlorddefenderdecline
check A's free decline and stop at B's unanswered Shooting unit selection.
--verify-commanderwreatheddefenderend and --verify-shadowlorddefenderend
check B skipping Be'lakor once and leave B's round-two order unanswered.
--verify-commanderwreathedsecondcommand and --verify-shadowlordsecondcommand
also check the opposite order in round two and B choosing Pall of Despair
or Wreathed in Shadows respectively. Leave A's Movement selection unanswered.
"""

import hashlib
import http.client
import json
import os
import re
import runpy
import secrets
import sys
import time
from dataclasses import dataclass, replace
from pathlib import Path
from types import SimpleNamespace
from urllib.parse import urlencode

HERE = Path(__file__).resolve().parent
LOCAL = HERE.parents[1] / ".local"
RUNTIME = LOCAL / "core-49.5.0"
BUILD = "warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326"
FRESH = "--fresh-empty-loopback-19159"
VERIFY = "--verify"
VERIFY_PLACEMENT = "--verify-placement"
VERIFY_COMMANDER = "--verify-commander"
VERIFY_SHADOW = "--verify-shadow"
SESSION = r"session-attached495-[a-f0-9]{32}"
CURSOR = r"[A-Za-z0-9_-]{64}"

# Reuse the direct loopback transports only. Their Standard setup, catalog,
# mission and historical build checks do not apply to this tournament game.
http_setup = SimpleNamespace(**runpy.run_path(str(HERE / "prepare_p3c_session.py")))
reader = SimpleNamespace(**runpy.run_path(str(HERE / "prepare_p4_fresh_match.py")))
# The two fixtures share the end-of-phase timing and public Overwatch contract.
p4 = SimpleNamespace(**runpy.run_path(str(HERE / "verify_p4_redeploy495.py")))
matches = reader.matches
ADMIN = http_setup.ADMIN
A, B = PLAYERS = reader.PLAYERS
ARMIES = {A: "army-alpha", B: "army-beta"}
LAYOUT = "take-and-hold-vs-purge-the-foe-layout-1"
HARP, CLAWS, ENEMY = "army-alpha:harp", "army-alpha:claws", "army-beta:belakor"
ATTACHED = "attached-unit:army-alpha:claws"
RESERVE = "select_reserve_declaration"
SELECT, PLACE = "select_deployment_unit", "submit_deployment_placement"
ORDER = "resolve_sequencing_order"
FORM = "select_faction_rule_battle_round_option"
MOVE = "select_movement_unit"
ACTION = "select_movement_action"
STRATAGEM = "use_stratagem"
SHOOTING = "select_shooting_unit"
SHOOTING_TYPE = "select_shooting_type"
DRAUGHT_DEFINITION_HASH = "2c518c24bf40be3d875266a39f8aa4a3c139f9a06e7cf0b75939f8a11fa59d6c"
WARP_SURGE_DEFINITION_HASH = "a55aeb57584ce39234c6f80c0a3bff2eb470f39102b1ddaf220365e141e62b93"
BINDING_SHADOW_DEFINITION_HASH = "b465afcfeec103c9a6893add88e7d478f0bc59a2b900dbaf3a12224cd9fc717a"
DEATH_DENIED_DEFINITION_HASH = "baaad3cb34745d7fd84680308338003e0a5d832d6116eace63174c220748f48f"
COMMAND_PROVIDERS_HASH = "c714447ff0fbb97cf4a0ef226f309081ba976832417d14703594ebabf37ca635"
ATTACHED_FORMATION_HASH = "932e526e30432391934ed7787b50e67e1baea8b836192197de8eafc453c4ae2a"
# Public, roster-specific Fights First sources for the Bodyguards and Leader.
FIGHTS_FIRST_REGISTRY_HASH = "26ec9b7c05ad3747cd18b3ab4b905bb06727e7bbf1c1ce8fd55756f7e6e2e53d"
BINDING_SHADOW_PARTICIPANT = (
    "stratagem:end-fight:1:player-a:player-b:player-b:gw-11e-phase17s-faction-stratagem-activation-2026-27:"
    "phase17s:stratagem:chaos-daemons:shadow-legion:000009979007:phase:fight"
)
BATTLE_CHOICES = (ORDER, FORM, MOVE, ACTION, p4.REACTION, STRATAGEM, SHOOTING, SHOOTING_TYPE)
COMMANDER = "faction-app:chaos-daemons:datasheet:belakor:strategic-commander"
BELAKOR_RULE = "gw-11e-chaos-daemons-datasheet-ir-2026-27:datasheet:000001148:"
SHADOW = BELAKOR_RULE + "6"
FORMS = tuple(BELAKOR_RULE + number for number in ("8", "9", "10"))
WREATHED, PALL, LORD = FORMS
FORM_MODES = {order + name: (order, source)
              for order in (VERIFY_COMMANDER, VERIFY_SHADOW)
              for name, source in (("wreathed", WREATHED), ("pall", PALL), ("lord", LORD))}
UNIT_MODES = {mode + "unit": mode for mode in (VERIFY_COMMANDER + "wreathed", VERIFY_SHADOW + "lord")}
HOLD_MODES = {mode + "hold": mode for mode in UNIT_MODES.values()}
DECLINE_MODES = {mode + "decline": mode for mode in UNIT_MODES.values()}
PASS_DRAUGHT = "--verify-commanderwreathedpass"
USE_DRAUGHT = "--verify-shadowlorduse"
DRAUGHT_MODES = {PASS_DRAUGHT: VERIFY_COMMANDER + "wreathed", USE_DRAUGHT: VERIFY_SHADOW + "lord"}
SHOOTER_MODES = {mode + "shooter": mode for mode in DRAUGHT_MODES}
NORMAL_MODES = {mode + "passnormal": mode for mode in UNIT_MODES.values()}
WARP_MODES = {mode + "passwarp": mode for mode in UNIT_MODES.values()}
BINDING_MODES = {mode + "passbinding": mode for mode in UNIT_MODES.values()}
DEATH_MODES = {mode + "passdeath": mode for mode in UNIT_MODES.values()}
DEFENDER_UNIT_MODES = {mode + "defenderunit": mode for mode in UNIT_MODES.values()}
DEFENDER_HOLD_MODES = {mode + "defenderhold": mode for mode in UNIT_MODES.values()}
DEFENDER_DECLINE_MODES = {mode + "defenderdecline": mode for mode in UNIT_MODES.values()}
DEFENDER_END_MODES = {mode + "defenderend": mode for mode in UNIT_MODES.values()}
# Each route fixes both rounds. Neither permits a paid Draught.
SECOND_COMMAND_MODES = {
    "--verify-commanderwreathedsecondcommand": (VERIFY_COMMANDER + "wreathed", VERIFY_SHADOW, PALL),
    "--verify-shadowlordsecondcommand": (VERIFY_SHADOW + "lord", VERIFY_COMMANDER, WREATHED),
}
POST_FORM_MODES = {**UNIT_MODES, **HOLD_MODES, **DECLINE_MODES, **DRAUGHT_MODES}
STEPS = ((A, reader.MISSIONS), (B, reader.MISSIONS), (A, RESERVE), (B, RESERVE),
         (B, SELECT), (B, PLACE), (A, SELECT))
FIXED = dict(mode="fixed", fixed_mission_ids=["assassination", "bring_it_down"])


def require(ok, reason):
    if not ok:
        raise SystemExit("Attached deployment failed - " + reason)


def fields(value, expected):
    return matches({key: value[key] for key in expected}, expected)


def digest(payload):
    encoded = json.dumps(payload, sort_keys=True, separators=(",", ":"), allow_nan=False)
    return hashlib.sha256(encoded.encode("utf-8")).hexdigest()


def identity():
    require(sys.flags.isolated and sys.flags.no_site and sys.dont_write_bytecode
            and sys.version_info[:3] == (3, 14, 5) and Path(sys.prefix).resolve() == RUNTIME
            and Path(sys.executable).resolve() == RUNTIME / "Scripts" / "python.exe",
            "use the prepared 49.5.0 Python with -I -B -S")
    packages = RUNTIME / "Lib" / "site-packages"
    sys.path.append(str(packages))
    import warhammer40k_core
    from warhammer40k_core.adapters.external_contract import EXTERNAL_CONTRACT_VERSION
    from warhammer40k_core.build_identity import verified_engine_build_identity

    require(Path(warhammer40k_core.__file__).resolve().is_relative_to(packages), "foreign Core")
    actual = verified_engine_build_identity()
    require(actual.build_id == BUILD and actual.resource_count == 3549
            and EXTERNAL_CONTRACT_VERSION == "49.5.0", "wrong Core build or contract")


def setup():
    from warhammer40k_core.core.ruleset_descriptor import RulesetDescriptor
    from warhammer40k_core.engine.list_validation import AttachmentDeclaration, UnitMusterSelection
    from warhammer40k_core.engine.mission_setup import MissionSetup
    from warhammer40k_core.engine.player_army_list import (
        PlayerArmyListUnit, army_muster_request_from_player_army_list, player_army_list_from_json_bytes,
    )
    from warhammer40k_core.engine.tournament import current_tournament_muster
    from warhammer40k_core.engine.wargear_selections import ModelProfileSelection
    from warhammer40k_core.rules.source_packages.warhammer_40000_11th import mfm_2026_12 as prices

    def unit(key, points, sheet, profiles):
        return PlayerArmyListUnit(declared_points=points, selection=UnitMusterSelection(
            unit_selection_id=key, datasheet_id=sheet,
            model_profile_selections=tuple(ModelProfileSelection(sheet + ":" + p, n) for p, n in profiles)))

    # December tournament data, using one catalog for both armies.
    base = current_tournament_muster("monster-mash", army_id=ARMIES[A], player_id=A)
    own = player_army_list_from_json_bytes(prices.roster_bytes("monster-mash"))
    opposing = player_army_list_from_json_bytes(prices.roster_bytes("cavalcade-shadow-bloodthirster"))
    leader = unit("harp", 60, "000001589", [("infernal-enrapturess", 1)])
    guards = unit("claws", 90, "000001142", [("alluress", 1), ("daemonettes", 9)])
    enemy, = (u for u in opposing.units if u.selection.unit_selection_id == "belakor")
    own = replace(own, units=(leader, guards), declared_total_points=150, enhancement_assignments=(),
                  detachment_selection=replace(own.detachment_selection, enhancement_ids=()),
                  attachment_declarations=(AttachmentDeclaration("harp", "claws"),),
                  warlord_selection=replace(own.warlord_selection, unit_selection_id="harp",
                                            model_profile_id="000001589:infernal-enrapturess"))
    opposing = replace(opposing, units=(enemy,), declared_total_points=enemy.declared_points,
                       detachment_selection=replace(opposing.detachment_selection, enhancement_ids=()),
                       enhancement_assignments=(), attachment_declarations=())
    requests = tuple(army_muster_request_from_player_army_list(
        catalog=base.catalog, army_list=army, army_id=ARMIES[player], player_id=player,
        points_source_package=prices.source_package()) for player, army in ((A, own), (B, opposing)))
    mission = MissionSetup.from_mission_pack(
        mission_pack=base.mission_pack, mission_pool_entry_id="mission-" + LAYOUT,
        terrain_layout_id=LAYOUT, attacker_player_id=A, defender_player_id=B,
        attacker_force_disposition_id=requests[0].force_disposition_id,
        defender_force_disposition_id=requests[1].force_disposition_id)
    return dict(
        ruleset_descriptor=RulesetDescriptor.warhammer_40000_eleventh_chapter_approved_2026_27(),
        player_ids=PLAYERS, turn_order=PLAYERS, army_catalog=base.catalog, army_muster_requests=requests,
        fixed_secondary_mission_ids=("assassination", "bring_it_down", "cleanse"),
        model_geometries=base.model_geometries, mission_setup=mission)


@dataclass(frozen=True)
class Fixture:
    session: str
    rules: str
    ruleset_id: dict
    catalog: dict
    mission: dict
    rosters: list
    members: dict
    shadow_catalog: dict

    @property
    def game(self):
        return self.session.removeprefix("session-")


def shadow_catalog(records):
    # Use the pinned public catalog, independent of anything in the session.
    # Core's Shadow Form lookup retains the last sorted record for the same
    # source and RuleIR hash when several clauses implement one ability.
    entries = {}
    for record in records:
        if record.datasheet_id != "000001148":
            continue
        ability = record.definition
        rule = ability.replay_payload["rule_ir"]
        source = rule["source_id"]
        if source in (SHADOW, *FORMS):
            require(source not in entries or entries[source]["ir_hash"] == rule["ir_hash"],
                    "ambiguous Shadow Form source")
            entries[source] = dict(record_id=record.record_id, ability_id=ability.ability_id,
                                   name=ability.name, ir_hash=rule["ir_hash"],
                                   rule_id=rule["rule_id"], clauses=rule["clauses"])
    require(set(entries) == {SHADOW, *FORMS}, "missing Shadow Form catalog entry")
    return entries


def fixture(inputs, session):
    from warhammer40k_core.engine.ability_catalog import catalog_ability_records_from_catalog
    from warhammer40k_core.engine.army_mustering import muster_army

    catalog = inputs["army_catalog"]
    requests = inputs["army_muster_requests"]
    first, second = (muster_army(catalog=catalog, request=req, model_geometries=inputs["model_geometries"])
                     for req in requests)
    formation, = first.attached_units
    require(formation.attached_unit_instance_id == ATTACHED
            and set(formation.component_unit_instance_ids) == {HARP, CLAWS}
            and formation.bodyguard_unit_instance_id == CLAWS
            and formation.leader_unit_instance_ids == (HARP,) and not second.attached_units,
            "unexpected attachment")
    members = {unit.unit_instance_id: set(unit.own_model_ids())
               for army in (first, second) for unit in army.source_units()}
    require({k: len(v) for k, v in members.items()} == {HARP: 1, CLAWS: 10, ENEMY: 1}
            and len(set.union(*members.values())) == 12, "unexpected muster membership")
    # Once formations are revealed, Core publishes all muster fields except
    # the strict roster validation switch. Check both public rosters exactly.
    rosters = [req.to_payload() for req in requests]
    for roster in rosters:
        require(roster.pop("roster_legality_required") is True, "strict roster required")
    reference = dict(catalog_id=catalog.catalog_id, source_package_id=catalog.source_package_id,
                     ruleset_id=catalog.ruleset_id.to_payload(), source_hash=digest(catalog.to_payload()))
    return Fixture(session, inputs["ruleset_descriptor"].descriptor_hash,
                   inputs["ruleset_descriptor"].ruleset_id.to_payload(), reference, inputs["mission_setup"].to_payload(),
                   rosters, members, shadow_catalog(catalog_ability_records_from_catalog(catalog)))


def creation(inputs, game):
    from warhammer40k_core.adapters import external_contract as wire
    from warhammer40k_core.engine.game_state import GameConfig

    config = GameConfig(game_id=game, private_rng_seed=secrets.token_hex(32), **inputs)
    body = dict(schema_version=wire.SESSION_CREATE_SCHEMA_VERSION, config=config.to_payload())
    sent = json.loads(json.dumps(body, allow_nan=False))
    wire.validate_external_request_payload(schema_name=wire.SESSION_CREATE_SCHEMA_NAME,
                                           payload=sent, payload_name="session create")
    restored = GameConfig.from_payload(sent["config"])
    require(restored.to_payload() == sent["config"] and not restored.allow_legacy_non_strict_rosters,
            "configuration round trip")
    return sent


def metadata(ctx, meta, viewer, state="active"):
    admin = viewer == ADMIN
    visibility = dict(role=ADMIN if admin else "player", player_id=None if admin else viewer,
                      delay_revisions=0, omniscient=admin, may_submit_decision=not admin,
                      may_mutate_lifecycle=admin)
    require(fields(meta, dict(ctx.catalog, ruleset_id=ctx.ruleset_id, rules_overlay_ids=[],
                              schema_version="session-metadata-v47-contract",
                              server_contract_version="49.5.0", engine_build_id=BUILD,
                              game_id=ctx.game, session_id=ctx.session, session_state=state,
                              ruleset_descriptor_hash=ctx.rules, visibility=visibility, terminal_reason=None))
            and type(meta["session_revision"]) is int and meta["session_revision"] >= 0
            and re.fullmatch(reader.SHA, meta["projection_state_hash"]) and meta["event_cursor"].strip()
            and (admin or meta["last_activity_at"] is None), "session or viewer mismatch")


def validate_command(envelope):
    from warhammer40k_core.adapters import external_contract as wire

    wire.validate_external_request_payload(schema_name=wire.SESSION_COMMAND_ENVELOPE_SCHEMA_NAME,
                                           payload=envelope, payload_name="command")


def command(ctx, actor, revision, submission, request_id=None):
    kind = submission["submission_kind"]
    operation = {"start_session": "start_session", "finite_option": "submit_finite_decision",
                 "parameterized_payload": "submit_parameterized_decision"}[kind]
    require((kind == "start_session") == (actor == ADMIN) == (request_id is None)
            and (kind != "parameterized_payload" or
                 (actor == B and submission["payload"]["unit_instance_id"] == ENEMY)),
            "outside the setup route")
    cid = "attached495-" + secrets.token_hex(16)
    envelope = dict(schema_version="session-command-envelope-v3-viewer-identities",
                    session_id=ctx.session, command_id=cid, expected_session_revision=revision,
                    request_id=request_id, result_id=cid + "-result" if request_id else None,
                    submission=submission)
    validate_command(envelope)
    result = http_setup.request(actor, f"/sessions/{ctx.session}/commands", envelope)
    meta = result["session"]
    metadata(ctx, meta, actor)
    require(fields(result, dict(schema_version="session-command-outcome-v47-contract",
                                command_id=cid, operation=operation, outcome_code="command_committed",
                                committed=True, accepted=True))
            and (meta["session_revision"] >= revision if actor == ADMIN else meta["session_revision"] > revision)
            and matches(result["checkpoint"], dict(
                session_revision=meta["session_revision"], event_cursor=meta["event_cursor"],
                viewer_player_id=meta["visibility"]["player_id"], visibility_role=meta["visibility"]["role"],
                projection_state_hash=meta["projection_state_hash"])), "unconfirmed command, do not retry")
    return meta


def waiting(actor, family, key):
    return dict(stage="battle" if family in BATTLE_CHOICES else "setup", status_kind="waiting_for_decision",
                actor_id=actor, decision_type=family, pending_request_id=key, message=None, payload=None)


def pending(ctx, viewer, actor, family):
    path = f"/sessions/{ctx.session}"
    meta = reader.get(viewer, path)
    metadata(ctx, meta, viewer)
    data = reader.get(viewer, path + "/projection")
    view = data["projection"]
    state_hash = meta["projection_state_hash"]
    revision = meta["session_revision"]
    require(revision > 0 and type(data["session_revision"]) is int
            and fields(data, dict(session_id=ctx.session, game_id=ctx.game, visibility_role="player",
                                  schema_version="session-projection-v10-viewer-identities", session_revision=revision,
                                  event_cursor=meta["event_cursor"], projection_state_hash=state_hash))
            and fields(view, dict(projection_schema="game-view-v14-viewer-identities", viewer_role="player",
                                  viewer_player_id=viewer, game_id=ctx.game,
                                  stage="battle" if family in BATTLE_CHOICES else "setup",
                                  player_ids=list(PLAYERS),
                                  mission_setup=ctx.mission, projection_state_hash=state_hash,
                                  rules_catalog=dict(ctx.catalog, projection_schema="rules-catalog-view-v2")))
            and state_hash == digest({k: v for k, v in view.items() if k != "projection_state_hash"}),
            "stale or foreign projection")
    req = view["pending_decision"]
    require(req and req["schema_version"] == "decision-request-view-v6-viewer-identities"
            and req["actor_id"] == actor and req["decision_type"] == family
            and req["is_parameterized"] is (family in (PLACE, p4.REACTION))
            and re.fullmatch("view-request-" + reader.SHA, req["request_id"])
            and matches(meta["lifecycle_status"], waiting(actor, family, req["request_id"])),
            "unexpected pending decision")
    return meta, view


def board(ctx, view, placed, attached=(), phase="command", *, active=A, battle_round=1):
    stage = (dict(current_setup_step=None, active_player_id=active, current_battle_phase=phase,
                  battle_round=battle_round) if attached else
             dict(current_setup_step="deploy_armies", active_player_id=None, current_battle_phase=None, battle_round=0))
    missions = [dict(FIXED, player_id=p, hidden=False, selected=True) for p in PLAYERS]
    require(type(view["battle_round"]) is int
            and fields(view, dict(stage, nested_interaction_requests=[], public_army_rosters=ctx.rosters,
                                  public_secondary_mission_choices=missions)), "wrong phase or public rosters")
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(set(rows) == set.union(*ctx.members.values()), "wrong battlefield membership")
    poses = {m["model_instance_id"]: m["pose"]["position"] for m in attached}
    for component, models in ctx.members.items():
        owner = B if component == ENEMY else A
        for model in models:
            row = rows[model]
            position = dict(x=40.8, y=2.4) if placed and owner == B else poses.get(model)
            pose = (dict(position=dict(x_inches=position["x"], y_inches=position["y"], z_inches=0),
                         facing_degrees=0) if position else None)
            require(fields(row, dict(entity_kind="model", model_instance_id=model, owner_player_id=owner,
                                     unit_instance_id=component, rules_unit_instance_id=ENEMY if owner == B else ATTACHED,
                                     state="placed" if pose else "undeployed", pose=pose,
                                     state_context=dict(transport_unit_instance_id=None, reserve_kind=None))),
                    "wrong deployment state or physical component")
            shape = row["geometry"]["support_shape"]
            support = (dict(kind="ellipse", length_inches=60 / 25.4, width_inches=35.5 / 25.4, radius_inches=None)
                       if component == HARP else dict(kind="circle", length_inches=None, width_inches=None,
                                                     radius_inches=(50 if owner == B else 12.5) / 25.4))
            require(fields(shape, support), "wrong base geometry")


def deployment(ctx, view, previous=None):
    req = view["pending_decision"]
    actor = req["actor_id"]
    board(ctx, view, placed=actor == A)
    rule = ATTACHED if actor == A else ENEMY
    components = {HARP, CLAWS} if actor == A else {ENEMY}
    members = set.union(*(ctx.members[k] for k in components))
    zone, = (z for z in ctx.mission["deployment_zones"] if z["player_id"] == actor)
    mission = {k: ctx.mission[k] for k in ("mission_pack_id", "deployment_map_id", "terrain_layout_id")}
    context = dict(mission, game_id=ctx.game, player_id=actor, setup_step="deploy_armies",
                   ruleset_descriptor_hash=ctx.rules, deployment_zone_ids=[zone["deployment_zone_id"]])
    option, = req["options"]
    ui = req["interaction"]
    constraints = ui["constraints"]
    require(ui["schema_version"] == "interaction-descriptor-v2-variants"
            and constraints["candidate_option_ids"] == [option["option_id"]], "wrong deployment interaction")
    if req["decision_type"] == SELECT:
        source = option["payload"]
        require(view["pending_proposal"] is None and option["option_id"] == "deploy:" + rule
                and source["submission_kind"] == SELECT and source["is_attached_rules_unit"] is (actor == A)
                and matches(req["payload"], dict(context, deployment_order_policy="defender_first_alternating",
                                                  deployment_zones=[zone])), "wrong deployment selection")
    else:
        source = view["pending_proposal"]
        require(req["decision_type"] == PLACE and option["option_id"] == "submit_parameterized_payload"
                and option["payload"] == dict(submission_kind="parameterized")
                and matches(req["payload"], dict(proposal_request=source))
                and fields(source, dict(request_id=req["request_id"], actor_id=actor, decision_type=PLACE,
                                         proposal_kind="deployment_placement", placement_kind="deployment",
                                         source_id=ctx.mission["source_id"], mission_setup=ctx.mission,
                                         legal_deployment_zones=[zone], context=dict(
                                             source_rule_id="core_rules_deploy_armies", is_attached_rules_unit=actor == A)))
                and re.fullmatch("view-request-" + reader.SHA, source["source_decision_request_id"])
                and source["source_decision_request_id"] != req["request_id"]
                and re.fullmatch("view-result-" + reader.SHA, source["source_decision_result_id"]),
                "wrong placement proposal")
        count = len(members)
        require(fields(ui, dict(interaction_kind="multi_model_placement", submission_kind="parameterized",
                                selected_entity_ids=[rule], required_inputs=["model_poses"],
                                proposal_kind="deployment_placement"))
                and fields(constraints, dict(exact_model_count=count, minimum_selections=count,
                                             maximum_selections=count, placement_kinds=["deployment"]))
                and fields(view["battlefield_view"]["interaction"], dict(
                    request_id=req["request_id"], selected_or_acting_entity_ids=[rule])),
                "wrong placement interaction")
        if previous is not None:
            selected = previous["options"][0]["payload"]
            require(source["source_decision_request_id"] == previous["request_id"]
                    and all(source[k] == selected[k] for k in ("component_unit_instance_ids", "model_instance_ids")),
                    "placement changed since selection")
    require(fields(source, dict(context, unit_instance_id=rule))
            and sorted(source["component_unit_instance_ids"]) == sorted(components)
            and sorted(source["model_instance_ids"]) == sorted(members), "deployment membership")
    return source


def model_placement(owner, unit, model, x, y):
    return dict(army_id=ARMIES[owner], player_id=owner, unit_instance_id=unit, model_instance_id=model,
                pose=dict(position=dict(x=x, y=y, z=0.0), facing=dict(degrees=0.0)))


def defender_placement(proposal):
    require(proposal["player_id"] == B and proposal["unit_instance_id"] == ENEMY, "only B may place")
    model, = proposal["model_instance_ids"]
    payload = {k: proposal[k] for k in ("proposal_kind", "game_id", "ruleset_descriptor_hash",
               "setup_step", "player_id", "unit_instance_id", "placement_kind", "context")}
    payload.update(proposal_request_id=proposal["request_id"],
                   model_placements=[model_placement(B, ENEMY, model, 40.8, 2.4)])
    return dict(submission_kind="parameterized_payload", payload=payload)


def private_choice(ctx, view):
    req = view["pending_decision"]
    missions = req["decision_type"] == reader.MISSIONS
    expected = reader.FIXED if missions else "complete_reserve_declarations"
    option, = (item for item in req["options"] if item["option_id"] == expected)
    require(view["pending_proposal"] is None and req["payload"]["secret"] is True, "wrong private choice")
    if missions:
        require(view["current_setup_step"] == reader.MISSIONS and matches(option["payload"], FIXED)
                and fields(req["payload"], dict(game_id=ctx.game, setup_step=reader.MISSIONS, fixed_choices_required=2)),
                "wrong Fixed missions")
    else:
        context = dict(game_id=ctx.game, player_id=req["actor_id"], setup_step="declare_battle_formations",
                       ruleset_descriptor_hash=ctx.rules, current_strategic_reserves_points=0)
        require(view["current_setup_step"] == context["setup_step"]
                and fields(req["payload"]["reserve_declaration_request"], dict(
                    context, request_id=req["request_id"], decision_type=RESERVE, actor_id=req["actor_id"]))
                and fields(option["payload"], dict(context, submission_kind=RESERVE, action_kind=expected,
                                                   reserve_kind=None, unit_instance_id=None, points_after_declaration=0)),
                "wrong reserve declaration")
    return option["option_id"]


def physical_board(ctx, view, attached=()):
    defender, = ctx.members[ENEMY]
    expected = []
    if attached:
        expected.append(dict(army_id=ARMIES[A], player_id=A, unit_placements=[
            dict(army_id=ARMIES[A], player_id=A, unit_instance_id=component,
                 model_placements=[m for m in attached if m["unit_instance_id"] == component])
            for component in (CLAWS, HARP)]))
    expected.append(dict(army_id=ARMIES[B], player_id=B, unit_placements=[
        dict(army_id=ARMIES[B], player_id=B, unit_instance_id=ENEMY,
             model_placements=[model_placement(B, ENEMY, defender, 40.8, 2.4)])]))
    state = view["battlefield_state"]
    require(state["battlefield_id"].strip() and state["battlefield_id"] == view["battlefield_view"]["battlefield_id"]
            and state["removed_model_ids"] == [] and matches(state["placed_armies"], expected),
            "wrong physical units or model placements")


def deployment_digest(ctx, view, issued):
    # Bind the precise viewer-issued order and both representations of the unchanged defender.
    defender, = ctx.members[ENEMY]
    state = view["battlefield_state"]
    row = view["battlefield_view"]["authoritative"]["models_by_id"][defender]
    return digest([issued, state["battlefield_id"], state["placed_armies"][-1], row])


def checkpoints(ctx, selection=None, committed=None):
    # Both viewers receive the public proposal. Never use A's request ID as
    # B's authority or compare player revisions. Each cursor stays with its viewer.
    checks = {}
    baseline = {}
    public = []
    aliases = []
    for viewer in PLAYERS:
        meta, view = pending(ctx, viewer, A, PLACE)
        if viewer == A and committed is not None:
            require(matches(meta, committed), "unexpected checkpoint after selection")
        proposal = deployment(ctx, view, selection if viewer == A else None)
        physical_board(ctx, view)
        command_points(view)
        local = ("request_id", "source_decision_request_id", "source_decision_result_id")
        aliases.append({proposal[k] for k in local} | {meta["event_cursor"]})
        public.append({k: v for k, v in proposal.items() if k not in local})
        checks[viewer] = digest(meta)  # Includes the validated hash of the entire viewer projection.
        require(re.fullmatch(CURSOR, meta["event_cursor"]), "invalid checkpoint cursor")
        baseline[viewer] = dict(revision=meta["session_revision"], cursor=meta["event_cursor"],
                                projection=meta["projection_state_hash"],
                                deployment=deployment_digest(ctx, view, reader.decision(view["pending_decision"])))
    require(matches(*public) and aliases[0].isdisjoint(aliases[1]), "inconsistent player proposals")
    return dict(session_id=ctx.session, checkpoints=checks, baseline=baseline)


PLACEMENT_EVENTS = (
    "decision_recorded", "deployment_unit_placed", "battlefield_models_placed",
    "setup_step_completed", "setup_step_completed", "setup_step_completed",
    "primary_turn_start_evidence_recorded", "setup_completion_gate_passed", "battle_started",
    "setup_step_completed", "timing_window_opened", "decision_requested", "battle_round_start_faction_rule_requested",
)


ORDER_EVENTS = {
    VERIFY_PLACEMENT: (),
    VERIFY_COMMANDER: ("decision_recorded", "command_points_gained", "decision_requested",
                       "battle_round_start_faction_rule_requested"),
    VERIFY_SHADOW: ("decision_recorded", "decision_requested", "battle_round_start_faction_rule_requested"),
}


FORM_EVENTS = ("decision_recorded", "rule_execution_aura_evaluated", "rule_execution_aura_evaluated",
               "catalog_shadow_form_selected")
COMMAND_EVENTS = (
    "timing_window_resolved", "timing_window_opened", "timing_window_resolved",
    "objective_marker_phase_start_proximity_snapshot", "timing_window_opened", "timing_window_resolved",
    "command_phase_start_synchronous_hooks_completed", "command_phase_start_effect_pass_completed",
    "command_phase_start_boundary_completed", "command_points_gained", "command_points_gained",
    "command_step_started", "command_phase_scoring_hooks_resolved", "battle_shock_step_snapshot_created",
    "battle_shock_step_completed", "timing_window_opened", "timing_window_resolved",
    "end_boundary_objective_control_determined", "timing_window_opened", "timing_window_resolved",
    "battle_phase_completed", "timing_window_opened", "timing_window_resolved",
    "objective_marker_phase_start_proximity_snapshot", "movement_phase_entered", "decision_requested",
)
UNIT_EVENTS = ("decision_recorded", "movement_unit_selected", "decision_requested")
HOLD_EVENTS = ("decision_recorded", "movement_activation_completed", "move_units_completed",
               "end_boundary_objective_control_determined", "timing_window_opened", "reaction_window_opened",
               "decision_requested")
OVERWATCH_DECLINE_EVENTS = (
    "decision_recorded", "stratagem_window_declined", "reaction_window_resolved", "reaction_parent_resumed",
    "timing_window_resolved", "battle_phase_completed", "objective_marker_phase_start_proximity_snapshot",
    "timing_window_opened", "timing_window_resolved", "decision_requested",
)
DECLINE_EVENTS = OVERWATCH_DECLINE_EVENTS + ("active_shooting_phase_stratagem_window_opened",)
DRAUGHT_EVENTS = {
    PASS_DRAUGHT: ("decision_recorded", "stratagem_window_declined", "decision_requested"),
    USE_DRAUGHT: ("decision_recorded", "command_points_spent", "stratagem_used", "rule_execution_target_bound",
                  "rule_execution_effect_applied", "rule_execution_effect_applied", "decision_requested"),
}
SHOOTER_EVENTS = ("decision_recorded", "shooting_unit_selected", "decision_requested",
                  "shooting_type_selection_requested")
NORMAL_EVENTS = (
    "decision_recorded", "shooting_type_selected", "shooting_without_attacks_completed",
    "shooting_phase_completed", "end_boundary_objective_control_determined",
    "timing_window_opened", "timing_window_resolved", "battle_phase_completed",
    "timing_window_opened", "timing_window_resolved", "objective_marker_phase_start_proximity_snapshot",
    "decision_requested",
)
FIGHT_STEPS = ("fight_phase_started", "pile_in_step_completed", "fight_step_completed", "consolidate_step_completed")
WARP_EVENTS = (
    "decision_recorded", "stratagem_window_declined", "charge_phase_completed",
    "end_boundary_objective_control_determined", "timing_window_opened", "timing_window_resolved",
    "battle_phase_completed", "objective_marker_phase_start_proximity_snapshot",
    "timing_window_opened", "timing_window_resolved", *FIGHT_STEPS,
    "end_boundary_objective_control_determined", "timing_window_opened",
    "decision_requested", "end_fight_stratagem_requested",
)
BINDING_END = (
    "decision_recorded", "stratagem_window_declined", "fight_phase_completed", "timing_window_resolved",
    "end_boundary_objective_control_determined", "timing_window_opened",
)
BINDING_COMMAND = (
    "timing_window_resolved", "primary_turn_start_evidence_recorded", "battle_phase_completed",
    "timing_window_opened", "timing_window_resolved", "objective_marker_phase_start_proximity_snapshot",
    "timing_window_opened", "timing_window_resolved", "command_phase_start_synchronous_hooks_completed",
    "command_phase_start_effect_pass_completed", "command_phase_start_boundary_completed",
    "command_points_gained", "command_points_gained", "command_step_started", "command_phase_scoring_hooks_resolved",
    "decision_requested", "command_phase_stratagem_requested",
)
DEATH_EVENTS = (
    "decision_recorded", "stratagem_window_declined", "decision_requested",
    "decision_recorded", "stratagem_window_declined", "battle_shock_step_snapshot_created",
    "battle_shock_step_completed", "timing_window_opened", "timing_window_resolved", "decision_requested",
    "decision_recorded", "stratagem_window_declined", "end_boundary_objective_control_determined",
    "timing_window_opened", "timing_window_resolved", "battle_phase_completed",
    "timing_window_opened", "timing_window_resolved", "objective_marker_phase_start_proximity_snapshot",
    "movement_phase_entered", "decision_requested",
)


def binding_events(viewer):
    private = ("primary_scoring_commit_checkpoint_recorded",) if viewer == A else ()
    return BINDING_END + private + BINDING_COMMAND


def defender_end_events(viewer):
    private = ("primary_scoring_commit_checkpoint_recorded",) if viewer == B else ()
    return (
        "decision_recorded", "shooting_phase_completion_declared", "shooting_phase_completed",
        "end_boundary_objective_control_determined", "timing_window_opened", "timing_window_resolved",
        "battle_phase_completed", "timing_window_opened", "timing_window_resolved",
        "objective_marker_phase_start_proximity_snapshot", "charge_phase_completed",
        "end_boundary_objective_control_determined", "timing_window_opened", "timing_window_resolved",
        "battle_phase_completed", "objective_marker_phase_start_proximity_snapshot",
        "timing_window_opened", "timing_window_resolved", *FIGHT_STEPS,
        "end_boundary_objective_control_determined", "timing_window_opened", "fight_phase_completed",
        "timing_window_resolved", "end_boundary_objective_control_determined", "timing_window_opened",
        *private, "timing_window_resolved", "timing_window_opened", "timing_window_resolved",
        "primary_turn_start_evidence_recorded", "battle_phase_completed", "timing_window_opened",
        "decision_requested", "battle_round_start_faction_rule_requested",
    )


def scoring_checkpoint(ctx, event, control):
    checkpoint = event["checkpoint"]
    turn = dict(game_id=ctx.game, battle_round=1, phase="command")
    require(event["scoring_player_id"] == A and event["scoring_boundary_kind"] == "ordinary"
            and control["record_ids"] == [event["objective_control_record_id"]]
            and fields(checkpoint, dict(turn, player_id=A, active_player_id=A, boundary_kind="primary_scoring_commit",
                                        schema_version="primary-mission-boundary-checkpoint-v1"))
            and type(checkpoint["battle_round"]) is int, "wrong private scoring checkpoint")


HISTORY_ERROR = "incomplete or unexpected placement history"


def history_page(ctx, viewer, start, remaining, seen):
    query = urlencode(dict(cursor=start["cursor"], limit=500))
    delta = reader.get(viewer, f"/sessions/{ctx.session}/events?{query}")
    fixed = dict(schema_version="event-delta-v6-viewer-identities", session_id=ctx.session,
                 game_id=ctx.game, visibility_role="player", supplied_cursor=start["cursor"],
                 from_revision=start["revision"], has_more=False, resync_required=False,
                 resync_reason=None, command_id=None)
    require(isinstance(delta, dict) and set(delta) == {
        *fixed, "events", "next_cursor", "to_revision", "projection_state_hash",
        "retention_limit", "revision_retention_limit",
    } and fields(delta, fixed), HISTORY_ERROR)
    events = delta["events"]
    limits = delta["retention_limit"], delta["revision_retention_limit"]
    end = dict(revision=delta["to_revision"], cursor=delta["next_cursor"],
               projection=delta["projection_state_hash"], limits=limits)
    require(type(delta["from_revision"]) is type(end["revision"]) is int
            and all(type(n) is int and n > 0 for n in limits)
            and ("limits" not in start or limits == start["limits"])
            and isinstance(end["cursor"], str) and re.fullmatch(CURSOR, end["cursor"])
            and isinstance(end["projection"], str) and re.fullmatch(reader.SHA, end["projection"])
            and isinstance(events, list) and len(events) == end["revision"] - start["revision"] <= min(500, *limits)
            and all(isinstance(e, dict) and set(e) == {"event_id", "event_type", "payload", "sequence_number"}
                    and isinstance(e["event_id"], str) and re.fullmatch("view-event-" + reader.SHA, e["event_id"])
                    and isinstance(e["payload"], dict)
                    and type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, start["revision"] + 1))
            and tuple(e["event_type"] for e in events) == remaining[:len(events)], HISTORY_ERROR)
    if events:
        aliases = {end["cursor"], *(e["event_id"] for e in events)}
        require(len(aliases) == len(events) + 1 and seen.isdisjoint(aliases), HISTORY_ERROR)
        seen.update(aliases)
    else:
        require(end["cursor"] == start["cursor"] and end["projection"] == start["projection"], HISTORY_ERROR)
    return events, end


def collect_history(ctx, baseline, expected):
    # Each authenticated player advances independently. Never persist private pages
    # or fetch a second view from the game client. No input or background thread.
    deadline = time.monotonic() + 33 * 60
    seen = {baseline[p]["cursor"] for p in PLAYERS}
    # Core hashes the viewer identity too. Keep earlier pages in this check
    # even when the next poll overwrites a player's latest checkpoint.
    owners = {baseline[p]["projection"]: p for p in PLAYERS}
    require(len(seen) == len(owners) == len(PLAYERS) and all(expected[p] for p in PLAYERS), HISTORY_ERROR)
    parts = {p: ([], baseline[p]) for p in PLAYERS}
    while True:
        complete = True
        for viewer in PLAYERS:
            events, start = parts[viewer]
            remaining = expected[viewer][len(events):]
            if not remaining:
                continue
            # Leave room for reader.get's 30-second loopback timeout.
            require(time.monotonic() + 30 <= deadline, "attached history timed out")
            page, end = history_page(ctx, viewer, start, remaining, seen)
            require(owners.setdefault(end["projection"], viewer) == viewer, HISTORY_ERROR)
            events.extend(page)
            parts[viewer] = events, end
            if len(page) != len(remaining):
                complete = False
        if complete:
            require(time.monotonic() <= deadline, "attached history timed out")
            return parts
        time.sleep(3)


def history_events(ctx, viewer, old, meta, expected_types, collected=None):
    # pending() has already authenticated this player's final projection and hash.
    if collected is None:
        events, end = history_page(ctx, viewer, old, expected_types, {old["cursor"]})
    else:
        events, end = collected[viewer]
    require(tuple(event["event_type"] for event in events) == expected_types
            and end["revision"] == old["revision"] + len(events)
            and fields(meta, dict(session_revision=end["revision"], event_cursor=end["cursor"],
                                  projection_state_hash=end["projection"])), HISTORY_ERROR)
    return events


def command_phase_events(viewer):
    events = COMMAND_EVENTS
    if viewer == A:
        index = events.index("battle_phase_completed")
        events = events[:index] + ("primary_scoring_commit_checkpoint_recorded",) + events[index:]
    return events


def command_events(viewer, order):
    deferred = ("command_points_gained",) if order == VERIFY_SHADOW else ()
    return FORM_EVENTS + deferred + command_phase_events(viewer)


def placement_events(viewer, order, form, mode, *, shooter, normal, warp, binding=False, death=False,
                     defender=False, defender_hold=False, defender_decline=False, defender_end=False,
                     second_order=None):
    expected_types = PLACEMENT_EVENTS + ORDER_EVENTS[order]
    if form:
        expected_types += command_events(viewer, order)
        if mode in POST_FORM_MODES:
            expected_types += UNIT_EVENTS
        if mode in HOLD_MODES or mode in DECLINE_MODES or mode in DRAUGHT_MODES:
            expected_types += HOLD_EVENTS
        if mode in DECLINE_MODES or mode in DRAUGHT_MODES:
            expected_types += DECLINE_EVENTS
        if mode in DRAUGHT_MODES:
            expected_types += DRAUGHT_EVENTS[mode]
            if shooter:
                expected_types += SHOOTER_EVENTS
            if normal:
                expected_types += NORMAL_EVENTS
            if warp:
                expected_types += WARP_EVENTS
            if binding:
                expected_types += binding_events(viewer)
            if death:
                expected_types += DEATH_EVENTS
            if defender:
                expected_types += UNIT_EVENTS
            if defender_hold:
                expected_types += HOLD_EVENTS
            if defender_decline:
                expected_types += OVERWATCH_DECLINE_EVENTS
            if defender_end:
                expected_types += defender_end_events(viewer)
            if second_order:
                expected_types += ORDER_EVENTS[second_order] + command_events(viewer, second_order)
    return expected_types


def placement_history(ctx, viewer, old, meta, expected_types, collected=None):
    events = history_events(ctx, viewer, old, meta, expected_types, collected)
    private_kind = "primary_scoring_commit_checkpoint_recorded"
    private_index = expected_types.index(private_kind) if private_kind in expected_types else None
    payloads = [event["payload"] for event in events]
    if viewer == A and private_index is not None:
        # Strip only A's Command checkpoint. The later end-turn checkpoint
        # belongs between that turn's opening and resolution events.
        control = payloads[expected_types.index("end_boundary_objective_control_determined")]
        scoring_checkpoint(ctx, payloads.pop(private_index), control)
    return payloads, [event["event_id"] for event in events]


def reviewed_placements(ctx, proposal):
    # The two prescribed rows follow the issued order, including the Leader last.
    models = proposal["model_instance_ids"]
    require(len(models) == 11 and set(models[:10]) == ctx.members[CLAWS] and {models[-1]} == ctx.members[HARP],
            "unexpected attached deployment order")
    positions = [(x, y) for y in (55, 56.06) for x in (27, 28.1, 29.2, 30.3, 31.4)]
    return [model_placement(A, CLAWS, model, x, y) for model, (x, y) in zip(models[:10], positions, strict=True)] + [
        model_placement(A, HARP, models[-1], 25, 55)]


def recorded_placement(ctx, view, history, phase, *, active=A, battle_round=1):
    record, effect, placed = history[:3]
    issued, result = record["request"], record["result"]
    proposal = issued["payload"]["proposal_request"]
    key = issued["request_id"]
    require(issued["decision_type"] == PLACE and issued["actor_id"] == A
            and proposal["request_id"] == key and proposal["unit_instance_id"] == ATTACHED
            and re.fullmatch("view-record-" + reader.SHA, record["record_id"])
            and re.fullmatch("view-result-" + reader.SHA, result["result_id"])
            and result["result_id"] != proposal["source_decision_result_id"]
            and fields(result, dict(actor_id=A, decision_type=PLACE, request_id=key,
                                    selected_option_id=reader.SUBMIT)), "wrong placement record")
    attached = reviewed_placements(ctx, proposal)
    expected = dict(proposal_request_id=key, proposal_kind="deployment_placement", game_id=ctx.game,
                    ruleset_descriptor_hash=ctx.rules, setup_step="deploy_armies", player_id=A,
                    unit_instance_id=ATTACHED, placement_kind="deployment", model_placements=attached,
                    context=dict(source_rule_id="core_rules_deploy_armies", is_attached_rules_unit=True))
    common = dict(game_id=ctx.game, setup_step="deploy_armies", battlefield_id=view["battlefield_view"]["battlefield_id"],
                  placement_kind="deployment", placed_model_count=11)
    resolution = effect["resolution"]
    require(matches(result["payload"], expected) and matches(resolution["proposal"], expected)
            and resolution["is_valid"] is True and resolution["violations"] == []
            and resolution["coherency_result"]["status"] == "coherent"
            and fields(effect, dict(common, source_decision_record_id=record["record_id"], player_id=A,
                                    unit_instance_id=ATTACHED, deployment_order_policy="defender_first_alternating"))
            and fields(placed, common) and type(effect["placed_model_count"]) is type(placed["placed_model_count"]) is int,
            "wrong submitted or resolved placement")
    batch = placed["transition_batch"]
    source = batch["placements"][0]["source_event_id"]
    transitions = [dict(model_instance_id=m["model_instance_id"], pose=m["pose"], placement_kind="deployment",
                        source_event_id=source, source_step="deploy_armies", source_phase=None,
                        source_rule_id="core_rules_deploy_armies") for m in attached]
    require(re.fullmatch("view-event-" + reader.SHA, source)
            and matches(batch, dict(placements=transitions, displacements=[], removals=[]))
            and matches(resolution["transition_batch"], batch), "wrong placement transitions")
    physical_board(ctx, view, attached)
    board(ctx, view, placed=True, attached=attached, phase=phase, active=active, battle_round=battle_round)
    return attached


def expected_gain(player, number, source_id, kind, *, battle_round=1):
    source = dict(battle_round=battle_round, player_id=player, source_id=source_id, source_kind=kind)
    transaction = dict(source, amount=1, cap_exempt=kind == "command_phase_start",
                       transaction_id=f"command-point:{player}:round-{battle_round:02d}:{number:06d}")
    return dict(source, status="applied", requested_amount=1, applied_amount=1,
                capped_reason=None, transaction=transaction)


def command_points(view, gains=(), command=(), spend=None, *, next_gains=(), second_gains=()):
    ledger = [dict(player_id=p, command_points=0, transactions=[]) for p in PLAYERS]
    if gains:
        gain, = gains
        expected = expected_gain(B, 1, COMMANDER, "other")
        require(digest(gain) == digest(expected), "wrong Strategic Commander gain")
        ledger[1].update(command_points=1, transactions=[expected["transaction"]])
    if command:
        # The two standard gains must be the exact prefix of Core's Command step.
        source = f"gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-{A}"
        standard = [expected_gain(p, i, source, "command_phase_start") for i, p in enumerate(PLAYERS, 1)]
        index = COMMAND_EVENTS.index("command_step_started")
        anchor = dict(game_id=view["game_id"], battle_round=1, active_player_id=A, phase="command",
                      command_point_gains=standard)
        require(len(gains) == 1 and digest(command[index - 2:index + 1]) == digest([*standard, anchor]),
                "wrong Command step gains")
        for row, gain in zip(ledger, standard, strict=True):
            row["command_points"] += 1
            row["transactions"].append(gain["transaction"])
        scores = [dict(player_id=p, victory_points=0, transactions=[]) for p in PLAYERS]
        require(digest(view["public_victory_point_ledgers"]) == digest(scores), "unexpected score change")
    if spend is not None:
        ledger[0]["command_points"] -= 1
        ledger[0]["transactions"].append(spend)
    if next_gains:
        for row, gain in zip(ledger, next_gains, strict=True):
            row["command_points"] += 1
            row["transactions"].append(gain["transaction"])
    for gain in second_gains:
        row = ledger[PLAYERS.index(gain["player_id"])]
        row["command_points"] += 1
        row["transactions"].append(gain["transaction"])
    # Unlike pose coordinates, CP, quantities and rounds must be JSON integers.
    require(digest(view["public_command_point_ledgers"]) == digest(ledger), "wrong command point history")


def round_request(ctx, history, family, *, battle_round=1):
    req, notice = history[-2:]
    key = req["request_id"]
    require(re.fullmatch("view-request-" + reader.SHA, key)
            and req["decision_type"] == family and req["actor_id"] == B
            and type(notice["battle_round"]) is int
            and matches(notice, dict(actor_id=B, decision_type=family, request_id=key, game_id=ctx.game,
                                     battle_round=battle_round)), "wrong round-start request")
    return req


def sequencing(ctx, history):
    req = round_request(ctx, history, ORDER)
    start = history[PLACEMENT_EVENTS.index("battle_started")]
    window = history[-3]["timing_window"]
    descriptor = dict(descriptor_id=f"timing-window:{ctx.game}:round-01:battle-round:start:descriptor",
                      source_rule_id="core-rules-lifecycle-timing", source_step="battle_round",
                      trigger_kind="start_battle_round", phase=None, metadata=None)
    require(fields(start, dict(game_id=ctx.game, ruleset_descriptor_hash=ctx.rules, active_player_id=A,
                               battle_round=1, first_battle_phase="command", turn_order=list(PLAYERS)))
            and type(start["battle_round"]) is type(window["battle_round"]) is int
            and history[-3]["resolution_order"] == []
            and re.fullmatch("view-window-" + reader.SHA, window["window_id"])
            and matches(window, dict(window_id=window["window_id"], game_id=ctx.game, battle_round=1,
                                     active_player_id=A, phase=None, trigger_event_id=None, descriptor=descriptor)),
            "wrong opening timing window")
    return sequencing_order(ctx, req, window, 1)


def sequencing_order(ctx, req, window, number):
    conflict = dict(conflict_id=f"timing-batch:battle-round-start:{ctx.game}:{number}:generation-0:tier-2",
                    game_id=ctx.game, active_player_id=A, player_ids=list(PLAYERS), timing_window=window,
                    sequence_exception_source_id=None)
    defender, = ctx.members[ENEMY]
    common = dict(player_id=B, label=None, origin="player", requirement="mandatory", secret=False)
    participants = [
        dict(common, participant_id=f"{COMMANDER}:{B}:{defender}:round:{number}", source_rule_id=COMMANDER,
             payload=dict(battle_round=number, source_model_id=defender)),
        dict(common, participant_id=f"{SHADOW}:{ctx.shadow_catalog[SHADOW]['record_id']}:{ENEMY}",
             source_rule_id=SHADOW, payload=None),
    ]
    payload = dict(secret=False, sequencing_model="select_next_participant", previously_selected_participant_ids=[],
                   sequencing_source_rule_id="gw-11e-core-sequencing:rules-sequencing", eligible_tier=2,
                   sequencing_conflict=conflict, participants=participants)
    require(digest(req["payload"]) == digest(payload), "wrong sequencing window or participants")
    ids = [item["participant_id"] for item in participants]
    options = [dict(option_id="next:" + item, label=item, payload=dict(
        deciding_player_id=B, previously_selected_participant_ids=[], remaining_participant_ids=ids,
        selected_participant_id=item, timing_window=window, sequencing_conflict_id=conflict["conflict_id"]))
        for item in ids]
    require(set(req) == {"request_id", "actor_id", "decision_type", "payload", "options"}
            and digest(req["options"]) == digest(options), "wrong sequencing options")
    return req


def recorded_choice(record, issued, option, reason):
    result = record["result"]
    expected = dict(actor_id=issued["actor_id"], decision_type=issued["decision_type"], request_id=issued["request_id"],
                    result_id=result["result_id"], selected_option_id=option["option_id"], payload=option["payload"])
    require(re.fullmatch("view-record-" + reader.SHA, record["record_id"])
            and re.fullmatch("view-result-" + reader.SHA, result["result_id"])
            and digest(record["request"]) == digest(issued) and digest(result) == digest(expected), reason)
    return result


def recorded_order(ctx, order, history, mode, *, battle_round=1):
    source = COMMANDER if mode == VERIFY_COMMANDER else SHADOW
    participant, = (p for p in order["payload"]["participants"] if p["source_rule_id"] == source)
    option, = (o for o in order["options"] if o["payload"]["selected_participant_id"] == participant["participant_id"])
    recorded_choice(history[0], order, option, "wrong recorded sequencing choice")
    return shadow_request(ctx, history, battle_round=battle_round)


def shadow_request(ctx, history, *, battle_round=1):
    form = round_request(ctx, history, FORM, battle_round=battle_round)
    common = dict(submission_kind="catalog_shadow_form_selection", hook_id="catalog-ir:shadow-form-choice",
                  battle_round=battle_round, source_unit_instance_id=ENEMY)
    options = []
    for rule in FORMS:
        entry = ctx.shadow_catalog[rule]
        options.append(dict(option_id="catalog-shadow-form:" + digest(rule)[:16], label=entry["name"],
                            payload=dict(common, selected_shadow_form_source_id=rule,
                                         selected_shadow_form_rule_ir_hash=entry["ir_hash"],
                                         selected_catalog_record_id=entry["record_id"],
                                         selected_ability_id=entry["ability_id"])))
    options.sort(key=lambda item: item["option_id"])
    shadow = ctx.shadow_catalog[SHADOW]
    payload = dict(common, active_player_id=A, player_id=B, game_id=ctx.game, phase="command",
                   catalog_record_id=shadow["record_id"], source_ability_id=shadow["ability_id"],
                   source_rule_id=SHADOW, source_rule_ir_hash=shadow["ir_hash"],
                   available_shadow_form_source_ids=[o["payload"]["selected_shadow_form_source_id"] for o in options])
    require(set(form) == {"request_id", "actor_id", "decision_type", "payload", "options"}
            and digest(form["payload"]) == digest(payload) and digest(form["options"]) == digest(options),
            "wrong Shadow Form request")
    return form


def recorded_form(ctx, issued, source, history, ids, *, battle_round=1):
    record, first, second, selected = history
    option, = (o for o in issued["options"] if o["payload"]["selected_shadow_form_source_id"] == source)
    result = recorded_choice(record, issued, option, "wrong recorded Shadow Form")
    link = dict(request_id=issued["request_id"], result_id=result["result_id"],
                selected_shadow_form_source_id=source)
    entry = ctx.shadow_catalog[source]
    origin = ctx.shadow_catalog[SHADOW]
    common = dict(link, source_rule_id=SHADOW, hook_id="catalog-ir:shadow-form-choice",
                  selected_shadow_form_rule_ir_hash=entry["ir_hash"])
    effect = selected["selection_effect"]
    payload = dict(common, effect_kind="catalog_shadow_form_selection", source_rule_ir_hash=origin["ir_hash"],
                   source_catalog_record_id=origin["record_id"], selected_catalog_record_id=entry["record_id"],
                   selected_option_id=option["option_id"])
    # Effect IDs are opaque and can embed the original result. Only the typed
    # request and result references are aliases in this viewer's history.
    expected_effect = dict(effect_id=effect["effect_id"], source_rule_id=SHADOW, owner_player_id=B,
                           target_unit_instance_ids=[ENEMY], started_battle_round=battle_round, started_phase="command",
                           expiration=dict(expiration_kind="end_battle_round", battle_round=battle_round,
                                           phase=None, player_id=None),
                           effect_payload=payload)
    require(effect["effect_id"].strip() and digest(effect) == digest(expected_effect)
            and fields(selected, dict(common, game_id=ctx.game, battle_round=battle_round, phase="command",
                                      player_id=B, source_unit_instance_id=ENEMY))
            and type(selected["battle_round"]) is int, "wrong Shadow Form selection effect")
    defender, = ctx.members[ENEMY]
    trigger = dict(link, source="catalog_shadow_form_selection")
    context = dict(game_id=ctx.game, player_id=B, active_player_id=A, battle_round=battle_round, phase="command",
                   source_unit_instance_id=ENEMY, source_model_instance_id=defender, trigger_payload=trigger,
                   target_player_id=None, target_unit_instance_ids=[],
                   record_persisting_effects=False)
    return check_auras(entry, source, selected, [first, second], ids[1:3], context)


def check_auras(entry, source, selected, auras, ids, context):
    execution = selected["rule_execution"]
    clauses = entry["clauses"]
    effects = execution["effect_payloads"]
    # In this fixture the two friendly auras reach the lone defender. Neither
    # enemy aura reaches the attached unit on the opposite deployment edge.
    targets = [] if source == PALL else [ENEMY]
    persisted = selected["created_persisting_effect_ids"]
    events = [dict(event_id=key, event_type="rule_execution_aura_evaluated", payload=aura)
              for key, aura in zip(ids, auras, strict=True)]
    require(len(clauses) == 2 and isinstance(effects, list) and len(effects) == 2
            and isinstance(persisted, list) and len(persisted) == (2 if targets else 0)
            and all(value.strip() for value in persisted)
            and len(set(persisted + [selected["selection_effect"]["effect_id"]])) == len(persisted) + 1
            and fields(execution, dict(status="applied", reason=None, rule_id=entry["rule_id"], source_id=source,
                                       rule_ir_hash=entry["ir_hash"], victory_point_transactions=[],
                                       command_point_transactions=[], target_bindings=[], created_persisting_effects=[],
                                       applied_clause_ids=[c["clause_id"] for c in clauses]))
            and digest(execution["replay_payload"]) == digest(dict(event_count=2, executed_clause_count=2))
            and digest(execution["aura_evaluations"]) == digest(auras)
            and digest(execution["event_records"]) == digest(events), "wrong Shadow Form execution")
    # The two effects share one viewer-scoped execution window, distinct from
    # the round-start window that is resolved after both mandatory effects.
    window = effects[0]["context"]["timing_window_id"]
    require(re.fullmatch("view-window-" + reader.SHA, window), "wrong aura window")
    context = dict(context, timing_window_id=window)
    for aura, clause, effect in zip(auras, clauses, effects, strict=True):
        rule = dict(rule_id=entry["rule_id"], source_id=source, clause_id=clause["clause_id"],
                    conditions=clause["conditions"])
        expected = dict(rule, source_unit_instance_id=ENEMY, affected_unit_instance_ids=targets,
                        core_rule_source_id="gw-11e-core-aura-psychic:aura-abilities")
        spec, = clause["effects"]
        details = dict(rule, effect_kind="generic_rule_execution", rule_ir_hash=entry["ir_hash"], effect_index=0,
                       target_unit_instance_ids=targets, effect=spec, target=clause["target"], duration=clause["duration"])
        require(digest(aura) == digest(expected) and digest({k: effect[k] for k in details}) == digest(details)
                and digest({k: effect["context"][k] for k in context}) == digest(context), "wrong aura evaluation")
    return window


def movement_request(ctx, command, opened, local):
    require(digest(command[0]) == digest(opened), "wrong resolved round window")
    turn = dict(game_id=ctx.game, battle_round=1, active_player_id=A)
    for i, kind in enumerate(COMMAND_EVENTS):
        if kind == "timing_window_opened":
            window = command[i]["timing_window"]
            require(re.fullmatch("view-window-" + reader.SHA, window["window_id"])
                    and fields(window, turn) and type(window["battle_round"]) is int
                    and digest(command[i]) == digest(command[i + 1]), "wrong Command or Movement window")
            local.append(window["window_id"])
    control = command[COMMAND_EVENTS.index("end_boundary_objective_control_determined")]
    records = control["record_ids"]
    require(isinstance(records, list) and len(records) == 1 and re.fullmatch("view-record-" + reader.SHA, records[0])
            and fields(control, dict(game_id=ctx.game, battle_round=1, phase="command"))
            and type(control["battle_round"]) is int, "wrong objective control record")
    local.append(records[0])
    completed = command[COMMAND_EVENTS.index("battle_phase_completed")]
    entered = dict(turn, phase="movement")
    require(fields(completed, dict(turn, completed_phase="command", next_phase="movement"))
            and type(completed["battle_round"]) is int and digest(command[-2]) == digest(entered),
            "wrong Command to Movement transition")
    req = attached_movement(ctx, entered, command[-1])
    local.append(req["request_id"])
    return req


def attached_movement(ctx, entered, req):
    payload = dict(entered, source_rule_id="gw-11e-core-rules:movement-phase:move-units-step")
    unit = dict(unit_instance_id=ATTACHED, component_unit_instance_ids=[CLAWS, HARP],
                model_instance_ids=sorted(ctx.members[CLAWS] | ctx.members[HARP]), unit_location="battlefield")
    option = dict(option_id=ATTACHED, label="Daemonettes + Infernal Enrapturess", payload=unit)
    require(re.fullmatch("view-request-" + reader.SHA, req["request_id"])
            and digest(req) == digest(dict(request_id=req["request_id"], actor_id=A, decision_type=MOVE,
                                           payload=payload, options=[option])),
            "wrong attached Movement request")
    return req


def recorded_unit(issued, history, local, *, defender=False):
    record, selected, action = history
    option, = issued["options"]
    unit, actor, name = (ENEMY, B, "Be'lakor") if defender else (ATTACHED, A, "attached")
    require(set(record) == {"record_id", "request", "result"}, f"wrong {name} unit record")
    result = recorded_choice(record, issued, option, f"wrong recorded {name} unit selection")
    payload = dict(issued["payload"], unit_instance_id=unit)
    expected = dict(payload, request_id=issued["request_id"], result_id=result["result_id"],
                    phase_body_status="unit_selected", unit_location="battlefield")
    require(digest(selected) == digest(expected), f"wrong {name} unit selection effect")
    options = []
    for kind, label, mode in (("advance", "Advance", "advance"), ("normal_move", "Normal Move", "normal")):
        move = dict(unit_instance_id=unit, movement_phase_action=kind)
        options.append(dict(option_id=kind, label=label, payload=dict(move, movement_mode=mode)))
        if defender:
            # Flight changes the option ID and mode, never the base action.
            options.append(dict(option_id=kind + ":fly_take_to_skies", label=label + " - Take To Skies",
                                payload=dict(move, movement_mode="fly_take_to_skies")))
    options.append(dict(option_id="remain_stationary", label="Remain Stationary", payload=dict(
        unit_instance_id=unit, movement_phase_action="remain_stationary", model_movements=[], movement_inches=0, witness=None)))
    key = action["request_id"]
    require(re.fullmatch("view-request-" + reader.SHA, key)
            and digest(action) == digest(dict(request_id=key, actor_id=actor, decision_type=ACTION,
                                              payload=payload, options=options)), f"wrong {name} Movement action")
    local.extend([record["record_id"], result["result_id"], key])
    return action


def recorded_hold(ctx, issued, history, alias, *, movement=None):
    # recorded_unit already bound the actor, unit and every action to this turn.
    owner = issued["actor_id"]
    name = "attached" if owner == A else "Be'lakor"
    events = dict(zip(HOLD_EVENTS, history, strict=True))
    record = events["decision_recorded"]
    require(set(record) == {"record_id", "request", "result"}, f"wrong {name} Movement record")
    option, = (o for o in issued["options"] if o["option_id"] == "remain_stationary")
    result = recorded_choice(record, issued, option, "wrong recorded Remain Stationary choice")
    alias(record["record_id"], "record")
    alias(result["result_id"], "result")
    turn = dict(game_id=ctx.game, active_player_id=owner, battle_round=1)
    phase = dict(turn, phase="movement")
    activation = dict(phase, **option["payload"], request_id=issued["request_id"], result_id=result["result_id"],
                      phase_body_status="activation_complete")
    # Each player has a single rules unit and nothing in reserve.
    completed = dict(phase, step="move_units", phase_body_status="move_units_complete", unarrived_reserve_count=0)
    require(digest(events["movement_activation_completed"]) == digest(activation)
            and digest(events["move_units_completed"]) == digest(completed), f"wrong {name} Movement completion")

    require(type(events["end_boundary_objective_control_determined"]["battle_round"]) is int,
            "wrong Movement objective control round")
    if owner == B:
        # recorded_death registered this viewer's Movement control record at phase start.
        end = phase_boundary(events.__getitem__, alias, turn, movement, "movement")
    else:
        p4.end_control(events.__getitem__, alias, ctx.game, "movement")
        end = p4.open_window(events.__getitem__, alias, turn, "end_phase", "movement")
    request = events["decision_requested"]
    payload = request["payload"]
    reaction = payload["reaction_window"]
    p4.overwatch_offer(request, ctx.game, payload["proposal_request"], owner=owner)
    alias(reaction["timing_window"]["window_id"], "window")
    opening = dict(request_id=request["request_id"], reaction_window=reaction,
                   parent_phase="movement", parent_step=p4.STEP)
    require(digest(events["reaction_window_opened"]) == digest(opening), "wrong Fire Overwatch opening")
    return request, end, payload["proposal_request"]["catalog_record"]["record_id"]


def proximity_snapshot(view, turn, previous, snapshot, alias, name, *, boundary=None):
    # The unit held. Compare Core's two proximity results without computing control in the client.
    phase = dict(turn, phase=name)
    source = snapshot["source_objective_control_record"]
    if boundary is None:
        alias(source["record_id"], "record")
    else:
        # movement_request or recorded_hold already registered this viewer's phase-end alias.
        require(boundary["record_ids"] == [source["record_id"]], f"wrong {name.title()} control reference")
    results = previous["source_objective_control_record"]["results"]
    expected = dict(phase, timing="phase_end", battlefield_id=view["battlefield_state"]["battlefield_id"],
                    record_id=source["record_id"], results=results)
    key = (f"objective-proximity:{turn['game_id']}:round-{turn['battle_round']:02d}:"
           f"turn:{turn['active_player_id']}:phase:{name}:start")
    require(isinstance(results, list) and results
            and digest(snapshot) == digest(dict(
                phase, snapshot_id=key, source_objective_control_record=expected, removed_model_ids=[],
                objective_ids_by_unit_instance_id=previous["objective_ids_by_unit_instance_id"])),
            f"wrong {name.title()} proximity snapshot")


def recorded_decline(view, issued, end, movement, history, alias, *, owner):
    turn = dict(game_id=view["game_id"], active_player_id=owner, battle_round=1)
    kinds = DECLINE_EVENTS if owner == A else OVERWATCH_DECLINE_EVENTS
    # The Standard game has no objective snapshot here. Check this fixture's
    # extra event separately and keep both timing resolutions in order.
    require(len(history) == len(kinds), "wrong attached decline event count")
    index = kinds.index("objective_marker_phase_start_proximity_snapshot")
    proximity_snapshot(view, turn, movement, history[index], alias, "shooting")
    stream = zip(kinds, history, strict=True)
    events = (event for i, event in enumerate(stream) if i != index)

    def take(kind):
        actual, payload = next(events)
        require(kind == actual, "wrong attached decline sequence")
        return payload

    request = p4.after_overwatch(take, alias, turn, issued, end)
    if owner == B:
        # Only A's Shooting phase opens a Draught of Terror window here.
        require(view["public_stratagem_use_records"] == [], "unexpected Fire Overwatch use")
        return shooting_request(request, dict(turn, phase="shooting"), alias)
    opened = take("active_shooting_phase_stratagem_window_opened")
    key = request["request_id"]
    window = request["payload"]["stratagem_context"]["timing_window_id"]
    _, use = request["options"]
    catalog = use["payload"]["catalog_record"]
    alias(key, "request")
    alias(window, "window")
    alias(catalog["record_id"], "record")
    definition = catalog["definition"]
    require(digest(definition) == DRAUGHT_DEFINITION_HASH, "wrong Draught of Terror definition")
    phase = dict(turn, phase="shooting", player_id=A)
    trigger = dict(selected_unit_instance_ids=[], shot_unit_instance_ids=[], skipped_unit_instance_ids=[])
    context = dict(phase, trigger_kind="during_phase", timing_window_id=window, trigger_payload=trigger)
    target = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=ATTACHED)
    entry = dict(record_id=catalog["record_id"], definition=definition, availability_kind="detachment",
                 detachment_id="daemonic-incursion", disabled=False)
    options = [
        dict(option_id=p4.DECLINE, label="Decline Stratagem Window", payload=dict(submission_kind=p4.DECLINE)),
        dict(option_id="use-stratagem:000008437004:target:" + ATTACHED, label="Draught of Terror",
             payload=dict(submission_kind=STRATAGEM, context=context, catalog_record=entry,
                          target_binding=target, effect_selection=None)),
    ]
    expected = dict(actor_id=A, decision_type=STRATAGEM, request_id=key, options=options,
                    payload=dict(finite=True, stratagem_context=context))
    notice = dict(phase, request_id=key, stratagem_context=context,
                  phase_body_status="active_shooting_phase_stratagem_pending")
    require(digest(request) == digest(expected) and digest(opened) == digest(notice),
            "wrong first Shooting stratagem offer")
    return request


def draught_effects(use, context, bound, applied):
    # Compare each event to the issued definition, already pinned by recorded_decline.
    rule = use["effect_payload"]["rule_ir"]
    binding, first, second = rule["clauses"]
    identity = dict(rule_id=rule["rule_id"], source_id=rule["rule_id"], target_unit_instance_ids=[ATTACHED])
    expected = dict(identity, clause_id=binding["clause_id"], target_kind=binding["target"]["kind"],
                    target_player_id=A)
    require(digest(bound) == digest(expected), "wrong Draught target binding")
    trigger = dict(context["trigger_payload"], stratagem_id=use["stratagem_id"], stratagem_use_id=use["use_id"],
                   effect_selection=None, stratagem_context=context)
    scope = dict(game_id=context["game_id"], player_id=A, active_player_id=A, battle_round=1, phase="shooting",
                 timing_window_id=context["timing_window_id"], source_unit_instance_id=ATTACHED,
                 source_model_instance_id=None, source_keywords=[], target_unit_instance_ids=[ATTACHED],
                 target_player_id=A, trigger_payload=trigger, record_persisting_effects=True)
    for clause, event in zip((first, second), applied, strict=True):
        effect, = clause["effects"]
        details = dict(identity, effect_kind="generic_rule_execution", rule_ir_hash=rule["ir_hash"],
                       clause_id=clause["clause_id"], effect_index=0, source_span=clause["source_span"],
                       target=clause["target"], duration=clause["duration"], effect=effect, context=scope)
        if clause["conditions"]:
            details["conditions"] = clause["conditions"]
        require(digest(event) == digest(details), "wrong Draught effect or context")


def draught_use(view, result, spend, used, bound, *effects):
    option = result["payload"]
    definition = option["catalog_record"]["definition"]
    context = option["context"]
    source = dict(player_id=A, battle_round=1, source_kind="stratagem_spend",
                  source_id=f"stratagem-use:{A}:round-01:000001")
    debit = dict(source, transaction_id=f"command-point:{A}:round-01:000002", amount=-1, cap_exempt=False)
    payment = dict(source, transaction=debit, status="applied", requested_amount=1, applied_amount=1,
                   insufficient_reason=None)
    require(digest(spend) == digest(payment), "wrong Draught payment")
    expected = dict(player_id=A, active_player_id=A, battle_round=1, phase="shooting", use_id=source["source_id"],
                    request_id=result["request_id"], result_id=result["result_id"],
                    selected_option_id=result["selected_option_id"], timing_window_id=context["timing_window_id"],
                    stratagem_id=definition["stratagem_id"], source_id=definition["source_id"],
                    handler_id=definition["handler_id"], target_binding=option["target_binding"],
                    targeted_unit_instance_ids=[ATTACHED], affected_unit_instance_ids=[ATTACHED],
                    command_point_transaction_id=debit["transaction_id"], command_point_cost=1,
                    command_point_modifier_ids=[], command_point_modifier_source_ids=[], effects_resolved=True,
                    unresolved_reason=None, effect_selection=None, effect_payload=definition["effect_payload"])
    require(digest(used) == digest(expected) and digest(view["public_stratagem_use_records"]) == digest([expected]),
            "wrong public Draught use")
    draught_effects(expected, context, bound, effects)
    return debit


def recorded_draught(view, issued, history, mode, alias):
    record, *resolution, request = history
    decline, use = issued["options"]
    require(set(record) == {"record_id", "request", "result"}, "wrong Draught record")
    result = recorded_choice(record, issued, use if mode == USE_DRAUGHT else decline, "wrong Draught answer")
    alias(record["record_id"], "record")
    alias(result["result_id"], "result")
    phase = dict(game_id=view["game_id"], active_player_id=A, battle_round=1, phase="shooting")
    if mode == USE_DRAUGHT:
        spend = draught_use(view, result, *resolution)
    else:
        spend = None
        declined, = resolution
        context = issued["payload"]["stratagem_context"]
        expected = dict(phase, player_id=A, trigger_kind="during_phase", decision_type=STRATAGEM,
                        timing_window_id=context["timing_window_id"], request_id=issued["request_id"],
                        result_id=result["result_id"])
        require(digest(declined) == digest(expected) and view["public_stratagem_use_records"] == [],
                "wrong free Draught decline")
    return shooting_request(request, phase, alias), spend


def shooting_request(request, phase, alias):
    owner = phase["active_player_id"]
    if owner == A:
        unit, label = ATTACHED, "Attached Unit: Daemonettes / Infernal Enrapturess"
    else:
        unit, label = ENEMY, "Be'lakor"
    key = request["request_id"]
    alias(key, "request")
    complete = "complete_shooting_phase"
    options = [
        dict(option_id=unit, label=label, payload=dict(unit_instance_id=unit)),
        dict(option_id=complete, label="Complete Shooting Phase", payload=dict(
            phase, submission_kind=complete, phase_body_status="shooting_phase_complete", skipped_unit_ids=[unit])),
    ]
    require(digest(request) == digest(dict(actor_id=owner, decision_type=SHOOTING, request_id=key,
                                          options=options, payload=phase)), "wrong attached Shooting selection")
    return request


def recorded_shooter(issued, history, alias):
    record, selected, request, notice = history
    require(set(record) == {"record_id", "request", "result"}, "wrong shooter record")
    # recorded_draught pinned both options, including their order. Only the attached unit may be chosen.
    option, _ = issued["options"]
    result = recorded_choice(record, issued, option, "wrong attached shooter answer")
    alias(record["record_id"], "record")
    alias(result["result_id"], "result")
    unit = dict(issued["payload"], unit_instance_id=ATTACHED)
    effect = dict(unit, request_id=issued["request_id"], result_id=result["result_id"],
                  phase_body_status="unit_selected")
    require(digest(selected) == digest(effect), "wrong attached shooter selection")

    # Both copies of the option and its notice must refer to this viewer's selection.
    key = request["request_id"]
    source = dict(unit, source_decision_request_id=issued["request_id"], source_decision_result_id=result["result_id"])
    offer = dict(source, legal_shooting_types=["normal"])
    normal = dict(option_id="normal", label="Normal Shooting",
                  payload=dict(source, submission_kind=SHOOTING_TYPE, shooting_type="normal"))
    expected = dict(actor_id=A, decision_type=SHOOTING_TYPE, request_id=key, options=[normal], payload=offer)
    require(digest(request) == digest(expected) and digest(notice) == digest(dict(offer, request_id=key)),
            "wrong attached Normal Shooting request")
    return request


def warp_surge_request(turn, request, alias):
    key = request["request_id"]
    window = request["payload"]["stratagem_context"]["timing_window_id"]
    _, guards, _ = request["options"]
    catalog = guards["payload"]["catalog_record"]
    alias(key, "request")
    alias(window, "window")
    alias(catalog["record_id"], "record")
    definition = catalog["definition"]
    require(digest(definition) == WARP_SURGE_DEFINITION_HASH, "wrong Warp Surge definition")
    context = dict(turn, phase="charge", player_id=A, trigger_kind="during_phase", timing_window_id=window)
    entry = dict(record_id=catalog["record_id"], definition=definition, availability_kind="detachment",
                 detachment_id="daemonic-incursion", disabled=False)
    options = [dict(option_id=p4.DECLINE, label="Decline Stratagem Window", payload=dict(submission_kind=p4.DECLINE))]
    # Core names each physical target separately in this offer.
    for unit in (CLAWS, HARP):
        target = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=unit)
        options.append(dict(option_id="use-stratagem:000008437003:target:" + unit, label="Warp Surge",
                            payload=dict(submission_kind=STRATAGEM, context=context, catalog_record=entry,
                                         target_binding=target, effect_selection=None)))
    expected = dict(actor_id=A, decision_type=STRATAGEM, request_id=key, options=options,
                    payload=dict(finite=True, stratagem_context=context))
    require(digest(request) == digest(expected), "wrong Warp Surge offer")
    return request


def phase_history(kinds, history):
    # Each window and control result must be consumed at its own boundary.
    events = zip(kinds, history, strict=True)

    def take(kind):
        actual, payload = next(events)
        require(kind == actual, "wrong attached phase sequence")
        if kind == "end_boundary_objective_control_determined":
            require(type(payload["battle_round"]) is int, "wrong objective control round")
        return payload

    return take


def phase_boundary(take, alias, turn, snapshot, phase, next_phase=None):
    # The phase-start snapshot names the same viewer-local PHASE_END
    # control record that Core reports again at the end of this phase.
    def same_control(value, kind):
        require(kind == "record" and value == snapshot["source_objective_control_record"]["record_id"],
                f"wrong {phase.title()} control reference")

    p4.end_control(take, same_control, turn["game_id"], phase, battle_round=turn["battle_round"])
    end = p4.open_window(take, alias, turn, "end_phase", phase)
    if next_phase:
        transition = dict(turn, completed_phase=phase, next_phase=next_phase, phase_body_status=phase + "_phase_complete")
        require(digest(take("timing_window_resolved")) == digest(end)
                and digest(take("battle_phase_completed")) == digest(transition),
                f"wrong {phase.title()} to {next_phase.title()} transition")
    return end


def recorded_normal(view, issued, shooting, history, alias):
    take = phase_history(NORMAL_EVENTS, history)
    # The type request already binds both viewer-local references to the preceding selection.
    answer = p4.normal_shooting(take, alias, issued)
    source = {k: v for k, v in issued["payload"].items() if k != "legal_shooting_types"}
    p4.no_attacks(take, source, answer)
    turn = dict(game_id=view["game_id"], active_player_id=A, battle_round=1)
    complete = dict(turn, phase="shooting", phase_body_status="shooting_phase_complete", skipped_unit_ids=[])
    require(digest(take("shooting_phase_completed")) == digest(complete), "wrong attached Shooting completion")
    phase_boundary(take, alias, turn, shooting, "shooting", "charge")
    p4.start_window(take, alias, turn, "charge")
    charge = take("objective_marker_phase_start_proximity_snapshot")
    proximity_snapshot(view, turn, shooting, charge, alias, "charge")
    return warp_surge_request(turn, take("decision_requested"), alias), charge


def fight_progress(take, turn):
    steps = ("start", "pile_in", "fight", "consolidate", "end")
    active = turn["active_player_id"]
    opponent = B if active == A else A

    def movement(step, done):
        return dict(step=step, completed_player_ids=list(PLAYERS) if done else [], completed_unit_ids=[],
                    next_player_id=active)

    for index, kind in enumerate(FIGHT_STEPS, 1):
        event = take(kind)
        registry = event["fight_phase_state"]["fight_order_state"]["fights_first_registry"]
        require(digest(registry) == FIGHTS_FIRST_REGISTRY_HASH, "wrong attached Fights First sources")
        # Both players finish each movement step without moving a unit.
        # The second ordering band is reached without selecting any combatant.
        order = dict(fights_first_registry=registry, ordering_bands=["fights_first", "remaining_combats"],
                     current_band_index=1 if index >= 3 else 0, next_player_id=opponent if index >= 3 else active,
                     eligible_passes=[], passed_player_ids=[], selected_to_fight_unit_ids=[], activation_selections=[],
                     engaged_at_fight_step_start_unit_ids=[], resolved_interrupts=[],
                     remaining_combats_activation_since_band_entry=False)
        statuses = [dict(step=step, status="complete" if i < index else "active" if i == index else "pending")
                    for i, step in enumerate(steps)]
        state = dict(active_player_id=active, battle_round=1, current_step=steps[index], step_states=statuses,
                     pile_in_state=movement("pile_in", index >= 2), consolidate_state=movement("consolidate", index == 4),
                     fight_order_state=order, active_activation=None, attack_sequence=None, phase_complete=False,
                     allocated_model_ids_this_phase=[], overrun_pile_in_completed_activation_result_ids=[])
        require(digest(event) == digest(dict(turn, phase="fight", phase_body_status=kind, fight_phase_state=state)),
                "wrong Fight progress before Binding Shadow" if active == A else "wrong B Fight progress")
    return state


def shadow_legion_request(turn, request, notice, alias, *, command=False):
    key = request["request_id"]
    window = request["payload"]["stratagem_context"]["timing_window_id"]
    _, use = request["options"]
    catalog = use["payload"]["catalog_record"]
    alias(key, "request")
    # Both offers have their own timing window, separate from each phase boundary.
    alias(window, "window")
    alias(catalog["record_id"], "record")
    definition = catalog["definition"]
    if command:
        label, number = "DEATH DENIED", "000009979004"
        participant = (f"stratagem:command-stratagems:{turn['game_id']}:1:player-b:player-b:"
                       "gw-11e-phase17s-faction-stratagem-activation-2026-27:"
                       "phase17s:stratagem:chaos-daemons:shadow-legion:000009979004:phase:command")
        require(digest(definition) == DEATH_DENIED_DEFINITION_HASH, "wrong Death Denied definition")
    else:
        label, number = "BINDING SHADOW", "000009979007"
        participant = BINDING_SHADOW_PARTICIPANT
        require(digest(definition) == BINDING_SHADOW_DEFINITION_HASH, "wrong Binding Shadow definition")
    phase = dict(turn, phase="command" if command else "fight", player_id=B)
    context = dict(phase, trigger_kind="during_phase" if command else "end_phase", timing_window_id=window)
    payload = dict(stratagem_context=context, timing_participant_id=participant)
    target = dict(target_kind="friendly_unit", target_player_id=B, target_unit_instance_id=ENEMY)
    entry = dict(record_id=catalog["record_id"], definition=definition, availability_kind="detachment",
                 detachment_id="shadow-legion", disabled=False)
    options = [
        dict(option_id=p4.DECLINE, label="Decline Stratagem Window", payload=dict(submission_kind=p4.DECLINE)),
        dict(option_id=f"use-stratagem:{number}:target:" + ENEMY, label=label,
             payload=dict(submission_kind=STRATAGEM, context=context, catalog_record=entry,
                          target_binding=target, effect_selection=None)),
    ]
    expected = dict(actor_id=B, decision_type=STRATAGEM, request_id=key, options=options, payload=dict(payload, finite=True))
    require(digest(request) == digest(expected) and digest(notice) == digest(dict(phase, request_id=key, **payload)),
            "wrong Command Death Denied offer" if command else "wrong end of Fight Binding Shadow offer")
    return request


def free_decline(take, issued, alias, name):
    record = take("decision_recorded")
    require(set(record) == {"record_id", "request", "result"}, f"wrong {name} record")
    result = recorded_choice(record, issued, issued["options"][0], f"wrong {name} answer")
    alias(record["record_id"], "record")
    alias(result["result_id"], "result")
    context = issued["payload"]["stratagem_context"]
    expected = dict(context, decision_type=STRATAGEM, request_id=issued["request_id"], result_id=result["result_id"])
    require(digest(take("stratagem_window_declined")) == digest(expected), f"wrong free {name} decline")


def recorded_warp(view, issued, charge, history, alias):
    take = phase_history(WARP_EVENTS, history)
    free_decline(take, issued, alias, "Warp Surge")
    turn = dict(game_id=view["game_id"], active_player_id=A, battle_round=1)
    complete = dict(turn, phase="charge", phase_body_status="charge_phase_complete", skipped_unit_ids=[])
    require(digest(take("charge_phase_completed")) == digest(complete), "wrong attached Charge completion")
    phase_boundary(take, alias, turn, charge, "charge", "fight")
    fight = take("objective_marker_phase_start_proximity_snapshot")
    proximity_snapshot(view, turn, charge, fight, alias, "fight")
    p4.start_window(take, alias, turn, "fight")
    fight_progress(take, turn)
    phase_boundary(take, alias, turn, fight, "fight")
    return shadow_legion_request(turn, take("decision_requested"), take("end_fight_stratagem_requested"), alias)


def turn_scoring(view, turn, event, control, *, phase="fight"):
    # The private projection carries a hash of the visible checkpoint. Validate
    # its complete model inventory against the independently checked board.
    checkpoint = event["checkpoint"]
    formation = checkpoint["attached_unit_formation_jsons"]
    require(digest(formation) == ATTACHED_FORMATION_HASH, "wrong end-turn formation")
    board_state = view["battlefield_state"]
    placements = [pose for army in board_state["placed_armies"] for unit in army["unit_placements"]
                  for pose in unit["model_placements"]]
    models = []
    for pose in sorted(placements, key=lambda p: p["model_instance_id"]):
        unit, model = pose["unit_instance_id"], pose["model_instance_id"]
        oc = {CLAWS: 2, HARP: 1, ENEMY: 5}[unit]
        profile = dict(characteristic="objective_control", value_kind="numeric", applied_modifier_ids=[],
                       base=oc, raw=oc, final=oc)
        value = json.dumps(profile, sort_keys=True, separators=(",", ":"))
        models.append(dict(component_unit_instance_id=unit, model_instance_id=model, owner_player_id=pose["player_id"],
                           alive=True, logical_terrain_area_ids=[], presence="battlefield",
                           model_placement_json=json.dumps(pose, sort_keys=True, separators=(",", ":")),
                           rules_unit_instance_id=ENEMY if unit == ENEMY else ATTACHED,
                           resolved_objective_control_json=value, source_objective_control_json=value,
                           wounds_remaining=view["model_display_by_id"][model]["wounds_remaining"]))
    owner = turn["active_player_id"]
    body = dict(turn, phase=phase, player_id=owner, battlefield_id=board_state["battlefield_id"],
                boundary_kind="primary_scoring_commit", schema_version="primary-mission-boundary-checkpoint-v1",
                model_states=models, attached_unit_formation_jsons=formation, active_primary_marker_jsons=[],
                active_secondary_mission_ids=["assassination", "bring-it-down"], objective_control_modifier_sources=[],
                advanced_unit_state_jsons=[], fell_back_unit_state_jsons=[], battle_shocked_unit_instance_ids=[],
                mission_action_prior_use_jsons=[], shot_unit_instance_ids=[])
    key = digest(body)
    expected = dict(body, checkpoint_hash=key, checkpoint_id="primary-mission-boundary:" + key)
    require(digest(event) == digest(dict(checkpoint=expected, scoring_player_id=owner, scoring_boundary_kind="ordinary",
                                         objective_control_record_id=control)),
            "wrong private end-turn checkpoint" if phase == "fight" else "wrong private Command checkpoint")


def turn_snapshots(ctx, view, *, round_two):
    def component(unit):
        return dict(unit_instance_id=unit, evaluated_model_instance_ids=sorted(ctx.members[unit]),
                    logical_terrain_area_ids=[], objective_marker_witnesses=[])

    memberships = [
        dict(rules_unit_instance_id=ENEMY, component_memberships=[component(ENEMY)]),
        dict(rules_unit_instance_id=ATTACHED, component_memberships=[component(CLAWS), component(HARP)]),
    ]
    turns = [(1, A), (1, B)]
    if round_two:
        turns.append((2, A))
    snapshots = [dict(game_id=ctx.game, battle_round=number, active_player_id=player,
                      rules_unit_memberships=memberships,
                      snapshot_id=f"primary-rules-unit-turn-start:{ctx.game}:round-{number:02d}:{player}",
                      source_id=f"{ctx.game}:primary-rules-unit-turn-start:round-{number:02d}:{player}")
                 for number, player in turns]
    require(digest(view["primary_rules_unit_turn_start_snapshots"]) == digest(snapshots),
            "wrong turn memberships" if round_two else "wrong first-round turn memberships")


def turn_start(view, turn, evidence, proximity, alias, index):
    owner = turn["active_player_id"]
    suffix = f"round-{turn['battle_round']:02d}:{owner}"
    snapshot = view["primary_rules_unit_turn_start_snapshots"][index]
    key = evidence["primary_objective_turn_start_state"]["source_objective_control_record"]["record_id"]
    alias(key, "record")
    source = dict(turn, phase="command", record_id=key, timing="turn_start",
                  battlefield_id=view["battlefield_state"]["battlefield_id"],
                  results=proximity["source_objective_control_record"]["results"])
    objective = dict(turn, player_id=owner, controlled_objective_ids=[], source_objective_control_record=source,
                     source_id=f"{turn['game_id']}:primary-turn-start:{suffix}",
                     state_id=f"primary-turn-start:{turn['game_id']}:{suffix}")
    turn_name = ("A", "B", "round-two")[index]
    require(digest(evidence) == digest(dict(turn, primary_objective_turn_start_state=objective,
                                            primary_rules_unit_turn_start_snapshot=snapshot)),
            f"wrong {turn_name} turn-start evidence")


def command_opening(take, turn, numbers):
    phase = dict(turn, phase="command")
    hooks = take("command_phase_start_synchronous_hooks_completed")
    inventory = {key: hooks[key] for key in ("provider_binding_inventory", "provider_registry_fingerprint",
                                             "provider_dispositions")}
    effect = dict(phase, effect_pass_index=1, provider_registry_fingerprint=inventory["provider_registry_fingerprint"],
                  provider_dispositions=[])
    require(digest(inventory) == COMMAND_PROVIDERS_HASH and digest(hooks) == digest(dict(phase, **inventory))
            and digest(take("command_phase_start_effect_pass_completed")) == digest(effect)
            and digest(take("command_phase_start_boundary_completed")) == digest(hooks), "wrong Command opening")
    number = turn["battle_round"]
    source = f"gw-11e-core-rules:command-phase:gain-core-cp:round-{number:02d}:active-{turn['active_player_id']}"
    gains = [expected_gain(player, i, source, "command_phase_start", battle_round=number)
             for player, i in zip(PLAYERS, numbers, strict=True)]
    require(digest([take("command_points_gained") for _ in PLAYERS]) == digest(gains)
            and digest(take("command_step_started")) == digest(dict(phase, command_point_gains=gains))
            and digest(take("command_phase_scoring_hooks_resolved")) == digest(dict(
                phase, timing="command_step_after_cp_before_battle_shock")), "wrong Command step")
    return gains


def end_turn(take, alias, view, viewer, prior, state, fight_end):
    steps = [dict(step, status="complete") for step in state["step_states"]]
    complete = dict(prior, phase="fight", phase_body_status="fight_phase_complete",
                    fight_phase_state=dict(state, phase_complete=True, step_states=steps))
    require(digest(take("fight_phase_completed")) == digest(complete)
            and digest(take("timing_window_resolved")) == digest(fight_end), "wrong Fight completion")
    # Fight and turn end have separate control records and separate windows.
    control = p4.end_control(take, alias, prior["game_id"], "fight")
    end = p4.open_window(take, alias, prior, "end_turn")
    if viewer == prior["active_player_id"]:
        turn_scoring(view, prior, take("primary_scoring_commit_checkpoint_recorded"), control)
    require(digest(take("timing_window_resolved")) == digest(end),
            "wrong end of A's turn" if prior["active_player_id"] == A else "wrong end of B's turn")


def recorded_binding(ctx, view, viewer, issued, warp, history, alias):
    take = phase_history(binding_events(viewer), history)
    free_decline(take, issued, alias, "Binding Shadow")
    prior = dict(game_id=ctx.game, active_player_id=A, battle_round=1)
    state = warp[WARP_EVENTS.index("consolidate_step_completed")]["fight_phase_state"]
    end_turn(take, alias, view, viewer, prior, state, warp[-3])
    turn = dict(prior, active_player_id=B)
    fight = warp[WARP_EVENTS.index("objective_marker_phase_start_proximity_snapshot")]
    turn_start(view, turn, take("primary_turn_start_evidence_recorded"), fight, alias, 1)
    transition = dict(turn, completed_phase="fight", next_phase="command", phase_body_status="fight_phase_complete")
    require(digest(take("battle_phase_completed")) == digest(transition), "wrong Fight to Command transition")
    p4.start_window(take, alias, turn)
    snapshot = take("objective_marker_phase_start_proximity_snapshot")
    proximity_snapshot(view, turn, fight, snapshot, alias, "command")
    p4.start_window(take, alias, turn, "command")
    gains = command_opening(take, turn, (2, 3))
    request = shadow_legion_request(turn, take("decision_requested"), take("command_phase_stratagem_requested"),
                                    alias, command=True)
    return request, gains, snapshot


def renewed_death(issued, request, alias):
    # The same viewer sees the same catalog record and options. Only the
    # opening offer has a timing participant and a separate request notice.
    key = request["request_id"]
    window = request["payload"]["stratagem_context"]["timing_window_id"]
    alias(key, "request")
    alias(window, "window")
    context = dict(issued["payload"]["stratagem_context"], timing_window_id=window)
    decline, use = issued["options"]
    target = dict(use, payload=dict(use["payload"], context=context))
    expected = dict(issued, request_id=key, options=[decline, target],
                    payload=dict(finite=True, stratagem_context=context))
    require(digest(request) == digest(expected), "wrong renewed Death Denied offer")
    return request


def command_battle_shock(take, turn, alias):
    phase = dict(turn, phase="command")
    owner = turn["active_player_id"]
    unit_id, components, count, wounds = (ENEMY, [ENEMY], 1, 20) if owner == B else (ATTACHED, [CLAWS, HARP], 11, None)
    strength = dict(player_id=owner, unit_instance_id=unit_id, starting_model_count=count, current_model_count=count,
                    single_model_starting_wounds=wounds, single_model_wounds_remaining=wounds,
                    is_below_starting_strength=False, is_at_half_strength=False, is_below_half_strength=False)
    unit = dict(unit_instance_id=unit_id, component_unit_instance_ids=components, is_battle_shocked=False,
                eligibility_reasons=[], forced_test_applications=[], below_half_strength_context=strength)
    snapshot = dict(phase, battle_shock_phase_start_unit_ids=[], battle_shock_candidate_inventory=[unit])
    complete = dict(phase, battle_shock_test_count=0, battle_shock_results=[], completed_battle_shock_test_request_ids=[])
    require(digest(take("battle_shock_step_snapshot_created")) == digest(snapshot)
            and digest(take("battle_shock_step_completed")) == digest(complete), "wrong Battle-shock step")
    abilities = p4.open_window(take, alias, turn, "during_phase", "command")
    require(digest(take("timing_window_resolved")) == digest(abilities), "wrong Command abilities resolution")


def recorded_death(ctx, view, issued, command, history, alias):
    turn = dict(game_id=ctx.game, active_player_id=B, battle_round=1)
    take = phase_history(DEATH_EVENTS, history)
    free_decline(take, issued, alias, "Death Denied")
    second = renewed_death(issued, take("decision_requested"), alias)
    free_decline(take, second, alias, "Death Denied")
    command_battle_shock(take, turn, alias)
    third = renewed_death(second, take("decision_requested"), alias)
    free_decline(take, third, alias, "Death Denied")
    phase_boundary(take, alias, turn, command, "command", "movement")
    p4.start_window(take, alias, turn, "movement")
    proximity_snapshot(view, turn, command, take("objective_marker_phase_start_proximity_snapshot"), alias, "movement")
    phase = dict(turn, phase="movement")
    require(digest(take("movement_phase_entered")) == digest(phase), "wrong B Movement entry")
    request = take("decision_requested")
    key = request["request_id"]
    alias(key, "request")
    unit = dict(unit_instance_id=ENEMY, component_unit_instance_ids=[ENEMY], model_instance_ids=sorted(ctx.members[ENEMY]),
                unit_location="battlefield")
    option = dict(option_id=ENEMY, label="Be'lakor", payload=unit)
    expected = dict(actor_id=B, decision_type=MOVE, request_id=key, options=[option],
                    payload=dict(phase, source_rule_id=p4.RULE))
    require(digest(request) == digest(expected), "wrong Be'lakor Movement request")
    return request


def recorded_defender_end(ctx, view, viewer, issued, shooting, history, alias):
    take = phase_history(defender_end_events(viewer), history)
    # shooting_request already registered this request and checked both options.
    record = take("decision_recorded")
    require(set(record) == {"record_id", "request", "result"}, "wrong B Shooting record")
    _, skip = issued["options"]
    result = recorded_choice(record, issued, skip, "wrong B Complete Shooting Phase answer")
    alias(record["record_id"], "record")
    alias(result["result_id"], "result")
    turn = dict(game_id=ctx.game, active_player_id=B, battle_round=1)
    declared = dict(turn, phase="shooting", phase_body_status="shooting_phase_complete", skipped_unit_ids=[ENEMY])
    require(digest(take("shooting_phase_completion_declared")) == digest(declared)
            and digest(take("shooting_phase_completed")) == digest(dict(declared, phase_body_status="complete")),
            "wrong B Shooting completion")

    # Anchor the unchanged proximity chain to every marker in this mission.
    markers = sorted(m["objective_marker_id"] for m in ctx.mission["objective_markers"])
    results = [dict(objective_id=key, status="uncontrolled", controlled_by_player_id=None, contributors=[],
                    retained_control_source_id=None, scores=[], unsupported_reason=None) for key in markers]
    require(shooting["objective_ids_by_unit_instance_id"] == {}
            and digest(shooting["source_objective_control_record"]["results"]) == digest(results),
            "wrong attached objective history")
    phase_boundary(take, alias, turn, shooting, "shooting", "charge")
    p4.start_window(take, alias, turn, "charge")
    charge = take("objective_marker_phase_start_proximity_snapshot")
    proximity_snapshot(view, turn, shooting, charge, alias, "charge")
    complete = dict(turn, phase="charge", phase_body_status="charge_phase_complete", skipped_unit_ids=[])
    require(digest(take("charge_phase_completed")) == digest(complete), "wrong B Charge completion")
    phase_boundary(take, alias, turn, charge, "charge", "fight")
    fight = take("objective_marker_phase_start_proximity_snapshot")
    proximity_snapshot(view, turn, charge, fight, alias, "fight")
    p4.start_window(take, alias, turn, "fight")
    state = fight_progress(take, turn)
    fight_end = phase_boundary(take, alias, turn, fight, "fight")
    end_turn(take, alias, view, viewer, turn, state, fight_end)
    p4.round_window(take, alias, ctx.game, 1, "end_battle_round")

    # A is active again. The round window stays open for B to choose first.
    following = dict(turn, active_player_id=A, battle_round=2)
    turn_start(view, following, take("primary_turn_start_evidence_recorded"), fight, alias, 2)
    transition = dict(following, completed_phase="fight", next_phase="command",
                      phase_body_status="fight_phase_complete")
    require(digest(take("battle_phase_completed")) == digest(transition), "wrong round-two Command transition")
    opened = p4.open_window(take, alias, following, "start_battle_round")
    request = round_request(ctx, [take("decision_requested"), take("battle_round_start_faction_rule_requested")],
                            ORDER, battle_round=2)
    alias(request["request_id"], "request")
    return sequencing_order(ctx, request, opened["timing_window"], 2), opened, fight


def recorded_second_command(ctx, view, viewer, issued, opened, fight, history, ids, alias, order, source,
                            *, first_aura_window):
    # The request came from B's Shooting completion. Resolve that exact window
    # after both effects. Only Commander first can grant CP before the form.
    split = len(ORDER_EVENTS[order])
    after = split + len(FORM_EVENTS)
    form = recorded_order(ctx, issued, history[:split], order, battle_round=2)
    alias(form["request_id"], "request")
    window = recorded_form(ctx, form, source, history[split:after], ids[split:after], battle_round=2)
    # Core uses the same catalog-shadow-form-selection context for every round.
    # Its viewer alias was registered in round one. Phase windows are still fresh.
    require(window == first_aura_window, "changed Shadow Form execution window")
    for record in (history[0], history[split]):
        require(set(record) == {"record_id", "request", "result"}, "wrong round-two decision record")
        alias(record["record_id"], "record")
        alias(record["result"]["result_id"], "result")
    commander = expected_gain(B, 4, COMMANDER, "other", battle_round=2)
    require(digest(history[1 if order == VERIFY_COMMANDER else after]) == digest(commander),
            "wrong round-two Strategic Commander gain")
    start = after + int(order == VERIFY_SHADOW)
    take = phase_history(command_phase_events(viewer), history[start:])
    require(digest(take("timing_window_resolved")) == digest(opened), "wrong resolved round-two window")
    turn = dict(game_id=ctx.game, active_player_id=A, battle_round=2)
    p4.start_window(take, alias, turn)
    command = take("objective_marker_phase_start_proximity_snapshot")
    proximity_snapshot(view, turn, fight, command, alias, "command")
    p4.start_window(take, alias, turn, "command")
    gains = command_opening(take, turn, (3, 5))
    command_battle_shock(take, turn, alias)
    end = phase_boundary(take, alias, turn, command, "command")
    require(digest(take("timing_window_resolved")) == digest(end), "wrong round-two Command end")
    if viewer == A:
        control = command["source_objective_control_record"]["record_id"]
        turn_scoring(view, turn, take("primary_scoring_commit_checkpoint_recorded"), control, phase="command")
    transition = dict(turn, completed_phase="command", next_phase="movement", phase_body_status="command_phase_complete")
    require(digest(take("battle_phase_completed")) == digest(transition), "wrong round-two Movement transition")
    p4.start_window(take, alias, turn, "movement")
    proximity_snapshot(view, turn, command, take("objective_marker_phase_start_proximity_snapshot"), alias, "movement")
    entered = dict(turn, phase="movement")
    require(digest(take("movement_phase_entered")) == digest(entered), "wrong round-two Movement entry")
    request = attached_movement(ctx, entered, take("decision_requested"))
    alias(request["request_id"], "request")
    return request, [commander, *gains]


def intact_wounds(ctx, view, *, normal):
    cards = view["model_display_by_id"]
    require(set(cards) == set.union(*ctx.members.values()), "wrong attached model cards")
    starting = {CLAWS: 1, HARP: 3, ENEMY: 20}
    wounds = {}
    for unit, members in ctx.members.items():
        for model in members:
            card = cards[model]
            start, left = card["starting_wounds"], card["wounds_remaining"]
            require(fields(card, dict(model_instance_id=model, unit_instance_id=unit, visible_status="visible"))
                    and type(start) is type(left) is int and start == left and left > 0, "expected intact models")
            if normal:
                require(start == starting[unit], "wrong attached starting wounds")
            wounds[model] = left
    return wounds


def unanswered(view, issued):
    req = view["pending_decision"]
    ui = req["interaction"]
    battlefield = view["battlefield_view"]["interaction"]
    family = issued["decision_type"]
    if family in (p4.REACTION, STRATAGEM, SHOOTING, SHOOTING_TYPE) or (
            family in (MOVE, ACTION) and issued["actor_id"] == B) or (family == MOVE and view["battle_round"] == 2):
        reaction = family == p4.REACTION
        shooting = family in (SHOOTING, SHOOTING_TYPE)
        proposal = issued["payload"]["proposal_request"] if reaction else None
        ids = [o["option_id"] for o in issued["options"]]
        selected = [ATTACHED] if family == SHOOTING_TYPE else [ENEMY] if family == ACTION else []
        p4.fixed_interaction(ui, selected, ids, reaction, followup=STRATAGEM if family == STRATAGEM else None)
        refs = ([dict(reference_kind="decision_option", reference_id=key) for key in ids]
                if family in (p4.REACTION, SHOOTING, MOVE) else [])
        expected = dict(request_id=issued["request_id"], selected_or_acting_entity_ids=selected,
                        legal_candidate_refs=refs, measurement_overlays=[], path_overlays=[])
        stratagem = {"shooting": "Draught of Terror", "charge": "Warp Surge", "fight": "Binding Shadow",
                     "command": "Death Denied"}.get(view["current_battle_phase"])
        name = {p4.REACTION: "Fire Overwatch", STRATAGEM: stratagem, SHOOTING: "Shooting unit selection",
                SHOOTING_TYPE: "Shooting type selection",
                MOVE: "Be'lakor Movement selection" if issued["actor_id"] == B else "attached Movement selection",
                ACTION: "Be'lakor Movement action"}[family]
        require(digest(req) == digest(dict(issued, schema_version="decision-request-view-v6-viewer-identities",
                                           is_parameterized=reaction, interaction=ui))
                and digest(view["pending_proposal"]) == digest(proposal)
                and digest(battlefield) == digest(expected) and (shooting or view["public_stratagem_use_records"] == []),
                "wrong unanswered " + name)
        return
    require(view["pending_proposal"] is None, "unexpected proposal for finite decision")
    if family == ORDER and view["battle_round"] == 2:
        # No residual Shooting candidate or selected model may accompany this order.
        ids = [o["option_id"] for o in issued["options"]]
        limits = dict(candidate_option_ids=ids, minimum_selections=None, maximum_selections=None, entity_kinds=[],
                      placement_kinds=[], maximum_distance_in=None, minimum_enemy_distance_in=None,
                      must_preserve_coherency=None, may_enter_engagement_range=None, exact_model_count=None,
                      submission_schema_ref="finite-submission.schema.json", proposal_schema_ref=None)
        order = dict(interaction_kind="ordered_sequencing", required_inputs=["ordered_options"])
        variant = dict(order, variant_id="finite_option", display_label="Confirm Order", proposal_schema_ref=None)
        interaction = dict(order, schema_version="interaction-descriptor-v2-variants", submission_kind="finite",
                           submission_variants=[variant], proposal_kind=None, constraints=limits,
                           selected_entity_ids=[],
                           display_hints=dict(confirm_label="Confirm Order", decline_label=None))
        expected = dict(issued, schema_version="decision-request-view-v6-viewer-identities",
                        is_parameterized=False, interaction=interaction)
        require(digest(req) == digest(expected) and digest(battlefield) == digest(dict(
            request_id=issued["request_id"], selected_or_acting_entity_ids=[], legal_candidate_refs=[],
            measurement_overlays=[], path_overlays=[])), "wrong unanswered round-two sequencing interaction")
        return
    action = issued["decision_type"] == ACTION
    selected = [ATTACHED] if action else []
    kind, inputs, count = {
        ORDER: ("ordered_sequencing", ["ordered_options"], None),
        FORM: ("opportunity_window", ["selected_option"], 1),
        MOVE: ("entity_selection", ["selected_entities"], 1),
        ACTION: ("finite_option_list", ["selected_option"], 1),
    }[issued["decision_type"]]
    variant, = ui["submission_variants"]
    if action:
        constraints = ui["constraints"]
        require(variant["display_label"] == "Confirm Option"
                and matches(ui["display_hints"], dict(confirm_label="Confirm Option", decline_label=None))
                and constraints["entity_kinds"] == []
                and type(constraints["minimum_selections"]) is type(constraints["maximum_selections"]) is int
                and fields(battlefield, dict(selected_or_acting_entity_ids=selected, legal_candidate_refs=[])),
                "wrong attached Movement action interaction")
    require(digest(reader.decision(req)) == digest(issued)
            and battlefield["request_id"] == issued["request_id"]
            and (issued["decision_type"] != MOVE or (
                ui["constraints"]["entity_kinds"] == ["unit"]
                and fields(view["battlefield_view"]["interaction"], dict(
                    selected_or_acting_entity_ids=[], measurement_overlays=[], path_overlays=[],
                    legal_candidate_refs=[dict(reference_kind="decision_option", reference_id=ATTACHED)]))))
            and fields(ui, dict(schema_version="interaction-descriptor-v2-variants", submission_kind="finite",
                                interaction_kind=kind, required_inputs=inputs, proposal_kind=None,
                                selected_entity_ids=selected))
            and fields(variant, dict(variant_id="finite_option", interaction_kind=kind, required_inputs=inputs,
                                     proposal_schema_ref=None))
            and fields(ui["constraints"], dict(candidate_option_ids=[o["option_id"] for o in issued["options"]],
                                                minimum_selections=count, maximum_selections=count,
                                                submission_schema_ref="finite-submission.schema.json")),
            "wrong unanswered decision or interaction")


def form_route(mode):
    # Both Normal Shooting routes require the free answer. Keep each route's original order and form.
    if mode in SECOND_COMMAND_MODES:
        return PASS_DRAUGHT, *FORM_MODES[SECOND_COMMAND_MODES[mode][0]]
    for routes in (NORMAL_MODES, WARP_MODES, BINDING_MODES, DEATH_MODES, DEFENDER_UNIT_MODES,
                   DEFENDER_HOLD_MODES, DEFENDER_DECLINE_MODES, DEFENDER_END_MODES):
        if mode in routes:
            return PASS_DRAUGHT, *FORM_MODES[routes[mode]]
    mode = SHOOTER_MODES.get(mode, mode)
    order_mode, form = FORM_MODES.get(POST_FORM_MODES.get(mode, mode), (mode, None))
    return mode, order_mode, form


def verify_placement(ctx, saved, mode=VERIFY_PLACEMENT, *, collected=None):
    public, aliases = [], []
    second = SECOND_COMMAND_MODES.get(mode)
    round_two = second is not None or mode in DEFENDER_END_MODES
    defender_decline = round_two or mode in DEFENDER_DECLINE_MODES
    defender_hold = defender_decline or mode in DEFENDER_HOLD_MODES
    defender = defender_hold or mode in DEFENDER_UNIT_MODES
    death = defender or mode in DEATH_MODES
    binding = death or mode in BINDING_MODES
    warp = binding or mode in WARP_MODES
    normal = warp or mode in NORMAL_MODES
    shooter = normal or mode in SHOOTER_MODES
    mode, order_mode, form = form_route(mode)
    expected = {p: placement_events(p, order_mode, form, mode, shooter=shooter, normal=normal, warp=warp,
                                    binding=binding, death=death, defender=defender, defender_hold=defender_hold,
                                    defender_decline=defender_decline, defender_end=round_two,
                                    second_order=second[1] if second else None)
                for p in PLAYERS}
    if binding:
        # The full A history exceeds Core's revision retention limit. Start at
        # the saved placement cursor and follow both viewers until the stop.
        collected = collect_history(ctx, saved["baseline"], expected)
    if second:
        actor, family = A, MOVE
    elif round_two:
        actor, family = B, ORDER
    elif defender_decline:
        actor, family = B, SHOOTING
    elif defender_hold:
        actor, family = A, p4.REACTION
    elif defender:
        actor, family = B, ACTION
    elif warp:
        actor, family = B, MOVE if death else STRATAGEM
    elif normal or mode in DECLINE_MODES:
        actor, family = A, STRATAGEM
    elif mode in DRAUGHT_MODES:
        actor, family = A, SHOOTING_TYPE if shooter else SHOOTING
    elif mode in HOLD_MODES:
        actor, family = B, p4.REACTION
    elif form:
        actor, family = A, ACTION if mode in UNIT_MODES else MOVE
    else:
        actor, family = B, ORDER if mode == VERIFY_PLACEMENT else FORM
    for viewer in PLAYERS:
        old = saved["baseline"][viewer]
        meta, view = pending(ctx, viewer, actor, family)
        history, event_ids = placement_history(ctx, viewer, old, meta, expected[viewer], collected)
        start = len(PLACEMENT_EVENTS)
        end = start + len(ORDER_EVENTS[order_mode])
        placement, sequencing_events = history[:start], history[start:end]
        record = history[0]
        issued = record["request"]
        # Metadata outside the lifecycle and checkpoint fields must still
        # describe the exact same player and session as at fixture creation.
        initial = dict(meta, event_cursor=old["cursor"], session_revision=old["revision"],
                       projection_state_hash=old["projection"], lifecycle_status=waiting(A, PLACE, issued["request_id"]))
        require(digest(initial) == saved["checkpoints"][viewer]
                and deployment_digest(ctx, view, issued) == old["deployment"], "placement differs from fixture")
        if second:
            phase = "movement"
        elif round_two:
            phase = "command"
        elif defender_decline:
            phase = "shooting"
        elif death:
            phase = "movement"
        elif binding:
            phase = "command"
        elif warp:
            phase = "fight"
        elif normal:
            phase = "charge"
        elif family in (STRATAGEM, SHOOTING, SHOOTING_TYPE):
            phase = "shooting"
        else:
            phase = "movement" if form else "command"
        attached = recorded_placement(ctx, view, placement, phase, active=B if binding and not round_two else A,
                                      battle_round=2 if round_two else 1)
        order = sequencing(ctx, placement)
        proposal = issued["payload"]["proposal_request"]
        public.append(dict(placements=attached, participants=order["payload"]["participants"],
                           models=view["battlefield_view"]["authoritative"]["models_by_id"]))
        if shooter:
            public[-1]["wounds"] = intact_wounds(ctx, view, normal=normal)
        local = [old["cursor"], meta["event_cursor"], issued["request_id"],
                 proposal["source_decision_request_id"], proposal["source_decision_result_id"],
                 record["record_id"], record["result"]["result_id"], order["request_id"],
                 placement[-3]["timing_window"]["window_id"],
                 history[2]["transition_batch"]["placements"][0]["source_event_id"], *event_ids]

        def alias(value, kind):
            require(re.fullmatch("view-" + kind + "-" + reader.SHA, value), "invalid attached history alias")
            local.append(value)

        if binding:
            turn_snapshots(ctx, view, round_two=round_two)

        current = order
        if sequencing_events:
            current = recorded_order(ctx, order, sequencing_events, order_mode)
            choice = sequencing_events[0]
            local.extend([choice["record_id"], choice["result"]["result_id"], current["request_id"]])
        gains = sequencing_events[1:-2]
        command = []
        spend = None
        next_gains = ()
        second_gains = ()
        if form:
            after_form = end + len(FORM_EVENTS)
            first_aura_window = recorded_form(ctx, current, form, history[end:after_form], event_ids[end:after_form])
            local.extend([history[end]["record_id"], history[end]["result"]["result_id"], first_aura_window])
            # Only a Shadow-first history has a deferred gain in this slot.
            command_start = after_form + (1 if order_mode == VERIFY_SHADOW else 0)
            command_end = command_start + len(COMMAND_EVENTS)
            gains.extend(history[after_form:command_start])
            command = history[command_start:command_end]
            current = movement_request(ctx, command, placement[-3], local)
        if mode in POST_FORM_MODES:
            unit_end = command_end + len(UNIT_EVENTS)
            current = recorded_unit(current, history[command_end:unit_end], local)
        if mode in HOLD_MODES or mode in DECLINE_MODES or mode in DRAUGHT_MODES:
            hold_end = unit_end + len(HOLD_EVENTS)
            current, movement_end, overwatch_catalog = recorded_hold(ctx, current, history[unit_end:hold_end], alias)
            alias(overwatch_catalog, "record")
            if mode in HOLD_MODES:
                alias(current["request_id"], "request")
            else:
                # The phase opening and closing use the same local control record.
                movement = command[-3]
                source = movement["source_objective_control_record"]
                boundary = history[unit_end + HOLD_EVENTS.index("end_boundary_objective_control_determined")]
                if not binding:
                    require(boundary["record_ids"] == [source["record_id"]], "wrong Movement control reference")
                public[-1].update(control=source["results"], proximity=movement["objective_ids_by_unit_instance_id"])
                if binding:
                    # The board is unchanged from A's opening turn through the Movement snapshot.
                    first = placement[PLACEMENT_EVENTS.index("primary_turn_start_evidence_recorded")]
                    opening = dict(game_id=ctx.game, active_player_id=A, battle_round=1)
                    initial = command[COMMAND_EVENTS.index("objective_marker_phase_start_proximity_snapshot")]
                    control = command[COMMAND_EVENTS.index("end_boundary_objective_control_determined")]
                    proximity_snapshot(view, opening, movement, initial, alias, "command", boundary=control)
                    proximity_snapshot(view, opening, initial, movement, alias, "movement", boundary=boundary)
                    turn_start(view, opening, first, movement, alias, 0)
                # after_overwatch registers B's issued request along with its one answer.
                decline_end = hold_end + len(DECLINE_EVENTS)
                current = recorded_decline(view, current, movement_end, movement, history[hold_end:decline_end],
                                           alias, owner=A)
        if mode in DRAUGHT_MODES:
            draught_end = decline_end + len(DRAUGHT_EVENTS[mode])
            current, spend = recorded_draught(view, current, history[decline_end:draught_end], mode, alias)
        if shooter:
            shooter_end = draught_end + len(SHOOTER_EVENTS)
            current = recorded_shooter(current, history[draught_end:shooter_end], alias)
            if normal:
                # normal_shooting registers the type request together with its answer.
                snapshot = history[hold_end + DECLINE_EVENTS.index("objective_marker_phase_start_proximity_snapshot")]
                normal_end = shooter_end + len(NORMAL_EVENTS)
                current, charge = recorded_normal(view, current, snapshot, history[shooter_end:normal_end], alias)
                if warp:
                    warp_end = normal_end + len(WARP_EVENTS)
                    warp_history = history[normal_end:warp_end]
                    current = recorded_warp(view, current, charge, warp_history, alias)
                    if binding:
                        binding_end = warp_end + len(binding_events(viewer))
                        current, next_gains, next_command = recorded_binding(
                            ctx, view, viewer, current, warp_history, history[warp_end:binding_end], alias)
                    if death:
                        death_end = binding_end + len(DEATH_EVENTS)
                        current = recorded_death(ctx, view, current, next_command, history[binding_end:death_end], alias)
                        if defender:
                            defender_end = death_end + len(UNIT_EVENTS)
                            current = recorded_unit(current, history[death_end:defender_end], local, defender=True)
            else:
                alias(current["request_id"], "request")
        if defender_hold:
            # Both turns use the same catalog entry for this viewer. Only the
            # first offer registers it, while each window and request is fresh.
            held = defender_end + len(HOLD_EVENTS)
            movement = history[binding_end + DEATH_EVENTS.index("objective_marker_phase_start_proximity_snapshot")]
            current, movement_end, catalog = recorded_hold(
                ctx, current, history[defender_end:held], alias, movement=movement)
            require(catalog == overwatch_catalog, "changed Fire Overwatch catalog record")
            if defender_decline:
                declined = held + len(OVERWATCH_DECLINE_EVENTS)
                decline = history[held:declined]
                current = recorded_decline(view, current, movement_end, movement, decline, alias, owner=B)
                if round_two:
                    shooting = decline[OVERWATCH_DECLINE_EVENTS.index("objective_marker_phase_start_proximity_snapshot")]
                    stop = declined + len(defender_end_events(viewer))
                    prior = history[declined:stop]
                    current, opened, fight = recorded_defender_end(ctx, view, viewer, current, shooting, prior, alias)
                    if second:
                        # The first private Command checkpoint was removed from
                        # A's payloads only. Align the second aura IDs from the end.
                        tail = history[stop:]
                        current, second_gains = recorded_second_command(
                            ctx, view, viewer, current, opened, fight, tail, event_ids[-len(tail):], alias, *second[1:],
                            first_aura_window=first_aura_window)
            else:
                alias(current["request_id"], "request")
        command_points(view, gains, command, spend, next_gains=next_gains, second_gains=second_gains)
        unanswered(view, current)
        require(len(set(local)) == len(local), "reused player alias")
        aliases.append(set(local))
    require(aliases[0].isdisjoint(aliases[1]) and matches(*public), "inconsistent player histories")


def prepare(ctx, body):
    created = http_setup.request(ADMIN, "/sessions", body, expected=201)
    metadata(ctx, created, ADMIN, "created")
    require(created["session_revision"] == 0, "not a new session")
    command(ctx, ADMIN, created["session_revision"], dict(submission_kind="start_session"))
    seen = set()
    selected = {}
    last = {}
    for actor, family in STEPS:
        meta, view = pending(ctx, actor, actor, family)
        req = view["pending_decision"]
        key = req["request_id"]
        require(key not in seen and (actor not in last or meta["session_revision"] >= last[actor]["session_revision"]),
                "repeated or stale request")
        seen.add(key)
        if family == PLACE:
            require(actor == B and matches(meta, last[B]), "unexpected checkpoint after defender selection")
            answer = defender_placement(deployment(ctx, view, selected[B]))
        else:
            if family == SELECT:
                deployment(ctx, view)
                selected[actor] = req
                choice = req["options"][0]["option_id"]
            else:
                choice = private_choice(ctx, view)
            answer = dict(submission_kind="finite_option", option_id=choice)
        last[actor] = command(ctx, actor, meta["session_revision"], answer, key)
    return checkpoints(ctx, selected[A], last[A])


def receipt(path, mode):
    require(path.is_file() and path.stat().st_size <= 1024, "missing or oversized receipt")
    saved = json.loads(path.read_bytes())
    keys = {"session_id", "checkpoints"}
    require((set(saved) == keys | {"baseline"} or (mode == VERIFY and set(saved) == keys))
            and re.fullmatch(SESSION, saved["session_id"])
            and set(saved["checkpoints"]) == set(PLAYERS)
            and all(re.fullmatch(reader.SHA, saved["checkpoints"][p]) for p in PLAYERS), "invalid receipt")
    if "baseline" in saved:
        require(set(saved["baseline"]) == set(PLAYERS), "missing player baseline")
        for item in saved["baseline"].values():
            require(set(item) == {"revision", "cursor", "projection", "deployment"}
                    and type(item["revision"]) is int and item["revision"] > 0
                    and re.fullmatch(CURSOR, item["cursor"]) and re.fullmatch(reader.SHA, item["projection"])
                    and re.fullmatch(reader.SHA, item["deployment"]), "invalid player baseline")
    return saved


def main(argv):
    form_modes = (*FORM_MODES, *POST_FORM_MODES, *SHOOTER_MODES, *NORMAL_MODES, *WARP_MODES, *BINDING_MODES,
                  *DEATH_MODES, *DEFENDER_UNIT_MODES, *DEFENDER_HOLD_MODES, *DEFENDER_DECLINE_MODES,
                  *DEFENDER_END_MODES, *SECOND_COMMAND_MODES)
    modes = (FRESH, VERIFY, *ORDER_EVENTS, *form_modes)
    require(not argv or (len(argv) == 2 and argv[0] in modes),
            "use no arguments for offline validation or an exact mode and private receipt")
    if argv:
        mode, name = argv
        path = Path(name)
        require(path.is_absolute() and re.fullmatch(r"attached495-[0-9a-f]{32}\.json", path.name)
                and path.parent == LOCAL == LOCAL.resolve() and path.resolve() == path and LOCAL.is_dir(),
                "invalid private receipt path")
        if mode == FRESH:
            require(not path.exists(), "receipt already exists")
        for actor in ((ADMIN, *PLAYERS) if mode == FRESH else PLAYERS):
            token = os.environ.get(http_setup.TOKENS[actor], "")
            require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    identity()
    inputs = setup()
    if argv and mode != FRESH:
        saved = receipt(path, mode)
        ctx = fixture(inputs, saved["session_id"])
        if mode in form_modes:
            verify_placement(ctx, saved, mode)
            if mode in SECOND_COMMAND_MODES:
                opening, second_order, second_form = SECOND_COMMAND_MODES[mode]
                order, source = FORM_MODES[opening]
                names = {VERIFY_COMMANDER: "Strategic Commander", VERIFY_SHADOW: "Shadow Form"}
                print(f"PASS - both histories confirm {names[order]} first and {ctx.shadow_catalog[source]['name']} "
                      "in round one, A declining Draught of Terror for free, B skipping Be'lakor, "
                      f"then {names[second_order]} first and {ctx.shadow_catalog[second_form]['name']} in round two. "
                      "Two aura evaluations per round, A at 3 CP, B at 5 CP, no score change, "
                      "three turn snapshots, twelve unchanged poses and wounds, "
                      "and A's unanswered round-two Movement unit selection.")
                return
            round_two = mode in DEFENDER_END_MODES
            defender_decline = round_two or mode in DEFENDER_DECLINE_MODES
            defender_hold = defender_decline or mode in DEFENDER_HOLD_MODES
            defender = defender_hold or mode in DEFENDER_UNIT_MODES
            death = defender or mode in DEATH_MODES
            binding = death or mode in BINDING_MODES
            warp = mode in WARP_MODES
            normal = mode in NORMAL_MODES
            shooter = mode in SHOOTER_MODES
            mode, order, source = form_route(mode)
            first = "Strategic Commander" if order == VERIFY_COMMANDER else "Shadow Form"
            if mode in DRAUGHT_MODES:
                answer = ("using Draught of Terror on the attached unit for 1 CP with two resolved effects"
                          if mode == USE_DRAUGHT else "declining Draught of Terror for free")
                choice = ("A selecting the attached shooter once and leaving Normal Shooting unanswered"
                          if shooter else "A's unanswered Shooting unit selection")
                if binding:
                    last = "leaving Death Denied unanswered in B's Command phase"
                    if death:
                        if defender_decline:
                            finish = ("B skipping Be'lakor once with Complete Shooting Phase and leaving B's "
                                      "round-two sequencing order unanswered with A active" if round_two else
                                      "leaving B's choice of Be'lakor or Complete Shooting Phase unanswered")
                            movement = ("selecting Be'lakor once, choosing Remain Stationary once, "
                                        f"A declining Fire Overwatch once for free and {finish}")
                        elif defender_hold:
                            movement = ("selecting Be'lakor once, choosing Remain Stationary once "
                                        "and leaving A's Fire Overwatch unanswered")
                        elif defender:
                            movement = "selecting Be'lakor once and leaving all five Movement actions unanswered"
                        else:
                            movement = "leaving B's Be'lakor Movement choice unanswered"
                        last = "declining Death Denied three times for free and " + movement
                    choice = ("A selecting the attached shooter once, choosing Normal Shooting without attacks, "
                              f"declining Warp Surge once for free, B declining Binding Shadow once for free and {last}")
                elif warp:
                    choice = ("A selecting the attached shooter once, choosing Normal Shooting without attacks, "
                              "declining Warp Surge once for free and leaving B's Binding Shadow unanswered "
                              "at the end of A's Fight phase")
                elif normal:
                    choice = ("A selecting the attached shooter once, choosing Normal Shooting without attacks "
                              "and leaving Warp Surge unanswered in Charge")
                stop = f"B declining Fire Overwatch once for free, A {answer} and {choice}"
            elif mode in DECLINE_MODES:
                stop = ("A's attached Remain Stationary action with no reserves, B declining Fire Overwatch "
                        "once for free and A's unanswered Draught of Terror in Shooting")
            elif mode in HOLD_MODES:
                stop = "A's attached Remain Stationary action with no reserves and B's unanswered Fire Overwatch"
            elif mode in UNIT_MODES:
                stop = "A's attached unit selection and unanswered Movement action"
            else:
                stop = "A's unanswered attached Movement choice"
            cp = (2, 3) if binding else (0 if mode == USE_DRAUGHT else 1, 2)
            print(f"PASS - both histories confirm {first} first and {ctx.shadow_catalog[source]['name']}, "
                  f"two aura evaluations, A at {cp[0]} CP, B at {cp[1]} CP, "
                  "no score change, twelve unchanged poses "
                  f"and {stop}.")
        elif mode in (VERIFY_COMMANDER, VERIFY_SHADOW):
            verify_placement(ctx, saved, mode)
            choice = "Strategic Commander first, B at 1 CP" if mode == VERIFY_COMMANDER else "Shadow Form first, B at 0 CP"
            print(f"PASS - both histories confirm one attached deployment, eleven reviewed poses, unchanged defender, {choice}, "
                  "A at 0 CP and B's unanswered Shadow Form choice.")
        elif mode == VERIFY_PLACEMENT:
            verify_placement(ctx, saved)
            print("PASS - both histories confirm one attached deployment, eleven reviewed poses, unchanged defender "
                  "and B's unanswered sequencing decision in round one Command.")
        else:
            current = checkpoints(ctx)
            require(fields(current, saved), "player checkpoint changed")
            print("PASS - both players are unchanged at A's unanswered attached deployment.")
        return
    ctx = fixture(inputs, "session-attached495-" + secrets.token_hex(16))
    body = creation(inputs, ctx.game)
    print("PASS - strict Core 49.5.0 setup with one Leader, ten Bodyguards and one defender.")
    if argv:
        with path.open("x", encoding="utf-8") as stream:
            saved = prepare(ctx, body)
            json.dump(saved, stream, allow_nan=False)
        print("PASS - both views verified. Leave A's attached deployment unanswered.")


def run(argv):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, ImportError, ValueError, KeyError, TypeError,
            AttributeError, IndexError, RuntimeError, OverflowError) as error:
        raise SystemExit("Attached deployment failed - " + type(error).__name__) from None


if __name__ == "__main__":
    # An unexpected dependency failure can include the private request in its exception text.
    sys.excepthook = lambda kind, _value, _trace: print("Attached deployment failed - " + kind.__name__, file=sys.stderr)
    run(sys.argv[1:])
