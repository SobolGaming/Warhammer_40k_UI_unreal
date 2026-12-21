"""Free Heroic Intervention decline in a disposable two-target Charge game on Core 49.4.0.

--prepare declines B's optional Charge Move once, stopping at A's reaction.
Only Unreal submits A's decline. --verify reads the two player histories
through A's unanswered round-two Blessings. Never retry a command.
"""

import http.client
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_pair_decline494.py"))))
pair, single, co, ow, digest = prior.pair, prior.single, prior.co, prior.ow, prior.digest
core, fight = prior.core, co.fight
A, B = PLAYERS = pair.PLAYERS
PREFIX = "p5heroic494-"
ENV = "WH_P5HEROIC494_DISPOSABLE_SESSION"
STEP = "charge_phase_end_reactions"
HANDLER = "core:heroic-intervention"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Heroic Intervention 49.4 failed - {reason}")


def check_offer(issued, game):
    """Bind all identities inside this viewer's issued request, including the catalog alias."""
    proposal = issued["payload"]["proposal_request"]
    catalog = proposal["catalog_record"]
    rule = catalog["definition"]
    target = rule["target_spec"]
    require(catalog["record_id"].strip() and catalog["disabled"] is False and catalog["availability_kind"] == "core"
            and catalog["detachment_id"] is None and rule["handler_id"] == HANDLER
            and rule["name"] == "Heroic Intervention" and rule["stratagem_id"] == "heroic-intervention"
            and rule["source_id"] == "gw-11e-core-stratagems:core:heroic-intervention"
            and type(rule["command_point_cost"]) is int and rule["command_point_cost"] == 1
            and rule["timing"] == dict(phase="charge", trigger_kind="end_phase", timing_window_id=None)
            and target["target_kind"] == "friendly_unit" and target["target_policy_id"] == "heroic_intervention_unit"
            and target["enumerable"] is False, "wrong Heroic Intervention rule, target policy or cost")
    window = proposal["context"]["timing_window_id"]
    key = issued["request_id"]
    require(key.strip() and window.strip(), "missing reaction or timing identity")
    turn = dict(game_id=game, battle_round=1, phase="charge", active_player_id=B)
    trigger = dict(trigger_window="end_opponent_charge_phase", timing_window_id=window,
                   active_player_id=B, reacting_player_id=A)
    context = dict(turn, player_id=A, trigger_kind="end_phase", trigger_payload=trigger, timing_window_id=window)
    identity = dict(request_id=key, actor_id=A, decision_type=ow.REACTION)
    expected = dict(identity, proposal_kind=ow.KIND, context=context, catalog_record=catalog,
                    target_binding=None, effect_selection=None)
    descriptor = dict(descriptor_id="core-heroic-intervention-end-opponent-charge", source_rule_id=HANDLER,
                      phase="charge", source_step=STEP, trigger_kind="end_phase", metadata=trigger)
    timing = dict(turn, descriptor=descriptor, window_id=window, trigger_event_id=None)
    reaction = dict(timing_window=timing, eligible_player_ids=[A], blocks_parent=True)
    handler = dict(declinable=True, proposal_request=expected)
    payload = dict(handler, interrupts_parent=True, handler_payload=handler, reaction_window=reaction,
                   parent=dict(phase="charge", step=STEP))
    option = dict(option_id=ow.SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    require(digest(issued) == digest(dict(identity, options=[option], payload=payload)), "wrong Charge reaction")
    return reaction


def check_descriptor(ui):
    limits, variants = ui["constraints"], ui["submission_variants"]
    require(ui["schema_version"] == "interaction-descriptor-v2-variants" and ui["submission_kind"] == "parameterized"
            and ui["selected_entity_ids"] == [] and len(variants) == 1
            and ui["proposal_kind"] == variants[0]["variant_id"] == ow.KIND
            and ui["interaction_kind"] == variants[0]["interaction_kind"] == "entity_selection"
            and ui["required_inputs"] == variants[0]["required_inputs"] == ["selected_entities"]
            and limits["proposal_schema_ref"] == variants[0]["proposal_schema_ref"] == ow.SCHEMA
            and limits["submission_schema_ref"] == "parameterized-submission.schema.json"
            and limits["candidate_option_ids"] == [ow.SUBMIT] and limits["entity_kinds"] == ["target"]
            and all(type(limits[k]) is int and limits[k] == 1 for k in ("minimum_selections", "maximum_selections")),
            "wrong 49.4 target descriptor")


def zero_vp(rows):
    return digest([dict(player_id=row["player_id"], victory_points=0, transactions=[]) for row in rows])


def check_award(events, frame):
    """The free decline ends the turn. Only Outmaneuver scores, once, for B."""
    rows = {row["player_id"]: row for row in frame.view["public_victory_point_ledgers"]}
    awards = rows[B]["transactions"]
    require(rows[A]["victory_points"] == 0 and rows[A]["transactions"] == []
            and rows[B]["victory_points"] == 4 and type(awards) is list and len(awards) == 1,
            "expected one scoring transaction for B only")
    award = awards[0]
    fields = dict(player_id=B, phase="fight", battle_round=1, scoring_timing="turn_end",
                  source_id="primary-outmaneuver", source_kind="primary", amount=4, hidden=False)
    require(digest({key: award.get(key) for key in fields}) == digest(fields), "wrong public Outmaneuver award")
    controls = [e["payload"] for e in events if e["event_type"] == "end_boundary_objective_control_determined"]
    # Charge end, Fight end and turn end are separate control boundaries in each viewer stream.
    require(len(controls) == 3, "expected three objective control records")
    record_ids = []
    for control, phase in zip(controls, ("charge", "fight", "fight"), strict=True):
        ids = control.get("record_ids")
        require(control.get("game_id") == frame.view["game_id"] and control.get("phase") == phase
                and type(control.get("battle_round")) is int and control["battle_round"] == 1
                and type(ids) is list and len(ids) == 1 and isinstance(ids[0], str)
                and ids[0].strip() and ids[0] not in record_ids, "wrong or reused control boundary")
        record_ids.append(ids[0])
    meta = award["metadata"]
    record = meta.get("objective_control_record_id")
    rule = "outmaneuver-first-round-objectives"
    objective = "disruption-vs-disruption-layout-3-expansion-01"
    facts = dict(scoring_rule_id=rule, scoring_rule_condition="each_non_home_objective_controlled_first_battle_round",
                 primary_scoring_achieved_rule_ids=[rule], primary_scoring_selected_rule_ids=[rule],
                 controlled_objective_ids=[objective], score_count=1, victory_points_per_count=4)
    require(digest({key: meta.get(key) for key in facts}) == digest(facts)
            and objective in frame.view["battlefield_view"]["authoritative"]["objectives_by_id"]
            and objective not in meta["home_objective_ids"] and isinstance(record, str) and record.strip()
            and record == record_ids[-1], "wrong scoring objective or control record")
    if frame.viewer == B:
        commits = [e["payload"] for e in events if e["event_type"] == "primary_scoring_commit_checkpoint_recorded"]
        require(len(commits) == 1 and commits[0]["objective_control_record_id"] == record,
                "award does not match B's checkpoint")


def prepare():
    saved = prior.prepare()
    session, moves = saved["session_id"], saved["baseline"]
    # Re-read B's own request immediately before the one additional setup command.
    frame = pair.snapshot(session, B, pair.MOVE)
    proposal = frame.view["pending_proposal"]
    ctx = proposal["context"]
    row = dict(frame.row, summary=digest(pair.public_summary(ctx, frame.points)))
    require(digest(row) == digest(moves[B]) and proposal["request_id"] == row["request"]
            and proposal["unit_instance_id"] == pair.CHARGER and ctx["target_selection"]["target_ids"] == pair.PAIR
            and ctx.get("charge_move_required_target_unit_instance_ids") == [], "stale or mandatory Charge Move")
    ow.command(session, B, frame.revision, pair.parameterized(single.decline(proposal)), row["request"], prefix=PREFIX)
    baseline = {}
    for viewer in PLAYERS:
        before = moves[viewer]
        frame = prior.after(session, viewer, before)
        events = ow.multi.viewer_events(session, viewer, before, frame.row, frame.view)
        catalog = prior.history(events, before, frame)
        check_offer(frame.issued, frame.view["game_id"])
        check_descriptor(frame.request["interaction"])
        # prior.history removes only the viewer-local record_id from the public catalog summary.
        require(frame.row["vp"] == zero_vp(frame.view["public_victory_point_ledgers"]), "expected no prior VP")
        baseline[viewer] = dict(frame.row, summary=digest([catalog, frame.points]))
    require(baseline[A]["summary"] == baseline[B]["summary"], "public offers or points disagree")
    return dict(session_id=session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)


def after(session, viewer, before):
    frame = co.pending(co.read(session, viewer))
    view, req = frame.view, frame.request
    require(frame.revision > before["revision"] and view["stage"] == "battle" and view["current_setup_step"] is None
            and type(view["battle_round"]) is int and view["battle_round"] == 2
            and view["current_battle_phase"] == "command" and view["active_player_id"] == req["actor_id"] == A
            and req["decision_type"] == single.NEXT and req["is_parameterized"] is False
            and view["pending_proposal"] is None and view["nested_interaction_requests"] == []
            and view["public_stratagem_use_records"] == [], "wrong round, spend or next choice")
    pair.capture_board(frame)
    require(all(frame.row[k] == before[k] for k in pair.SHARED if k != "vp")
            and before["vp"] == zero_vp(view["public_victory_point_ledgers"]),
            "changed models, wounds, objectives, CP or pre-award VP")
    return frame


def check_blessings(die, issued):
    payload, values = issued["payload"], die["values"]
    require(digest([payload["base_dice_count"], payload["bloodshed_points_spent"]]) == digest([8, 0])
            and die["roll_id"].strip() and die["source"] == "rng"
            and digest(die["spec"]["expression"]) == digest(dict(quantity=9, sides=6, modifier=0))
            and len(values) == 9 and all(type(v) is int and 1 <= v <= 6 for v in values)
            and type(die["total"]) is int and die["total"] == sum(values)
            and digest(payload["dice_values"]) == digest(values), "wrong round-two Blessings dice")
    for option in issued["options"]:
        data = option["payload"]
        require(data["player_id"] == A and data["submission_kind"] == "select_world_eaters_blessings"
                and all(digest(data[k]) == digest(payload[k]) for k in (
                    "battle_round", "dice_values", "hook_id", "effect_kind", "faction_id", "source_rule_id",
                    "bloodshed_points_spent")), "wrong Blessings option")


def history(events, before, frame):
    require([e["event_type"] for e in events] == co.EVENTS[:4] + single.charge_end_events(frame.viewer),
            "expected one free reaction decline and the complete Charge and Fight history")
    fight.history(events, before, frame.row)
    record, declined, resolved, resumed = (e["payload"] for e in events[:4])
    issued, result = record["request"], record["result"]
    game = frame.view["game_id"]
    reaction = check_offer(issued, game)
    fight.choose(record, A, ow.SUBMIT, dict(submission_kind="decline_stratagem_window"))
    turn = dict(game_id=game, active_player_id=B, battle_round=1)
    expected = dict(turn, player_id=A, phase="charge", trigger_kind="end_phase",
                    timing_window_id=reaction["timing_window"]["window_id"], decision_type=ow.REACTION,
                    request_id=before["request"], result_id=result["result_id"])
    resume = dict(reaction_window=reaction, parent_phase="charge", parent_step=STEP, decision_record=record)
    require(fight.distinct([before["request"], result["result_id"], frame.row["request"]])
            and digest(declined) == digest(expected) and digest(resolved) == digest(resumed) == digest(resume),
            "wrong decline or resumed Charge")
    offer = single.check_charge_end(events[4:], turn, frame, pair.PAIR)
    check_award(events, frame)
    check_blessings(events[-3]["payload"], events[-2]["payload"])
    return offer


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(pair.SESSION, session)
            and os.environ.get(ENV, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong receipt or session")
    hashes = ("decision", "summary", *pair.SHARED)
    for viewer in PLAYERS:
        row = baseline[viewer]
        require(set(row) == {"viewer", "revision", "cursor", "request", *hashes}
                and row["viewer"] == viewer and type(row["revision"]) is int and row["revision"] > 0
                and row["cursor"].strip() and len(row["cursor"]) <= 2048 and row["request"].strip()
                and all(re.fullmatch(ow.SHA, row[k]) for k in hashes), "invalid viewer receipt")
    require(baseline[A]["summary"] == baseline[B]["summary"], "public receipt summaries disagree")
    offers = {}
    for viewer in PLAYERS:
        before = baseline[viewer]
        frame = after(session, viewer, before)
        events = ow.multi.viewer_events(session, viewer, before, frame.row, frame.view)
        offers[viewer] = history(events, before, frame)
    require(offers[A] == offers[B], "public Blessings offers disagree")


def main():
    if single.run_cli(__doc__, PREFIX, prepare, verify):
        print("As A, decline Heroic Intervention once. Leave A's round-two Blessings unanswered.")
    else:
        print("PASS - both histories confirm a free Heroic Intervention decline, unchanged models and CP, B scoring 4 VP for Outmaneuver, "
              "no Fights First, engagement or activation, and A's unanswered Blessings for both units.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Heroic Intervention 49.4 failed - {type(error).__name__}") from None
