"""Inspect A's first D3 attack count on dedicated Core 49.3.0 at 127.0.0.1:19159.

--prepare declares copies 1 and 3 once. Never answer the resulting opportunity.
--verify reads both player histories and projections. Keep the receipt private.
"""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

physical = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_physical.py"))))
core, decl, digest = physical.core, physical.decl, physical.digest
A, B = PLAYERS = physical.PLAYERS
SESSION = r"session-p5d3-[0-9a-f]{32}"
SHA = physical.oval.complete.SHA
UNIT = physical.UNITS[A]
REROLL = "use-stratagem:command-reroll:target:" + UNIT


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 D3 inspection failed - {reason}")


def configure(payload):
    physical.configure(payload)
    config = payload["config"]
    require(re.fullmatch(physical.SESSION, "session-" + config["game_id"]), "wrong physical weapons game")
    config["game_id"] = "p5d3-" + config["game_id"].removeprefix("p5physical-")


def check_offer(view, request, dice):
    # physical.check_events has joined the D3 to the accepted first weapon and
    # the unanswered decision. Check the two actions against that same roll.
    payload, ui = request["payload"], request["interaction"]
    ctx, window = payload["stratagem_context"], payload["opportunity_window"]
    trigger, timing = ctx["trigger_payload"], window["timing_window"]
    decl.context(timing, view["game_id"])
    roll, original = trigger["dice_roll_state"], dice["payload"]
    target = dict(roll_id=original["roll_id"], roll_type=physical.ROLL, affected_unit_instance_id=UNIT)
    descriptor = timing["descriptor"]
    require(original["source"] == "rng" and original["spec"]["reroll_forbidden_rule_ids"] == []
            and set(trigger) == {*target, "source_phase", "ranged_attack_count_scope_id", "dice_roll_state"}
            and descriptor["metadata"] == target and descriptor["source_step"] == physical.ROLL
            and descriptor["source_rule_id"] == "core:command-reroll" and descriptor["phase"] == "shooting"
            and descriptor["trigger_kind"] == "after_dice_roll" and timing["trigger_event_id"] == dice["event_id"]
            and window["anchor_event_ids"] == [dice["event_id"]]
            and window["metadata"] == dict(phase="shooting", roll_type=physical.ROLL, roll_id=original["roll_id"]),
            "wrong D3 trigger or dice event")
    ids = [o["option_id"] for o in request["options"]]
    actions = {a["action_id"]: a for a in window["legal_actions"]}
    require(ui["interaction_kind"] == "opportunity_window" and ui["submission_kind"] == "finite"
            and ui["constraints"]["candidate_option_ids"] == ids and len(ids) == len(window["legal_actions"]) == 2
            and set(ids) == set(actions) == {REROLL, decl.DECLINE}
            and window["window_id"].strip() and window["window_id"] == payload["opportunity_window_id"]
            == timing["window_id"] == ctx["timing_window_id"] and window["acting_player_id"] == A
            and window["priority_order"] == window["eligible_player_ids"] == [A]
            and window["default_action_id"] == decl.DECLINE and window["closes_on"] == "all_players_pass_current_revision"
            and type(window["revision"]) is int and window["revision"] == 1
            and type(window["sequence_number"]) is int and window["sequence_number"] > 0
            and re.fullmatch(SHA, window["state_hash"]) and re.fullmatch(SHA, payload["legal_action_fingerprint"]),
            "wrong opportunity or actions")
    authority = {k: window[k] for k in ("sequence_number", "revision", "window_id", "state_hash")}
    for option in request["options"]:
        action = actions[option["option_id"]]
        value = option["payload"]
        expected = dict(authority, action=action, submission_kind="opportunity_action",
                        legal_action_fingerprint=payload["legal_action_fingerprint"])
        require(digest(value["opportunity_submission"]) == digest(expected), "wrong issued submission")
        if option["option_id"] == decl.DECLINE:
            require(option["label"] == "Decline Stratagem Window" and value["submission_kind"] == decl.DECLINE
                    and action["label"] == "Decline Command Re-roll" and action["action_kind"] == "pass"
                    and action["source_id"] == "core:pass" and action["controller_id"] is None
                    and action["target_ids"] == action["cost"] == [] and action["target_spec"] is None
                    and action["batching_mode"] == "none" and digest(action["payload"]) == digest({"pass": True}),
                    "wrong decline action")
            continue
        catalog = value["catalog_record"]
        definition = catalog["definition"]
        eligible = definition["eligible_roll_types"]
        binding = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=UNIT)
        require(option["label"] == definition["name"] == action["label"] == "Command Re-roll"
                and catalog["disabled"] is False and catalog["availability_kind"] == "core"
                and definition["stratagem_id"] == "command-reroll" and definition["handler_id"] == "core:command-reroll"
                and definition["target_spec"]["target_kind"] == "friendly_unit"
                and definition["timing"] == dict(phase=None, timing_window_id=None, trigger_kind="after_dice_roll")
                and isinstance(eligible, list) and all(isinstance(k, str) for k in eligible) and eligible.count(physical.ROLL) == 1
                and type(definition["command_point_cost"]) is int and definition["command_point_cost"] == 1
                and value["submission_kind"] == decl.STRATAGEM and value["effect_selection"] is None
                and value["target_binding"] == binding and digest(value["context"]) == digest(ctx)
                and action["controller_id"] == A
                and action["source_id"] == "core:command-reroll" and action["action_kind"] == "reroll"
                and action["target_ids"] == [UNIT] and action["target_spec"] == target and action["batching_mode"] == "one_of"
                and digest(action["cost"]) == digest([dict(amount=1, resource="cp")])
                and digest(action["payload"]) == digest(dict(stratagem_id="command-reroll", option_id=REROLL, roll_state=roll)),
                "wrong Command Re-roll action, roll, unit or price")
    return roll["current_values"][0], roll["current_total"]


def capture(declaration):
    verified = physical.verify(declaration, session_pattern=SESSION, capture=True)
    baseline, results = {}, {}
    for player, (row, view, request, events) in verified.items():
        results[player] = check_offer(view, request, events[-3])
        baseline[player] = dict(revision=row["revision"], projection=digest(view), events=digest(events))
    # Only the public face and total are shared. Revisions and aliases are viewer-local.
    require(results[A] == results[B], "different public D3 results")
    return baseline, results[A]


def prepare():
    declaration = physical.prepare(equipment=configure, session_pattern=SESSION)
    session = declaration["session_id"]
    row, view, request = physical.snapshot(session, A, decl.DECLARE, session_pattern=SESSION)
    answer = physical.declaration(view, request)
    original = declaration["baseline"][A]
    require(all(row[k] == original[k] for k in ("revision", "request", "rows"))
            and digest(physical.decision(request)) == original["decision"] and digest(answer) == original["expected"],
            "declaration changed before submission")
    core.command(session, A, row["revision"], dict(submission_kind="parameterized_payload", payload=answer), row["request"])
    baseline, _ = capture(declaration)
    return dict(session_id=session, declaration=declaration["baseline"], baseline=baseline)


def verify(saved):
    require(set(saved) == {"session_id", "declaration", "baseline"} and set(saved["baseline"]) == set(PLAYERS)
            and all(set(row) == {"revision", "projection", "events"} and type(row["revision"]) is int
                    and row["revision"] > 0 and re.fullmatch(SHA, row["projection"]) and re.fullmatch(SHA, row["events"])
                    for row in saved["baseline"].values()), "invalid receipt")
    current, result = capture(dict(session_id=saved["session_id"], baseline=saved["declaration"]))
    require(current == saved["baseline"], "player revision, projection or history changed")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(r"p5d3-[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path,
            "expected private D3 receipt")
    for actor in (PLAYERS if args.verify else (core.ADMIN, *PLAYERS)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream)
        print("Prepared A's unanswered first D3 Command Re-roll")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        die, total = verify(json.loads(path.read_bytes()))
        print(f"PASS - both player views unchanged, unanswered D3 Command Re-roll, die {die}, total {total}, 1 CP")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 D3 inspection failed - {type(error).__name__}") from None
