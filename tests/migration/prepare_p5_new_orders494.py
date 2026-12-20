"""A's first New Orders offer on disposable Core 49.4.0 at 127.0.0.1:19159.

--prepare draws two random Tactical cards, resolves their setup and stops at
New Orders. Decline once in Unreal. Leave the separate replacement unanswered.
--verify reads only player projections and events. Never retry a mutation.
Keep .local/p5orders494-<32 lowercase hex>.json private.
"""

import http.client
import json
import os
import re
import runpy
import sys
from collections import Counter
from pathlib import Path
from types import SimpleNamespace

draw = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_tactical_draw494.py"))))
ow, core, digest = draw.ow, draw.core, draw.digest
A, B = PLAYERS = draw.PLAYERS
PREFIX = "p5orders494-"
VARIABLE = "WH_P5ORDERS494_DISPOSABLE_SESSION"
ORDERS, DECLINE = "use_stratagem", "decline_stratagem_window"
REPLACE, KEEP = "replace_tactical_secondary_mission", "decline_tactical_secondary_replacement"
SOURCE = "gw-11e-warhammer-event-companion-v1-1-2026-07:secondary:tactical-procedure"
WHEN, TEMPT = "resolve_tactical_secondary_when_drawn", "select_tempting_target_objective"
BEACON, BURDEN = "select_beacon_unit", "select_burden_of_trust_guard"
EVENTS = ["decision_recorded", "stratagem_window_declined", "battle_shock_step_snapshot_created",
          "battle_shock_step_completed", "timing_window_opened", "timing_window_resolved", "decision_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 New Orders failed - {reason}")


def finite(view, actor, interaction):
    request = view["pending_decision"]
    options = request["options"]
    ids = [option["option_id"] for option in options]
    require(request["actor_id"] == actor and request["is_parameterized"] is False
            and view["pending_proposal"] is None and view["nested_interaction_requests"] == []
            and ids and len(set(ids)) == len(ids) and all(key.strip() and key != ow.SUBMIT for key in ids),
            "expected current player's finite options")
    ui = request["interaction"]
    limits, variants = ui["constraints"], ui["submission_variants"]
    unit = interaction == "entity_selection"
    require(ui["schema_version"] == "interaction-descriptor-v2-variants" and ui["submission_kind"] == "finite"
            and ui["proposal_kind"] is None and ui["selected_entity_ids"] == []
            and limits["candidate_option_ids"] == ids and limits["entity_kinds"] == (["unit"] if unit else [])
            and limits["submission_schema_ref"] == "finite-submission.schema.json"
            and all(type(limits[k]) is int and limits[k] == 1 for k in ("minimum_selections", "maximum_selections"))
            and len(variants) == 1 and variants[0]["variant_id"] == "finite_option"
            and variants[0]["proposal_schema_ref"] is limits["proposal_schema_ref"] is None
            and variants[0]["interaction_kind"] == ui["interaction_kind"] == interaction
            and variants[0]["required_inputs"] == ui["required_inputs"] == (
                ["selected_entities"] if unit else ["selected_option"]), "invalid finite descriptor")
    return {option["option_id"]: option for option in options}


def prerequisite(view, active):
    # Test setup only. Core resolves mandatory shuffles itself, possibly after
    # an earlier Keep. Inspect the current hand and the actor's issued options.
    request = view["pending_decision"]
    kind, payload = request["decision_type"], request["payload"]
    require(kind in (WHEN, TEMPT, BEACON, BURDEN), "unexpected decision before New Orders")
    actor = B if kind == TEMPT else A
    require(view["viewer_player_id"] == actor, "wrong setup viewer")
    options = finite(view, actor, "entity_selection" if kind == BEACON else "finite_option_list")
    card = payload["secondary_mission_id"]
    # Core orders the finite controls by ID, but the legal list in both payloads
    # retains the source sequence (e.g. skip before guard, keep before discard).
    legal = payload["legal_option_ids"]
    require(isinstance(legal, list) and sorted(legal) == sorted(options), "wrong card setup candidates")
    common = dict(game_id=view["game_id"], player_id=A, phase="command", battle_round=1, secondary_mission_id=card,
                  legal_option_ids=legal, secret=actor == A)
    require(card in active, "setup targets an inactive card")
    if kind == WHEN:
        common.update(active_player_id=A)
        key, extra = f"keep:{card}", dict(action="keep")
    elif kind == TEMPT:
        common.update(actor_player_id=B)
        key = next(iter(options))
        objective = options[key]["payload"]["objective_id"]
        require(card == "a-tempting-target" and objective.strip() and key == f"tempting:{objective}",
                "wrong opponent objective")
        extra = dict(objective_id=objective)
    elif kind == BEACON:
        require(card == "beacon", "wrong Beacon mission")
        unit = ow.p4.setup.UNITS[A]
        key, extra = f"beacon:{unit}", dict(unit_instance_id=unit)
    else:
        objective = payload["objective_id"]
        require(card == "burden-of-trust" and objective.strip(), "wrong guard mission")
        common.update(objective_id=objective)
        key, extra = f"skip:{objective}", dict(skip=True)
    require(key in options and digest(payload) == digest(common)
            and digest(options[key]["payload"]) == digest(dict(common, **extra)), "wrong card setup option")
    return options[key]["option_id"]


def turn(view):
    return dict(game_id=view["game_id"], active_player_id=A, phase="command", battle_round=1)


def new_orders(view, active):
    options = finite(view, A, "opportunity_window")
    request = view["pending_decision"]
    payload = request["payload"]
    window = payload["stratagem_context"]["timing_window_id"]
    context = dict(turn(view), player_id=A, trigger_kind="start_phase", timing_window_id=window)
    require(request["decision_type"] == ORDERS and window.strip() and len(active) == 2 and len(options) == 3
            and digest(payload) == digest(dict(finite=True, stratagem_context=context))
            and DECLINE in options and options[DECLINE]["payload"] == dict(submission_kind=DECLINE),
            "wrong Command stratagem window")
    catalogs = set()
    for card in active:
        key = f"use-stratagem:new-orders:target:{card}"
        require(key in options and options[key]["label"] == "New Orders", "missing card-specific offer")
        choice = options[key]["payload"]
        record = choice["catalog_record"]
        definition = record["definition"]
        target = definition["target_spec"]
        binding = dict(target_kind="tactical_secondary_card", target_player_id=A,
                       target_unit_instance_id=None, target_secondary_mission_id=card)
        expected = dict(submission_kind=ORDERS, context=context, catalog_record=record,
                        target_binding=binding, effect_selection=None)
        require(digest(choice) == digest(expected) and record["disabled"] is False and record["record_id"].strip()
                and record["availability_kind"] == "core" and record["detachment_id"] is None
                and definition["stratagem_id"] == "new-orders" and definition["handler_id"] == "core:new-orders"
                and definition["name"] == "New Orders" and definition["restriction_policy"]["once_per_battle"] is True
                and type(definition["command_point_cost"]) is int and definition["command_point_cost"] == 1
                and definition["timing"] == dict(trigger_kind="start_phase", phase="command", timing_window_id=None)
                and target["enumerable"] is True and target["target_kind"] == "tactical_secondary_card"
                and target["target_policy_id"] == "active_tactical_secondary_card", "invalid New Orders binding")
        catalogs.add(digest(record))
    require(len(catalogs) == 1, "different New Orders catalog records")


def replacement(view, active):
    options = finite(view, A, "confirmation")
    request = view["pending_decision"]
    common = dict(turn(view), player_id=A, timing="end_of_command_phase", replacement_source_id=SOURCE,
                  replacement_cost_cp=1, replacement_discard_count=1, replacement_draw_count=1)
    expected = dict(common, legal_secondary_mission_ids=sorted(active), replacement_used=False)
    require(request["decision_type"] == REPLACE and digest(request["payload"]) == digest(expected)
            and len(active) == 2 and len(options) == 3 and KEEP in options
            and digest(options[KEEP]["payload"]) == digest(common), "wrong end-of-Command replacement")
    for card in active:
        key = f"replace:{card}"
        require(key in options and digest(options[key]["payload"]) == digest(dict(common, secondary_mission_id=card)),
                "wrong replacement target")


def shuffle_target(session, start, row, view):
    # The first draw is public. A mandatory Defend Stronghold shuffle is
    # owner-only and may occur after a different card's Keep decision.
    _, active = draw.public_cards(view, B)
    if len(set(active.values())) == 1:
        return ""
    events = ow.multi.viewer_events(session, B, start, row, view)
    draws = [event["payload"] for event in events if event["event_type"] == "tactical_secondary_missions_drawn"]
    require(len(draws) == 1 and all(event["event_type"] != draw.SHUFFLE for event in events),
            "unexpected public draw history")
    cards = draws[0]["secondary_mission_card_states"]
    initial = {draw.card_id(card, A): card["source_result_id"] for card in cards}
    require(len(cards) == len(initial) == len(active) == 2 and len(set(initial.values())) == 1
            and initial.keys() - active.keys() == {"defend-stronghold"}
            and all(active[k] == initial[k] for k in initial.keys() & active.keys()), "changed original draw")
    return (active.keys() - initial.keys()).pop()


def card_inventory(view, viewer, shuffled=""):
    cards = view["public_secondary_mission_card_states"]
    if not shuffled:
        return digest(cards)
    # Core assigns result aliases in visible event order, then projects the
    # current view. Only B's reference to a hidden automatic shuffle can move
    # when a later public result takes its place. A sees the actual event.
    _, active = draw.public_cards(view, viewer)
    require(viewer == B and view["viewer_player_id"] == B and shuffled in active and len(set(active.values())) == 2
            and re.fullmatch(r"view-result-[0-9a-f]{64}", active[shuffled]), "invalid projected shuffle reference")
    return digest([dict(card, source_result_id="viewer-only-shuffle")
                   if card["player_id"] == A and card["secondary_mission_id"] == shuffled else card for card in cards])


def checkpoint(session, viewer, after):
    row, view, active = draw.snapshot(session, viewer)
    # Public, even in B's view. Validate A's option data in each viewer namespace.
    require(view["viewer_player_id"] == viewer, "wrong viewer")
    (replacement if after else new_orders)(view, active)
    # Authoritative poses are already covered by draw.snapshot. The separate
    # model display carries the wounds for the ten placed Scouts.
    models = view["battlefield_view"]["authoritative"]["models_by_id"]
    scouts = [key for key, model in models.items() if model["state"] == "placed"]
    require(len(scouts) == 10, "wrong deployed Scout count")
    for key in scouts:
        display = view["model_display_by_id"][key]
        require(display["model_instance_id"] == key and display["visible_status"] == "visible"
                and display["unit_instance_id"] == models[key]["unit_instance_id"]
                and all(type(display[k]) is int and display[k] == 2 for k in ("starting_wounds", "wounds_remaining")),
                "changed Scout identity or wounds")
    row["cards"] = digest(view["public_secondary_mission_card_states"])
    return row, view, sorted(active)


def prepare():
    saved = draw.prepare()
    session, start = saved["session_id"], saved["baseline"]
    ow.command(session, A, start[A]["revision"], dict(submission_kind="finite_option", option_id="draw"),
               start[A]["request"], prefix=PREFIX)
    draw.verify(saved)
    # At most six Burden guard choices plus the other card-specific prompts.
    seen = set()
    for _ in range(12):
        row, view, active = draw.snapshot(session, A)
        request = view["pending_decision"]
        if request["decision_type"] == ORDERS:
            break
        actor = request["actor_id"]
        if actor == B:
            require(request["decision_type"] == TEMPT, "unexpected opponent decision")
            row, view, active = draw.snapshot(session, B)
        require(actor in PLAYERS and row["unchanged"] == start[actor]["unchanged"]
                and (actor, row["request"]) not in seen, "repeated request or changed setup")
        key = prerequisite(view, active)
        seen.add((actor, row["request"]))
        ow.command(session, actor, row["revision"], dict(submission_kind="finite_option", option_id=key),
                   row["request"], prefix=PREFIX)
    else:
        raise SystemExit("P5 New Orders failed - setup limit reached")
    baseline, hands = {}, {}
    split = {}
    for viewer in PLAYERS:
        row, view, hands[viewer] = checkpoint(session, viewer, False)
        split[viewer] = len(set(draw.public_cards(view, viewer)[1].values())) == 2
        if viewer == B:
            shuffled = shuffle_target(session, start[B], row, view)
            if shuffled:
                row["shuffle"] = shuffled
                row["cards"] = card_inventory(view, viewer, shuffled)
        require(row["unchanged"] == start[viewer]["unchanged"] and row["revision"] > start[viewer]["revision"],
                "inconsistent public state after setup")
        baseline[viewer] = row
    require(hands[A] == hands[B] and split[A] == split[B], "inconsistent public cards")
    return dict(saved, baseline=baseline)


def expected_inventory(view):
    # The snapshot includes all living A units, including reserves. The pinned
    # session-create.json fields three Deep Strike models, five Scouts and a
    # single 12-wound vehicle. None is eligible for a test at full strength.
    deep, vehicle = ow.p4.normal.RESERVES
    models = view["battlefield_view"]["authoritative"]["models_by_id"]
    counts = Counter(model["unit_instance_id"] for model in models.values() if model["owner_player_id"] == A)
    require(counts == {deep: 3, ow.p4.setup.UNITS[A]: 5, vehicle: 1}, "wrong A model inventory")
    inventory = []
    for unit, count in sorted(counts.items()):
        wounds = 12 if unit == vehicle else None
        strength = dict(player_id=A, unit_instance_id=unit, current_model_count=count, starting_model_count=count,
                        single_model_starting_wounds=wounds, single_model_wounds_remaining=wounds,
                        is_at_half_strength=False, is_below_half_strength=False, is_below_starting_strength=False)
        inventory.append(dict(unit_instance_id=unit, component_unit_instance_ids=[unit], is_battle_shocked=False,
                              eligibility_reasons=[], forced_test_applications=[], below_half_strength_context=strength))
    return inventory


def check_history(events, old, view):
    require([e["event_type"] for e in events] == EVENTS and len({e["event_id"] for e in events}) == len(EVENTS)
            and all(e["event_id"].strip() for e in events), "expected one free decline through Command")
    record, declined, snapshot, completed, opened, closed, asked = (e["payload"] for e in events)
    issued, result = record["request"], record["result"]
    expected = dict(actor_id=A, decision_type=ORDERS, request_id=old["request"], result_id=result["result_id"],
                    selected_option_id=DECLINE, payload=dict(submission_kind=DECLINE))
    context = issued["payload"]["stratagem_context"]
    decline = dict(context, request_id=old["request"], result_id=result["result_id"], decision_type=ORDERS)
    require(record["record_id"].strip() and result["result_id"].strip() and issued["request_id"] == old["request"]
            and issued["actor_id"] == A and issued["decision_type"] == ORDERS and digest(issued) == old["decision"]
            and digest(record) == digest(dict(record_id=record["record_id"], request=issued, result=expected))
            and digest(declined) == digest(decline), "wrong New Orders decline")
    current = turn(view)
    require(digest(snapshot) == digest(dict(current, battle_shock_phase_start_unit_ids=[],
                                            battle_shock_candidate_inventory=expected_inventory(view)))
            and digest(completed) == digest(dict(current, battle_shock_test_count=0, battle_shock_results=[],
                                                 completed_battle_shock_test_request_ids=[])),
            "unexpected Battle-shock history")
    window = opened["timing_window"]
    descriptor = window["descriptor"]
    require(window["window_id"].strip() and window["window_id"] != context["timing_window_id"]
            and descriptor["descriptor_id"].strip() and descriptor["source_rule_id"] == "rule:08:08.04:1"
            and descriptor["metadata"] is None
            and descriptor["phase"] == "command" and descriptor["source_step"] == "command_abilities"
            and descriptor["trigger_kind"] == "during_phase" and opened["resolution_order"] == []
            and digest(window) == digest(dict(current, window_id=window["window_id"], descriptor=descriptor,
                                               trigger_event_id=None)) and digest(opened) == digest(closed)
            and asked["request_id"] != old["request"] and digest(asked) == digest(ow.decision(view["pending_decision"])),
            "wrong abilities or replacement history")


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(ow.SESSION, session)
            and os.environ.get(VARIABLE, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong session or receipt")
    for viewer in PLAYERS:
        old = baseline[viewer]
        extra = {"shuffle"} if viewer == B and old.get("shuffle") in draw.TITLES else set()
        require(set(old) == {"viewer", "revision", "cursor", "request", "decision", "unchanged", "cards"} | extra
                and old["viewer"] == viewer and type(old["revision"]) is int and old["revision"] > 0
                and old["request"].strip() and old["cursor"].strip() and len(old["cursor"]) <= 2048
                and all(re.fullmatch(ow.SHA, old[k]) for k in ("decision", "unchanged", "cards")), "invalid receipt")
    hands = {}
    for viewer in PLAYERS:
        old = baseline[viewer]
        row, view, hands[viewer] = checkpoint(session, viewer, True)
        require(row["revision"] > old["revision"] and row["unchanged"] == old["unchanged"]
                and card_inventory(view, viewer, old.get("shuffle", "")) == old["cards"],
                "stale projection or changes to models, points or cards")
        check_history(ow.multi.viewer_events(session, viewer, old, row, view), old, view)
    require(hands[A] == hands[B], "different public cards")


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    require(len(args) == 2 and args[0] in ("--prepare", "--verify"), "expected a mode and a path")
    preparing = args[0] == "--prepare"
    path = Path(args[1])
    require(path.is_absolute() and re.fullmatch(PREFIX + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected private receipt")
    actors = (core.ADMIN, *PLAYERS) if preparing else PLAYERS
    tokens = [os.environ.get(core.TOKENS[p], "") for p in actors]
    require(len(set(tokens)) == len(actors) and all(re.fullmatch(r"[!-~]{1,256}", t) for t in tokens), "invalid credentials")
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Decline New Orders once as A. Leave the end-of-Command replacement unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both histories confirm one free New Orders decline, unchanged models, cards, 1 CP and 0 VP each, and A's pending replacement.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 New Orders failed - {type(error).__name__}") from None
