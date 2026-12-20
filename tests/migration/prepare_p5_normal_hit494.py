"""Keep A's first Normal Scout hit die on disposable Core 49.4.0 at 127.0.0.1:19159.

--prepare selects the rifle at (1, 39) and stops at A's first hit offer.
In Unreal choose Keep die once. Leave the second hit offer unanswered.
--verify reads both player histories. Never retry a mutation or share the
private .local/p5normalhit494-<32 lowercase hex>.json receipt.
"""

import http.client
import json
import os
import re
import runpy
import sys
from pathlib import Path
from types import SimpleNamespace

order = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_normal_order494.py"))))
squad, use, ow, core, digest = order.squad, order.use, order.ow, order.core, order.digest
A, B = PLAYERS = order.PLAYERS
PREFIX = "p5normalhit494-"
VARIABLE = "WH_P5NORMALHIT494_DISPOSABLE_SESSION"
STEP = "attack_sequence_step"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Normal Scout hit failed - {reason}")


def history(session, viewer, old):
    row, view = squad.snapshot(session, viewer, old)
    return row, view, ow.multi.viewer_events(session, viewer, old, row, view)


def select_rifle(session, old):
    # Bind the current A option to the two verified pools, irrespective of the
    # order in which Core lists their options or the aliases in B's history.
    row, view, events = history(session, A, old)
    require(digest(events) == old["declaration"], "changed declaration or stale group offer")
    record, accepted, choice, auto, evidence, offered = (e["payload"] for e in events)
    context = squad.automatic(choice, auto, evidence, view["game_id"])
    shots = record["result"]["payload"]["declarations"]
    pools = squad.pending_groups(view, offered, context, shots, accepted["attack_pools"])
    matches = [o for o in offered["options"]
               if pools[o["payload"]["gathered_group"]["pool_indices"][0]][0] == order.POSITION]
    require(len(matches) == 1, "expected one rifle at (1, 39)")
    option, = matches
    ow.command(session, A, row["revision"], dict(submission_kind="finite_option", option_id=option["option_id"]),
               row["request"], prefix=PREFIX)


def prepare():
    saved = order.prepare()
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(use.SESSION, session) and saved["version"] == ow.VERSION and saved["build"] == ow.BUILD,
            "unexpected setup")
    select_rifle(session, before[A])
    baseline, faces = {}, {}
    for viewer in PLAYERS:
        old = before[viewer]
        _, view, events = history(session, viewer, old)
        faces[viewer] = order.check_history(events, old, view)
        # Re-read from this same viewer's pre-declaration cursor after the
        # client answers. Keep only a digest of the checked interval.
        keys = ("viewer", "revision", "cursor", "request", "vp", "ledgers", "models")
        baseline[viewer] = dict({k: old[k] for k in keys}, events=digest(events))
    require(faces[A] == faces[B], "players disagree on hit dice")
    return dict(saved, baseline=baseline), faces[A]


def check_decline(issued, record, declined):
    skip, = (o for o in issued["options"] if o["option_id"] == order.armour.DECLINE)
    ids = dict(request_id=issued["request_id"], decision_type="use_stratagem", result_id=record["result"]["result_id"])
    expected = dict(ids, actor_id=A, selected_option_id=skip["option_id"], payload=skip["payload"])
    context = issued["payload"]["stratagem_context"]
    keys = ("game_id", "battle_round", "phase", "active_player_id", "player_id", "timing_window_id", "trigger_kind")
    window = {k: context[k] for k in keys}
    require(digest(record) == digest(dict(record_id=record["record_id"], request=issued, result=expected))
            and digest(declined) == digest(dict(window, **ids)), "wrong decline, player or first hit window")


def check_hit(group, issued, hit, critical):
    choice = group["result"]["payload"]
    shot, = choice["gathered_group"]["contributions"]
    sequence, pool = choice["sequence_id"], shot["pool_index"]
    attack = f"{sequence}:pool-{pool + 1:03d}:attack-001"
    state = issued["payload"]["stratagem_context"]["trigger_payload"]["dice_roll_state"]
    detail = hit["payload"]
    require(hit["step"] == "hit" and hit["sequence_id"] == sequence and hit["attack_context_id"] == attack
            and type(hit["pool_index"]) is int and hit["pool_index"] == pool
            and type(hit["attack_index"]) is int and hit["attack_index"] == 0
            and detail["weapon_profile_id"] == shot["weapon_profile_id"] and detail["skipped"] is False
            and detail["selected_weapon_ability_ids"] == [] and detail["is_psychic_attack"] is False
            and digest(detail["roll_state"]) == digest(state) and type(detail["unmodified_roll"]) is int
            and detail["unmodified_roll"] == state["current_total"] and type(detail["successful"]) is bool
            and detail["critical"] is bool(critical), "wrong first attack or changed hit die")
    if critical:
        require(detail["successful"] and digest(critical[0]) == digest(dict(hit, step="critical_hit")),
                "wrong critical hit evidence")
    return detail["successful"], detail["critical"]


def check_history(events, old, view):
    cut = len(order.EVENTS)
    prefix, suffix = events[:cut], events[cut:]
    require(digest(prefix) == old["events"], "changed history before Keep die")
    kinds = ["decision_recorded", "stratagem_window_declined", STEP]
    if len(suffix) == 5:
        kinds.append(STEP)
    require([e["event_type"] for e in suffix] == [*kinds, "decision_requested"],
            "expected one decline, one hit and no further roll or answer")
    record, declined, hit, *critical, asked = (e["payload"] for e in suffix)
    group, first, second, issued = (e["payload"] for e in prefix[-4:])
    records = [e["payload"] for e in events if e["event_type"] == "decision_recorded"]
    source = records[0]["result"]["payload"]
    identities = ([e["event_id"] for e in events], [r["record_id"] for r in records],
                  [source["source_decision_request_id"], *(r["request"]["request_id"] for r in records), asked["request_id"]],
                  [source["source_decision_result_id"], *(r["result"]["result_id"] for r in records)])
    require(all(len(set(keys)) == len(keys) and all(k.strip() for k in keys) for keys in identities),
            "missing or repeated public identity")
    check_decline(issued, record, declined)
    outcome = check_hit(group, issued, hit, critical)
    # The two faces can match. Require the second original dice_rolled event,
    # including its own attack, roll identity, anchor and nested submissions.
    order.hit_offer(view, asked, prefix[-2])
    require(asked["payload"]["opportunity_window_id"] != issued["payload"]["opportunity_window_id"],
            "reused first hit window")
    return first["total"], second["total"], outcome


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(use.SESSION, session)
            and os.environ.get(VARIABLE, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong session or receipt")
    hashes = ("events", "ledgers", "models", "vp")
    for viewer in PLAYERS:
        old = baseline[viewer]
        require(set(old) == {"viewer", "revision", "cursor", "request", *hashes} and old["viewer"] == viewer
                and type(old["revision"]) is int and old["revision"] > 0 and old["request"].strip()
                and old["cursor"].strip() and len(old["cursor"]) <= 2048
                and all(re.fullmatch(ow.SHA, old[k]) for k in hashes), "invalid player receipt")
    observed = {}
    for viewer in PLAYERS:
        old = baseline[viewer]
        _, view, events = history(session, viewer, old)
        observed[viewer] = check_history(events, old, view)
    require(observed[A] == observed[B], "players disagree on dice or first hit outcome")
    return observed[A][:2]


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    require(len(args) == 2 and args[0] in ("--prepare", "--verify"), "expected a mode and a path")
    preparing = args[0] == "--prepare"
    path = Path(args[1])
    require(path.is_absolute() and re.fullmatch(PREFIX + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected private receipt")
    for actor in ((core.ADMIN, *PLAYERS) if preparing else PLAYERS):
        require(re.fullmatch(r"[!-~]{1,256}", os.environ.get(core.TOKENS[actor], "")), "invalid credentials")
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            saved, (first, second) = prepare()
            json.dump(saved, stream, allow_nan=False)
        print(f"First hit die {first}, second hit die {second}. Choose Keep die once as A. Leave the next offer unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        first, second = verify(json.loads(path.read_bytes()))
        print(f"PASS - both histories confirm A kept hit die {first}, 1 CP each and the unanswered offer on die {second}.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Normal Scout hit failed - {type(error).__name__}") from None
