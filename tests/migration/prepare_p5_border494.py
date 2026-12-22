"""B's first Normal Scout group on disposable Core 49.4.0 at 127.0.0.1:19159.

Use --prepare or --verify with an absolute .local/p5border494-<32 lowercase hex>.json
receipt. Preparation declares B's two rifles and leaves both groups pending.
Only Unreal selects the rifle at (1, 17). Verification reads both player
histories through B's unanswered first hit offer. Never retry a command.
"""

import http.client
import json
import re
import runpy
import sys
from pathlib import Path
from types import SimpleNamespace

shoot = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_bshoot494.py"))))
squad, use, ow, core, digest = shoot.squad, shoot.use, shoot.ow, shoot.core, shoot.digest
A, B = PLAYERS = shoot.PLAYERS
PREFIX = "p5border494-"
VARIABLE = "WH_P5BORDER494_DISPOSABLE_SESSION"
POSITION = (1, 17)
HIT, REROLL = "attack_sequence.hit", "use_stratagem"
PASS, RULE = "decline_stratagem_window", "core:command-reroll"
EVENTS = [*squad.EVENTS, "decision_recorded", "dice_rolled", "dice_rolled", "decision_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 B weapon order failed - {reason}")


def declare(session, old):
    # Re-read B's authority and inventory immediately before the only new command.
    revision, view = core.projection(session, B)
    meta = core.request(B, f"/sessions/{session}")
    ow.metadata(meta, session, B)
    request, status = shoot.current(view, shoot.DECLARE), meta["lifecycle_status"]
    require(type(revision) is int and revision == old["revision"] == meta["session_revision"]
            and old["viewer"] == view["viewer_player_id"] == B and view["viewer_role"] == "player"
            and view["game_id"] == meta["game_id"] and view["projection_state_hash"] == meta["projection_state_hash"]
            and meta["terminal_reason"] is None and view["stage"] == status["stage"] == "battle"
            and view["current_setup_step"] is None and view["active_player_id"] == B
            and type(view["battle_round"]) is int and view["battle_round"] == 1
            and status["status_kind"] == "waiting_for_decision" and status["actor_id"] == B
            and status["pending_request_id"] == request["request_id"] == old["request"]
            and status["decision_type"] == shoot.DECLARE and view["nested_interaction_requests"] == []
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and digest(ow.decision(request)) == old["decision"], "stale B declaration")
    require(view["public_stratagem_use_records"] == [] and digest(view["public_command_point_ledgers"]) == old["ledgers"]
            and digest(view["public_victory_point_ledgers"]) == old["vp"], "changed points or stratagem use")
    shoot.skip.scouts(view, old)
    p = view["pending_proposal"]
    source = {key: p[key] for key in ("source_decision_request_id", "source_decision_result_id")}
    body, _ = shoot.declaration(view, source, None)
    require(digest(body) == old["expected"], "changed rifles or order")
    ow.command(session, B, revision, dict(submission_kind="parameterized_payload", payload=body),
               old["request"], prefix=PREFIX)


def prepare():
    saved = shoot.prepare()
    session, before = squad.check_receipt(saved, VARIABLE)
    declare(session, before[B])
    observed, declarations = {}, {}
    for viewer in PLAYERS:
        old = before[viewer]
        _, view, events = shoot.snapshot(session, viewer, old)
        observed[viewer] = shoot.check_history(events, old, view)
        # Retain each pre-declaration cursor and bind its whole checked interval,
        # including the automatic target and the exact pending two-group offer.
        declarations[viewer] = digest(events)
    require(observed[A] == observed[B], "players disagree on B's public groups")
    return dict(saved, declarations=declarations)


def chosen_group(issued, record, view):
    positions = use.board(view, moved=True)[B]
    matches = [o for o in issued["options"] if positions[
        o["payload"]["gathered_group"]["contributions"][0]["attacker_model_instance_id"]] == POSITION]
    require(len(matches) == 1 and digest(record["request"]) == digest(issued), "wrong issued group choice")
    option, = matches
    expected = dict(actor_id=B, decision_type=shoot.snap.GROUP, request_id=issued["request_id"],
                    selected_option_id=option["option_id"], result_id=record["result"]["result_id"], payload=option["payload"])
    require(digest(record["result"]) == digest(expected), "wrong B rifle, option or result")
    shot, = option["payload"]["gathered_group"]["contributions"]
    return shot


def hit_roll(die, sequence, shot, index):
    attack = f"{sequence}:pool-{shot['pool_index'] + 1:03d}:attack-{index:03d}"
    spec = dict(actor_id=B, roll_type=HIT, expression=dict(quantity=1, sides=6, modifier=0),
                reason=f"Hit roll for {shot['weapon_profile_id']} attack {attack}", reroll_forbidden_rule_ids=[])
    face = die["total"]
    require(type(face) is int and 1 <= face <= 6
            and digest(die) == digest(dict(roll_id=die["roll_id"], spec=spec, source="rng", total=face, values=[face])),
            "wrong hit die, attack or rifle")
    return face


def controls(request):
    ids = [o["option_id"] for o in request["options"]]
    inputs = ["selected_option"]
    hints = dict(confirm_label="Resolve Opportunity", decline_label="Decline")
    variant = dict(variant_id="finite_option", interaction_kind="opportunity_window", required_inputs=inputs,
                   proposal_schema_ref=None, display_label=hints["confirm_label"])
    limits = dict(candidate_option_ids=ids, entity_kinds=[], minimum_selections=1, maximum_selections=1,
                  maximum_distance_in=None, minimum_enemy_distance_in=None, exact_model_count=None,
                  must_preserve_coherency=None, may_enter_engagement_range=None, placement_kinds=[],
                  submission_schema_ref="finite-submission.schema.json", proposal_schema_ref=None)
    expected = dict(schema_version="interaction-descriptor-v2-variants", interaction_kind="opportunity_window",
                    submission_kind="finite", proposal_kind=None, selected_entity_ids=[], required_inputs=inputs,
                    constraints=limits, submission_variants=[variant], display_hints=hints)
    require(len(ids) == len(set(ids)) == 2 and PASS in ids and all(k.strip() for k in ids)
            and digest(request["interaction"]) == digest(expected), "wrong hit controls")


def actions(options, window, fingerprint, context, target, state):
    # The issued option order can differ from the order of the legal actions.
    by_id = {o["option_id"]: o for o in options}
    key, = (k for k in by_id if k != PASS)
    legal = {a["action_id"]: a for a in window["legal_actions"]}
    skip = dict(action_id=PASS, label="Decline Command Re-roll", action_kind="pass", controller_id=None,
                source_id="core:pass", batching_mode="none", target_ids=[], target_spec=None, cost=[], payload={"pass": True})
    paid = dict(action_id=key, label="Command Re-roll", action_kind="reroll", controller_id=B, source_id=RULE,
                batching_mode="one_of", target_ids=[shoot.UNIT], target_spec=target, cost=[dict(resource="cp", amount=1)],
                payload=dict(stratagem_id="command-reroll", option_id=key, roll_state=state))
    require(len(window["legal_actions"]) == 2 and digest(legal) == digest({PASS: skip, key: paid}),
            "wrong hit action, die, target or price")
    authority = {k: window[k] for k in ("window_id", "state_hash", "sequence_number", "revision")}
    submission = dict(authority, submission_kind="opportunity_action", legal_action_fingerprint=fingerprint)
    decline = dict(submission_kind=PASS, opportunity_submission=dict(submission, action=skip))
    require(by_id[PASS]["label"] == "Decline Stratagem Window" and digest(by_id[PASS]["payload"]) == digest(decline),
            "wrong decline option")
    value = by_id[key]["payload"]
    catalog = value["catalog_record"]
    definition = catalog["definition"]
    spec, eligible = definition["target_spec"], definition["eligible_roll_types"]
    binding = dict(target_kind="friendly_unit", target_player_id=B, target_unit_instance_id=shoot.UNIT)
    expected = dict(submission_kind=REROLL, opportunity_submission=dict(submission, action=paid),
                    target_binding=binding, context=context, catalog_record=catalog, effect_selection=None)
    require(digest(value) == digest(expected) and by_id[key]["label"] == definition["name"] == "Command Re-roll"
            and catalog["availability_kind"] == "core" and catalog["disabled"] is False and catalog["detachment_id"] is None
            and definition["handler_id"] == RULE and definition["stratagem_id"] == "command-reroll"
            and definition["timing"] == dict(phase=None, timing_window_id=None, trigger_kind="after_dice_roll")
            and spec["target_kind"] == "friendly_unit" and spec["enumerable"] is True
            and spec["target_policy_id"] == "command_reroll_unit" and type(eligible) is list
            and all(type(k) is str for k in eligible) and eligible.count("hit_roll") == 1
            and type(definition["command_point_cost"]) is int and definition["command_point_cost"] == 1,
            "wrong issued Command Re-roll")


def hit_offer(view, asked, first, *, battle_round=1):
    request = shoot.current(view, REROLL)
    require(digest(asked) == digest(ow.decision(request)), "wrong unanswered hit decision")
    controls(request)
    payload, die = request["payload"], first["payload"]
    window = payload["opportunity_window"]
    key = window["window_id"]
    state = dict(original_result=die, current_values=die["values"], current_total=die["total"],
                 rerolls=[], result_override=None)
    target = dict(roll_id=die["roll_id"], roll_type=HIT, affected_unit_instance_id=shoot.UNIT)
    trigger = dict(target, source_phase="shooting", dice_roll_state=state)
    turn = dict(shoot.turn(view), battle_round=battle_round)
    context = dict(turn, player_id=B, timing_window_id=key, trigger_kind="after_dice_roll", trigger_payload=trigger)
    descriptor = dict(descriptor_id=window["timing_window"]["descriptor"]["descriptor_id"], source_rule_id=RULE,
                      trigger_kind="after_dice_roll", phase="shooting", source_step=HIT, metadata=target)
    timing = dict(turn, window_id=key, descriptor=descriptor, trigger_event_id=first["event_id"])
    expected = dict(window_id=key, timing_window=timing, state_hash=window["state_hash"],
                    sequence_number=window["sequence_number"], revision=1, anchor_event_ids=[first["event_id"]],
                    acting_player_id=B, eligible_player_ids=[B], priority_order=[B], legal_actions=window["legal_actions"],
                    default_action_id=PASS, closes_on="all_players_pass_current_revision",
                    metadata=dict(phase="shooting", roll_type=HIT, roll_id=die["roll_id"]))
    fingerprint = payload["legal_action_fingerprint"]
    require(key.strip() and descriptor["descriptor_id"].strip() and re.fullmatch(ow.SHA, window["state_hash"])
            and type(window["sequence_number"]) is int and window["sequence_number"] > 0 and re.fullmatch(ow.SHA, fingerprint)
            and digest(payload) == digest(dict(finite=True, submission_family="opportunity_window",
                                              opportunity_window_id=key, opportunity_window=expected,
                                              stratagem_context=context, legal_action_fingerprint=fingerprint)),
            "wrong hit window, first die or attacker")
    actions(request["options"], window, fingerprint, context, target, state)


def check_history(events, declaration, view):
    require([e["event_type"] for e in events] == EVENTS and digest(events[:len(squad.EVENTS)]) == declaration,
            "changed declaration, missing rolls or extra choice")
    offered, record, first, second, asked = (e["payload"] for e in events[-5:])
    records = [e["payload"] for e in events if e["event_type"] == "decision_recorded"]
    source = records[0]["result"]["payload"]
    identities = ([e["event_id"] for e in events], [r["record_id"] for r in records],
                  [source["source_decision_request_id"], *(r["request"]["request_id"] for r in records), asked["request_id"]],
                  [source["source_decision_result_id"], *(r["result"]["result_id"] for r in records)],
                  [first["roll_id"], second["roll_id"]])
    require(all(len(set(keys)) == len(keys) and all(k.strip() for k in keys) for keys in identities),
            "repeated or missing public identity")
    shot = chosen_group(offered, record, view)
    sequence = offered["payload"]["sequence_id"]
    faces = tuple(hit_roll(die, sequence, shot, i) for i, die in enumerate((first, second), 1))
    hit_offer(view, asked, events[-3])
    return faces


def verify(saved):
    opening = dict(saved)
    declarations = opening.pop("declarations", {})
    session, before = squad.check_receipt(opening, VARIABLE)
    require(set(declarations) == set(PLAYERS) and all(re.fullmatch(ow.SHA, declarations[p]) for p in PLAYERS),
            "missing checked declarations")
    observed = {}
    for viewer in PLAYERS:
        _, view, events = shoot.snapshot(session, viewer, before[viewer])
        observed[viewer] = check_history(events, declarations[viewer], view)
    require(observed[A] == observed[B], "players disagree on B's hit dice")
    return observed[B]


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    path, preparing = squad.receipt_path(args, PREFIX)
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("As B choose only the Normal rifle at (1, 17). Leave the first hit offer unanswered.")
    else:
        first, second = verify(json.loads(path.read_bytes()))
        print(f"PASS - both histories confirm B's group at (1, 17), hits rolled {first} and {second}, "
              f"2 CP and 0 VP each, and B's unanswered Command Re-roll on {first}.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 B weapon order failed - {type(error).__name__}") from None
