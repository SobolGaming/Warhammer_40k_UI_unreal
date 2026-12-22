"""Finish both rifles in B's split declaration on Core 49.4.0.

Run --prepare once with a fresh absolute .local/p4match494-<32 lowercase
hex>.json path on the dedicated 127.0.0.1:19159 host. Keep all nine
receipts private. Choose Scouts first, decline every Command Re-roll and
use A's first offered allocation whenever asked. Run --second at the
second rifle's first unanswered hit and --verify before A
chooses a round-three Movement unit. Only --prepare sends commands.
"""

import http.client
import runpy
from collections import deque
from pathlib import Path
from types import SimpleNamespace

resolve = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_resolve494.py"))))
matrix, match, split, opening = resolve.matrix, resolve.match, resolve.split, resolve.opening
same, digest, take, snap = matrix.same, matrix.digest, matrix.take, matrix.snap
A, B, SCOUTS, DEEP = split.A, split.B, split.SCOUTS, split.DEEP
NAMES = {SCOUTS: "Scouts", DEEP: "Deep Strike"}


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 split resolution failed - {reason}")


def triple(queue):
    return [matrix.volley.take(queue, kind) for kind in snap.AUTO]


def last_target(queue, issued, remaining):
    record = snap.automatic_record(triple(queue), snap.RESOLVE)
    target = remaining["payload"]["target_unit_instance_id"]
    same(record["request"]["payload"], dict(issued["payload"], target_unit_instance_ids=[target]),
         "wrong remaining target or sequence")
    same(record["request"]["options"], [remaining], "changed remaining option")


def rifle(queue, phase, issued, index, shot, pool, wounds, removed, first_only):
    target = shot["target_unit_instance_id"]
    resolve.automatic(triple(queue), issued, shot, pool, index, target)
    sequence = issued["payload"]["sequence_id"]
    batch = f"{sequence}:pool-{index + 1:03d}"
    attacks = [dict(sequence_id=sequence, pool_index=index, attack_index=i,
                    attack_context_id=f"{batch}:attack-{i + 1:03d}") for i in (0, 1)]
    facts = []
    hits = matrix.rolls(queue, phase, attacks, "hit", facts)
    successful = matrix.rolls(queue, phase, hits, "wound", facts)
    if successful:
        matrix.saves(queue, phase, successful, shot, batch, wounds, removed, facts, first_only=first_only)
    bearer = shot["attacker_model_instance_id"]
    same(take(queue, "attack_sequence_models_attacked"), dict(phase, sequence_id=sequence,
         attacking_unit_instance_id=matrix.UNIT, attack_phase="shooting", model_instance_ids=[bearer]),
         "wrong completed rifle")
    return dict(target=target, pool=index, bearer=bearer, dice=facts, wounds=wounds,
                allocations=sum(f[4] for f in facts if f[0] == "save"), lost=sum(2 - n for n in wounds.values()))


def history(viewer, old, checkpoint, view, events, first):
    # The saved digest binds the player's checked declaration, both accepted
    # pools and the exact outstanding two-target request at decision 44.
    require(digest([old, checkpoint["snapshot"], events[:3]]) == checkpoint["history"],
            "changed declaration or target checkpoint")
    matrix.volley.second.identities(events)
    current, following = (match.turn(view["game_id"], stage) for stage in ("b2", "a3"))
    phase = dict(current, phase="shooting")
    queue = deque(events)
    record = take(queue, "decision_recorded")
    shots = record["result"]["payload"]["declarations"]
    models = view["battlefield_view"]["authoritative"]["models_by_id"]
    pairs, _ = split.shot_order(record["request"]["payload"]["proposal_request"], models, shots, viewer)
    pools = matrix.accepted_pools(queue, phase, record, pairs)
    issued = take(queue, "decision_requested")
    options = {o["payload"]["target_unit_instance_id"]: o for o in issued["options"]}
    require(set(options) == set(NAMES) and first in options, "wrong target order")
    selected = options[first]
    opening.answer(queue, issued, B, snap.RESOLVE, selected["option_id"], selected["payload"])
    other, = (key for key in options if key != first)
    facts, health, removed = [], {}, {}
    for target in (first, other):
        if target == other:
            last_target(queue, issued, options[other])
        index, = (i for i, row in enumerate(shots) if row["target_unit_instance_id"] == target)
        wounds = {key: 2 for key, row in models.items() if row["unit_instance_id"] == target}
        require(len(wounds) == (5 if target == SCOUTS else 3), "wrong defending squad")
        # Only A issues allocations. B may see a different option order.
        facts.append(rifle(queue, phase, issued, index, shots[index], pools[index], wounds, removed, viewer == A))
        health.update(wounds)
    same(take(queue, "attack_sequence_completed"), dict(sequence_id=issued["payload"]["sequence_id"],
         attacking_unit_instance_id=matrix.UNIT, attacker_player_id=B), "wrong sequence completion")
    same(take(queue, "shooting_phase_completed"), dict(phase, phase_body_status="shooting_phase_complete",
         skipped_unit_ids=[]), "unfinished B Shooting")
    units = matrix.board(view, old, health, removed, defenders=(SCOUTS, DEEP))
    tail = match.public_events(queue, viewer, current, following)
    movement = matrix.change_turn(tail, current, following, old, view, units)
    same(movement, matrix.fresh.decision(view["pending_decision"]), "wrong A Movement choice")
    require(not tail, "extra events after Movement")
    return facts


def second_file(path):
    file = path.with_suffix(".second-rifle.json")
    require(file.resolve() == file and not file.is_symlink(), "invalid second rifle receipt path")
    return file


def boundary(old, checkpoint, row, events):
    # At this point Core has automatically chosen the last target and its
    # only group. Both hit dice are public and the first is unanswered.
    require(10 < len(events) <= 128 and isinstance(events, list)
            and row["viewer"] == old["viewer"] and row["revision"] == old["revision"] + len(events)
            and row["cursor"].strip() and row["cursor"] != old["cursor"] and len(row["cursor"]) <= 2048
            and all(type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, old["revision"] + 1)), "invalid first interval")
    same(digest([old, checkpoint["snapshot"], events[:3]]), checkpoint["history"], "wrong declaration")
    kinds = [event["event_type"] for event in events]
    end = "attack_sequence_models_attacked"
    require(kinds.count(end) == 1 and kinds[-10:] == [
        end, *snap.AUTO, *snap.AUTO, "dice_rolled", "dice_rolled", "decision_requested"
    ], "expected first hit on the second rifle")
    requested = events[-1]["payload"]
    require(requested["actor_id"] == B and requested["decision_type"] == resolve.order.REROLL
            and row["decision"] == digest(requested) and row["vp"] == old["vp"]
            and row["roster"] == old["roster"] and row["cp"] == old["cp"]
            and row["used"] == old["used"] + opening.identities(events), "incorrect second rifle boundary")
    return [events[-3]["payload"]["total"], events[-2]["payload"]["total"]]


def second(path):
    session, reply, pages = resolve.checkpoint(path, "verify")
    file = second_file(path)
    require(not file.exists(), "second rifle already recorded")
    saved, dice = {}, {}
    for viewer in matrix.PLAYERS:
        old = reply["pages"][viewer]
        row, view, events = matrix.snapshot(session, viewer, old, resolve.order.REROLL)
        dice[viewer] = boundary(old, pages[viewer], row, events)
        same(matrix.fresh.decision(view["pending_decision"]), events[-1]["payload"], "wrong pending hit")
        saved[viewer] = dict(row=row, events=events, checksum=digest([old, row, events]))
    same(dice[A], dice[B], "different second rifle dice")
    opening.save(file, saved)
    print("Both player histories recorded through the first unanswered hit on the second rifle.")


def verify(path, first=SCOUTS):
    session, reply, pages = resolve.checkpoint(path, "verify")
    file = second_file(path)
    # Short histories can still be checked from the declaration in one
    # interval. Never ignore an existing checkpoint or a server resync.
    saved = opening.read(file, 16 * 1024 * 1024) if file.exists() else None
    if saved is not None:
        require(set(saved) == set(matrix.PLAYERS), "missing player history")
    facts = {}
    for viewer in matrix.PLAYERS:
        old = reply["pages"][viewer]
        start, prefix = old, []
        if saved is not None:
            part = saved[viewer]
            start, prefix = part["row"], part["events"]
            same(digest([old, start, prefix]), part["checksum"], "changed second rifle receipt")
            boundary(old, pages[viewer], start, prefix)
        _, view, events = matrix.snapshot(session, viewer, start, match.first.UNIT)
        facts[viewer] = history(viewer, old, pages[viewer], view, prefix + events, first)
    same(facts[A], facts[B], "players disagree on order, rifle, dice, allocation or damage")
    return facts[A]


def main(argv=None):
    parser = opening.Parser(description=__doc__, allow_abbrev=False)
    modes = parser.add_mutually_exclusive_group(required=True)
    for name in ("prepare", "second", "verify"):
        modes.add_argument("--" + name, type=Path, action="append")
    stage, paths = next((k, v) for k, v in vars(parser.parse_args(argv)).items() if v is not None)
    require(len(paths) == 1, "expected one private receipt")
    path, = paths
    if stage == "prepare":
        resolve.main(["--prepare", str(path)])
        return
    if stage == "second":
        second(path)
        return
    facts = verify(path)
    choices = 45 + sum(len(row["dice"]) + row["allocations"] for row in facts)
    print(f"PASS - both histories confirm {choices} decisions. Resolution order follows.")
    for row in facts:
        # Save applications are sorted by face. Show dice in the order kept.
        order = ("hit", "wound", "save")
        rolls = sorted(row["dice"], key=lambda die: (order.index(die[0]), die[1]))
        dice = ", ".join(f"{die[0]} {die[2]}" for die in rolls)
        choices = "choice" if row["allocations"] == 1 else "choices"
        wounds = "wound" if row["lost"] == 1 else "wounds"
        print(f"{NAMES[row['target']]} kept dice ({dice}), {row['allocations']} allocation {choices}, "
              f"{row['lost']} {wounds} lost.")
    print("5 CP and 0 VP each. A's round-three Movement choice between three units is unanswered.")


def run(argv=None):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, IndexError,
            RuntimeError, OverflowError) as error:
        raise SystemExit(f"P5 split resolution failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
