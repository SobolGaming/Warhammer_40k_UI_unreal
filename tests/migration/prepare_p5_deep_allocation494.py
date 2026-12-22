"""One Deep Strike allocation on a dedicated Core 49.4.0 host at 127.0.0.1:19159.

--prepare uses one fresh absolute .local/p4match494-<32 lowercase hex>.json
receipt. Keep all eight files, including games with no save. Never retry.
--offer rechecks A's unanswered allocation. In Unreal select A's first
entry exactly once. Stop and --verify before answering anything else.
Only --prepare sends commands. The helper never allocates a model.
"""

import http.client
import re
import runpy
from collections import deque
from pathlib import Path
from time import monotonic
from types import SimpleNamespace

helpers = Path(__file__).resolve().parent
deep = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p5_deep_save494.py")))
matrix, match, setup, opening, volley = deep.matrix, deep.match, deep.setup, deep.opening, deep.volley
digest, same, fields, take = deep.digest, deep.same, deep.fields, deep.take
A, B = PLAYERS = deep.PLAYERS
DEEP = deep.DEEP
STAGE = "deep-allocation"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Deep Strike allocation failed - {reason}")


def checkpoint(old, row, view, events):
    snapshot = digest([row, view])
    return dict(snapshot=snapshot, count=len(events), history=digest([old, snapshot, events]))


def decline(session, reply, page, deadline):
    # The two-view reader just checked the exact free option and its die.
    # Re-read A immediately before submission and bind all three responses.
    old = reply["pages"][A]
    row, view, _, events = deep.snapshot(session, A, old)
    same(checkpoint(old, row, view, events), page, "changed save before decline")
    request = view["pending_decision"]
    require(request["actor_id"] == A and request["decision_type"] == deep.order.REROLL,
            "wrong defender decision")
    skip, = (o for o in request["options"] if o["option_id"] == volley.DECLINE)
    require(monotonic() < deadline, "setup timed out")
    setup.ow.command(session, A, row["revision"], dict(submission_kind="finite_option", option_id=skip["option_id"]),
                     request["request_id"], prefix="p5deepalloc494-")


def positions(view, removed):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    sheet = "core-deep-strike-unit"
    require(view["unit_display_by_id"][DEEP]["datasheet_id"] == sheet, "wrong Deep Strike unit card")
    points = {}
    for model, row in rows.items():
        if row["unit_instance_id"] != DEEP:
            continue
        fields(row, dict(owner_player_id=A, model_instance_id=model, rules_unit_instance_id=DEEP),
               "wrong Deep Strike owner or model")
        require(view["model_display_by_id"][model]["datasheet_id"] == sheet, "wrong Deep Strike model card")
        if model in removed:
            point = removed[model]["position"]
            points[model] = (point["x"], point["y"])
        else:
            point = row["pose"]["position"]
            points[model] = (point["x_inches"], point["y_inches"])
    require(len(rows) == 14 and len(points) == 3 and set(points.values()) == set(deep.split.POINTS[DEEP]),
            "wrong Deep Strike positions")
    return points


def unanswered(view, attack, shot, group, state, models):
    request = view["pending_decision"]
    deep.allocation(request, attack, shot, group, state, models)
    options = request["options"]
    ids = [o["option_id"] for o in options]
    require(request["actor_id"] == A and all(o["label"] == o["option_id"] for o in options)
            and ids == request["payload"]["legal_model_ids"], "wrong defender labels or order")
    ui = request["interaction"]
    fields(ui, dict(schema_version="interaction-descriptor-v2-variants", selected_entity_ids=[], proposal_kind=None),
           "wrong model interaction")
    fields(ui["constraints"], dict(minimum_selections=1, maximum_selections=1, proposal_schema_ref=None,
           submission_schema_ref="finite-submission.schema.json"), "wrong finite model selection")
    variant, = ui["submission_variants"]
    fields(variant, dict(variant_id="finite_option", interaction_kind="entity_selection", proposal_schema_ref=None,
           required_inputs=["selected_entities"]), "wrong model submission")
    refs = [dict(reference_kind="decision_option", reference_id=m) for m in ids]
    same(view["battlefield_view"]["interaction"], dict(request_id=request["request_id"], legal_candidate_refs=refs,
         selected_or_acting_entity_ids=[], path_overlays=[], measurement_overlays=[]), "wrong battlefield options")


def movement(queue, viewer, old, view, phase, sequence, shot, wounds, removed):
    source = dict(sequence_id=sequence, attacking_unit_instance_id=deep.UNIT)
    same(take(queue, "attack_sequence_models_attacked"), dict(phase, **source, attack_phase="shooting",
         model_instance_ids=[shot["attacker_model_instance_id"]]), "wrong completed rifle")
    same(take(queue, "attack_sequence_completed"), dict(source, attacker_player_id=B), "wrong attack completion")
    same(take(queue, "shooting_phase_completed"), dict(phase, phase_body_status="shooting_phase_complete",
         skipped_unit_ids=[]), "unfinished Shooting")
    units = matrix.board(view, old, wounds, removed, defenders=(DEEP,))
    current, following = (match.turn(view["game_id"], stage) for stage in ("b2", "a3"))
    tail = match.public_events(queue, viewer, current, following)
    issued = matrix.change_turn(tail, current, following, old, view, units)
    same(issued, matrix.fresh.decision(view["pending_decision"]), "wrong Movement offer")
    require(not tail, "extra events after Movement")


def history(viewer, old, view, events, answered):
    queue = deque(events)
    phase = dict(match.turn(view["game_id"], "b2"), phase="shooting")
    shot, sequence = deep.accepted(queue, view, phase)
    batch = sequence + ":pool-001"
    attacks = [dict(sequence_id=sequence, pool_index=0, attack_index=i,
                    attack_context_id=f"{batch}:attack-{i + 1:03d}") for i in (0, 1)]
    rolls = []
    hits = matrix.rolls(queue, phase, attacks, "hit", rolls)
    successful = matrix.rolls(queue, phase, hits, "wound", rolls)
    require(successful, "no allocation after failed wounds")
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    wounds = {m: 2 for m, row in rows.items() if row["unit_instance_id"] == DEEP}
    group, dice = deep.save_group(queue, successful, batch, wounds)
    saves = [(attack, matrix.keep(queue, die, phase, attack, "save.armour", wounds, DEEP))
             for attack, die in zip(successful, dice, strict=True)]
    # Core walks the kept dice low to high. Distinct tied rolls retain their
    # attack order. The representative in the roll reason is not the choice.
    saves.sort(key=lambda pair: pair[1]["current_total"])
    ordered = [(attack["attack_index"] + 1, state["current_total"]) for attack, state in saves]
    removed, outcomes = {}, []
    selected = None
    for index, (attack, state) in enumerate(saves):
        if not answered or (index == 1 and outcomes[0][0]):
            same(take(queue, "decision_requested"), matrix.fresh.decision(view["pending_decision"]),
                 "wrong unanswered allocation")
            require(not queue, "extra decisions after allocation offer")
            unanswered(view, attack, shot, group, state, wounds)
            status = "second" if answered else "allocation"
            break
        # Only A's issued order determines which model to pick. B must see
        # that same physical recipient even if B sees another order.
        model, chosen = matrix.allocation(queue, attack, shot, group, state, wounds, first_only=viewer == A)
        require(chosen == (index == 0) and (index == 0 or model == selected), "unexpected second model choice")
        selected = model
        outcomes.append(matrix.save(queue, phase, attack, shot, group, state, model, wounds, removed))
    else:
        movement(queue, viewer, old, view, phase, sequence, shot, wounds, removed)
        status = "movement"
    return dict(status=status, rolls=rolls, saves=ordered, selected=selected, outcomes=outcomes,
                points=positions(view, removed), wounds=wounds)


def observe(session, reply, previous, *, preparing=False, answered=False):
    # Only the Movement snapshot permits casualties or the new CP grant.
    # Inspect A's metadata to choose the reader, then verify both snapshots.
    meta = None
    movement_due = False
    if answered:
        meta = matrix.fresh.get(A, f"/sessions/{session}")
        setup.ow.metadata(meta, session, A)
        kind = meta["lifecycle_status"]["decision_type"]
        require(kind in (volley.ALLOCATE, match.first.UNIT), "unexpected following decision")
        movement_due = kind == match.first.UNIT
    facts, pages, order = {}, {}, []
    for viewer in PLAYERS:
        old, before = reply["pages"][viewer], previous[viewer]
        if movement_due:
            row, view, events = matrix.snapshot(session, viewer, old, match.first.UNIT)
            volley.second.identities(events)
        else:
            row, view, _, events = deep.snapshot(session, viewer, old)
        if meta is not None and viewer == A:
            same([row["revision"], row["cursor"], row["projection"]],
                 [meta["session_revision"], meta["event_cursor"], meta["projection_state_hash"]],
                 "A changed during verification")
        count = before["count"]
        require(len(events) <= 128 and digest([old, before["snapshot"], events[:count]]) == before["history"],
                "changed original history")
        pages[viewer] = checkpoint(old, row, view, events)
        if preparing:
            require(len(events) == count + 3, "wrong final save decline")
        elif answered:
            require(len(events) > count and events[count - 1]["event_type"] == "decision_requested"
                    and events[count - 1]["payload"]["decision_type"] == volley.ALLOCATE
                    and events[count]["event_type"] == "decision_recorded", "expected one allocation response")
        else:
            same(pages[viewer], before, "changed unanswered choice")
        facts[viewer] = history(viewer, old, view, events, answered)
        if viewer == A and not movement_due:
            order = [o["option_id"] for o in view["pending_decision"]["options"]]
    same(facts[A], facts[B], "players disagree on dice, selected model, position or damage")
    result = facts[A]
    if not movement_due:
        result["captions"] = [result["points"][m] for m in order]
    return result, pages


def report(facts):
    dice = ", ".join(f"{kind} {attack + 1} rolled {face}" for kind, attack, face, _, _ in facts["rolls"])
    print(f"B's rifle at (1, 15.2) against Deep Strike. {dice}.")
    if facts["status"] == "missed":
        deep.report(facts)
        return
    saves = ", ".join(f"attack {attack} rolled {face}" for attack, face in sorted(facts["saves"]))
    print(f"A kept the original armour dice. {saves}.")
    # A forced second application adds no player decision.
    count = 44 + len(facts["rolls"]) + len(facts["saves"]) + int(facts["selected"] is not None)
    if facts["selected"] is not None:
        model = facts["selected"]
        results = ", ".join("saved" if outcome[0] else "failed" for outcome in facts["outcomes"])
        print(f"PASS - both histories confirm {count} decisions. A chose {facts['points'][model]} once. "
              f"Armour results {results}. Selected model has {facts['wounds'][model]} of 2 wounds.")
    else:
        print(f"Both histories confirm {count} decisions. A's first Deep Strike allocation is unanswered.")
    if facts["status"] == "movement":
        placed = 14 - sum(n == 0 for n in facts["wounds"].values())
        print(f"{placed} placed. 5 CP and 0 VP each. Leave A's round-three Movement unanswered.")
        return
    attack, face = facts["saves"][int(facts["status"] == "second")]
    entries = ", ".join(str(p) for p in facts["captions"])
    print(f"Attack {attack}, armour die {face}. 14 placed. 4 CP and 0 VP each. "
          f"A's order in inches, each with 2 of 2 wounds, is {entries}.")
    if facts["status"] == "second":
        print("Leave A's second allocation unanswered.")


def prepare(path, deadline):
    session, hold, files = matrix.receipts(path, "reply")
    require(not files["reply"].exists(), "reply already recorded")
    reply = matrix.observe(session, hold, False, target_counts=deep.split.B_COUNTS, stage=STAGE)
    deep.declare(session, hold, reply, deadline)
    facts, pages = deep.observe(session, reply)
    if facts["status"] != "missed":
        if len(facts["saves"]) == 2:
            decline(session, reply, pages[A], deadline)
            facts, pages = deep.observe(session, reply, saved=pages, declined=True)
            require(facts["status"] == "second", "expected second original save")
        decline(session, reply, pages[A], deadline)
        facts, pages = observe(session, reply, pages, preparing=True)
    opening.save(files["reply"], dict(reply=reply, status=facts["status"], pages=pages))
    report(facts)


def check(path, mode):
    session, hold, files = matrix.receipts(path, "verify")
    saved = opening.read(files["reply"], 512 * 1024)
    reply, pages = saved["reply"], saved["pages"]
    matrix.reply_receipt(hold, reply, STAGE)
    require(set(saved) == {"reply", "status", "pages"} and saved["status"] in ("missed", "allocation")
            and set(pages) == set(PLAYERS) and all(set(p) == {"snapshot", "history", "count"}
            and type(p["count"]) is int and 0 < p["count"] <= 128
            and all(re.fullmatch(setup.ow.SHA, p[k]) for k in ("snapshot", "history")) for p in pages.values()),
            "invalid allocation checkpoint")
    if saved["status"] == "missed":
        require(mode == "verify", "no allocation in this game")
        facts, _ = deep.observe(session, reply, saved=pages)
        require(facts["status"] == "missed", "changed no-save game")
    else:
        facts, _ = observe(session, reply, pages, answered=mode == "verify")
    report(facts)


def run(argv=None):
    try:
        parser = opening.Parser(description=__doc__, allow_abbrev=False)
        modes = parser.add_mutually_exclusive_group(required=True)
        for name in ("prepare", "offer", "verify"):
            modes.add_argument("--" + name, type=Path, action="append")
        mode, paths = next((k, v) for k, v in vars(parser.parse_args(argv)).items() if v is not None)
        require(len(paths) == 1, "expected one private receipt")
        path, = paths
        if mode == "prepare":
            deadline = monotonic() + setup.SETUP_SECONDS
            deep.split.prepare(path, lambda args: prepare(path, deadline))
        else:
            check(path, mode)
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, IndexError,
            RuntimeError, OverflowError) as error:
        raise SystemExit(f"P5 Deep Strike allocation failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
