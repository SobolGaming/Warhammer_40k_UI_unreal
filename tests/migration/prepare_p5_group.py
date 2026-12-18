"""Start after a two-weapon declaration. Verify resolving the Skullhurler first."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

multi = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_multi.py"))))
roll = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_reroll.py"))))
core, decl, A, B, UNITS = multi.core, multi.decl, multi.A, multi.B, multi.UNITS
digest, GROUP = multi.digest, multi.GROUP


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 weapon order failed — {reason}")


def prepare():
    saved = multi.prepare()
    session = saved["session_id"]
    revision, view, request = decl.read(session, A, decl.DECLARE)
    expected = saved["baseline"][A]
    payload = multi.declaration(view, request)
    require(revision == expected["revision"] and request["request_id"] == expected["request"]
            and digest(payload) == expected["expected"], "declaration changed during setup")
    core.command(session, A, revision, {"submission_kind": "parameterized_payload", "payload": payload},
                 request["request_id"])
    # Capture each viewer's cursor at the exact group request already checked
    # against the declaration, including the joins to both accepted pools.
    verified = multi.verify(saved, capture_groups=True)
    baseline = {}
    for viewer, (row, view, request) in verified.items():
        row.update(decision=digest(roll.decision_fields(request)), ledgers=digest(roll.ledger_map(view)))
        baseline[viewer] = row
    return {"session_id": session, "baseline": baseline}


def check_events(events, game, original, request):
    kinds = ["decision_recorded", "dice_rolled", "random_characteristic_rolled", "decision_requested"]
    require([e["event_type"] for e in events] == kinds and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() and type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, original["revision"] + 1)), "unexpected event sequence")
    recorded, dice, count, offered = (e["payload"] for e in events)
    issued, result = recorded["request"], recorded["result"]
    require(digest(issued) == original["decision"] and issued["actor_id"] == result["actor_id"] == A
            and issued["request_id"] == result["request_id"] == original["request"]
            and issued["decision_type"] == result["decision_type"] == GROUP and result["result_id"].strip()
            and len(issued["options"]) == 2, "wrong recorded request")
    selected = [o for o in issued["options"] if o["option_id"] == result["selected_option_id"]]
    require(len(selected) == 1 and digest(selected[0]["payload"]) == digest(result["payload"]),
            "wrong recorded option")
    selection = result["payload"]
    group = selection["gathered_group"]
    contribution, = group["contributions"]
    require(selection["submission_kind"] == GROUP and selection["sequence_id"] == issued["payload"]["sequence_id"]
            and selection["target_unit_instance_id"] == group["target_unit_instance_id"] == UNITS[B]
            and group["group_id"] == result["selected_option_id"] and contribution["weapon_profile_id"] == decl.SKULL
            and contribution["attacker_model_instance_id"] == multi.MODELS[A]
            and contribution["target_unit_instance_id"] == UNITS[B], "expected the issued Skullhurler group")

    # Check the pinned Core's per-weapon gathering scope in the viewer history.
    pool = contribution["pool_index"]
    scope = f"ranged-gather:{selection['sequence_id']}:pool-{pool + 1:03d}:{contribution['weapon_instance_id']}"
    state, values = count["roll_state"], dice["values"]
    require(count["scope_id"] == scope and count["characteristic"] == "attacks" and count["timing"] == "per_weapon"
            and dice["spec"]["actor_id"] == A and dice["spec"]["roll_type"] == roll.ROLL
            and digest(dice["spec"]["expression"]) == digest({"quantity": 2, "sides": 6, "modifier": 0})
            and len(values) == 2 and all(type(v) is int and 1 <= v <= 6 for v in values)
            and all(type(v) is int and v == sum(values) for v in (dice["total"], state["current_total"], count["value"]))
            and digest(state["original_result"]) == digest(dice) and digest(state["current_values"]) == digest(values)
            and state["rerolls"] == [] and state["result_override"] is None, "wrong initial 2D6 roll")
    ctx = offered["payload"]["stratagem_context"]
    decl.context(ctx, game)
    trigger = ctx["trigger_payload"]
    require(digest(offered) == digest(roll.decision_fields(request)) and offered["decision_type"] == decl.STRATAGEM
            and offered["actor_id"] == ctx["player_id"] == A and offered["request_id"] != original["request"]
            and ctx["trigger_kind"] == "after_dice_roll" and trigger["affected_unit_instance_id"] == UNITS[A]
            and trigger["source_phase"] == "shooting" and trigger["roll_type"] == roll.ROLL
            and dice["roll_id"].strip() and trigger["roll_id"] == dice["roll_id"]
            and trigger["ranged_attack_count_scope_id"] == scope and digest(trigger["dice_roll_state"]) == digest(state),
            "wrong pending roll opportunity")


def verify(saved):
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p5decl-[a-f0-9]{32}", session) and set(before) == {A, B}, "invalid session")
    for viewer in (A, B):
        original = before[viewer]
        require(type(original["revision"]) is int and original["revision"] >= 0 and original["cursor"].strip()
                and original["request"].strip(), "invalid receipt")
        row, view, request = roll.snapshot(session, viewer, False)
        require(original["rows"] == row["rows"] and original["ledgers"] == digest(roll.ledger_map(view)),
                "unexpected battlefield change or CP spend")
        events = multi.viewer_events(session, viewer, original, row, view)
        check_events(events, view["game_id"], original, request)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    path = args.verify or args.prepare
    require(re.fullmatch(r"p5group-[0-9a-f]{32}\.json", path.name) and core.LOCAL.resolve() == core.LOCAL
            and path.resolve() == core.LOCAL / path.name, "expected private group receipt")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — one Skullhurler selection, pending 2D6 attack count and both viewer histories")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print("Prepared A's pending weapon group choice")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 weapon order failed — {type(error).__name__}") from None
