"""Resolve A's Scouts first after B's split Normal declaration on Core 49.4.0.

Use --prepare once on a dedicated 127.0.0.1:19159 host with a fresh absolute
.local/p4match494-<32 lowercase hex>.json path. Keep all eight files private.
Reopen as B. Repeat --order before choosing the Scouts, second in Core's list.
After confirming that one choice use --verify with the first hit offer still
open. Only --prepare sends commands. Never retry setup or resume a game.
"""

import http.client
import re
import runpy
from collections import deque
from pathlib import Path
from time import monotonic
from types import SimpleNamespace

here = Path(__file__).resolve().parent
split = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_split494.py")))
order = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_border494.py")))
matrix, match, setup, opening = split.matrix, split.match, split.setup, split.opening
A, B, SCOUTS = split.A, split.B, split.SCOUTS
same, digest, snap = matrix.same, matrix.digest, matrix.snap
PREFIX = "p5resolve494-"
EVENTS = ["decision_recorded", "shooting_declaration_accepted", "decision_requested", "decision_recorded",
          *snap.AUTO, "dice_rolled", "dice_rolled", "decision_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 resolve target failed - {reason}")


def prepare_order(path, deadline):
    session, hold, files = matrix.receipts(path, "reply")
    require(not files["reply"].exists(), "reply already recorded")
    reply = matrix.observe(session, hold, False, target_counts=split.B_COUNTS, stage="resolve")
    # Use only B's checked authority, inventory order and issued physical copies.
    row, view, _ = matrix.snapshot(session, B, hold["pages"][B], split.late.DECLARE)
    same(row, reply["pages"][B], "B's declaration changed")
    request = view["pending_decision"]
    same(view["pending_proposal"], request["payload"]["proposal_request"], "changed proposal")
    matrix.reply.matrix(request, matrix.UNIT, [setup.ow.SUBMIT], finite=False)
    picks = split.rifles(view["pending_proposal"], view["battlefield_view"]["authoritative"]["models_by_id"])
    body, _ = matrix.declaration_body(request, [(key, split.SHOTS[point]) for key, point in picks.items()])
    require(monotonic() < deadline, "setup timed out")
    setup.ow.command(session, B, row["revision"], dict(submission_kind="parameterized_payload", payload=body),
                     request["request_id"], prefix=PREFIX)
    # Keep the pre-declaration cursors. The later target and hit offers alone
    # cannot identify either rifle, its accepted pool or its attack order.
    pages = split.verify(session, reply)
    opening.save(files["reply"], dict(reply=reply, order=pages))


def automatic(events, issued, shot, pool, index, target=SCOUTS):
    record = snap.automatic_record(events, snap.GROUP)
    result = record["result"]
    key, sequence = result["selected_option_id"], issued["payload"]["sequence_id"]
    context = dict(sequence_id=sequence, submission_kind=snap.GROUP, target_unit_instance_id=target)
    same(record["request"]["payload"], dict(context, game_id=issued["payload"]["game_id"], phase="shooting",
         battle_round=2, attacker_player_id=B, attacking_unit_instance_id=matrix.UNIT, group_ids=[key]),
         "wrong automatic group request")
    contribution = snap.contribution(shot, index)
    group = dict(group_id=key, target_unit_instance_id=target, pool_indices=[index], target_has_character=False,
                 contributions=[contribution], total_attacks=2, signature=split.late.squad.signature(pool))
    same(result["payload"], dict(context, gathered_group=group), "wrong automatic rifle or target")
    return contribution


def history(view, events, old, page):
    require([e["event_type"] for e in events] == EVENTS
            and digest([old, page["snapshot"], events[:3]]) == page["history"],
            "changed declaration, missing roll or extra decision")
    matrix.volley.second.identities(events)
    issued = events[2]["payload"]
    _, choice = issued["options"]
    require(choice["payload"]["target_unit_instance_id"] == SCOUTS, "expected Scouts second")
    opening.answer(deque([events[3]]), issued, B, split.RESOLVE, choice["option_id"], choice["payload"])
    # Pool order follows B's rifles. The target option index is independent.
    shots = events[0]["payload"]["result"]["payload"]["declarations"]
    pools = events[1]["payload"]["attack_pools"]
    index, = (i for i, shot in enumerate(shots) if shot["target_unit_instance_id"] == SCOUTS)
    shot = automatic(events[4:7], issued, shots[index], pools[index], index)
    sequence = issued["payload"]["sequence_id"]
    faces = tuple(order.hit_roll(e["payload"], sequence, shot, n) for n, e in enumerate(events[7:9], 1))
    order.hit_offer(view, events[-1]["payload"], events[7], battle_round=2)
    return faces


def checkpoint(path, stage):
    session, hold, files = matrix.receipts(path, stage)
    saved = opening.read(files["reply"], 512 * 1024)
    reply, pages = saved["reply"], saved["order"]
    matrix.reply_receipt(hold, reply, "resolve")
    require(set(saved) == {"reply", "order"} and set(pages) == set(matrix.PLAYERS)
            and all(set(page) == {"history", "snapshot"} and all(re.fullmatch(matrix.fresh.SHA, v)
                    for v in page.values()) for page in pages.values()), "wrong target checkpoint")
    return session, reply, pages


def read(path, stage):
    session, reply, pages = checkpoint(path, stage)
    if stage == "order":
        same(split.verify(session, reply), pages, "target choice changed during review")
        return
    faces = {}
    for viewer in matrix.PLAYERS:
        old = reply["pages"][viewer]
        row, view, events = matrix.snapshot(session, viewer, old, order.REROLL)
        require(all(row[k] == old[k] for k in ("board", "display", "cp", "vp")), "changed board, health or points")
        match.board(view, old, "reply")
        faces[viewer] = history(view, events, old, pages[viewer])
    same(faces[A], faces[B], "players disagree on hit dice")
    print("PASS - both histories confirm 45 decisions. B chose Scouts second in the list to resolve first. "
          f"Core selected the rifle at (1, 17) and rolled {faces[B][0]} and {faces[B][1]} to hit. "
          "14 undamaged models, 4 CP and 0 VP each. B's first Command Re-roll is unanswered.")


def main(argv=None):
    parser = opening.Parser(description=__doc__, allow_abbrev=False)
    modes = parser.add_mutually_exclusive_group(required=True)
    for name in ("prepare", "order", "verify"):
        modes.add_argument("--" + name, type=Path, action="append")
    stage, paths = next((k, v) for k, v in vars(parser.parse_args(argv)).items() if v is not None)
    require(len(paths) == 1, "expected one private receipt")
    path, = paths
    if stage == "prepare":
        deadline = monotonic() + setup.SETUP_SECONDS
        split.prepare(path, lambda args: prepare_order(path, deadline))
    else:
        read(path, stage)
    if stage != "verify":
        print("Both histories confirm 44 decisions. Deep Strike is first and Scouts second. "
              "B's choice of which target to resolve is unanswered.")


def run(argv=None):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, IndexError,
            RuntimeError, OverflowError) as error:
        raise SystemExit(f"P5 resolve target failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
