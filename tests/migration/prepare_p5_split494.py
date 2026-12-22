"""Two Scout rifles against different units on disposable Core 49.4.0.

Use --prepare once with a new absolute .local/p4match494-<32 lowercase hex>.json
path. Keep all eight receipts private. Reopen as B and run --reply as often as
needed before submission. After the split declaration run --verify without
choosing a target to resolve. Only --prepare sends commands. Never retry setup.
Use a dedicated 127.0.0.1:19159 host.
"""

import http.client
import runpy
from collections import deque
from functools import partial
from pathlib import Path
from types import SimpleNamespace

setup = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_reply494.py"))))
matrix, match, late, opening = setup.matrix, setup.match, setup.late, setup.opening
same, fields, take = matrix.same, matrix.fields, matrix.take
A, B, DEEP, SCOUTS = match.A, match.B, match.DEEP, matrix.TARGET
RESOLVE = matrix.snap.RESOLVE
POINTS = {**match.POINTS, DEEP: [(1, 32), (1, 34), (1, 36)]}
# Observed visible and in-range counts for each bearer. None means out of range.
A_COUNTS = {(1, 39): (0, 4), (1, 40.8): (0, 2), (1, 42.6): None, (2.8, 39): (3, 4), (2.8, 40.8): (3, 2)}
B_COUNTS = {
    SCOUTS: {(1, 17): (2, 4), (1, 15.2): (2, 2), (1, 13.4): None, (2.8, 17): (0, 4), (2.8, 15.2): (0, 2)},
    DEEP: dict.fromkeys(matrix.reply.COUNTS, (3, 3)),
}
SHOTS = {(1, 17): SCOUTS, (1, 15.2): DEEP}


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 split fire failed - {reason}")


def rifles(proposal, models):
    picks = {}
    for weapon in proposal["available_weapons"]:
        point = models[weapon["model_instance_id"]]["pose"]["position"]
        xy = (point["x_inches"], point["y_inches"])
        if xy in SHOTS:
            picks[weapon["weapon_instance_id"]] = xy
    require(len(picks) == 2 and set(picks.values()) == SHOTS.keys(), "wrong split rifles")
    return picks


def shot_order(proposal, models, declarations, viewer):
    # Both histories must show B's issued order. A may have a different inventory
    # order and different copy IDs, so compare only public positions and targets.
    picks = rifles(proposal, models)
    copies = [shot["weapon_instance_id"] for shot in declarations]
    require(len(copies) == 2 and set(copies) == picks.keys()
            and (viewer != B or copies == list(picks)), "wrong split rifles, copies or order")
    return [(key, SHOTS[picks[key]]) for key in copies], [picks[key] for key in copies]


def unanswered(view, issued):
    request = view["pending_decision"]
    same(issued, matrix.fresh.decision(request), "wrong target offer")
    sequence = issued["payload"]["sequence_id"]
    require(sequence.strip(), "missing attack sequence")
    selection = dict(submission_kind=RESOLVE, sequence_id=sequence)
    targets = [DEEP, SCOUTS]
    same(issued["payload"], dict(selection, game_id=view["game_id"], battle_round=2, phase="shooting",
         attacker_player_id=B, attacking_unit_instance_id=matrix.UNIT, target_unit_instance_ids=targets),
         "wrong unresolved targets")
    for option, target in zip(issued["options"], targets, strict=True):
        require(option["option_id"] == "resolve-target:" + target and option["label"] == target,
                "wrong target identity")
        same(option["payload"], dict(selection, target_unit_instance_id=target), "wrong target or sequence")
    ui = request["interaction"]
    fields(ui, dict(schema_version="interaction-descriptor-v2-variants", interaction_kind="entity_selection",
           submission_kind="finite", selected_entity_ids=[], proposal_kind=None, required_inputs=["selected_entities"]),
           "wrong target selection")
    fields(ui["constraints"], dict(entity_kinds=["target_unit"], minimum_selections=1, maximum_selections=1,
           candidate_option_ids=[o["option_id"] for o in issued["options"]], proposal_schema_ref=None,
           submission_schema_ref="finite-submission.schema.json"), "wrong target choices")
    variant, = ui["submission_variants"]
    fields(variant, dict(variant_id="finite_option", interaction_kind="entity_selection", proposal_schema_ref=None,
           required_inputs=["selected_entities"]), "wrong target interaction")


def verify(session, checkpoint):
    orders, pages = {}, {}
    for viewer in matrix.PLAYERS:
        old = checkpoint["pages"][viewer]
        row, view, events = matrix.snapshot(session, viewer, old, RESOLVE)
        require(all(row[k] == old[k] for k in ("board", "display", "cp", "vp")), "changed board, health or points")
        match.board(view, old, "reply")
        matrix.volley.second.identities(events)
        queue = deque(events)
        record = take(queue, "decision_recorded")
        proposal = record["request"]["payload"]["proposal_request"]
        models = view["battlefield_view"]["authoritative"]["models_by_id"]
        shots = record["result"]["payload"]["declarations"]
        choices, orders[viewer] = shot_order(proposal, models, shots, viewer)
        phase = dict(match.turn(view["game_id"], "b2"), phase="shooting")
        matrix.accepted_pools(queue, phase, record, choices)
        unanswered(view, take(queue, "decision_requested"))
        require(not queue, "extra events after split fire")
        snapshot = matrix.digest([row, view])
        pages[viewer] = dict(history=matrix.digest([old, snapshot, events]), snapshot=snapshot)
    same(orders[A], orders[B], "players disagree on declaration order")
    return pages


def read(stage, path, *, initial=False):
    session, hold, files = matrix.receipts(path, stage)
    file = files["reply"]
    if initial:
        require(not file.exists(), "reply already recorded")
        opening.save(file, matrix.observe(session, hold, False, target_counts=B_COUNTS, stage="split"))
    else:
        checkpoint = opening.read(file, 512 * 1024)
        matrix.reply_receipt(hold, checkpoint, "split")
        if stage == "verify":
            verify(session, checkpoint)
            print("PASS - both histories confirm 44 decisions, two Normal rifles, two targets, 14 undamaged models, "
                  "4 CP and 0 VP each. B's choice of which target to resolve is unanswered.")
            return
        current = matrix.observe(session, hold, False, target_counts=B_COUNTS, stage="split")
        same(current, checkpoint, "B's declaration changed during review")
    print("Both histories confirm 43 decisions. B has 15 pairs, two legal against Scouts and five against Deep Strike.")


def prepare(path, reply):
    readers = dict(shoot=partial(late.main, points=POINTS), declaration=partial(late.main, counts=A_COUNTS),
                   reply=reply)
    setup.main(["--prepare", str(path)], points=POINTS, readers=readers)


def main(argv=None):
    parser = opening.Parser(description=__doc__, allow_abbrev=False)
    modes = parser.add_mutually_exclusive_group(required=True)
    for name in ("prepare", "reply", "verify"):
        modes.add_argument("--" + name, type=Path, action="append")
    stage, paths = next((k, v) for k, v in vars(parser.parse_args(argv)).items() if v is not None)
    require(len(paths) == 1, "expected one private receipt")
    path, = paths
    if stage == "prepare":
        prepare(path, lambda args: read("reply", path, initial=True))
    else:
        read(stage, path)


def run(argv=None):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, IndexError,
            RuntimeError, OverflowError) as error:
        raise SystemExit(f"P5 split fire failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
