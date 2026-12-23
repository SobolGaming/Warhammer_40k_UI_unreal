"""Inspect A's unanswered armour save on dedicated Core 49.4.0 at 127.0.0.1:19159.

--prepare selects B's first rifle at (1, 17) once per fresh two-rifle game.
Only a verified different decision permits another game, up to ten games.
--verify reads both views and histories. Never answer the offer or retry a command.
Use an absolute .local/p5armour494-<32 lowercase hex>.json private receipt.
"""

import http.client
import json
import os
import re
import runpy
import sys
from pathlib import Path
from types import SimpleNamespace

order = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_snap_order494.py"))))
core, snap, ow, digest = order.core, order.snap, order.ow, order.digest
A, B = PLAYERS = order.PLAYERS
PREFIX = "p5armour494-"
VARIABLE = "WH_P5ARMOUR494_DISPOSABLE_SESSION"
LIMIT = 10
ROLL = "attack_sequence.save.armour"
DECLINE = "decline_stratagem_window"
RULE = "core:command-reroll"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 armour inspection failed - {reason}")


def check_payment(view):
    ledgers = view["public_command_point_ledgers"]
    require(len(ledgers) == 2 and digest({p["player_id"]: p["command_points"] for p in ledgers}) == digest({A: 1, B: 0}),
            "unexpected command points")
    use, = view["public_stratagem_use_records"]
    require(use["player_id"] == B and use["handler_id"] == snap.RULE and use["phase"] == "movement"
            and use["targeted_unit_instance_ids"] == [snap.SHOOTER] and use["effects_resolved"] is True
            and type(use["command_point_cost"]) is int and use["command_point_cost"] == 1, "wrong paid reaction")


def choose(saved):
    # The pair preparation checked both histories through the declaration.
    # Read B again immediately before dispatch and use B's actual option ID.
    session, old = saved["session_id"], saved["baseline"][B]
    revision, view = core.projection(session, B)
    meta = core.request(B, f"/sessions/{session}")
    ow.metadata(meta, session, B)
    request, status = view["pending_decision"], meta["lifecycle_status"]
    require(type(revision) is int and revision == old["revision"] == meta["session_revision"]
            and old["viewer"] == view["viewer_player_id"] == B and view["viewer_role"] == "player"
            and view["game_id"] == meta["game_id"] and view["projection_state_hash"] == meta["projection_state_hash"]
            and meta["terminal_reason"] is None and view["stage"] == status["stage"] == "battle"
            and view["current_setup_step"] is None and view["active_player_id"] == A
            and type(view["battle_round"]) is int and view["battle_round"] == 1
            and status["status_kind"] == "waiting_for_decision" and status["actor_id"] == B
            and status["pending_request_id"] == request["request_id"] == old["request"]
            and status["decision_type"] == snap.GROUP
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and digest(ow.decision(request)) == old["issued"] and order.descriptor(request) == old["descriptor"],
            "stale group offer")
    order.unchanged(dict(cp=digest(view["public_command_point_ledgers"]), vp=digest(view["public_victory_point_ledgers"]),
                         uses=digest(view["public_stratagem_use_records"])), old, view)
    check_payment(view)
    snap.group_offer(view, ow.decision(request), request["payload"]["sequence_id"], count=2)
    positions = snap.use.board(view, moved=True)[B]
    matches = []
    for option in request["options"]:
        shot, = option["payload"]["gathered_group"]["contributions"]
        if positions[shot["attacker_model_instance_id"]] == order.POSITION:
            matches.append(option["option_id"])
    require(len(matches) == 1, "missing or ambiguous first rifle")
    body = dict(submission_kind="finite_option", option_id=matches[0])
    ow.command(session, B, revision, body, old["request"], prefix=PREFIX)


def check_interaction(request, *, actor=A):
    ids = [option["option_id"] for option in request["options"]]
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
    require(request["actor_id"] == actor and request["decision_type"] == order.REROLL
            and request["is_parameterized"] is False and len(ids) == len(set(ids)) == 2 and DECLINE in ids
            and digest(request["interaction"]) == digest(expected), "wrong armour controls")


def check_actions(options, window, fingerprint, context, target, state, *, unit=snap.TARGET, actor=A):
    # Pair by the issued identities. Options and legal actions have different orders.
    by_id = {o["option_id"]: o for o in options}
    use_id, = (key for key in by_id if key != DECLINE)
    actions = {a["action_id"]: a for a in window["legal_actions"]}
    require(use_id.strip() and len(window["legal_actions"]) == 2 and actions.keys() == by_id.keys(),
            "unrelated opportunity actions")
    skip = dict(action_id=DECLINE, label="Decline Command Re-roll", action_kind="pass", controller_id=None,
                source_id="core:pass", batching_mode="none", target_ids=[], target_spec=None, cost=[], payload={"pass": True})
    use = dict(action_id=use_id, label="Command Re-roll", action_kind="reroll", controller_id=actor, source_id=RULE,
               batching_mode="one_of", target_ids=[unit], target_spec=target, cost=[dict(resource="cp", amount=1)],
               payload=dict(stratagem_id="command-reroll", option_id=use_id, roll_state=state))
    require(digest(actions) == digest({DECLINE: skip, use_id: use}), "wrong save action, die, target or price")
    authority = {k: window[k] for k in ("window_id", "state_hash", "sequence_number", "revision")}
    submission = dict(authority, submission_kind="opportunity_action", legal_action_fingerprint=fingerprint)
    decline = dict(submission_kind=DECLINE, opportunity_submission=dict(submission, action=skip))
    require(by_id[DECLINE]["label"] == "Decline Stratagem Window" and digest(by_id[DECLINE]["payload"]) == digest(decline),
            "wrong decline option")
    value = by_id[use_id]["payload"]
    catalog = value["catalog_record"]
    definition = catalog["definition"]
    spec = definition["target_spec"]
    eligible = definition["eligible_roll_types"]
    binding = dict(target_kind="friendly_unit", target_player_id=actor, target_unit_instance_id=unit)
    expected = dict(submission_kind=order.REROLL, opportunity_submission=dict(submission, action=use),
                    target_binding=binding, context=context, catalog_record=catalog, effect_selection=None)
    require(digest(value) == digest(expected) and by_id[use_id]["label"] == definition["name"] == "Command Re-roll"
            and catalog["availability_kind"] == "core" and catalog["disabled"] is False and catalog["detachment_id"] is None
            and definition["handler_id"] == RULE and definition["stratagem_id"] == "command-reroll"
            and definition["timing"] == dict(phase=None, timing_window_id=None, trigger_kind="after_dice_roll")
            and spec["target_kind"] == "friendly_unit" and spec["enumerable"] is True
            and spec["target_policy_id"] == "command_reroll_unit"
            and type(eligible) is list and all(type(k) is str for k in eligible) and eligible.count("save_roll") == 1
            and type(definition["command_point_cost"]) is int and definition["command_point_cost"] == 1,
            "wrong issued Command Re-roll")


def check_offer(view, events):
    request = view["pending_decision"]
    check_interaction(request)
    payload = request["payload"]
    window, context = payload["opportunity_window"], payload["stratagem_context"]
    trigger = context["trigger_payload"]
    # Core rolls the pool together. The latest die need not be the one offered.
    saves = [e for e in events if e["event_type"] == "dice_rolled" and e["payload"]["spec"]["roll_type"] == ROLL]
    linked = [e for e in saves if e["payload"]["roll_id"] == trigger["roll_id"]
              and window["anchor_event_ids"] == [e["event_id"]]]
    require(len(saves) in (1, 2) and len(linked) == 1 and linked[0] is saves[0], "wrong save or anchor")
    die = linked[0]["payload"]
    # order.verify already checked exact actor, D6, RNG source, total and values.
    state = dict(original_result=die, current_values=die["values"], current_total=die["total"],
                 rerolls=[], result_override=None)
    target = dict(roll_id=die["roll_id"], roll_type=ROLL, affected_unit_instance_id=snap.TARGET)
    expected_trigger = dict(target, source_phase="shooting", dice_roll_state=state)
    turn = dict(game_id=view["game_id"], battle_round=1, active_player_id=A)
    key = window["window_id"]
    expected_context = dict(turn, phase="movement", player_id=A, timing_window_id=key,
                            trigger_kind="after_dice_roll", trigger_payload=expected_trigger)
    timing = window["timing_window"]
    descriptor = dict(descriptor_id=timing["descriptor"]["descriptor_id"], trigger_kind="after_dice_roll",
                      source_rule_id=RULE, phase="shooting", source_step=ROLL, metadata=target)
    expected_timing = dict(turn, phase="shooting", window_id=key, descriptor=descriptor,
                           trigger_event_id=linked[0]["event_id"])
    require(view["current_battle_phase"] == "movement" and digest(context) == digest(expected_context)
            and descriptor["descriptor_id"].strip() and digest(timing) == digest(expected_timing),
            "wrong Movement context or Shooting trigger")
    fingerprint = payload["legal_action_fingerprint"]
    require(set(payload) == {"finite", "stratagem_context", "opportunity_window", "opportunity_window_id",
                             "submission_family", "legal_action_fingerprint"}
            and payload["finite"] is True and payload["submission_family"] == "opportunity_window"
            and key.strip() and key == payload["opportunity_window_id"] and window["acting_player_id"] == A
            and window["metadata"] == dict(roll_type=ROLL, roll_id=die["roll_id"], phase="shooting")
            and window["priority_order"] == window["eligible_player_ids"] == [A]
            and window["default_action_id"] == DECLINE and window["closes_on"] == "all_players_pass_current_revision"
            and type(window["revision"]) is int and window["revision"] == 1
            and type(window["sequence_number"]) is int and window["sequence_number"] > 0
            and re.fullmatch(ow.SHA, window["state_hash"]) and re.fullmatch(ow.SHA, fingerprint),
            "wrong save opportunity")
    check_actions(request["options"], window, fingerprint, context, target, state)
    automatic = any(e["event_type"] == "attack_sequence_auto_selection_recorded" for e in events)
    return die["total"], len(saves), automatic


def capture(pair):
    checked = order.verify(pair, count=2, capture=True)
    baseline, results = {}, {}
    for viewer in PLAYERS:
        row, view, events = checked[viewer]
        check_payment(view)
        request = view["pending_decision"]
        if request["decision_type"] != order.REROLL:
            require(request["actor_id"] == A and request["decision_type"] in (order.ORDER, order.ALLOCATE, ow.shoot.UNIT),
                    "unexpected alternative request")
            results[viewer] = None
            continue
        results[viewer] = check_offer(view, events)
        baseline[viewer] = dict(revision=row["revision"], projection=digest(view), events=digest(events))
    require(results[A] == results[B], "different public armour outcomes")
    if results[A] is None:
        return None
    face, count, automatic = results[A]
    source = "automatic second rifle" if automatic else "selected rifle"
    return baseline, f"Armour die {face} (1 of {count}, {source}), A's Scouts, Command Re-roll 1 CP, Movement, unanswered."


def prepare():
    seen = set()
    for number in range(1, LIMIT + 1):
        # The existing setup generates a fresh private 32-byte seed and new
        # game independently for every call. No exception may restart a game.
        pair = order.prepare(count=2)
        session = pair["session_id"]
        require(session not in seen, "duplicate disposable session")
        seen.add(session)
        choose(pair)
        result = capture(pair)
        if result is not None:
            baseline, summary = result
            return dict(pair, groups=pair["baseline"], baseline=baseline), summary
        print(f"Other verified decision in game {number} of {LIMIT}.", flush=True)
    raise SystemExit("P5 armour inspection stopped after ten games without a save opportunity.")


def verify(saved):
    require(set(saved) == {"session_id", "version", "build", "rifles", "groups", "baseline"}
            and os.environ.get(VARIABLE, saved["session_id"]) == saved["session_id"]
            and set(saved["baseline"]) == set(PLAYERS)
            and all(set(row) == {"revision", "projection", "events"} and type(row["revision"]) is int
                    and row["revision"] > 0 and re.fullmatch(ow.SHA, row["projection"]) and re.fullmatch(ow.SHA, row["events"])
                    for row in saved["baseline"].values()), "invalid armour receipt")
    pair = dict(saved)
    pair["baseline"] = pair.pop("groups")
    current = capture(pair)
    require(current is not None and current[0] == saved["baseline"], "player revision, projection or history changed")
    return current[1]


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    require(len(args) == 2 and args[0] in ("--prepare", "--verify"), "expected --prepare or --verify and a path")
    preparing = args[0] == "--prepare"
    path = Path(args[1])
    require(path.is_absolute() and re.fullmatch(PREFIX + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected private receipt")
    for actor in ((core.ADMIN, *PLAYERS) if preparing else PLAYERS):
        require(re.fullmatch(r"[!-~]{1,256}", os.environ.get(core.TOKENS[actor], "")), "invalid credentials")
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            saved, summary = prepare()
            json.dump(saved, stream, allow_nan=False)
        print(f"Prepared - {summary}")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        summary = verify(json.loads(path.read_bytes()))
        print(f"PASS - both views and histories unchanged. {summary}")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RuntimeError, RecursionError) as error:
        raise SystemExit(f"P5 armour inspection failed - {type(error).__name__}") from None
