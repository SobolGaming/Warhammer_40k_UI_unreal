"""A's Punishment target after pledging 1 on fresh Core 49.4.0 at 127.0.0.1:19159.

--prepare leaves the single fallback enemy unanswered. Only Unreal chooses
the target. --verify reads each player's public progress and history through
B's unanswered Fulgrim ability. Keep receipts private. Never retry a mutation.
"""

import http.client
import importlib.util
import os
import re
from pathlib import Path

PREFIX = "p5punishment494-"
SESSION = "session-" + PREFIX + r"[0-9a-f]{32}"
ENV = "WH_P5PUNISHMENT494_DISPOSABLE_SESSION"

# The same two-Warlord game, with a distinct disposable session family.
# Load a private instance so the pledge helper's own CLI stays independent.
spec = importlib.util.spec_from_file_location("pledge494", Path(__file__).with_name("prepare_p5_pledge494.py"))
pledge = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pledge)
pledge.PREFIX = PREFIX
co, ow, digest = pledge.co, pledge.ow, pledge.digest
A, B = PLAYERS = pledge.PLAYERS
UNIT, MODEL = pledge.UNITS[B], pledge.MODELS[B]
MISSION = "primary-punishment"
DESC = "punishment-condemn-enemy-units"
RULE = "gw-11e-warhammer-event-companion-v1-4-2026-12:primary-choice-rule:" + DESC
CHOICE = "select_primary_mission_choice"
NEXT = "select_faction_rule_command_phase_start_option"
HOOK = "catalog-ir:command-phase-ability-mode"
SOURCE = "gw-11e-emperors-children-fulgrim-datasheet-2026-07:datasheet:000004077:"
MODES = [("Beguiling Form", "defensive_hit_roll_modifier", SOURCE + "7"),
         ("Daemonic Speed", "fights_first", SOURCE + "8"),
         ("Enthralling Hypnosis (Aura)", "fall_back_leadership_denial_aura", SOURCE + "9")]
EVENTS = ["decision_recorded", "primary_mission_choice_resolved", "timing_window_resolved",
          "timing_window_opened", "decision_requested", "command_phase_start_faction_rule_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Punishment 49.4 failed - {reason}")


def expected_offer(game, request, option):
    # The test pins this fixture's evidence. Option IDs always come from Core.
    evidence = ["objective-control:round-01:player-a:command:turn_start",
                f"primary-rules-unit-turn-start:{game}:round-01:player-a", f"primary-turn-start:{game}:round-01:player-a"]
    context = dict(game_id=game, player_id=A, phase="command", battle_round=1, choice_kind="punishment_condemnation",
                   primary_mission_id=MISSION, source_descriptor_id=DESC, source_rule_id=RULE,
                   subject_id=None, source_action_id=None, legal_target_ids=[UNIT], selected_target_ids=[],
                   used_fallback_candidates=True, evidence_ids=evidence)
    selected = dict(option_id=option, label="Select " + UNIT, payload=dict(context, selected_target_ids=[UNIT]))
    return dict(actor_id=A, decision_type=CHOICE, request_id=request, payload=context, options=[selected])


def check_finite(req, mission):
    ids = [o["option_id"] for o in req["options"]]
    kind, label, decline = (("finite_option_list", "Confirm Option", None) if mission else
                            ("opportunity_window", "Resolve Opportunity", "Decline"))
    variant = dict(variant_id="finite_option", display_label=label, interaction_kind=kind,
                   required_inputs=["selected_option"], proposal_schema_ref=None)
    limits = dict(candidate_option_ids=ids, entity_kinds=[], exact_model_count=None, placement_kinds=[],
                  maximum_distance_in=None, minimum_enemy_distance_in=None, may_enter_engagement_range=None,
                  must_preserve_coherency=None, minimum_selections=1, maximum_selections=1,
                  proposal_schema_ref=None, submission_schema_ref="finite-submission.schema.json")
    expected = dict(schema_version="interaction-descriptor-v2-variants", interaction_kind=kind, submission_kind="finite",
                    proposal_kind=None, selected_entity_ids=[], required_inputs=["selected_option"],
                    constraints=limits, submission_variants=[variant],
                    display_hints=dict(confirm_label=label, decline_label=decline))
    require(len(ids) == (1 if mission else len(MODES)) and co.fight.distinct(ids) and ow.SUBMIT not in ids
            and req["is_parameterized"] is False and digest(req["interaction"]) == digest(expected),
            "wrong finite options or interaction")


def snapshot(session, viewer, kind):
    frame = co.pending(co.read(session, viewer))
    view, req = frame.view, frame.request
    mission = kind == CHOICE
    require(view["stage"] == "battle" and view["current_setup_step"] is None and view["active_player_id"] == A
            and view["current_battle_phase"] == "command"
            and type(view["battle_round"]) is int and view["battle_round"] == 1
            and req["actor_id"] == (A if mission else B) and req["decision_type"] == kind
            and view["nested_interaction_requests"] == [] and view["pending_proposal"] is None,
            "wrong round, turn, phase or actor")
    check_finite(req, mission)
    setup = view["mission_setup"]
    assignments = [dict(player_id=A, force_disposition_id="purge-the-foe", primary_mission_id=MISSION),
                   dict(player_id=B, force_disposition_id="disruption", primary_mission_id="primary-delaying-action")]
    ledgers = co.roll.ledger_map(view)
    require(setup["mission_pool_entry_id"] == "mission-" + pledge.LAYOUT
            and setup["primary_mission_assignments"] == assignments
            and all(row["command_points"] == 1 and len(row["transactions"]) == 1 for row in ledgers.values()),
            "wrong mission assignment or CP")
    stable = digest([ledgers, setup, view["primary_rules_unit_turn_start_snapshots"], view["unit_display_by_id"],
                     view["public_secondary_mission_card_states"]])
    frame.row = dict(viewer=viewer, revision=frame.revision, cursor=frame.meta["event_cursor"],
                     request=req["request_id"], decision=digest(frame.issued), board=pledge.check_board(view),
                     stable=stable)
    if mission:
        option = req["options"][0]["option_id"]
        require(re.fullmatch("primary-mission-choice:" + ow.SHA, option)
                and digest(expected_offer(view["game_id"], req["request_id"], option)) == frame.row["decision"]
                and view["primary_mission_progress_state"] == dict(markers=[], consecration_designations=[],
                                                                   condemned_selections=[]),
                "wrong fallback enemy, source, evidence or prior progress")
        frame.row["option"] = option
    return frame


def check_window(entry, game, phase):
    window = entry["timing_window"]
    descriptor = window["descriptor"]
    require(window["window_id"].strip() and window["game_id"] == game and window["active_player_id"] == A
            and type(window["battle_round"]) is int and window["battle_round"] == 1
            and window["phase"] == descriptor["phase"] == phase and entry["resolution_order"] == []
            and descriptor["trigger_kind"] == ("start_phase" if phase else "start_turn")
            and descriptor["source_step"] == (phase or "player_turn")
            and descriptor["source_rule_id"] == "core-rules-lifecycle-timing", "wrong turn or Command boundary")
    return window["window_id"]


def prepare():
    saved = pledge.prepare()
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(SESSION, session), "unexpected disposable game before pledge")
    current = baseline[A]
    payload = dict(submission_kind=pledge.QUANTITY, quantity=1)
    ow.command(session, A, current["revision"], dict(submission_kind="parameterized_payload", payload=payload),
               current["request"], prefix=PREFIX)
    for viewer in PLAYERS:
        frame = snapshot(session, viewer, CHOICE)
        record, pledged, gain_a, gain_b, closed, opened, asked, notice = pledge.delta(
            baseline[viewer], frame, pledge.EVENTS)
        pledge.check_pledge(record, pledged)
        pledge.check_cp(frame.view, gain_a, gain_b)
        pledge.check_next(frame, asked, notice)
        require(closed["timing_window"]["descriptor"]["trigger_kind"] == "start_battle_round",
                "wrong prior timing window")
        check_window(opened, frame.view["game_id"], None)
        frame.row["window"] = digest(opened)
        baseline[viewer] = frame.row
    check_receipt(saved)
    return saved


def check_receipt(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(SESSION, session)
            and os.environ.get(ENV, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong receipt or session")
    game = session.removeprefix("session-")
    for viewer in PLAYERS:
        row = baseline[viewer]
        require(set(row) == {"viewer", "revision", "cursor", "request", "decision", "board", "stable", "option", "window"}
                and row["viewer"] == viewer and type(row["revision"]) is int and row["revision"] > 0
                and row["cursor"].strip() and len(row["cursor"]) <= 2048 and row["request"].strip()
                and all(re.fullmatch(ow.SHA, row[k]) for k in ("board", "stable", "window"))
                and re.fullmatch("primary-mission-choice:" + ow.SHA, row["option"])
                and row["decision"] == digest(expected_offer(game, row["request"], row["option"])),
                "invalid viewer receipt")


def check_result(frame, before, record, event):
    option = record["request"]["options"][0]
    co.fight.choose(record, A, before["option"], option["payload"])
    resolved = event["payload"]
    selection = resolved["condemned_selection"]
    result_id = record["result"]["result_id"]
    facts = dict(game_id=frame.view["game_id"], mission_id=MISSION, source_descriptor_id=DESC, source_rule_id=RULE,
                 active_player_id=A, owner_player_id=A, battle_round=1, used_fallback_candidates=True,
                 candidate_policy_id="enemy_battlefield_unit", candidate_evidence_ids=option["payload"]["evidence_ids"],
                 candidate_rules_unit_instance_ids=[UNIT], selected_rules_unit_instance_ids=[UNIT],
                 minimum_selection_count=1, maximum_selection_count=1, selection_id=selection["selection_id"],
                 selection_request_id=before["request"], selection_result_id=result_id, source_event_id=event["event_id"])
    expected = dict(automatic=False, request_id=before["request"], result_id=result_id,
                    selected_option_id=before["option"], choice=option["payload"], condemned_selection=facts,
                    created_markers=[], removed_marker=None, updated_designation=None)
    progress = dict(condemned_selections=[facts], markers=[], consecration_designations=[])
    require(re.fullmatch("primary-condemned-selection:" + ow.SHA, facts["selection_id"])
            and digest(resolved) == digest(expected)
            and digest(frame.view["primary_mission_progress_state"]) == digest(progress),
            "wrong manual condemnation, event binding or mission progress")


def check_next(frame, asked, notice):
    scope = dict(game_id=frame.view["game_id"], phase="command", battle_round=1, active_player_id=A)
    data = asked["payload"]
    source = dict(scope, player_id=B, hook_id=HOOK, submission_kind="catalog_command_phase_ability_mode",
                  source_model_instance_id=MODEL, source_unit_instance_id=UNIT, source_rules_unit_instance_id=UNIT,
                  source_rule_id=SOURCE + "5", source_rule_ir_hash=data["source_rule_ir_hash"],
                  catalog_record_id="data-package:core-v2:court-of-slaughter-anvanth:2026-08:catalog-ability:"
                                    "000004077:000004077:daemon-primarch-of-slaanesh",
                  clause_id="phase17k:emperors-children:fulgrim:datasheet:000004077:5:clause:001")
    context = dict(source, actor_may_be_non_active=True, available_mode_source_rule_ids=[m[2] for m in MODES])
    require(digest(asked) == digest(frame.issued) and digest(data) == digest(context)
            and re.fullmatch(ow.SHA, data["source_rule_ir_hash"]), "wrong Fulgrim ability request")
    for option, (label, semantic, rule) in zip(asked["options"], MODES, strict=True):
        expected = dict(source, selected_mode_name=label, selected_mode_semantic=semantic,
                        selected_mode_source_rule_id=rule)
        require(option["label"] == label and digest(option["payload"]) == digest(expected), "wrong ability mode")
    # These are opaque Core hashes. The viewer gets an aliased request ID.
    expected = dict(scope, request_id=frame.row["request"], decision_type=NEXT, provider_hook_id=HOOK,
                    provider_source_id=HOOK, provider_registry_fingerprint=notice["provider_registry_fingerprint"],
                    request_payload_hash=notice["request_payload_hash"])
    require(digest(notice) == digest(expected)
            and all(re.fullmatch(ow.SHA, notice[k]) for k in ("provider_registry_fingerprint", "request_payload_hash")),
            "wrong Command phase ability notice")


def verify(saved):
    check_receipt(saved)
    session = saved["session_id"]
    for viewer in PLAYERS:
        before = saved["baseline"][viewer]
        frame = snapshot(session, viewer, NEXT)
        require(all(before[k] == frame.row[k] for k in ("viewer", "stable", "board"))
                and frame.revision > before["revision"], "stale viewer or changed models, CP or mission")
        events = ow.multi.viewer_events(session, viewer, before, frame.row, frame.view)
        require([e["event_type"] for e in events] == EVENTS, "unexpected player history")
        co.fight.history(events, before, frame.row)
        record, _, closed, opened, asked, notice = [e["payload"] for e in events]
        check_result(frame, before, record, events[1])
        game = frame.view["game_id"]
        require(digest(closed) == before["window"]
                and check_window(closed, game, None) != check_window(opened, game, "command"),
                "turn window changed or repeated")
        check_next(frame, asked, notice)


def main():
    if pledge.single.run_cli(__doc__, PREFIX, prepare, verify):
        print("As A, choose B's Fulgrim once for Punishment. Leave B's Command phase ability unanswered.")
    else:
        print("PASS - both histories confirm A condemned B's Fulgrim once, 1 CP and 0 VP each, unchanged Warlords "
              "and B's unanswered ability choice during A's Command phase.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Punishment 49.4 failed - {type(error).__name__}") from None
