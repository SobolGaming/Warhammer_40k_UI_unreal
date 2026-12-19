"""Prepare B's first melee hit re-roll. Verify one decline up to the second hit offer."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

melee = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_melee_declaration.py"))))
A, B, core = melee.A, melee.B, melee.core
pile, roll, digest = melee.pile, melee.roll, melee.digest
USE, DECLINE = melee.USE, melee.DECLINE


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 melee hit failed — {reason}")


def submit_strike(session, before):
    revision, view = core.projection(session, B)
    request = view["pending_decision"]
    issued = roll.decision_fields(request)
    pile.impact.check_phase({**view, "phase": view["current_battle_phase"]}, session.removeprefix("session-"), "fight")
    require(type(revision) is int and revision == before["revision"] and view["viewer_player_id"] == B
            and view["stage"] == "battle" and view["current_setup_step"] is None
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is True and request["request_id"] == before["request"]
            and digest(issued) == before["decision"]
            and digest(view["pending_proposal"]) == digest(issued["payload"]["proposal_request"])
            and digest(roll.ledger_map(view)) == before["ledgers"]
            and digest(view["battlefield_view"]["authoritative"]["models_by_id"]) == before["rows"], "stale melee offer")
    answer = melee.declaration(issued, view["game_id"])
    require(digest(answer) == before["expected"], "changed Strike declaration")
    core.command(session, B, revision, dict(submission_kind="parameterized_payload", payload=answer), before["request"])


def after_strike(session, saved, actor):
    # An eligible defender can receive Frenzied Resilience before the automatic target and weapon selections.
    pending = {}
    for viewer in (A, B):
        before = saved["baseline"][viewer]
        row, view, request = melee.snapshot(session, viewer)
        require(row["rows"] == before["rows"] and row["ledgers"] == before["ledgers"], "board or CP changed")
        events = pile.multi.viewer_events(session, viewer, before, row, view)
        melee.check_events(events, view["game_id"], before, request)
        pending[viewer] = row, request, events
    require(pending[A][1]["actor_id"] == pending[B][1]["actor_id"] == actor, "inconsistent next actor")
    return pending


def check_defender(events, game, before, request, accepted):
    kinds = ["decision_recorded", "stratagem_window_declined", *melee.KINDS[2:]]
    record, declined, *tail = pile.history(events, before, kinds)
    ctx = check_decline(record, declined, game, before, A)
    sequence = accepted["attack_sequence_id"]
    strike, = accepted["proposal"]["declarations"]
    require(ctx["trigger_payload"]["attack_sequence_id"] == sequence, "wrong defensive window")
    records = [record, tail[1], tail[4]]
    for ids in ([r["record_id"] for r in records], [r["result"]["result_id"] for r in records] + [accepted["result_id"]],
                [r["request"]["request_id"] for r in records] + [accepted["request_id"], tail[-1]["request_id"]]):
        require(len(ids) == len(set(ids)) and all(i.strip() for i in ids), "repeated decision identity")
    melee.check_automatic(*tail[:3], game, sequence, melee.TARGET, strike)
    melee.check_automatic(*tail[3:6], game, sequence, melee.GROUP, strike)
    melee.check_hits(tail[6:-1], sequence, strike["weapon_profile_id"])
    melee.check_offer(tail[-1], game, request, events[8])


def prepare(*, capture=None, decline_terror=False):
    saved = melee.prepare(decline_terror=decline_terror)
    session = saved["session_id"]
    submit_strike(session, saved["baseline"][B])
    actor = melee.verify(saved)
    pending = after_strike(session, saved, actor)
    original, offer, _ = pending[A]
    if actor == A:
        decline, = (o for o in offer["options"] if o["payload"]["submission_kind"] == DECLINE)
        choice = dict(submission_kind="finite_option", option_id=decline["option_id"])
        core.command(session, A, original["revision"], choice, original["request"])

    baseline = {}
    for viewer in (A, B):
        row, request, events = pending[viewer]
        accepted = events[1]["payload"]
        if actor == A:
            before = row
            row, view, request = pile.snapshot(session, viewer, True)
            require(row["rows"] == before["rows"] and row["ledgers"] == before["ledgers"], "board or CP changed")
            events = pile.multi.viewer_events(session, viewer, before, row, view)
            check_defender(events, view["game_id"], before, request, accepted)
        # The next opportunity concerns a die already rolled. Bind its event and result even when the faces match.
        first, second = events[8:10]
        sequence = accepted["attack_sequence_id"]
        profile = accepted["proposal"]["declarations"][0]["weapon_profile_id"]
        actions = request["payload"]["opportunity_window"]["legal_actions"]
        action, = (a for a in actions if a["action_kind"] == "reroll")
        row.update(defender_offered=actor == A, summary=saved["baseline"][viewer]["summary"], face=first["payload"]["total"],
                   cost=action["cost"][0]["amount"],
                   strike=digest([sequence, profile]), second=digest([second["event_id"], second["payload"]]))
        baseline[viewer] = row
        if capture is not None:
            # A subsequent check can follow this same batch without storing raw dice or offers in the receipt.
            capture[viewer] = (request, events[8:15])
    return {"session_id": session, "baseline": baseline}


def check_decline(record, declined, game, original, actor):
    issued, result = record["request"], record["result"]
    ctx = issued["payload"]["stratagem_context"]
    pile.impact.check_phase(ctx, game, "fight")
    require(issued["actor_id"] == ctx["player_id"] == actor and issued["decision_type"] == USE,
            "wrong decline actor")
    decline, = (o for o in issued["options"] if o["option_id"] == DECLINE)
    expected = dict(request_id=original["request"], result_id=result["result_id"], actor_id=actor,
                    decision_type=USE, selected_option_id=DECLINE, payload=decline["payload"])
    require(record["record_id"].strip() and result["result_id"].strip() and digest(result) == digest(expected),
            "wrong decline result")
    window = {k: ctx[k] for k in ("game_id", "battle_round", "phase", "active_player_id", "player_id",
                                 "timing_window_id", "trigger_kind")}
    window.update({k: result[k] for k in ("request_id", "result_id", "decision_type")})
    require(digest(window) == digest(declined), "wrong decline window")
    return ctx


def check_next(asked, request, game, original, previous):
    ctx = asked["payload"]["stratagem_context"]
    trigger = ctx["trigger_payload"]
    hit = trigger["dice_roll_state"]["original_result"]
    timing = asked["payload"]["opportunity_window"]["timing_window"]
    anchor = timing["trigger_event_id"]
    require(asked["request_id"].strip() and asked["request_id"] != original["request"]
            and ctx["timing_window_id"] != previous["timing_window_id"]
            and trigger["roll_id"] != previous["trigger_payload"]["roll_id"]
            and type(hit["total"]) is int and 1 <= hit["total"] <= 6
            and digest([anchor, hit]) == original["second"], "not the original second hit")
    melee.check_offer(asked, game, request, dict(event_id=anchor, payload=hit))
    return hit["total"]


def check_events(events, game, original, request):
    kinds = ["decision_recorded", "stratagem_window_declined", "attack_sequence_step"]
    if len(events) == 5:
        kinds.append("attack_sequence_step")
    record, declined, hit, *critical, asked = pile.history(events, original, [*kinds, "decision_requested"])
    ctx = check_decline(record, declined, game, original, B)
    result = hit["payload"]
    trigger = ctx["trigger_payload"]
    state = trigger["dice_roll_state"]
    require(ctx["trigger_kind"] == "after_dice_roll" and trigger["roll_type"] == melee.HIT
            and trigger["affected_unit_instance_id"] == melee.units[B] and type(state["current_total"]) is int
            and state["current_total"] == original["face"], "wrong first hit")
    require(hit["step"] == "hit" and digest([hit["sequence_id"], result["weapon_profile_id"]]) == original["strike"]
            and hit["attack_context_id"] == hit["sequence_id"] + ":pool-001:attack-001"
            and type(hit["pool_index"]) is int and hit["pool_index"] == 0
            and type(hit["attack_index"]) is int and hit["attack_index"] == 0
            and digest(result["roll_state"]) == digest(state) and type(result["unmodified_roll"]) is int
            and result["unmodified_roll"] == original["face"] and result["skipped"] is False
            and result["selected_weapon_ability_ids"] == [] and result["is_psychic_attack"] is False
            and type(result["successful"]) is bool and result["critical"] is bool(critical), "wrong first hit resolution")
    if critical:
        require(result["successful"] and digest(critical[0]) == digest(dict(hit, step="critical_hit")),
                "wrong critical hit continuation")
    return check_next(asked, request, game, original, ctx)


def verify(saved):
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[a-f0-9]{32}", session) and set(before) == {A, B}, "invalid session")
    faces = {}
    hashes = ("rows", "ledgers", "decision", "strike", "second")
    for viewer in (A, B):
        original = before[viewer]
        require(type(original["revision"]) is int and original["revision"] >= 0 and original["cursor"].strip()
                and original["request"].strip() and type(original["face"]) is int and 1 <= original["face"] <= 6
                and type(original["cost"]) is int and original["cost"] == 1
                and all(re.fullmatch(r"[0-9a-f]{64}", original[k]) for k in hashes), "invalid receipt")
        row, view, request = pile.snapshot(session, viewer, True)
        require(row["rows"] == original["rows"] and row["ledgers"] == original["ledgers"], "board or CP changed")
        events = pile.multi.viewer_events(session, viewer, original, row, view)
        faces[viewer] = check_events(events, view["game_id"], original, request)
    return faces[B]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    require(path.is_absolute() and re.fullmatch(r"p5hit-[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected an absolute private melee hit receipt path")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        face = verify(json.loads(path.read_bytes()))
        print(f"PASS — next face {face}")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    row = saved["baseline"][B]
    print(json.dumps({"face": row["face"], "cost": row["cost"]}))


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 melee hit failed — {type(error).__name__}") from None
