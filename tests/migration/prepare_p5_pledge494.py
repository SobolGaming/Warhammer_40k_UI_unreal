"""Round-one Coterie pledge on a fresh Core 49.4.0 host at 127.0.0.1:19159.

--prepare deploys two Warlords and stops at A's unanswered quantity request.
Only Unreal submits the pledge. --verify reads both players' public histories.
Keep the receipt private and never retry a mutation.
"""

import http.client
import os
import re
import runpy
import secrets
from dataclasses import replace
from pathlib import Path
from types import SimpleNamespace

single = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_ch494.py"))))
co, ow, core, digest = single.co, single.ow, single.core, single.digest
A, B = PLAYERS = ow.PLAYERS
PREFIX = "p5pledge494-"
SESSION = "session-" + PREFIX + r"[0-9a-f]{32}"
ENV = "WH_P5PLEDGE494_DISPOSABLE_SESSION"
LAYOUT = "purge-the-foe-vs-disruption-layout-2"
ARMY = {A: "court-a", B: "court-b"}
UNITS = {p: ARMY[p] + ":fulgrim" for p in PLAYERS}
MODELS = {p: UNITS[p] + ":000004077:fulgrim-epic-hero:001" for p in PLAYERS}
START = {A: (4.0, 55.5, 0), B: (40.0, 4.5, 180)}
FACTION = "emperors-children"
COTERIE = "coterie-of-the-conceited"
QUANTITY = "submit_faction_rule_battle_round_quantity"
KIND = "battle_round_quantity"
SOURCE = f"gw-11e-faction-detachments-2026-27:detachment:{FACTION}:{COTERIE}"
HOOK = "warhammer_40000_11th:emperors_children:coterie:pledges:start"
LABEL = "Pledge enemy units destroyed this battle round"
ORDER = "resolve_sequencing_order"
NEXT = "select_primary_mission_choice"
ARMY_RULE = "faction-app:emperors-children:army-rules"
EVENTS = ["decision_recorded", "emperors_children_coterie_pledged", "command_points_gained",
          "command_points_gained", "timing_window_resolved", "timing_window_opened",
          "decision_requested", "primary_mission_choice_requested"]
STEPS = ((A, "select_secondary_missions"), (B, "select_secondary_missions"),
         (A, "select_reserve_declaration"), (B, "select_reserve_declaration"),
         (B, "select_deployment_unit"), (B, "submit_deployment_placement"),
         (A, "select_deployment_unit"), (A, "submit_deployment_placement"))


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Coterie pledge 49.4 failed - {reason}")


def configuration(*, layout=LAYOUT):
    # December Court's strict Warlord-only fixture and the Coterie catalog
    # composition from Core's Mercurial/Coterie scenario, with December sources.
    from warhammer40k_core.build_identity import verified_engine_build_identity
    from warhammer40k_core.core.detachment import DetachmentDefinition
    from warhammer40k_core.engine.game_state import GameConfig
    from warhammer40k_core.engine.list_validation import DetachmentSelection
    from warhammer40k_core.engine.mission_setup import MissionSetup
    from warhammer40k_core.engine.mission_state_validation import runtime_ruleset_descriptor_for_mission_setup
    from warhammer40k_core.engine.missions import current_tournament_mission_pack
    from warhammer40k_core.engine.player_army_list import (
        army_muster_request_from_player_army_list, player_army_list_from_json_bytes,
    )
    from warhammer40k_core.rules.source_packages.warhammer_40000_11th import mfm_2026_12 as december

    require(verified_engine_build_identity().build_id == ow.BUILD, "wrong installed Core")
    prices = december.source_package()
    base, geometry = december.roster_catalog("court-of-slaughter")
    source, = (d for d in prices.faction_by_id(FACTION).detachments if d.detachment_id == COTERIE)
    require(source.detachment_point_cost == 3 and "purge-the-foe" in source.allowed_force_disposition_ids
            and all(d.detachment_id != COTERIE for d in base.detachments), "unexpected December detachment")
    coterie = DetachmentDefinition(
        detachment_id=source.detachment_id, canonical_detachment_id=source.detachment_id,
        name=source.name, faction_id=FACTION, detachment_point_cost=source.detachment_point_cost,
        force_disposition_ids=source.allowed_force_disposition_ids, source_ids=(source.source_id,))
    catalog = replace(base, detachments=(*base.detachments, coterie))
    full = player_army_list_from_json_bytes(december.roster_bytes("court-of-slaughter"))
    hero, = (u for u in full.units if u.selection.unit_selection_id == "fulgrim")
    require(hero.declared_points == 315 and hero.selection.datasheet_id == "000004077"
            and full.warlord_selection.unit_selection_id == "fulgrim", "wrong Warlord")
    armies = []
    for player in PLAYERS:
        selection = (DetachmentSelection(faction_id=FACTION, detachment_ids=(COTERIE,))
                     if player == A else replace(full.detachment_selection, enhancement_ids=()))
        roster = replace(full, army_list_id="pledge-" + ARMY[player], units=(hero,),
                         declared_total_points=hero.declared_points, attachment_declarations=(),
                         enhancement_assignments=(), detachment_selection=selection,
                         force_disposition_id="purge-the-foe" if player == A else "disruption",
                         provenance=replace(full.provenance, source_format="reviewed-december-test-subset"))
        armies.append(army_muster_request_from_player_army_list(
            catalog=catalog, army_list=roster, army_id=ARMY[player], player_id=player, points_source_package=prices))
    mission = MissionSetup.from_mission_pack(
        mission_pack=current_tournament_mission_pack(), mission_pool_entry_id="mission-" + layout,
        terrain_layout_id=layout, attacker_player_id=A, defender_player_id=B,
        attacker_force_disposition_id=armies[0].force_disposition_id,
        defender_force_disposition_id=armies[1].force_disposition_id)
    return GameConfig(
        game_id=PREFIX + secrets.token_hex(16), private_rng_seed=secrets.token_hex(32),
        ruleset_descriptor=runtime_ruleset_descriptor_for_mission_setup(mission, rules_overlay_ids=()),
        player_ids=PLAYERS, turn_order=PLAYERS, army_catalog=catalog, army_muster_requests=tuple(armies),
        fixed_secondary_mission_ids=("assassination", "bring_it_down", "cleanse"),
        model_geometries=geometry, mission_setup=mission)


def create():
    config = configuration()
    session = "session-" + config.game_id
    body = dict(schema_version="session-create-v6-numerical-identity", config=config.to_payload())
    created = core.request(core.ADMIN, "/sessions", body, expected=201)
    ow.metadata(created, session, core.ADMIN, "created")
    require(created["session_revision"] == 0, "unexpected creation revision")
    ow.command(session, core.ADMIN, created["session_revision"], dict(submission_kind="start_session"), prefix=PREFIX)
    return session


def placement(frame):
    actor, p = frame.viewer, frame.view["pending_proposal"]
    require(frame.request["is_parameterized"] is True and p["proposal_kind"] == "deployment_placement"
            and p["decision_type"] == "submit_deployment_placement" and p["request_id"] == frame.request["request_id"]
            and p["player_id"] == p["actor_id"] == actor and p["game_id"] == frame.view["game_id"]
            and p["unit_instance_id"] == UNITS[actor] and p["model_instance_ids"] == [MODELS[actor]]
            and p["terrain_layout_id"] == LAYOUT, "unexpected deployment")
    fields = ("proposal_kind", "game_id", "ruleset_descriptor_hash", "setup_step", "player_id",
              "unit_instance_id", "placement_kind", "context")
    x, y, angle = START[actor]
    pose = dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=angle))
    model = dict(army_id=ARMY[actor], player_id=actor, unit_instance_id=UNITS[actor],
                 model_instance_id=MODELS[actor], pose=pose)
    payload = dict({k: p[k] for k in fields}, proposal_request_id=p["request_id"], model_placements=[model])
    return dict(submission_kind="parameterized_payload", payload=payload)


def setup_answer(frame):
    actor, req = frame.viewer, frame.request
    kind = req["decision_type"]
    require(req["actor_id"] == actor and frame.view["stage"] == "setup", "wrong setup actor or stage")
    if kind == "submit_deployment_placement":
        return placement(frame)
    choices = {"select_secondary_missions": core.FIXED, "select_deployment_unit": "deploy:" + UNITS[actor],
               "select_reserve_declaration": "complete_reserve_declarations"}
    require(kind in choices and req["is_parameterized"] is False, "unexpected setup request")
    return co.target.finite(req, choices[kind])


def sequence_choice(frame):
    req, game = frame.request, frame.view["game_id"]
    data = req["payload"]
    conflict = data["sequencing_conflict"]
    window = conflict["timing_window"]
    pledge = HOOK + ":" + A
    participants = data["participants"]
    row, = (p for p in participants if p["participant_id"] == pledge)
    selected, = (o for o in req["options"] if o["payload"]["selected_participant_id"] == pledge)
    selection = selected["payload"]
    require(req["decision_type"] == ORDER and req["actor_id"] == A and req["is_parameterized"] is False
            and data["sequencing_model"] == "select_next_participant" and not data["previously_selected_participant_ids"]
            and window["game_id"] == conflict["game_id"] == game and window["active_player_id"] == A
            and type(window["battle_round"]) is int and window["battle_round"] == 1
            and window["descriptor"]["trigger_kind"] == "start_battle_round" and len(participants) == 2
            and {p["source_rule_id"] for p in participants} == {ARMY_RULE, SOURCE}
            and row["player_id"] == A and row["source_rule_id"] == SOURCE and row["requirement"] == "mandatory"
            and len(req["options"]) == 2 and co.fight.distinct([o["option_id"] for o in req["options"]])
            and selection["deciding_player_id"] == A and selection["sequencing_conflict_id"] == conflict["conflict_id"]
            and digest(selection["timing_window"]) == digest(window), "wrong round-start sequence")
    return selected


def expected_request(game, key):
    context = dict(game_id=game, battle_round=1, source_rule_id=SOURCE, hook_id=HOOK,
                   model_instance_id=MODELS[A], label=LABEL)
    option = dict(option_id=ow.SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    return dict(request_id=key, decision_type=QUANTITY, actor_id=A, payload=context, options=[option])


def check_quantity(frame):
    # Core 49.4 declares a flat context. Only the separate pending_proposal
    # augments it with the three current identities.
    view, req = frame.view, frame.request
    key = req["request_id"]
    issued = expected_request(view["game_id"], key)
    proposal = dict(issued["payload"], request_id=key, actor_id=A, decision_type=QUANTITY)
    status = frame.meta["lifecycle_status"]
    require(req["schema_version"] == "decision-request-view-v6-viewer-identities" and key.strip()
            and req["is_parameterized"] is True and digest(ow.decision(req)) == digest(issued)
            and digest(view["pending_proposal"]) == digest(proposal)
            and status["stage"] == "battle" and status["status_kind"] == "waiting_for_decision"
            and status["actor_id"] == A and status["decision_type"] == QUANTITY and status["pending_request_id"] == key,
            "wrong Warlord, offer, flat proposal or metadata")
    schema = "proposal-payload.schema.json#/$defs/battle_round_quantity"
    variant = dict(variant_id=KIND, display_label="Confirm Quantity", interaction_kind="quantity_selection",
                   required_inputs=["quantity"], proposal_schema_ref=schema)
    limits = dict(candidate_option_ids=[ow.SUBMIT], entity_kinds=[], exact_model_count=None, placement_kinds=[],
                  maximum_distance_in=None, minimum_enemy_distance_in=None, may_enter_engagement_range=None,
                  must_preserve_coherency=None, minimum_selections=None, maximum_selections=None,
                  proposal_schema_ref=schema, submission_schema_ref="parameterized-submission.schema.json")
    expected = dict(schema_version="interaction-descriptor-v2-variants", interaction_kind="quantity_selection",
                    submission_kind="parameterized", proposal_kind=KIND, selected_entity_ids=[MODELS[A]],
                    required_inputs=["quantity"], submission_variants=[variant], constraints=limits,
                    display_hints=dict(confirm_label="Confirm Quantity", decline_label=None))
    require(digest(req["interaction"]) == digest(expected), "wrong pledge interaction")
    frame.issued = issued


def check_board(view):
    board = view["battlefield_view"]["authoritative"]
    rows, shown = board["models_by_id"], view["model_display_by_id"]
    require(set(rows) == set(shown) == set(MODELS.values()), "unexpected battlefield")
    for player, model in MODELS.items():
        row, display = rows[model], shown[model]
        pose = row["pose"]
        xyz = pose["position"]
        point = (xyz["x_inches"], xyz["y_inches"], pose["facing_degrees"])
        require(row["state"] == "placed" and row["entity_kind"] == "model" and row["owner_player_id"] == player
                and row["model_instance_id"] == display["model_instance_id"] == model
                and row["unit_instance_id"] == row["rules_unit_instance_id"] == display["unit_instance_id"] == UNITS[player]
                and co.rect.numbers((*point, xyz["z_inches"]), (*START[player], 0))
                and display["datasheet_id"] == "000004077" and display["visible_status"] == "visible"
                and all(type(display[k]) is int and display[k] == 16 for k in ("starting_wounds", "wounds_remaining")),
                "wrong Fulgrim, health or pose")
    vp = [dict(player_id=p, victory_points=0, transactions=[]) for p in PLAYERS]
    require(digest(view["public_victory_point_ledgers"]) == digest(vp)
            and view["public_stratagem_use_records"] == [], "unexpected VP or stratagem")
    return digest([rows, shown, board["objectives_by_id"]])


def snapshot(session, viewer, kind):
    frame = co.read(session, viewer)
    req, view = frame.request, frame.view
    require(req["actor_id"] == A and req["decision_type"] == kind and view["stage"] == "battle"
            and view["current_setup_step"] is None and type(view["battle_round"]) is int and view["battle_round"] == 1
            and view["active_player_id"] == A and view["current_battle_phase"] == "command"
            and view["nested_interaction_requests"] == [], "wrong Command phase, actor or request")
    if kind == QUANTITY:
        check_quantity(frame)
    else:
        co.pending(frame)
        require(req["is_parameterized"] is False and view["pending_proposal"] is None, "expected finite decision")
    if kind != NEXT:
        require(all(v["command_points"] == 0 and v["transactions"] == [] for v in co.roll.ledger_map(view).values()),
                "unexpected CP before pledge")
    frame.row = dict(viewer=viewer, revision=frame.revision, cursor=frame.meta["event_cursor"],
                     request=req["request_id"], decision=digest(frame.issued), board=check_board(view))
    return frame


def delta(before, frame, kinds):
    require(before["viewer"] == frame.viewer and before["board"] == frame.row["board"]
            and frame.revision > before["revision"] and frame.row["request"] != before["request"],
            "stale decision, wrong viewer or changed battlefield")
    events = ow.multi.viewer_events(frame.session, frame.viewer, before, frame.row, frame.view)
    require([e["event_type"] for e in events] == kinds, "unexpected player history")
    co.fight.history(events, before, frame.row)
    return [e["payload"] for e in events]


def prepare():
    session = create()
    seen, last = set(), {}
    for actor, kind in STEPS:
        frame = co.pending(co.read(session, actor))
        key = frame.request["request_id"]
        require(frame.request["decision_type"] == kind and (actor, key) not in seen
                and frame.revision > last.get(actor, -1), "unexpected or repeated setup request")
        seen.add((actor, key))
        last[actor] = frame.revision
        ow.command(session, actor, frame.revision, setup_answer(frame), key, prefix=PREFIX)
    orders = {p: snapshot(session, p, ORDER) for p in (B, A)}
    choices = {p: sequence_choice(f) for p, f in orders.items()}
    current = orders[A]
    require(current.revision > last[A] and (A, current.row["request"]) not in seen, "stale sequencing request")
    ow.command(session, A, current.revision, dict(submission_kind="finite_option", option_id=choices[A]["option_id"]),
               current.row["request"], prefix=PREFIX)
    baseline = {}
    for viewer in PLAYERS:
        frame = snapshot(session, viewer, QUANTITY)
        record, asked, notice = delta(orders[viewer].row, frame, [
            "decision_recorded", "decision_requested", "battle_round_start_faction_rule_requested"])
        selected = choices[viewer]
        co.fight.choose(record, A, selected["option_id"], selected["payload"])
        expected = dict(actor_id=A, game_id=frame.view["game_id"], battle_round=1,
                        decision_type=QUANTITY, request_id=frame.row["request"])
        require(digest(asked) == frame.row["decision"] and digest(notice) == digest(expected),
                "issued pledge differs from the player projection")
        baseline[viewer] = frame.row
    return dict(session_id=session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)


def check_receipt(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(SESSION, session)
            and os.environ.get(ENV, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong receipt or session")
    for viewer in PLAYERS:
        row = baseline[viewer]
        require(set(row) == {"viewer", "revision", "cursor", "request", "decision", "board"}
                and row["viewer"] == viewer and type(row["revision"]) is int and row["revision"] > 0
                and row["cursor"].strip() and len(row["cursor"]) <= 2048 and row["request"].strip()
                and re.fullmatch(ow.SHA, row["board"])
                and row["decision"] == digest(expected_request(session.removeprefix("session-"), row["request"])),
                "invalid viewer receipt")


def check_pledge(record, pledged):
    co.fight.choose(record, A, ow.SUBMIT, dict(submission_kind=QUANTITY, quantity=1))
    result = record["result"]
    expected = dict(player_id=A, faction_id=FACTION, request_id=result["request_id"], result_id=result["result_id"],
                    source_rule_id=SOURCE, state_kind="emperors_children_coterie_pledge",
                    state_id=f"{HOOK}:1:{A}", setup_step="declare_battle_formations",
                    payload=dict(battle_round=1, quantity=1, warlord_model_instance_id=MODELS[A]))
    require(result["decision_type"] == QUANTITY and digest(pledged) == digest(expected),
            "wrong recorded pledge, Warlord or round")


def check_cp(view, gain_a, gain_b):
    ledgers = co.roll.ledger_map(view)
    for player, gain in ((A, gain_a), (B, gain_b)):
        source = dict(player_id=player, source_id=ARMY_RULE, source_kind="other", battle_round=1)
        tx = dict(source, amount=1, cap_exempt=False, transaction_id=gain["transaction"]["transaction_id"])
        expected = dict(source, transaction=tx, requested_amount=1, applied_amount=1, status="applied", capped_reason=None)
        require(tx["transaction_id"].strip() and digest(gain) == digest(expected)
                and ledgers[player]["command_points"] == 1 and digest(ledgers[player]["transactions"]) == digest([tx]),
                "wrong automatic army rule CP gain")
    require(gain_a["transaction"]["transaction_id"] != gain_b["transaction"]["transaction_id"], "reused CP transaction")


def check_next(frame, asked, notice):
    game, req = frame.view["game_id"], frame.request
    option, = req["options"]
    ctx = req["payload"]
    expected = dict(request_id=req["request_id"], actor_id=A, game_id=game, battle_round=1, phase="command",
                    decision_type=NEXT)
    require(digest(asked) == digest(frame.issued) and digest(notice) == digest(expected)
            and ctx["game_id"] == game and ctx["phase"] == "command" and ctx["player_id"] == A
            and type(ctx["battle_round"]) is int and ctx["battle_round"] == 1
            and ctx["primary_mission_id"] == "primary-punishment" and ctx["choice_kind"] == "punishment_condemnation"
            and ctx["source_descriptor_id"] == "punishment-condemn-enemy-units"
            and ctx["legal_target_ids"] == [UNITS[B]] and ctx["selected_target_ids"] == []
            and option["option_id"].strip() and req["interaction"]["submission_kind"] == "finite"
            and req["interaction"]["constraints"]["candidate_option_ids"] == [option["option_id"]]
            and digest(option["payload"]) == digest(dict(ctx, selected_target_ids=[UNITS[B]])),
            "wrong next Punishment choice")


def verify(saved):
    check_receipt(saved)
    for viewer in PLAYERS:
        frame = snapshot(saved["session_id"], viewer, NEXT)
        before = saved["baseline"][viewer]
        record, pledged, gain_a, gain_b, closed, opened, asked, notice = delta(before, frame, EVENTS)
        check_pledge(record, pledged)
        check_cp(frame.view, gain_a, gain_b)
        for entry, trigger in ((closed, "start_battle_round"), (opened, "start_turn")):
            window = entry["timing_window"]
            require(window["descriptor"]["trigger_kind"] == trigger and window["game_id"] == frame.view["game_id"]
                    and type(window["battle_round"]) is int and window["battle_round"] == 1,
                    "wrong round-start transition")
        check_next(frame, asked, notice)


def main():
    if single.run_cli(__doc__, PREFIX, prepare, verify):
        print("As A, pledge 1 enemy unit once. Leave the Punishment target unanswered.")
    else:
        print("PASS - both player histories confirm one pledge of 1, 1 CP and 0 VP each, "
              "unchanged Warlords and A's unanswered Punishment target.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Coterie pledge 49.4 failed - {type(error).__name__}") from None
