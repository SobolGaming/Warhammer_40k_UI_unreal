"""Stop at A's Counteroffensive offer. After one manual decline, check both views for no change.

Core 49.3.0 rejects the decline before processing the command. Only the client can witness
the attempt and HTTP 400. Verification reads both public streams and never sends the decline.
"""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

damage = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_melee_damage.py"))))
A, B, units, models = damage.A, damage.B, damage.units, damage.models
core, pile, roll, digest = damage.core, damage.pile, damage.roll, damage.digest
DECISION = "submit_stratagem_target_proposal"
KIND = "stratagem_target_binding"
TRIGGER = "just_after_enemy_unit_has_fought"
HANDLER = "core:counteroffensive"
TAIL = ["attack_sequence_models_attacked", "attack_sequence_completed", "melee_attack_sequence_completed",
        "fight_selection_completed", "unit_has_fought", "fight_activation_completed", "reaction_window_opened",
        "decision_requested"]
SHARED = ("ledgers", "health", "rows", "cost", "balance", "definition")


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Counteroffensive failed — {reason}")


def same(actual, expected, reason):
    require(digest(actual) == digest(expected), reason)


def check_definition(record):
    definition = record["definition"]
    timing = dict(trigger_kind=TRIGGER, phase="fight", timing_window_id=None)
    target = dict(target_kind="friendly_unit", enumerable=False, target_policy_id="counteroffensive_unit",
                  required_keywords=[], required_keywords_any=[], required_faction_keywords=[], excluded_keywords=[],
                  excluded_faction_keywords=[])
    require(record["record_id"].strip() and record["disabled"] is False and record["availability_kind"] == "core"
            and record["detachment_id"] is None and definition["stratagem_id"] == "counteroffensive"
            and definition["name"] == "Counteroffensive" and definition["category"] == "strategic_ploy"
            and definition["handler_id"] == HANDLER and definition["source_id"] == "gw-11e-core-stratagems:core:counteroffensive"
            and type(definition["command_point_cost"]) is int and definition["command_point_cost"] == 2
            and digest(definition["target_spec"]) == digest(target) and digest(definition["timing"]) == digest(timing)
            and definition["eligible_roll_types"] == [] and definition["restriction_policy"]["same_stratagem_per_phase"] is True
            and digest(definition["effect_payload"]) == digest(dict(requires_opponent_turn=True)),
            "wrong stratagem, cost or target policy")
    return definition


def offer(request, game):
    payload = request["payload"]
    proposal = payload["proposal_request"]
    record = proposal["catalog_record"]
    definition = check_definition(record)
    context = proposal["context"]
    window = context["timing_window_id"]
    trigger = context["trigger_payload"]
    selection = trigger["fought_selection"]
    event = trigger["trigger_event_id"]
    key = request["request_id"]
    require(all(v.strip() for v in (window, key, event, selection["request_id"], selection["result_id"]))
            and key != selection["request_id"], "missing or stale reaction identities")
    expected = dict(request_id=selection["request_id"], result_id=selection["result_id"], player_id=B,
                    unit_instance_id=units[B], battle_round=1, ordering_band="fights_first", fight_type="normal",
                    interrupt_id=None, eligibility_reasons=["charged_this_turn", "engaged_at_fight_step_start", "currently_engaged"])
    same(selection, expected, "wrong completed fighter")
    same(trigger, dict(fought_unit_instance_id=units[B], fought_selection=selection, trigger_event_id=event,
                       eligible_unit_instance_ids=[units[A]]), "wrong trigger or eligible target")
    turn = dict(game_id=game, battle_round=1, phase="fight", active_player_id=B)
    same(context, dict(turn, player_id=A, trigger_kind=TRIGGER, timing_window_id=window, trigger_payload=trigger),
         "wrong reacting player or Fight window")
    same(proposal, dict(request_id=key, actor_id=A, decision_type=DECISION, proposal_kind=KIND, context=context,
                        catalog_record=record, target_binding=None, effect_selection=None), "wrong proposal")
    descriptor = dict(descriptor_id="core-counteroffensive-after-enemy-fought", source_rule_id=HANDLER, phase="fight",
                      source_step="fight", trigger_kind=TRIGGER, metadata=trigger)
    timing = dict(turn, window_id=window, descriptor=descriptor, trigger_event_id=event)
    reaction = dict(timing_window=timing, eligible_player_ids=[A], blocks_parent=True)
    handler = dict(proposal_request=proposal, declinable=True)
    # Public pending requests and events omit the queue's private continuation token.
    body = dict(handler, handler_payload=handler, reaction_window=reaction, interrupts_parent=True,
                parent=dict(phase="fight", step="fight"))
    option = dict(option_id=pile.SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    same(roll.decision_fields(request), dict(request_id=key, actor_id=A, decision_type=DECISION, payload=body,
                                            options=[option]), "wrong decision, reaction or decline flag")
    ui = request["interaction"]
    limits = ui["constraints"]
    require(request["is_parameterized"] is True and ui["interaction_kind"] == "entity_selection"
            and ui["submission_kind"] == "parameterized" and ui["proposal_kind"] == KIND
            and ui["selected_entity_ids"] == [] and ui["required_inputs"] == ["selected_entities"]
            and limits["candidate_option_ids"] == [pile.SUBMIT] and limits["entity_kinds"] == ["target"]
            and type(limits["minimum_selections"]) is int and type(limits["maximum_selections"]) is int
            and limits["minimum_selections"] == limits["maximum_selections"] == 1
            and limits["submission_schema_ref"] == "parameterized-submission.schema.json"
            and limits["proposal_schema_ref"] == "proposal-payload.schema.json#/$defs/stratagem_target_binding",
            "wrong target interaction")
    return definition


def snapshot(session, viewer):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    request = view["pending_decision"]
    game = session.removeprefix("session-")
    pile.impact.check_phase({**view, "phase": view["current_battle_phase"]}, game, "fight")
    require(meta["session_state"] == "active" and meta["game_id"] == game and meta["event_cursor"].strip()
            and type(revision) is int and revision >= 0 and type(meta["session_revision"]) is int
            and meta["session_revision"] == revision and view["viewer_player_id"] == viewer
            and meta["projection_state_hash"] == view["projection_state_hash"]
            and re.fullmatch(r"[a-f0-9]{64}", view["projection_state_hash"])
            and view["stage"] == "battle" and view["current_setup_step"] is None
            and request["schema_version"] == "decision-request-view-v6-viewer-identities", "wrong player projection")
    definition = offer(request, game)
    same(view["pending_proposal"], request["payload"]["proposal_request"], "pending proposal differs from decision")
    pile.rect.POSES[A], pile.rect.POSES[B] = pile.impact.target.A_END, pile.END
    pile.rect.check_models(view)
    health, ledgers = damage.display(view), roll.ledger_map(view)
    balance = ledgers[A]["command_points"]
    cost = definition["command_point_cost"]
    require(all(health[p][1] > 0 for p in (A, B)) and balance >= cost, "missing vehicle or insufficient A CP")
    row = dict(revision=revision, cursor=meta["event_cursor"], request=request["request_id"],
               projection=view["projection_state_hash"], decision=digest(request), definition=digest(definition),
               health=health, ledgers=digest(ledgers), balance=balance, cost=cost,
               rows=digest(view["battlefield_view"]["authoritative"]["models_by_id"]))
    return row, view, request


def check_opening(events, before, row, view, request):
    game = view["game_id"]
    result = damage.check_events(events, game, before, request)
    require(len(events) == row["revision"] - before["revision"] == 2 + 2 * len(before["saves"]) + len(TAIL)
            and [e["event_type"] for e in events[-len(TAIL):]] == TAIL, "unexpected action after saves")
    require(row["rows"] == before["rows"] and row["ledgers"] == before["ledgers"]
            and row["health"] == {p: [before["health"][p][0], result["remaining"][p]] for p in (A, B)},
            "placements, wounds or CP disagree with damage")
    _, complete, done, selected, fought, finished, opened, asked = [e["payload"] for e in events[-len(TAIL):]]
    payload = request["payload"]
    trigger = payload["proposal_request"]["context"]["trigger_payload"]
    activation = trigger["fought_selection"]
    turn = dict(game_id=game, battle_round=1, phase="fight", activation_selection=activation)
    sequence = dict(turn, attack_sequence_id=complete["sequence_id"])
    same(done, dict(turn, phase_body_status="melee_attack_sequence_completed"), "wrong melee completion")
    same(selected, dict(sequence, phase_body_status="fight_selection_completed", has_fought=True), "wrong selection")
    same(fought, dict(sequence, phase_body_status="unit_fought"), "wrong fought unit or sequence")
    same(finished, activation, "wrong completed activation")
    require(trigger["trigger_event_id"] == events[-4]["event_id"], "trigger was not the unit_has_fought event")
    same(opened, dict(reaction_window=payload["reaction_window"], parent_phase="fight", parent_step="fight",
                      request_id=request["request_id"]), "wrong reaction opening")
    same(asked, roll.decision_fields(request), "public offer differs from history")
    return result


def agree(rows):
    require(all(digest(rows[A][k]) == digest(rows[B][k]) for k in SHARED), "public views disagree")


def prepare():
    saved = damage.prepare()
    session, baseline = saved["session_id"], saved["baseline"]
    current, view, request = pile.snapshot(session, A, True, actors=(A,))
    require(all(current[k] == baseline[A][k] for k in ("revision", "request", "decision", "rows", "ledgers"))
            and damage.display(view) == baseline[A]["health"], "stale last save opportunity")
    damage.submit(session, A, current, request, damage.melee.DECLINE)
    outcome = damage.verify(saved)
    if outcome["remaining"][A] == 0:
        raise SystemExit("UNTESTED — A was destroyed before a Counteroffensive offer")
    require(outcome["actor"] == A and outcome["decision"] == DECISION, "unexpected decision after the final save")
    outcomes = {}
    for viewer in (A, B):
        before = baseline[viewer]
        row, view, request = snapshot(session, viewer)
        events = pile.multi.viewer_events(session, viewer, before, row, view)
        outcomes[viewer] = check_opening(events, before, row, view, request)
        same(outcomes[viewer]["remaining"], outcome["remaining"], "changed damage history")
        baseline[viewer] = dict(row, summary=before["summary"])
    agree(baseline)
    same(outcomes[A], outcomes[B], "viewer save histories disagree")
    return saved


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[a-f0-9]{32}", session) and set(baseline) == {A, B}, "invalid receipt")
    for viewer in (A, B):
        before = baseline[viewer]
        row, view, _ = snapshot(session, viewer)
        same(before, dict(row, summary=before["summary"]), "session changed or offer no longer pending")
        require(pile.multi.viewer_events(session, viewer, before, row, view) == [], "unexpected viewer events")
    agree(baseline)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    require(path.is_absolute() and re.fullmatch(r"p5counter-[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected an absolute private Counteroffensive receipt path")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — A's offer remains pending. Both public views and CP ledgers are unchanged. "
              "The client must confirm the single HTTP 400 response.")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    private = json.dumps(saved)
    require(len(private.encode("utf-8")) <= 8192, "oversized receipt")
    with path.open("x", encoding="utf-8") as stream:
        stream.write(private)
    row = saved["baseline"][A]
    print(f"Prepared A's Counteroffensive for {row['cost']} CP with {row['balance']} CP available. "
          f"A has {row['health'][A][1]} wounds and B has {row['health'][B][1]}.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Counteroffensive failed — {type(error).__name__}") from None
