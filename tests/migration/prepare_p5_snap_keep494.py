"""Keep the first Scout armour die on dedicated Core 49.4.0 at 127.0.0.1:19159.

--prepare uses the bounded two-rifle setup and stops before A's first answer.
In Unreal, decline once and leave A's next request unanswered.
--verify reads both player histories. Never retry a command.
Use an absolute .local/p5keep494-<32 lowercase hex>.json private receipt.
"""

import http.client
import json
import os
import re
import runpy
import sys
from collections import deque
from pathlib import Path
from types import SimpleNamespace

armour = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_snap_armour494.py"))))
order, snap, ow, core, digest = armour.order, armour.snap, armour.ow, armour.core, armour.digest
A, B = PLAYERS = armour.PLAYERS
PREFIX = "p5keep494-"
VARIABLE = "WH_P5KEEP494_DISPOSABLE_SESSION"
HASHES = ("vp", "cp", "uses", "models", "window")
SUFFIX = ["decision_recorded", "stratagem_window_declined", "reaction_window_resolved",
          "reaction_parent_resumed", "decision_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Overwatch keep failed - {reason}")


def prepare():
    saved, summary = armour.prepare()
    return receipt(saved), summary


def receipt(saved):
    baseline = {}
    for viewer in PLAYERS:
        # Keep the group cursor so verify can read the exact checked prefix
        # followed by the decline in one same-viewer delta.
        group, offer = saved["groups"][viewer], saved["baseline"][viewer]
        row = {k: group[k] for k in ("viewer", "revision", "request", "cursor", *HASHES)}
        baseline[viewer] = dict(row, offered_revision=offer["revision"], events=offer["events"])
    return dict(session_id=saved["session_id"], version=saved["version"], build=saved["build"],
                rifles=saved["rifles"], baseline=baseline)


def check_receipt(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "rifles", "baseline"}
            and re.fullmatch(snap.use.SESSION, session) and os.environ.get(VARIABLE, session) == session
            and saved["version"] == ow.VERSION and saved["build"] == ow.BUILD
            and type(saved["rifles"]) is int and saved["rifles"] == 2 and set(baseline) == set(PLAYERS),
            "wrong session or receipt")
    for viewer, row in baseline.items():
        require(set(row) == {"viewer", "revision", "request", "cursor", *HASHES, "offered_revision", "events"}
                and row["viewer"] == viewer and type(row["revision"]) is type(row["offered_revision"]) is int
                and 0 < row["revision"] < row["offered_revision"] and row["request"].strip()
                and row["cursor"].strip() and len(row["cursor"]) <= 2048
                and all(re.fullmatch(ow.SHA, row[k]) for k in (*HASHES, "events")), "invalid player receipt")


def check_decline(prefix, suffix, old, request):
    require([e["event_type"] for e in suffix] == SUFFIX, "expected one decline and no new dice or other actions")
    record, declined, resolved, resumed, asked = (e["payload"] for e in suffix)
    issued, continued = (e["payload"] for e in prefix[-2:])
    previous = [e["payload"] for e in prefix if e["event_type"] == "decision_recorded"]
    skip, = (o for o in issued["options"] if o["option_id"] == armour.DECLINE)
    result = record["result"]
    ids = dict(request_id=issued["request_id"], result_id=result["result_id"], decision_type=order.REROLL)
    expected = dict(ids, actor_id=A, selected_option_id=skip["option_id"], payload=skip["payload"])
    require(issued["decision_type"] == order.REROLL and issued["actor_id"] == A
            and continued["next_request_id"] == ids["request_id"] and record["record_id"].strip()
            and result["result_id"].strip() and all(record["record_id"] != p["record_id"]
            and result["result_id"] != p["result"]["result_id"] for p in previous)
            and digest(record) == digest(dict(record_id=record["record_id"], request=issued, result=expected)),
            "wrong original request, decline result or actor")
    context = issued["payload"]["stratagem_context"]
    window = {k: context[k] for k in ("game_id", "player_id", "active_player_id", "battle_round", "phase",
                                      "trigger_kind", "timing_window_id")}
    # Core strips its internal resume token from both public events.
    resume = dict(reaction_window=continued["reaction_window"], parent_phase="movement",
                  parent_step=ow.STEP, decision_record=record)
    snap.check_reaction(resolved, old, record)
    require(digest(declined) == digest(dict(window, **ids)) and digest(resolved) == digest(resumed) == digest(resume),
            "wrong decline window or resumed reaction")
    require(request["actor_id"] == A and request["request_id"] != ids["request_id"]
            and all(request["request_id"] != p["request"]["request_id"] for p in previous)
            and digest(asked) == digest(ow.decision(request)), "wrong next decision")
    return context, previous[-1]["result"]["payload"]["gathered_group"]["contributions"]


def check_models(view, prefix, asked, context, contribution):
    request = view["pending_decision"]
    require(request["decision_type"] == order.ALLOCATE, "expected A's model selection")
    targets = snap.use.board(view, moved=True)[A]
    wound, = (e["payload"] for e in prefix if e["event_type"] == "attack_sequence_step"
              and e["payload"]["step"] == "wound" and e["payload"]["payload"]["successful"])
    # The verified allocation and save precede the first opportunity. Reuse
    # the pair verifier to join those original events to the new request.
    allocation, save = prefix[-4:-2]
    _, facts = order.defender(deque([allocation, save, asked]), request, wound["sequence_id"],
                              contribution, [wound], set(), targets)
    body = request["payload"]
    attack, ui = body["attack_context"], request["interaction"]
    state = context["trigger_payload"]["dice_roll_state"]
    expected = dict(attack_context=attack, roll_state=state, value=state["current_total"])
    require(digest(body["save_die"]) == digest(expected) and attack["source_phase"] == "shooting"
            and type(attack["attack_index"]) is int and attack["attack_index"] == wound["attack_index"]
            and digest(body["allocation_context"]) == digest(allocation["payload"]["payload"]["allocation_context"])
            and set(body["legal_model_ids"]) == set(targets)
            and ui["required_inputs"] == ["selected_entities"] and ui["constraints"]["entity_kinds"] == ["model"],
            "changed save, attack, model list or controls")
    return facts


def check_history(view, events, old):
    cut = old["offered_revision"] - old["revision"]
    prefix, suffix = events[:cut], events[cut:]
    require(len(prefix) == cut and digest(prefix) == old["events"], "changed history before decline")
    request = view["pending_decision"]
    context, contributions = check_decline(prefix, suffix, old, request)
    saves = [e for e in prefix if e["event_type"] == "dice_rolled" and e["payload"]["spec"]["roll_type"] == armour.ROLL]
    face = saves[0]["payload"]["total"]
    if len(saves) == 1:
        shot, = contributions
        facts = check_models(view, prefix, suffix[-1], context, shot)
        return face, order.ALLOCATE, facts
    require(len(saves) == 2 and request["decision_type"] == order.REROLL
            and request["payload"]["opportunity_window_id"] != context["timing_window_id"],
            "expected a new offer on the second original save")
    # Check every anchor, nested submission and action against die two only.
    other, _, _ = armour.check_offer(view, [saves[1]])
    return face, order.REROLL, other


def verify(saved, *, capture=False):
    check_receipt(saved)
    results, checked = {}, {}
    for viewer in PLAYERS:
        old = saved["baseline"][viewer]
        row, view, events = snap.read_view(saved["session_id"], viewer, old)
        order.unchanged(row, old, view)
        armour.check_payment(view)
        results[viewer] = check_history(view, events, old)
        if capture:
            checked[viewer] = row, view, events
    require(results[A] == results[B], "players disagree on the public outcome")
    if capture:
        return checked
    face, kind, facts = results[A]
    pending = "model selection" if kind == order.ALLOCATE else f"Command Re-roll on the second original die ({facts})"
    return f"Armour die {face} kept. A has 1 CP, B has 0. A's {pending} is unanswered."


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
        print(f"Prepared - {summary} Decline once as A. Leave the next request unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        print(f"PASS - both histories confirm one decline. {verify(json.loads(path.read_bytes()))}")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RuntimeError, RecursionError) as error:
        raise SystemExit(f"P5 Overwatch keep failed - {type(error).__name__}") from None
