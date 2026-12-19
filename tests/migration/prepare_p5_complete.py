"""Finish a disposable five-round game on dedicated Core 49.3.0 at 127.0.0.1:19159.

--prepare creates a new separated two-vehicle game, passes combat, and checks
both final histories. --verify only reads both terminal views and metadata.
Never resume, replay or retry a command. Keep the receipt private.
"""

import argparse
import http.client
import json
import os
import re
import runpy
import time
from pathlib import Path
from types import SimpleNamespace

multi = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_multi.py"))))
core, rect, digest = multi.core, multi.rect, multi.digest
A, B = PLAYERS = (rect.A, rect.B)
SESSION = r"session-p3rect-[0-9a-f]{32}"
SHA = r"[0-9a-f]{64}"
OPTIONS = {kind: rect.CHOICES[kind] for kind in (
    "select_faction_rule_battle_round_option", "select_movement_action", "select_movement_action_grant",
    "use_stratagem", "start_mission_action")}
OPTIONS.update({kind: rect.flow.OPTIONS[kind] for kind in (
    "select_shooting_unit", "select_charging_unit", "select_fight_activation")})


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 completed game failed - {reason}")


def metadata(session, player, revision, view):
    meta = core.request(player, f"/sessions/{session}")
    core.check_metadata(meta, session, player)
    scope = meta["visibility"]
    require(scope["may_mutate_lifecycle"] is False and scope["omniscient"] is False
            and scope["may_submit_decision"] is True and type(scope["delay_revisions"]) is int
            and scope["delay_revisions"] == 0 and meta["last_activity_at"] is None
            and meta["game_id"] == view["game_id"] == session.removeprefix("session-")
            and view["viewer_player_id"] == player and view["player_ids"] == list(PLAYERS)
            and type(revision) is int and type(meta["session_revision"]) is int
            and revision == meta["session_revision"] > 0 and meta["event_cursor"].strip()
            and re.fullmatch(SHA, view["projection_state_hash"])
            and meta["projection_state_hash"] == view["projection_state_hash"], "wrong player snapshot")
    return meta


def scores(rows, field):
    require(isinstance(rows, list) and len(rows) == 2
            and {row["player_id"] for row in rows} == set(PLAYERS)
            and all(type(row[field]) is int and row[field] >= 0 for row in rows), "invalid score rows")
    return {row["player_id"]: row[field] for row in rows}


def terminal(meta, view):
    status, reason = meta["lifecycle_status"], meta["terminal_reason"]
    require(meta["session_state"] == status["status_kind"] == "terminal"
            and status["stage"] == view["stage"] == "complete" and status["message"].strip()
            and reason == dict(code="game_complete", message=status["message"])
            and all(status[key] is None for key in ("pending_request_id", "decision_type", "actor_id"))
            and all(view[key] is None for key in ("current_setup_step", "current_battle_phase", "active_player_id",
                                                  "pending_decision", "pending_proposal"))
            and view["nested_interaction_requests"] == [], "missing or contradictory completion")
    result = status["payload"]
    require(result["game_id"] == view["game_id"] and result["result_id"].strip()
            and all(type(n) is int and n == 5 for n in (
                view["battle_round"], result["battle_round"], result["game_length_battle_rounds"])),
            "wrong final game or round")
    # The public ledger is raw. Only the final scoring result supplies capped VP.
    final = scores(result["final_scores"], "victory_points")
    audit = result["scoring_audit"]["player_scores"]
    raw = scores(audit, "raw_victory_points")
    require(scores(audit, "victory_points") == final and raw == scores(view["public_victory_point_ledgers"], "victory_points")
            and all(final[player] <= raw[player] for player in PLAYERS), "inconsistent score audit")
    winners = result["winner_player_ids"]
    require(winners == [p for p in PLAYERS if final[p] == max(final.values())]
            and result["is_draw"] is (len(winners) == 2), "inconsistent Core result")
    return final[A], final[B], "Draw" if result["is_draw"] else ("A wins" if winners == [A] else "B wins")


def choice(request):
    kind = request["decision_type"]
    if kind == "resolve_sequencing_order":
        selected = request["options"][0]["option_id"]
    elif kind == "select_movement_unit":
        selected = rect.UNITS[request["actor_id"]]
    else:
        require(kind in OPTIONS, "unexpected battle decision")
        selected = OPTIONS[kind]
    return rect.flow.choose(request, (selected,))


def check_events(events, before, after, result):
    kinds = [event["event_type"] for event in events]
    require(len(events) == after["revision"] - before["revision"] >= 3
            and kinds[0] == "decision_recorded" and kinds.count("game_completed") == 1
            and kinds[-2:] == ["battle_phase_completed", "game_completed"]
            and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() and type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, before["revision"] + 1)), "incomplete final history")
    request = before["request"]
    issued = {k: request[k] for k in ("request_id", "actor_id", "decision_type", "options", "payload")}
    option = choice(request)
    record = events[0]["payload"]
    answer = record["result"]
    expected = dict(request_id=request["request_id"], actor_id=request["actor_id"],
                    decision_type=request["decision_type"], selected_option_id=option["option_id"],
                    result_id=answer["result_id"], payload=option["payload"])
    require(record["record_id"].strip() and answer["result_id"].strip()
            and digest(record["request"]) == digest(issued) and digest(answer) == digest(expected)
            and sum(e["payload"]["request"]["request_id"] == request["request_id"]
                    for e in events if e["event_type"] == "decision_recorded") == 1, "wrong final decision")
    phase = dict(game_id=result["game_id"], battle_round=5, completed_phase="fight", active_player_id=None,
                 next_phase=None, phase_body_status="fight_phase_complete")
    require(digest(events[-2]["payload"]) == digest(phase)
            and digest(events[-1]["payload"]) == digest(result), "wrong phase or game result")


def completed(session, snapshots, before=None):
    baseline, summaries = {}, {}
    for player in PLAYERS:
        revision, view = snapshots[player]
        meta = metadata(session, player, revision, view)
        summaries[player] = terminal(meta, view)
        row = baseline[player] = dict(revision=revision, metadata=digest(meta), projection=digest(view))
        if before is not None:
            original = before[player]
            events = multi.viewer_events(session, player, original, row, view)
            # Record, request and result aliases are scoped to this viewer.
            check_events(events, original, row, meta["lifecycle_status"]["payload"])
    require(summaries[A] == summaries[B], "players disagree about the result")
    return dict(session_id=session, baseline=baseline), summaries[A]


def prepare():
    deadline = time.monotonic() + 1800
    session = rect.prepare()
    require(re.fullmatch(SESSION, session), "wrong preparation game")
    previous, seen, last, rounds = None, set(), {p: -1 for p in PLAYERS}, set()
    for index in range(193):
        require(time.monotonic() < deadline, "time limit")
        snapshots = {p: core.projection(session, p) for p in PLAYERS}
        if any(view["stage"] == "complete" for _, view in snapshots.values()):
            require(previous and rounds == {1, 2, 3, 4, 5}, "early completion")
            return completed(session, snapshots, previous)
        actors = [p for p, (_, view) in snapshots.items() if view["pending_decision"]
                  and view["pending_decision"]["actor_id"] == p]
        require(index < 192 and len(actors) == 1, "decision limit or ambiguous actor")
        actor, = actors
        rev, view = snapshots[actor]
        request, number = view["pending_decision"], view["battle_round"]
        key = actor, request["request_id"]
        require(request["schema_version"] == "decision-request-view-v6-viewer-identities"
                and key[1].strip() and key not in seen and type(rev) is int and rev > last[actor]
                and view["game_id"] == session.removeprefix("session-") and view["stage"] == "battle"
                and view["pending_proposal"] is None and type(number) is int and 1 <= number <= 5
                and number in (len(rounds), len(rounds) + 1), "stale decision or wrong battle")
        rect.check_models(view)
        option = choice(request)
        if number == 5:
            previous = {}
            for player, (revision, scoped) in snapshots.items():
                meta = metadata(session, player, revision, scoped)
                require(meta["session_state"] == "active" and meta["terminal_reason"] is None,
                        "expected active session")
                previous[player] = dict(revision=revision, cursor=meta["event_cursor"],
                                        request=scoped["pending_decision"])
        seen.add(key)
        last[actor] = rev
        rounds.add(number)
        require(time.monotonic() < deadline, "time limit")
        submission = dict(submission_kind="finite_option", option_id=option["option_id"])
        core.command(session, actor, rev, submission, request["request_id"])


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "baseline"} and re.fullmatch(SESSION, session)
            and set(baseline) == set(PLAYERS) and all(set(row) == {"revision", "metadata", "projection"}
            and type(row["revision"]) is int and row["revision"] > 0 and re.fullmatch(SHA, row["metadata"])
            and re.fullmatch(SHA, row["projection"]) for row in baseline.values()), "invalid receipt")
    current, summary = completed(session, {p: core.projection(session, p) for p in PLAYERS})
    require(current == saved, "terminal snapshot changed")
    return summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(re.fullmatch(r"p5complete-[0-9a-f]{32}\.json", path.name) and core.LOCAL.resolve() == core.LOCAL
            and path.resolve() == core.LOCAL / path.name, "expected private completion receipt")
    for actor in (PLAYERS if args.verify else (core.ADMIN, *PLAYERS)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            saved, summary = prepare()
            json.dump(saved, stream)
    else:
        require(path.is_file() and path.stat().st_size <= 2048, "missing or oversized receipt")
        summary = verify(json.loads(path.read_bytes()))
    a, b, outcome = summary
    print(f"A {a} VP, B {b} VP. {outcome}.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 completed game failed - {type(error).__name__}") from None
