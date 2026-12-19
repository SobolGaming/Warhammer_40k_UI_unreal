"""Prepare B's two turn-end missions. Verify Bring It Down first through the next unanswered decision."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

consolidate = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_fight_consolidate.py"))))
A, B, core, pile = consolidate.A, consolidate.B, consolidate.core, consolidate.pile
digest, roll, ORDER = consolidate.digest, consolidate.roll, consolidate.ORDER
BOARD = ("rows", "objectives", "health", "ledgers")
END_ORDER = ["non_mission_rules", "mission_rules"]
PRIMARY, SECONDARY = "primary-outmaneuver", "bring-it-down"
SEQUENCING = "gw-11e-core-sequencing:rules-sequencing"
EXCEPTION = "gw-11e-core-sequencing:end-turn-mission-order"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 score order failed — {reason}")


def ledgers(view):
    rows = view["public_victory_point_ledgers"]
    by_player = {row["player_id"]: row for row in rows}
    require(isinstance(rows, list) and len(rows) == 2 and set(by_player) == {A, B}, "wrong VP ledgers")
    for player, row in by_player.items():
        txs = row["transactions"]
        require(isinstance(txs, list) and len({t["transaction_id"] for t in txs}) == len(txs)
                and all(t["transaction_id"].strip() and t["player_id"] == player
                        and type(t["amount"]) is int and t["amount"] >= 0 for t in txs)
                and type(row["victory_points"]) is int and row["victory_points"] == sum(t["amount"] for t in txs),
                "invalid VP transaction or total")
    return by_player


def score_baseline(view):
    vp = ledgers(view)
    cp = roll.ledger_map(view)
    return dict(command={p: cp[p]["command_points"] for p in (A, B)}, vp=digest(vp), count=len(vp[B]["transactions"]),
                totals={p: vp[p]["victory_points"] for p in (A, B)})


def check_order(issued):
    # Consolidate.check_events binds both issued options to the actual end-turn boundary.
    payload = issued["payload"]
    conflict = payload["sequencing_conflict"]
    window = conflict["timing_window"]
    desc = window["descriptor"]
    primary, secondary = payload["participants"]
    require(issued["actor_id"] == B and issued["decision_type"] == ORDER
            and type(payload["eligible_tier"]) is int and payload["eligible_tier"] == 5
            and payload["sequencing_source_rule_id"] == SEQUENCING
            and conflict["sequence_exception_source_id"] == desc["source_rule_id"] == EXCEPTION
            and desc["descriptor_id"].strip() and desc["metadata"] is None and window["trigger_event_id"] is None
            and all(p["label"] is None and "prerequisite_for" not in p for p in (primary, secondary))
            and primary["source_rule_id"].endswith(f":scoring:{B}:{PRIMARY}")
            and secondary["source_rule_id"].endswith(":secondary:bring-it-down:scoring-rule:bring-it-down-fixed"),
            "wrong mission source, tier or turn-end timing")
    boundary = primary["payload"]["objective_control_record_id"]
    require(primary["payload"] == dict(primary_mission_id=PRIMARY, objective_control_record_id=boundary)
            and secondary["payload"] == dict(secondary_mission_id=SECONDARY, mode="fixed",
                                             objective_control_record_id=boundary), "wrong mission pair")
    choices = [o for o in issued["options"]
               if o["payload"]["selected_participant_id"] == secondary["participant_id"]]
    require(len(choices) == 1, "missing or ambiguous Bring It Down option")
    return choices[0], boundary, secondary["source_rule_id"]


def prepare():
    saved = consolidate.prepare()
    session, baseline = saved["session_id"], saved["baseline"]
    row, view, request = consolidate.snapshot(session, B, after=False)
    require(all(row[k] == baseline[B][k] for k in row), "stale Consolidate request")
    proposal = consolidate.check_request(roll.decision_fields(request), view["game_id"],
                                         view["battlefield_view"]["authoritative"]["objectives_by_id"])
    answer = dict(proposal_request_id=proposal["request_id"], proposal_kind=proposal["proposal_kind"],
                  unit_instance_id=proposal["unit_instance_id"], movement_phase_action=proposal["movement_phase_action"],
                  movement_mode=proposal["context"]["movement_mode"])
    core.command(session, B, row["revision"], dict(submission_kind="parameterized_payload", payload=answer),
                 row["request"])
    openings = {}
    for viewer in (A, B):
        before = baseline[viewer]
        row, view, request = consolidate.snapshot(session, viewer, after=True)
        require(row["revision"] > before["revision"] and all(row[k] == before[k] for k in BOARD),
                "stale projection or board change after Stay")
        events = pile.multi.viewer_events(session, viewer, before, row, view)
        evidence = consolidate.check_events(events, view["game_id"], before, request, viewer)
        openings[viewer] = request["decision_type"], evidence
        if request["decision_type"] == ORDER:
            option, _, _ = check_order(request)
            baseline[viewer] = dict(row, summary=before["summary"], turn=digest(events[-2]["payload"]),
                                    choice=digest(option), **score_baseline(view))
    require(openings[A] == openings[B], "players disagree on the next offer")
    if openings[B][0] != ORDER:
        raise SystemExit("UNTESTED — Core advanced without the two-mission order")
    require(all(baseline[A][k] == baseline[B][k] for k in (*BOARD, "totals", "command")), "public views disagree")
    return saved


def check_awards(view, before, boundary, source):
    # Compare the earlier ledger prefix in this viewer's namespace. Read all amounts from Core.
    vp = ledgers(view)
    count = before["count"]
    transactions = vp[B]["transactions"]
    prefix = dict(vp[B], victory_points=before["totals"][B], transactions=transactions[:count])
    require(count < len(transactions) and before["totals"][A] == vp[A]["victory_points"]
            and digest({A: vp[A], B: prefix}) == before["vp"], "missing award or changed prior VP history")
    require(vp[B]["victory_points"] > before["totals"][B], "B's public VP did not increase")
    awards = transactions[count:]
    rules = set()
    for index, tx in enumerate(awards):
        metadata = tx["metadata"]
        require(tx["phase"] == "fight" and type(tx["battle_round"]) is int and tx["battle_round"] == 1
                and tx["scoring_timing"] == "turn_end" and tx["hidden"] is False
                and metadata["objective_control_record_id"] == boundary, "wrong award boundary")
        if index == 0:
            require(tx["source_kind"] == "fixed_secondary" and tx["source_id"] == SECONDARY
                    and metadata["secondary_mission_id"] == SECONDARY and metadata["scoring_turn_active_player_id"] == B
                    and metadata["scoring_rule_source_ids"] == [source]
                    and metadata["scoring_rule_ids"] == ["bring-it-down-fixed"], "wrong first award")
        else:
            rule = metadata["scoring_rule_id"]
            require(tx["source_kind"] == "primary" and tx["source_id"] == PRIMARY
                    and rule in ("outmaneuver-enemy-home-turn-end", "outmaneuver-first-round-objectives")
                    and rule not in rules, "unexpected subsequent award")
            rules.add(rule)
    return dict(secondary=awards[0]["amount"], total=vp[B]["victory_points"],
                primary=[(t["metadata"]["scoring_rule_id"], t["amount"]) for t in awards[1:]])


def check_handoff(payloads, game, before, request):
    turn, opened, closed, start, done, new_round, die, asked, notice = payloads
    require(digest(turn) == before["turn"] and digest(opened) == digest(closed), "wrong closed window")
    seen = set()
    for event, trigger, active, number, order in (
            (turn, "end_turn", B, 1, END_ORDER), (opened, "end_battle_round", A, 1, END_ORDER),
            (new_round, "start_battle_round", A, 2, [])):
        window = event["timing_window"]
        require(window["game_id"] == game and window["active_player_id"] == active
                and type(window["battle_round"]) is int and window["battle_round"] == number
                and window["phase"] is window["descriptor"]["phase"] is None
                and window["window_id"].strip() and window["window_id"] not in seen
                and window["descriptor"]["trigger_kind"] == trigger and event["resolution_order"] == order,
                "wrong turn or round window")
        seen.add(window["window_id"])
    transition = dict(game_id=game, battle_round=2, active_player_id=A, next_phase="command",
                      completed_phase="fight", phase_body_status="fight_phase_complete")
    require(start["game_id"] == game and type(start["battle_round"]) is int and start["battle_round"] == 2
            and start["active_player_id"] == A and digest(done) == digest(transition), "wrong round handoff")
    return consolidate.check_next(die, asked, notice, request, game, before["request"])


def check_events(events, before, view, request, viewer):
    # The internal sequencing transition is redacted. The public record binds the issued result.
    game = view["game_id"]
    kinds = ["decision_recorded", *consolidate.KINDS[9:]]
    if viewer == B:
        kinds.insert(1, consolidate.CHECKPOINT)
    payloads = pile.history(events, before, kinds)
    record = payloads.pop(0)
    option, boundary, source = check_order(record["request"])
    result = record["result"]
    expected = dict(request_id=before["request"], actor_id=B, decision_type=ORDER, result_id=result["result_id"],
                    selected_option_id=option["option_id"], payload=option["payload"])
    require(record["record_id"].strip() and result["result_id"].strip() and digest(option) == before["choice"]
            and digest(result) == digest(expected), "expected the issued Bring It Down option first")
    if viewer == B:
        commit = payloads.pop(0)
        checkpoint = commit["checkpoint"]
        pile.impact.check_phase(checkpoint, game, "fight")
        require(commit["objective_control_record_id"] == boundary and commit["scoring_boundary_kind"] == "ordinary"
                and checkpoint["boundary_kind"] == "primary_scoring_commit"
                and commit["scoring_player_id"] == checkpoint["player_id"] == B, "wrong primary checkpoint")
    handoff = check_handoff(payloads, game, before, request)
    return handoff, check_awards(view, before, boundary, source)


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[0-9a-f]{32}", session) and set(baseline) == {A, B}, "invalid session")
    outcomes = {}
    for viewer in (A, B):
        before = baseline[viewer]
        require(type(before["revision"]) is int and before["revision"] >= 0 and before["cursor"].strip()
                and before["request"].strip() and type(before["count"]) is int and before["count"] >= 0
                and set(before["totals"]) == {A, B} and all(type(n) is int and n >= 0 for n in before["totals"].values())
                and all(re.fullmatch(r"[a-f0-9]{64}", before[k]) for k in (*BOARD, "turn", "choice", "decision", "vp")),
                "invalid receipt")
        row, view, request = consolidate.snapshot(session, viewer, after=True)
        require(request["decision_type"] == consolidate.NEXT and row["revision"] > before["revision"]
                and all(row[k] == before[k] for k in BOARD), "expected the next decision with unchanged board and CP")
        current = score_baseline(view)
        require(digest(current["command"]) == digest(before["command"]), "unexpected change in public CP")
        events = pile.multi.viewer_events(session, viewer, before, row, view)
        outcomes[viewer] = check_events(events, before, view, request, viewer)
    require(outcomes[A] == outcomes[B] and all(baseline[A][k] == baseline[B][k] for k in (*BOARD, "totals", "command")),
            "players disagree on the scoring result or next decision")
    return outcomes[B][1]


def public_points(saved, result=None):
    """Report only independently verified public totals for the screen comparison."""
    row = saved["baseline"][A]
    cp, vp = row["command"], row["totals"]
    total = vp[B] if result is None else result["total"]
    return f"A {cp[A]} CP {vp[A]} VP, B {cp[B]} CP {total} VP"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    require(path.is_absolute() and re.fullmatch(r"p5(?:points|order)-[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected an absolute private score order receipt path")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        saved = json.loads(path.read_bytes())
        result = verify(saved)
        print(f"PASS — {public_points(saved, result)}. Both histories confirm Bring It Down first. Core recorded {result['secondary']} VP "
              f"for Bring It Down and {result['total']} VP overall for B. Round two Blessings remains unanswered.")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    private = json.dumps(saved)
    require(len(private.encode("utf-8")) <= 8192, "oversized receipt")
    with path.open("x", encoding="utf-8") as stream:
        stream.write(private)
    print(f"Public scores before ordering — {public_points(saved)}.")
    print("Prepared B's two turn-end missions. Choose Bring It Down first and leave the next decision unanswered.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 score order failed — {type(error).__name__}") from None
