"""Read both player histories of one disposable Core 49.4.0 game on 127.0.0.1:19159.

Use the absolute private .local/p4match494-<32 lowercase hex>.json from
prepare_p4_rapid494.py --prepare. Check --offer before confirming the vehicle,
--paid before placement and --retry after Core records (7,55,0) facing 0.
After (7,57,0) facing 0 use --verify following a retry or --direct without
one. Leave B's Shooting unanswered. All modes are player GETs only.
"""

import http.client
import runpy
import os
import re
from collections import deque
from pathlib import Path
from types import SimpleNamespace

rapid = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("verify_p4_rapid494.py"))))

A, B = PLAYERS = rapid.PLAYERS
match, opening, fresh, ow = rapid.match, rapid.opening, rapid.fresh, rapid.ow
require, same, fields, digest, take = rapid.require, rapid.same, rapid.fields, rapid.digest, rapid.take
UNIT = match.VEHICLE
KIND = fresh.RESERVES[UNIT]
PROPOSAL = KIND + "_placement"
HANDLER = "core:rapid-ingress"
SCHEMA = "proposal-payload.schema.json#/$defs/generic_placement"
INVALID = "rapid_ingress_placement_invalid"
COUNTS = dict(offer=38, paid=39, retry=40, direct=40, verify=41)


def receipt(path):
    paths = rapid.files(path)
    session, a2 = rapid.checkpoint(path)
    b2 = opening.read(paths["rapid-b2"], 512 * 1024)
    saved = opening.read(paths["rapid"], 8192)
    require(b2["stage"] == "rapid-b2" and b2["previous"] == digest(a2) and saved["previous"] == digest(b2)
            and set(b2["pages"]) == set(saved["pages"]) == set(PLAYERS), "wrong receipt chain")
    for viewer in PLAYERS:
        old, row = b2["pages"][viewer], saved["pages"][viewer]
        require(old["viewer"] == viewer and type(old["revision"]) is type(row["revision"]) is int
                and old["revision"] > 0 and old["cursor"].strip() and len(old["cursor"]) <= 2048
                and set(row) == {"prefix", "revision", "snapshot"}
                and all(re.fullmatch(fresh.SHA, row[k]) for k in ("prefix", "snapshot")), "wrong viewer receipt")
    return session, b2, saved


def snapshot(session, viewer, old, mode):
    final = mode in ("direct", "verify")
    actor, kind = (B, rapid.late.UNIT) if final else (A, ow.REACTION if mode == "offer" else match.PLACE)
    meta = fresh.get(viewer, f"/sessions/{session}")
    ow.metadata(meta, session, viewer)
    same(meta["visibility"], dict(role="player", player_id=viewer, delay_revisions=0, omniscient=False,
         may_submit_decision=True, may_mutate_lifecycle=False), "wrong viewer permissions")
    game, rev = meta["game_id"], meta["session_revision"]
    row = dict(viewer=viewer, revision=rev, cursor=meta["event_cursor"], projection=meta["projection_state_hash"])
    require(meta["terminal_reason"] is None and 0 < rev - old["revision"] <= 128 and row["cursor"] != old["cursor"]
            and len(row["cursor"]) <= 2048, "wrong session or revision")
    data = fresh.get(viewer, f"/sessions/{session}/projection")
    fields(data, dict(schema_version="session-projection-v10-viewer-identities", session_id=session, game_id=game,
           visibility_role="player", session_revision=rev, event_cursor=row["cursor"],
           projection_state_hash=row["projection"]), "wrong projection")
    view = data["projection"]
    fields(view, dict(match.turn(game, "b2"), projection_schema="game-view-v14-viewer-identities", stage="battle",
           current_setup_step=None, current_battle_phase="shooting" if final else "movement",
           viewer_role="player", viewer_player_id=viewer, player_ids=list(PLAYERS), nested_interaction_requests=[],
           projection_state_hash=row["projection"]), "wrong player, turn or phase")
    request = view["pending_decision"]
    fields(request, dict(schema_version="decision-request-view-v6-viewer-identities", actor_id=actor,
           decision_type=kind, is_parameterized=not final), "wrong pending choice")
    require(request["request_id"].strip() and digest(view["public_victory_point_ledgers"]) == old["vp"],
            "changed VP or missing pending ID")
    balances = {A: 4 if mode == "offer" else 3, B: 4}
    for key, field, expected in (("public_command_point_ledgers", "command_points", balances),
                                 ("public_victory_point_ledgers", "victory_points", {A: 0, B: 0})):
        require(opening.volley.inventory([ledger["player_id"] for ledger in view[key]], PLAYERS), "wrong ledger players")
        same({ledger["player_id"]: ledger[field] for ledger in view[key]}, expected, "wrong CP or VP balance")
    same(view["pending_proposal"], None if final else request["payload"]["proposal_request"], "wrong proposal copy")
    status = meta["lifecycle_status"]
    if mode == "retry":
        # Core retains INVALID on the session. The new request belongs to the projection.
        fields(status, dict(stage="battle", status_kind="invalid", actor_id=None, decision_type=None,
               pending_request_id=None), "expected a recorded invalid placement")
    else:
        fields(status, dict(stage="battle", status_kind="waiting_for_decision", actor_id=actor, decision_type=kind,
               pending_request_id=request["request_id"]), "wrong pending status")
    events = rapid.late.event_page(session, viewer, old, row, game)
    return row, view, status, events


def board(view, old, final):
    models = view["battlefield_view"]["authoritative"]["models_by_id"]
    model, = (key for key, row in models.items() if row["unit_instance_id"] == UNIT)
    vehicle = models[model]
    if final:
        pose = dict(position=dict(x_inches=7, y_inches=57, z_inches=0), facing_degrees=0)
        require(vehicle["state"] == "placed" and fresh.matches(vehicle["pose"], pose), "wrong final vehicle pose")
        # Compare the entire original board with only this one placement undone in a copy.
        prior = models.copy()
        prior[model] = dict(vehicle, state="reserves", pose=None)
        view = dict(view, battlefield_view=dict(authoritative=dict(models_by_id=prior)))
    units = rapid.board(view, old)
    require(units[UNIT] == [model] and model.strip(), "expected one reserve vehicle")
    return units, model


def target(issued):
    p = issued["payload"]["proposal_request"]
    binding = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=UNIT)
    return dict(proposal=dict(proposal_kind=p["proposal_kind"], context=p["context"], catalog_record=p["catalog_record"],
                              target_binding=binding, effect_selection=None))


def payment(queue, issued, old, view):
    body = target(issued)
    record = opening.answer(queue, issued, A, ow.REACTION, ow.SUBMIT, body)
    ids = dict(request_id=issued["request_id"], result_id=record["result"]["result_id"])
    same(take(queue, "stratagem_target_proposal_accepted"), dict(ids, **body), "wrong accepted target")
    spend, use = take(queue, "command_points_spent"), take(queue, "stratagem_used")
    txid, useid = use["command_point_transaction_id"], use["use_id"]
    require(txid.strip() and useid.strip() and txid != useid, "missing use or transaction ID")
    p = body["proposal"]
    same(use, dict(ids, use_id=useid, player_id=A, battle_round=2, active_player_id=B, phase="movement",
         selected_option_id=ow.SUBMIT, timing_window_id=p["context"]["timing_window_id"], stratagem_id="rapid-ingress",
         handler_id=HANDLER, source_id=rapid.RAPID, target_binding=p["target_binding"], targeted_unit_instance_ids=[UNIT],
         affected_unit_instance_ids=[UNIT], command_point_cost=1, command_point_transaction_id=txid,
         command_point_modifier_ids=[], command_point_modifier_source_ids=[], effects_resolved=True,
         effect_selection=None, effect_payload=p["catalog_record"]["definition"]["effect_payload"],
         unresolved_reason=None), "wrong paid use")
    same(view["public_stratagem_use_records"], [use], "wrong public use history")
    source = dict(player_id=A, battle_round=2, source_id=useid, source_kind="stratagem_spend")
    tx = dict(source, transaction_id=txid, amount=-1, cap_exempt=False)
    same(spend, dict(source, transaction=tx, status="applied", requested_amount=1, applied_amount=1,
         insufficient_reason=None), "wrong debit")
    ledgers = list(view["public_command_point_ledgers"])
    txids = [entry["transaction_id"] for ledger in ledgers for entry in ledger["transactions"]]
    require(len(set(txids)) == len(txids) == 9 and all(i.strip() for i in txids), "missing or repeated CP transaction")
    for index, ledger in enumerate(ledgers):
        payer = ledger["player_id"] == A
        require(len(ledger["transactions"]) == 4 + int(payer), "wrong CP transaction count")
        if payer:
            history = ledger["transactions"]
            same(history[-1], tx, "missing ledger debit")
            ledgers[index] = dict(ledger, command_points=4, transactions=history[:-1])
    require(digest(ledgers) == old["cp"], "earlier CP history changed")
    return record, use


def placement(queue, scope, model, use, parent, record, previous=None):
    request = take(queue, "decision_requested")
    p = request["payload"]["proposal_request"]
    key, spatial = request["request_id"], p["spatial_context_hash"]
    require(key.strip() and re.fullmatch(fresh.SHA, spatial), "missing placement identity")
    source = dict(request_id=key, proposal_kind=PROPOSAL, placement_kinds=[KIND], spatial_context_hash=spatial,
                  source_decision_request_id=use["request_id"], source_decision_result_id=use["result_id"])
    reserve = p["context"]["reserve_state"]
    fields(reserve, dict(player_id=A, unit_instance_id=UNIT, reserve_kind=KIND, source_rule_ids=[KIND],
           reserve_origin="declare_battle_formations", declared_during_step="declare_battle_formations",
           status="in_reserves", embarked_unit_instance_ids=[], post_arrival_restrictions=[],
           large_model_exception_used=False, destroyed_at_end_of_battle=False, arrived_phase=None,
           arrived_battle_round=None, required_arrival_placement_kind=None, required_arrival_battle_round=None,
           required_arrival_phase=None, required_arrival_source_rule_id=None), "wrong reserve state")
    ctx = dict(reserve_state=reserve, model_instance_ids=[model], component_unit_instance_ids=[UNIT],
               stratagem_handler_id=HANDLER, stratagem_use=use)
    same(p, dict(source, actor_id=A, decision_type=match.PLACE, game_id=scope["game_id"], battle_round=2,
         phase="movement", unit_instance_id=UNIT, movement_phase_action=None, context=ctx), "wrong placement context")
    option = dict(option_id=ow.SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    same(request, dict(request_id=key, actor_id=A, decision_type=match.PLACE, options=[option],
         payload=dict(proposal_request=p)), "wrong placement request")
    extra = dict(stratagem_use_id=use["use_id"])
    if previous is not None:
        same(ctx, previous["payload"]["proposal_request"]["context"], "retry changed target or source")
        extra = dict(previous_proposal_request_id=previous["request_id"], rejected_result_id=record["result"]["result_id"])
    notice = dict(scope, **source, **extra, phase_body_status="rapid_ingress_placement_proposal_required")
    same(take(queue, "placement_proposal_requested"), notice, "wrong placement notice")
    same(take(queue, "reaction_window_continued"), dict(parent, decision_record=record, next_request_id=key),
         "wrong reaction continuation")
    return request


def interaction(ui):
    model = dict(interaction_kind="multi_model_placement", required_inputs=["model_poses"])
    fields(ui, dict(model, schema_version="interaction-descriptor-v2-variants", submission_kind="parameterized",
           selected_entity_ids=[UNIT], proposal_kind=PROPOSAL), "wrong placement interaction")
    variant, = ui["submission_variants"]
    fields(variant, dict(model, variant_id=PROPOSAL, proposal_schema_ref=SCHEMA), "wrong placement variant")
    fields(ui["constraints"], dict(proposal_schema_ref=SCHEMA, submission_schema_ref="parameterized-submission.schema.json",
           candidate_option_ids=[ow.SUBMIT], placement_kinds=[KIND], entity_kinds=["unit", "model"],
           must_preserve_coherency=True, exact_model_count=None, minimum_selections=None, maximum_selections=None),
           "wrong placement constraints")


def attempt(queue, request, scope, model, y):
    record = take(queue, "decision_recorded")
    same(record["request"], request, "unissued placement")
    owner = dict(player_id=A, army_id=fresh.ARMY[A], unit_instance_id=UNIT)
    pose = dict(position=dict(x=7, y=y, z=0), facing=dict(degrees=0))
    placed = dict(owner, model_placements=[dict(owner, model_instance_id=model, pose=pose)])
    ids = dict(request_id=request["request_id"], result_id=record["result"]["result_id"])
    body = dict(proposal_request_id=request["request_id"], proposal_kind=PROPOSAL, unit_instance_id=UNIT,
                placement_kind=KIND, attempted_placement=placed)
    require(fresh.matches(record["result"], dict(ids, actor_id=A, decision_type=match.PLACE,
            selected_option_id=ow.SUBMIT, payload=body)), "wrong submitted placement")
    return record, dict(scope, **ids, placement_kind=KIND), placed, pose


def invalid(queue, request, scope, model):
    record, identity, _, _ = attempt(queue, request, scope, model, 55)
    event = take(queue, INVALID)
    violations, coherent = event["violations"], event["coherency_result"]
    same(event, dict(identity, proposal_kind=PROPOSAL, phase_body_status=INVALID, violations=violations,
         coherency_result=coherent), "wrong invalid attempt")
    fields(coherent, dict(status="coherent", unit_instance_id=UNIT, model_instance_ids=[model],
           offending_model_instance_ids=[], violations=[]), "wrong coherency result")
    require(isinstance(violations, list) and all(v["violation_code"].strip() and v["model_instance_id"] in (None, model)
            for v in violations) and any(v["violation_code"] == "strategic_reserves_edge_distance"
            and v["model_instance_id"] == model for v in violations), "missing edge violation for the vehicle")
    return record, event


def arrival(queue, request, scope, model, use, parent, outer, turn):
    record, identity, placed, pose = attempt(queue, request, scope, model, 57)
    rules = dict(rules_unit_instance_id=UNIT, component_unit_placements=[placed])
    transition = dict(model_instance_id=model, placement_kind=KIND, pose=pose, source_phase="movement",
                      source_step="move_units", source_rule_id=KIND, source_event_id=None)
    batch = dict(placements=[transition], removals=[], displacements=[])
    expected = dict(identity, step="rapid_ingress", component_unit_instance_ids=[UNIT], rules_unit_placement=rules,
                    transition_batch=batch, phase_body_status="rapid_ingress_unit_arrived", large_model_exception_used=False,
                    post_arrival_restrictions=[], stratagem_use=use)
    arrived = take(queue, "reinforcement_unit_arrived")
    require(fresh.matches(arrived, expected), "wrong arrival effects")
    same(take(queue, "rapid_ingress_resolved"), arrived, "inconsistent Rapid Ingress resolution")
    for kind in ("reaction_window_resolved", "reaction_parent_resumed"):
        same(take(queue, kind), dict(parent, decision_record=record), "wrong resumed parent")
    same(take(queue, "timing_window_resolved"), outer, "wrong resolved Movement window")
    pending = rapid.shooting(queue, turn)
    done, _ = match.shooting(pending, turn)
    require(done["skipped_unit_ids"] == [match.SCOUT[B]], "wrong B Shooting inventory")
    return pending


def history(mode, old, saved, row, view, status, events):
    pending = view["pending_decision"]
    used = old["used"] + opening.identities(events) + [digest(pending["request_id"])]
    require(len(used) == len(set(used)) and digest(events[0]["payload"]["request"]) == old["decision"]
            and sum(e["event_type"] == "decision_recorded" for e in events) == COUNTS[mode] - 34,
            "reused ID, wrong B2 request or wrong decision count")
    split = saved["revision"] - old["revision"]
    require(0 < split <= len(events) and digest(events[:split]) == saved["prefix"], "changed offer history")
    prefix, queue = deque(events[:split]), deque(events[split:])
    turn = match.turn(view["game_id"], "b2")
    final = mode in ("direct", "verify")
    units, model = board(view, old, final)
    match.movement(prefix, turn, units, view)
    rapid.boundary(prefix, turn)
    outer = prefix[0]["payload"]
    issued = rapid.reactions(prefix, view["game_id"], False)
    if mode == "offer":
        require(digest(row) == saved["snapshot"] and digest(view["public_command_point_ledgers"]) == old["cp"]
                and view["public_stratagem_use_records"] == [], "changed offer, points or uses")
        rapid.hero.check_descriptor(pending["interaction"])
    else:
        parent = rapid.proposal(issued, issued["payload"]["proposal_request"]["context"])
        scope = dict(turn, phase="movement", player_id=A, unit_instance_id=UNIT)
        record, use = payment(queue, issued, old, view)
        issued = placement(queue, scope, model, use, parent, record)
        if mode in ("retry", "verify"):
            record, event = invalid(queue, issued, scope, model)
            issued = placement(queue, scope, model, use, parent, record, issued)
            if mode == "retry":
                same(status["payload"], dict(event, next_request_id=issued["request_id"]), "wrong retry metadata")
        if final:
            issued = arrival(queue, issued, scope, model, use, parent, outer, turn)
        else:
            interaction(pending["interaction"])
    require(not queue, "extra events after the requested boundary")
    same(fresh.decision(pending), issued, "projection disagrees with issued decision")
    return issued


def observe(path, mode):
    session, b2, saved = receipt(path)
    positions = {}
    for viewer in PLAYERS:
        old = b2["pages"][viewer]
        row, view, status, events = snapshot(session, viewer, old, mode)
        issued = history(mode, old, saved["pages"][viewer], row, view, status, events)
        models = view["battlefield_view"]["authoritative"]["models_by_id"]
        positions[viewer] = {k: (r["unit_instance_id"], r["state"], r["pose"]) for k, r in models.items()}
        if viewer == A:
            actor = session, row["revision"], issued
    same(positions[A], positions[B], "public positions disagree")
    return actor


def main(argv=None):
    parser = opening.Parser(description=__doc__, allow_abbrev=False)
    modes = parser.add_mutually_exclusive_group(required=True)
    for mode in COUNTS:
        modes.add_argument("--" + mode, action="append", type=Path)
    args = vars(parser.parse_args(argv))
    mode, = (name for name in COUNTS if args[name])
    tokens = [os.environ.get(match.TOKENS[p], "") for p in PLAYERS]
    require(len(args[mode]) == 1 and len(set(tokens)) == 2 and all(re.fullmatch(r"[!-~]{1,256}", t) for t in tokens),
            "expected one receipt and distinct player credentials")
    observe(args[mode][0], mode)
    message = dict(offer="A's Rapid Ingress is unchanged.", paid="A paid 1 CP. Placement is unanswered.",
                   retry="Core recorded the invalid point. A's replacement placement is unanswered.",
                   direct="A arrived on the first attempt. B's Shooting is unanswered.",
                   verify="A arrived on the second attempt. B's Shooting is unanswered.")
    print(f"{COUNTS[mode]} recorded decisions. Both histories checked. {message[mode]}")


def run(argv=None):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, ValueError, TypeError, KeyError, IndexError, AttributeError,
            RuntimeError, OverflowError) as error:
        raise SystemExit(f"Paid Rapid Ingress observer failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
