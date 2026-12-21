"""First Normal or Assault Scout group on disposable Core 49.4.0 at 127.0.0.1:19159.

--prepare declares A's two rifles once and stops at the group choice.
Use --assault before --prepare or --verify for Assault after Advance.
Use an absolute .local/p5assaultorder494-<32 lowercase hex>.json receipt for Assault.
Only the client chooses the rifle at (1, 39). --verify reads both public
histories through the unanswered hit offer. Never retry a mutation or
share the private receipt.
"""

import http.client
import json
import os
import re
import runpy
import sys
from pathlib import Path
from types import SimpleNamespace

here = Path(__file__).resolve().parent
squad = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_normal_squad494.py")))
armour = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_snap_armour494.py")))
core, ow, use, digest = squad.core, squad.ow, squad.use, squad.digest
A, B = PLAYERS = squad.PLAYERS
PREFIX = "p5normalorder494-"
VARIABLE = "WH_P5NORMALORDER494_DISPOSABLE_SESSION"
ASSAULT_PREFIX = "p5assaultorder494-"
ASSAULT_VARIABLE = "WH_P5ASSAULTORDER494_DISPOSABLE_SESSION"
POSITION = (1, 39)
HIT = "attack_sequence.hit"
EVENTS = [*squad.EVENTS, "decision_recorded", "dice_rolled", "dice_rolled", "decision_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Scout order failed - {reason}")


def prepare(*, assault=False):
    shooting_type = "assault" if assault else "normal"
    prefix = ASSAULT_PREFIX if assault else PREFIX
    saved = squad.prepare(assault=True) if assault else squad.prepare()
    return declare(saved, prefix, shooting_type)


def declare(saved, prefix, shooting_type, *, all_five=False):
    layout = "full" if all_five else "standard"
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(use.SESSION, session) and saved["version"] == ow.VERSION and saved["build"] == ow.BUILD,
            "unexpected setup")
    # Re-read A's current authority and bind the exact rifle submission to
    # the already verified unit and shooting type before sending it once.
    row, view = ow.snapshot(session, A)
    row["vp"] = digest(view["public_victory_point_ledgers"])
    p = view["pending_proposal"]
    source = {k: p[k] for k in ("source_decision_request_id", "source_decision_result_id")}
    body, _ = squad.declaration(view, source, shooting_type=shooting_type, layout=layout, all_five=all_five)
    require(view["current_battle_phase"] == "shooting" and dict(row, expected=digest(body)) == before[A],
            "stale declaration or changed Scout rifles")
    ow.command(session, A, row["revision"], dict(submission_kind="parameterized_payload", payload=body),
               row["request"], prefix=prefix)

    observed, baseline = {}, {}
    for viewer in PLAYERS:
        old = before[viewer]
        row, view = squad.snapshot(session, viewer, old)
        events = ow.multi.viewer_events(session, viewer, old, row, view)
        observed[viewer] = squad.check_history(events, old, view, shooting_type=shooting_type, layout=layout,
                                               all_five=all_five)
        # Keep the pre-declaration cursor. Verification reads the whole interval,
        # including this exact declaration, automatic target and issued offer.
        keys = ("viewer", "revision", "cursor", "request", "vp", "ledgers", "models")
        baseline[viewer] = dict({k: old[k] for k in keys}, declaration=digest(events))
    require(observed[A] == observed[B], "players disagree on the declared groups")
    return dict(saved, baseline=baseline)


def chosen_group(issued, record, view, *, all_five=False):
    # The declaration history already verified every contribution and pool.
    # Both option order and identifiers can differ between viewers.
    positions = use.board(view, moved=True, layout="full" if all_five else "standard")[A]
    matches = [o for o in issued["options"] if positions[
        o["payload"]["gathered_group"]["contributions"][0]["attacker_model_instance_id"]] == POSITION]
    require(len(matches) == 1 and digest(record["request"]) == digest(issued), "wrong issued group choice")
    option, = matches
    result = record["result"]
    expected = dict(actor_id=A, decision_type=squad.snap.GROUP, request_id=issued["request_id"],
                    selected_option_id=option["option_id"], result_id=result["result_id"], payload=option["payload"])
    require(digest(result) == digest(expected), "wrong group result or Scout position")
    return option["payload"]["gathered_group"]["contributions"][0]


def hit_roll(event, sequence, shot, index):
    roll = event["payload"]
    attack = f"{sequence}:pool-{shot['pool_index'] + 1:03d}:attack-{index:03d}"
    spec = dict(actor_id=A, roll_type=HIT, expression=dict(quantity=1, sides=6, modifier=0),
                reason=f"Hit roll for {shot['weapon_profile_id']} attack {attack}", reroll_forbidden_rule_ids=[])
    require(roll["source"] == "rng" and digest(roll["spec"]) == digest(spec)
            and type(roll["total"]) is int and 1 <= roll["total"] <= 6
            and digest(roll["values"]) == digest([roll["total"]]), "wrong hit die, attack or rifle")
    return roll["total"]


def hit_offer(view, asked, first):
    request = view["pending_decision"]
    require(view["pending_proposal"] is None and digest(asked) == digest(ow.decision(request)),
            "wrong unanswered decision")
    armour.check_interaction(request)
    payload = request["payload"]
    window = payload["opportunity_window"]
    key = window["window_id"]
    die = first["payload"]
    state = dict(original_result=die, current_values=die["values"], current_total=die["total"],
                 rerolls=[], result_override=None)
    target = dict(roll_id=die["roll_id"], roll_type=HIT, affected_unit_instance_id=squad.UNIT)
    trigger = dict(target, source_phase="shooting", dice_roll_state=state)
    turn = dict(game_id=view["game_id"], phase="shooting", active_player_id=A, battle_round=1)
    context = dict(turn, player_id=A, timing_window_id=key, trigger_kind="after_dice_roll", trigger_payload=trigger)
    timing = window["timing_window"]
    descriptor = dict(descriptor_id=timing["descriptor"]["descriptor_id"], trigger_kind="after_dice_roll",
                      source_rule_id=armour.RULE, phase="shooting", source_step=HIT, metadata=target)
    expected = dict(turn, window_id=key, descriptor=descriptor, trigger_event_id=first["event_id"])
    require(descriptor["descriptor_id"].strip() and digest(timing) == digest(expected)
            and window["anchor_event_ids"] == [first["event_id"]] and digest(payload["stratagem_context"]) == digest(context)
            and window["metadata"] == dict(roll_type=HIT, roll_id=die["roll_id"], phase="shooting"),
            "offer not anchored to the selected rifle's first hit die")
    fingerprint = payload["legal_action_fingerprint"]
    require(payload["finite"] is True and payload["submission_family"] == "opportunity_window"
            and key.strip() and key == payload["opportunity_window_id"] and window["acting_player_id"] == A
            and window["priority_order"] == window["eligible_player_ids"] == [A]
            and window["default_action_id"] == armour.DECLINE and window["closes_on"] == "all_players_pass_current_revision"
            and type(window["revision"]) is int and window["revision"] == 1
            and type(window["sequence_number"]) is int and window["sequence_number"] > 0
            and re.fullmatch(ow.SHA, window["state_hash"]) and re.fullmatch(ow.SHA, fingerprint),
            "wrong Command Re-roll opportunity")
    # Same A squad, catalog and nested finite actions as the armour window.
    armour.check_actions(request["options"], window, fingerprint, context, target, state)
    use_option, = (o for o in request["options"] if o["option_id"] != armour.DECLINE)
    require(use_option["payload"]["catalog_record"]["definition"]["eligible_roll_types"].count("hit_roll") == 1,
            "Command Re-roll does not cover hits")


def check_history(events, old, view, *, shooting_type="normal", all_five=False):
    require([e["event_type"] for e in events] == EVENTS and digest(events[:len(squad.EVENTS)]) == old["declaration"],
            "changed declaration, missing rolls or extra choice")
    offered, record, first, second, asked = (e["payload"] for e in events[-5:])
    records = [e["payload"] for e in events if e["event_type"] == "decision_recorded"]
    source = records[0]["result"]["payload"]
    # The saved digest binds the accepted pools and group signatures. Also
    # bind the requested mode when a receipt is presented under another name.
    shots = source["declarations"]
    require(len(shots) == (5 if all_five else 2) and all(shot["shooting_type"] == shooting_type for shot in shots),
            "wrong declaration type for this order check")
    identities = ([e["event_id"] for e in events], [r["record_id"] for r in records],
                  [source["source_decision_request_id"], *(r["request"]["request_id"] for r in records), asked["request_id"]],
                  [source["source_decision_result_id"], *(r["result"]["result_id"] for r in records)],
                  [first["roll_id"], second["roll_id"]])
    require(all(len(set(keys)) == len(keys) and all(k.strip() for k in keys) for keys in identities),
            "repeated or missing public identity")
    shot = chosen_group(offered, record, view, all_five=all_five)
    sequence = offered["payload"]["sequence_id"]
    faces = tuple(hit_roll(e, sequence, shot, i) for i, e in enumerate(events[-3:-1], 1))
    hit_offer(view, asked, events[-3])
    return faces


def verify(saved, *, assault=False):
    shooting_type = "assault" if assault else "normal"
    variable = ASSAULT_VARIABLE if assault else VARIABLE
    return verify_order(saved, variable, shooting_type)


def verify_order(saved, variable, shooting_type, *, all_five=False):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(use.SESSION, session)
            and os.environ.get(variable, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong session or receipt")
    hashes = ("declaration", "ledgers", "models", "vp")
    for viewer in PLAYERS:
        old = baseline[viewer]
        require(set(old) == {"viewer", "revision", "cursor", "request", *hashes} and old["viewer"] == viewer
                and type(old["revision"]) is int and old["revision"] > 0 and old["request"].strip()
                and old["cursor"].strip() and len(old["cursor"]) <= 2048
                and all(re.fullmatch(ow.SHA, old[k]) for k in hashes), "invalid player receipt")
    observed = {}
    for viewer in PLAYERS:
        old = baseline[viewer]
        row, view = squad.snapshot(session, viewer, old)
        events = ow.multi.viewer_events(session, viewer, old, row, view)
        observed[viewer] = check_history(events, old, view, shooting_type=shooting_type, all_five=all_five)
    require(observed[A] == observed[B], "players disagree on hit dice")
    return observed[A]


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    assault = args[:1] == ["--assault"]
    if assault:
        args = args[1:]
    prefix = ASSAULT_PREFIX if assault else PREFIX
    label = "Assault" if assault else "Normal"
    require(len(args) == 2 and args[0] in ("--prepare", "--verify"), "expected a mode and a path")
    preparing = args[0] == "--prepare"
    path = Path(args[1])
    require(path.is_absolute() and re.fullmatch(prefix + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected private receipt")
    for actor in ((core.ADMIN, *PLAYERS) if preparing else PLAYERS):
        require(re.fullmatch(r"[!-~]{1,256}", os.environ.get(core.TOKENS[actor], "")), "invalid credentials")
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(assault=assault), stream, allow_nan=False)
        print(f"Choose only A's {label} rifle at (1, 39). Leave the hit offer unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        first, second = verify(json.loads(path.read_bytes()), assault=assault)
        group = "Assault group" if assault else "group"
        print(f"PASS - both histories confirm one {group} at (1, 39), hits rolled {first} and {second}, "
              f"1 CP each and A's unanswered Command Re-roll on {first}.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Scout order failed - {type(error).__name__}") from None
