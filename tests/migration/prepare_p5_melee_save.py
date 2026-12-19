"""Open A's first save re-roll after B paid for a hit. Verify one paid save and the next Fight request."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

fight = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_return_fight.py"))))
damage, pile, core, roll = fight.damage, fight.pile, fight.core, fight.roll
A, B, models, units, digest = fight.A, fight.B, fight.models, fight.units, fight.digest


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 first save failed — {reason}")


def prepare():
    saved, pending, batches, views = fight.prepare_first_save()
    baseline = saved["baseline"]
    for viewer in (A, B):
        row = baseline[viewer]
        sequence, profile, dice, group, _ = batches[viewer]
        rows = views[viewer]["battlefield_view"]["authoritative"]["models_by_id"]
        removed = {**rows, models[A]: dict(rows[models[A]], state="destroyed", pose=None)}
        saves = [dict(index=i, face=e["payload"]["total"], die=digest(e["payload"])) for i, e in dice]
        row.update(strike=digest([sequence, profile]), group=digest(group), saves=saves, removed=digest(removed))
        damage.offer(row, pending[viewer], dice[0][1], views[viewer]["game_id"], [], [])
        receipt(row)
    fight.compare_views(baseline, {p: [(s["index"], s["face"]) for s in baseline[p]["saves"]] for p in (A, B)})
    return saved


def receipt(row):
    saves = row["saves"]
    require(type(row["revision"]) is int and row["revision"] >= 0 and row["request"].strip() and row["cursor"].strip()
            and isinstance(saves, list) and 1 <= len(saves) <= 7 and type(row["cost"]) is int and row["cost"] == 1
            and type(row["face"]) is int and row["face"] == saves[0]["face"]
            and all(type(s["index"]) is int and 0 <= s["index"] < 7 and type(s["face"]) is int and 1 <= s["face"] <= 6
                    and re.fullmatch(r"[0-9a-f]{64}", s["die"]) for s in saves)
            and [s["index"] for s in saves] == sorted({s["index"] for s in saves})
            and fight.distinct([s["die"] for s in saves]) and row["requests"] == [digest(row["request"])]
            and len(row["windows"]) == 1 and re.fullmatch(r"[0-9a-f]{64}", row["windows"][0])
            and all(re.fullmatch(r"[0-9a-f]{64}", row[k]) for k in (
                "decision", "strike", "group", "rows", "removed", "ledgers", "objectives"))
            and row["rows"] != row["removed"] and set(row["health"]) == {A, B}
            and all(type(top) is int and type(left) is int and 0 < left <= top for top, left in row["health"].values()),
            "invalid receipt or batch")


def destruction(tail, game, sequence, lethal, remaining, request, view):
    deferred = fight.take(tail, "attack_model_destruction_deferred")
    fight.attacked(tail, game, B, sequence)
    removal, = (e["event_id"] for e in tail if e["event_type"] == "model_destroyed")
    remaining[B], evidence = damage.check_removal(tail, game, lethal, deferred, remaining[B])
    fight.completed(tail, B, sequence)
    departure = fight.take(tail, "primary_battlefield_departure_recorded")
    destroyed = fight.take(tail, "primary_unit_destruction_recorded")
    left = departure["primary_battlefield_departure_state"]
    loss = destroyed["primary_unit_destruction_state"]
    for event in (departure, destroyed, left, loss):
        pile.impact.check_phase(event, game, "fight")
    require(left["departure_id"].strip() and left["owner_player_id"] == A and left["removal_kind"] == "destroyed"
            and left["rules_unit_instance_id"] == units[A] and left["removed_model_instance_ids"] == [models[A]]
            and destroyed["source_model_destroyed_event_id"] == loss["source_model_destroyed_event_id"] == removal
            and loss["source_battlefield_departure_ids"] == [left["departure_id"]]
            and loss["destroyed_player_id"] == A and loss["destroying_player_id"] == B
            and loss["destroyed_unit_instance_id"] == units[A], "wrong removal or scoring record")
    fight.finish_activation(tail, game, B, sequence)
    fight.check_phase_step(fight.take(tail, "fight_step_completed"), game, "fight_step_completed", 3)
    require(len(tail) == 2 and remaining[B] > 0 and request["is_parameterized"] is True, "missing B Consolidate")
    opening = fight.consolidate.check_opening(tail, request, view)
    return evidence, opening


def check_events(events, before, row, view, request):
    game = view["game_id"]
    tail = fight.history(events, before, row)
    require(view["battle_round"] == 1 and row["objectives"] == before["objectives"]
            and [e["event_type"] for e in tail].count("decision_recorded") == 1, "wrong round, board or command count")
    offer = tail[0]["payload"]["request"]["payload"]["stratagem_context"]
    first, *rest = before["saves"]
    die = offer["trigger_payload"]["dice_roll_state"]["original_result"]
    require(digest(die) == first["die"] and die["total"] == first["face"]
            and [digest(offer["timing_window_id"])] == before["windows"], "wrong original saving throw or window")
    state = fight.paid(tail, game, before, roll.ledger_map(view), A, fight.SAVE, dict(payload=die))
    replacement = state["current_total"]
    step = tail[0]["payload"]
    sequence, profile = step["sequence_id"], step["payload"]["weapon_profile_id"]
    group = step["payload"]["allocation_group_id"]
    require(digest([sequence, profile]) == before["strike"] and digest(group) == before["group"],
            "wrong Strike or allocation group")
    remaining = {p: before["health"][p][1] for p in (A, B)}
    results, success, reaction = [], None, None
    # Core orders simultaneous saves by the updated die, then attack index. A casualty may end the batch early.
    order = sorted([dict(first, face=replacement), *rest], key=lambda s: (s["face"], s["index"]))
    for item in order:
        paid = item["index"] == first["index"]
        original = tail[0]["payload"]["payload"]["roll_state"]["original_result"]
        require(digest(original) == item["die"] and (paid or original["total"] == item["face"]),
                "different saving throw or order")
        remaining[A], lethal = fight.saves(tail, A, sequence, profile, [(item["index"], dict(payload=original))],
                                          group, remaining[A], results, state if paid else None)
        if paid:
            success = results[-1][2]["successful"]
        if lethal:
            reaction = destruction(tail, game, sequence, lethal, remaining, request, view)
            break
    if remaining[A]:
        require(type(success) is bool, "unresolved first save")
        fight.finished(tail, game, B, sequence)
        fight.opening(tail, view, request)
    expected = {p: [before["health"][p][0], remaining[p]] for p in (A, B)}
    require(row["rows"] == (before["rows"] if remaining[A] else before["removed"]) and row["health"] == expected,
            "placements or damage disagree with the public models")
    return dict(original=first["face"], replacement=replacement, successful=success, remaining=remaining,
                actor=request["actor_id"], decision=request["decision_type"], evidence=digest([results, reaction]))


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[0-9a-f]{32}", session) and set(baseline) == {A, B}, "invalid session")
    rows, results = {}, {}
    for viewer in (A, B):
        before = baseline[viewer]
        receipt(before)
        row, view, request = fight.snapshot(session, viewer)
        require(row["revision"] > before["revision"], "no new public history")
        events = pile.multi.viewer_events(session, viewer, before, row, view)
        results[viewer] = check_events(events, before, row, view, request)
        rows[viewer] = row
    fight.compare_views(baseline, {p: [(s["index"], s["face"]) for s in baseline[p]["saves"]] for p in (A, B)})
    fight.compare_views(rows, results)
    return results[A]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    require(path.is_absolute() and re.fullmatch(r"p5save-[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected an absolute private first save receipt path")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        result = verify(json.loads(path.read_bytes()))
        left = result["remaining"]
        status = {True: "successful", False: "failed", None: "unresolved because A was destroyed first"}
        pending = "A's activation" if left[A] else "B's Consolidate"
        print(f"PASS — A paid 1 CP to re-roll {result['original']} to {result['replacement']}. "
              f"The save was {status[result['successful']]}. A has {left[A]} wounds and B has {left[B]}. "
              f"Core awaits {pending}.")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    private = json.dumps(saved)
    require(len(private.encode("utf-8")) <= 8192, "oversized receipt")
    with path.open("x", encoding="utf-8") as stream:
        stream.write(private)
    before = saved["baseline"][A]
    print(f"Prepared A's first save of {before['face']} after B's paid hit re-roll. "
          f"A has {before['health'][A][1]} wounds and B has {before['health'][B][1]}.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 first save failed — {type(error).__name__}") from None
