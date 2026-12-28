"""Test only. Validate a strict Core 49.5.0 attached deployment offline by default.

--fresh-empty-loopback-19159 requires a new, verified disposable host. There is
no public session listing. Never retry a mutation. Discard the host on failure.
--verify re-reads each player's checkpoint using only authenticated player GETs.
"""

import hashlib
import http.client
import json
import os
import re
import runpy
import secrets
import sys
from dataclasses import dataclass, replace
from pathlib import Path
from types import SimpleNamespace

HERE = Path(__file__).resolve().parent
LOCAL = HERE.parents[1] / ".local"
RUNTIME = LOCAL / "core-49.5.0"
BUILD = "warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326"
FRESH = "--fresh-empty-loopback-19159"
VERIFY = "--verify"
SESSION = r"session-attached495-[a-f0-9]{32}"

# Reuse the direct loopback transports only. Their Standard setup, catalog,
# mission and historical build checks do not apply to this tournament game.
http_setup = SimpleNamespace(**runpy.run_path(str(HERE / "prepare_p3c_session.py")))
reader = SimpleNamespace(**runpy.run_path(str(HERE / "prepare_p4_fresh_match.py")))
matches = reader.matches
ADMIN = http_setup.ADMIN
A, B = PLAYERS = reader.PLAYERS
ARMIES = {A: "army-alpha", B: "army-beta"}
LAYOUT = "take-and-hold-vs-purge-the-foe-layout-1"
HARP, CLAWS, ENEMY = "army-alpha:harp", "army-alpha:claws", "army-beta:belakor"
ATTACHED = "attached-unit:army-alpha:claws"
RESERVE = "select_reserve_declaration"
SELECT, PLACE = "select_deployment_unit", "submit_deployment_placement"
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

    @property
    def game(self):
        return self.session.removeprefix("session-")


def fixture(inputs, session):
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
                   inputs["ruleset_descriptor"].ruleset_id.to_payload(), reference, inputs["mission_setup"].to_payload(), rosters, members)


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
                                  viewer_player_id=viewer, game_id=ctx.game, stage="setup", player_ids=list(PLAYERS),
                                  mission_setup=ctx.mission, projection_state_hash=state_hash,
                                  rules_catalog=dict(ctx.catalog, projection_schema="rules-catalog-view-v2")))
            and state_hash == digest({k: v for k, v in view.items() if k != "projection_state_hash"}),
            "stale or foreign projection")
    req = view["pending_decision"]
    require(req and req["schema_version"] == "decision-request-view-v6-viewer-identities"
            and req["actor_id"] == actor and req["decision_type"] == family
            and req["is_parameterized"] is (family == PLACE)
            and re.fullmatch("view-request-" + reader.SHA, req["request_id"])
            and matches(meta["lifecycle_status"], dict(stage="setup", status_kind="waiting_for_decision",
                        actor_id=actor, decision_type=family, pending_request_id=req["request_id"],
                        message=None, payload=None)), "unexpected setup decision")
    return meta, view


def board(ctx, view, placed):
    require(fields(view, dict(current_setup_step="deploy_armies", active_player_id=None, current_battle_phase=None,
                              battle_round=0, nested_interaction_requests=[], public_army_rosters=ctx.rosters,
                              public_secondary_mission_choices=[dict(FIXED, player_id=p, hidden=False, selected=True)
                                                                for p in PLAYERS])), "wrong setup or public rosters")
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(set(rows) == set.union(*ctx.members.values()), "wrong battlefield membership")
    for component, models in ctx.members.items():
        owner = B if component == ENEMY else A
        deployed = placed and owner == B
        pose = dict(position=dict(x_inches=40.8, y_inches=2.4, z_inches=0), facing_degrees=0) if deployed else None
        for model in models:
            row = rows[model]
            require(fields(row, dict(entity_kind="model", model_instance_id=model, owner_player_id=owner,
                                     unit_instance_id=component, rules_unit_instance_id=ENEMY if owner == B else ATTACHED,
                                     state="placed" if deployed else "undeployed", pose=pose,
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


def defender_placement(proposal):
    require(proposal["player_id"] == B and proposal["unit_instance_id"] == ENEMY, "only B may place")
    model, = proposal["model_instance_ids"]
    payload = {k: proposal[k] for k in ("proposal_kind", "game_id", "ruleset_descriptor_hash",
               "setup_step", "player_id", "unit_instance_id", "placement_kind", "context")}
    payload.update(proposal_request_id=proposal["request_id"], model_placements=[
        dict(army_id=ARMIES[B], player_id=B, unit_instance_id=proposal["unit_instance_id"], model_instance_id=model,
             pose=dict(position=dict(x=40.8, y=2.4, z=0.0), facing=dict(degrees=0.0)))])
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


def checkpoints(ctx, selection=None, committed=None):
    # Both viewers receive the public proposal. Never use A's request ID as
    # B's authority or compare player revisions. Retain only private digests.
    checks = {}
    public = []
    aliases = []
    for viewer in PLAYERS:
        meta, view = pending(ctx, viewer, A, PLACE)
        if viewer == A and committed is not None:
            require(matches(meta, committed), "unexpected checkpoint after selection")
        proposal = deployment(ctx, view, selection if viewer == A else None)
        local = ("request_id", "source_decision_request_id", "source_decision_result_id")
        aliases.append({proposal[k] for k in local})
        public.append({k: v for k, v in proposal.items() if k not in local})
        checks[viewer] = digest(meta)  # Includes the validated hash of the entire viewer projection.
    require(matches(*public) and aliases[0].isdisjoint(aliases[1]), "inconsistent player proposals")
    return checks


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
    return dict(session_id=ctx.session, checkpoints=checkpoints(ctx, selected[A], last[A]))


def receipt(path):
    require(path.is_file() and path.stat().st_size <= 1024, "missing or oversized receipt")
    saved = json.loads(path.read_bytes())
    require(set(saved) == {"session_id", "checkpoints"} and re.fullmatch(SESSION, saved["session_id"])
            and set(saved["checkpoints"]) == set(PLAYERS)
            and all(re.fullmatch(reader.SHA, saved["checkpoints"][p]) for p in PLAYERS), "invalid receipt")
    return saved


def main(argv):
    require(not argv or (len(argv) == 2 and argv[0] in (FRESH, VERIFY)),
            "use no arguments for offline validation or an exact mode and private receipt")
    if argv:
        mode, name = argv
        path = Path(name)
        require(path.is_absolute() and re.fullmatch(r"attached495-[0-9a-f]{32}\.json", path.name)
                and path.parent == LOCAL == LOCAL.resolve() and path.resolve() == path and LOCAL.is_dir(),
                "invalid private receipt path")
        if mode == FRESH:
            require(not path.exists(), "receipt already exists")
        for actor in (PLAYERS if mode == VERIFY else (ADMIN, *PLAYERS)):
            token = os.environ.get(http_setup.TOKENS[actor], "")
            require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    identity()
    inputs = setup()
    if argv and mode == VERIFY:
        saved = receipt(path)
        ctx = fixture(inputs, saved["session_id"])
        require(checkpoints(ctx) == saved["checkpoints"], "player checkpoint changed")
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
