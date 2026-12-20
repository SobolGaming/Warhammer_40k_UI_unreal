"""One reserve arrival on dedicated Core 49.4.0 at 127.0.0.1:19159.

Choose --deep, --edge or --squad. Use --prepare <absolute path> for a fresh game.
For --deep or --edge, choose Deep Strike or Strategic Reserves respectively
in Unreal. Place (2,56), (4,56), (6,56) in issued order, facing zero.
For --squad, Strategic Reserves is the only method. Add (2,58), (4,58)
as the fourth and fifth positions in the same placement, also facing zero.
Stop at A's next unit choice. Never retry a mutation. Use --verify <absolute
path> with the same method to read both players' histories. Keep receipts private.
"""

import http.client
import json
import os
import re
import runpy
import sys
from pathlib import Path
from types import SimpleNamespace
from typing import NamedTuple

root = next(p for p in Path(__file__).resolve().parents if (p / "WarhammerClient.uproject").is_file())
helpers = root / "tests/migration"
method = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_reserve_method494.py"))))
matches = runpy.run_path(str(helpers / "prepare_p4_charge_move.py"))["matches_path"]
core, ow, digest = method.core, method.ow, method.digest
A, B = PLAYERS = method.PLAYERS
UNIT, SCOUTS, REMAINING = method.UNIT, method.old.setup.UNITS[A], method.old.DEEP
POINTS = ((2, 56), (4, 56), (6, 56))
EVENTS = ["decision_recorded", "reinforcement_unit_arrived", "decision_requested"]


class Arrival(NamedTuple):
    kind: str
    prefix: str
    variable: str
    fixture: method.ReserveFixture = method.DUAL
    points: tuple[tuple[int, int], ...] = POINTS


DEEP = Arrival("deep_strike", "p4deep494-", "WH_P4DEEP494_DISPOSABLE_SESSION")
EDGE = Arrival("strategic_reserves", "p4edge494-", "WH_P4EDGE494_DISPOSABLE_SESSION")
SQUAD = Arrival("strategic_reserves", method.SQUAD.prefix, "WH_P4SQUAD494_DISPOSABLE_SESSION",
                method.SQUAD, (*POINTS, (2, 58), (4, 58)))
MODES = {"--deep": DEEP, "--edge": EDGE, "--squad": SQUAD}


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 reserve arrival failed - {reason}")


def prepare(arrival):
    # The original fixture chooses only Ingress. The placement is Unreal's decision.
    return dict(method.prepare(arrival.fixture), placement_kind=arrival.kind)


def check_receipt(saved, arrival):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "placement_kind", "baseline"}
            and re.fullmatch(arrival.fixture.session_pattern, session) and saved["placement_kind"] == arrival.kind
            and os.environ.get(arrival.variable, session) == session
            and saved["version"] == ow.VERSION and saved["build"] == ow.BUILD
            and set(baseline) == set(PLAYERS), "wrong session, method or receipt")
    for viewer in PLAYERS:
        before = baseline[viewer]
        hashes = ("decision", "projection", "unchanged")
        require(set(before) == {"viewer", "revision", "cursor", "request", *hashes}
                and before["viewer"] == viewer and type(before["revision"]) is int and before["revision"] > 0
                and all(before[k].strip() and len(before[k]) <= 2048 for k in ("cursor", "request"))
                and all(re.fullmatch(ow.SHA, before[k]) for k in hashes), "invalid viewer receipt")


def check_board(view, before, members, arrival):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(len(rows) == 11 + arrival.fixture.count and len(members) == arrival.fixture.count == len(arrival.points)
            and sorted(k for k, row in rows.items() if row["unit_instance_id"] == UNIT) == members,
            "changed arrival inventory")
    # The prepared digest includes all rows and both complete ledgers. Only
    # the state and pose of each arriving model may differ from that snapshot.
    original = rows.copy()
    for key, (x, y) in zip(members, arrival.points, strict=True):
        row = rows[key]
        pose = dict(position=dict(x_inches=x, y_inches=y, z_inches=0), facing_degrees=0)
        require(row["model_instance_id"] == key and row["owner_player_id"] == A
                and row["rules_unit_instance_id"] == UNIT and row["state"] == "placed" and matches(row["pose"], pose),
                "wrong arrival identity or pose")
        original[key] = dict(row, state="reserves", pose=None)
    cp, vp = view["public_command_point_ledgers"], view["public_victory_point_ledgers"]
    require(digest([original, cp, vp]) == before["unchanged"], "changed model, CP or VP")
    totals = {}
    for ledgers, field in ((cp, "command_points"), (vp, "victory_points")):
        require(len(ledgers) == 2 and {r["player_id"] for r in ledgers} == set(PLAYERS)
                and all(type(r[field]) is int for r in ledgers), "wrong player ledgers")
        totals[field] = {r["player_id"]: r[field] for r in ledgers}
    # Only stable physical identities, public states, poses and point totals
    # cross viewer boundaries. Keep the ledger records scoped to their viewer.
    states = {key: (row["owner_player_id"], row["unit_instance_id"], row["state"], row["pose"])
              for key, row in rows.items()}
    return states, totals


def check_next(view, previous):
    request = view["pending_decision"]
    require(view["stage"] == "battle" and type(view["battle_round"]) is int and view["battle_round"] == 2
            and view["current_battle_phase"] == "movement" and view["current_setup_step"] is None
            and request["actor_id"] == view["active_player_id"] == A and view["pending_proposal"] is None
            and view["nested_interaction_requests"] == [] and view["public_stratagem_use_records"] == []
            and request["decision_type"] == "select_movement_unit" and request["is_parameterized"] is False
            and request["request_id"] != previous
            and digest(request["payload"]) == digest(dict(method.turn(view), source_rule_id=method.SOURCE)),
            "expected A's unanswered round-two movement unit choice")
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    options = request["options"]
    require(len(options) == 2 and {o["option_id"] for o in options} == {SCOUTS, REMAINING},
            "wrong remaining movement options")
    for option in options:
        unit = option["option_id"]
        model_ids = sorted(k for k, row in rows.items() if row["unit_instance_id"] == unit)
        expected = dict(unit_instance_id=unit, component_unit_instance_ids=[unit], model_instance_ids=model_ids,
                        unit_location="battlefield" if unit == SCOUTS else "strategic_reserves")
        require(option["payload"] == expected, "wrong remaining movement unit or models")


def check_placement(placement, poses):
    owner = dict(army_id="army-alpha", player_id=A, unit_instance_id=UNIT)
    models = placement["model_placements"]
    require(placement == dict(owner, model_placements=models) and len(models) == len(poses)
            and {m["model_instance_id"] for m in models} == set(poses), "wrong placement members or owner")
    for model in models:
        key = model["model_instance_id"]
        require(matches(model, dict(owner, model_instance_id=key, pose=poses[key])), "wrong recorded model pose")


def check_history(events, before, view, arrival):
    require([e["event_type"] for e in events] == EVENTS and len({e["event_id"] for e in events}) == len(EVENTS)
            and all(e["event_id"].strip() for e in events), "expected one arrival and no further action")
    record, arrived, asked = (e["payload"] for e in events)
    issued, result = record["request"], record["result"]
    proposal = issued["payload"]["proposal_request"]
    key, result_id = before["request"], result["result_id"]
    require(record["record_id"].strip() and digest(issued) == before["decision"]
            and issued["request_id"] == proposal["request_id"] == result["request_id"] == key
            and issued["actor_id"] == result["actor_id"] == A
            and issued["decision_type"] == result["decision_type"] == method.PLACEMENT
            and result_id.strip() and result_id != proposal["source_decision_result_id"]
            and result["selected_option_id"] == ow.SUBMIT and proposal["unit_instance_id"] == UNIT
            and proposal["proposal_kind"] == method.PROPOSAL and proposal["placement_kinds"] == list(arrival.fixture.kinds),
            "wrong recorded placement decision")
    members = proposal["context"]["model_instance_ids"]
    board = check_board(view, before, members, arrival)
    poses = {model: dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=0))
             for model, (x, y) in zip(members, arrival.points, strict=True)}
    payload = result["payload"]
    attempt = payload["attempted_placement"]
    require(payload == dict(proposal_request_id=key, proposal_kind=method.PROPOSAL, unit_instance_id=UNIT,
                            placement_kind=arrival.kind, attempted_placement=attempt), "wrong submitted method or unit")
    check_placement(attempt, poses)
    require([m["model_instance_id"] for m in attempt["model_placements"]] == members,
            "submitted order differs from the issued proposal")

    # The arrival event links to the proposal by the placement request/result pair.
    scope = dict(method.turn(view), step="move_units", player_id=A, unit_instance_id=UNIT, movement_phase_action="set_up",
                 component_unit_instance_ids=[UNIT], request_id=key, result_id=result_id, placement_kind=arrival.kind,
                 phase_body_status="reinforcement_unit_arrived", large_model_exception_used=False)
    # The public adapter removes internal Ingress authority for every viewer.
    require(set(arrived) == {*scope, "post_arrival_restrictions", "rules_unit_placement", "transition_batch"}
            and digest({k: arrived[k] for k in scope}) == digest(scope)
            and arrived["post_arrival_restrictions"] == [], "wrong arrival or restrictions")
    placement = arrived["rules_unit_placement"]
    components = placement["component_unit_placements"]
    require(placement["rules_unit_instance_id"] == UNIT and len(components) == 1, "wrong arrival component")
    check_placement(components[0], poses)
    batch = arrived["transition_batch"]
    transitions = batch["placements"]
    require(batch["removals"] == batch["displacements"] == [] and len(transitions) == len(members)
            and {m["model_instance_id"] for m in transitions} == set(members), "unexpected arrival transitions")
    for transition in transitions:
        model = transition["model_instance_id"]
        expected = dict(model_instance_id=model, pose=poses[model], placement_kind=arrival.kind, source_phase="movement",
                        source_step="move_units", source_rule_id=arrival.kind, source_event_id=None)
        require(matches(transition, expected), "wrong arrival transition")
    require(asked["request_id"] != proposal["source_decision_request_id"]
            and digest(asked) == digest(ow.decision(view["pending_decision"])), "wrong next request")
    # Compare public facts only. Aliases, cursors, revisions and ledger records are viewer-specific.
    return board, {o["option_id"]: o["payload"] for o in asked["options"]}


def verify(saved, arrival):
    check_receipt(saved, arrival)
    session = saved["session_id"]
    observed = {}
    for viewer in PLAYERS:
        before = saved["baseline"][viewer]
        revision, view = core.projection(session, viewer)
        meta = method.metadata(session, viewer, revision, view)
        require(revision > before["revision"] and meta["event_cursor"] != before["cursor"], "stale player projection")
        check_next(view, before["request"])
        row = dict(revision=revision, cursor=meta["event_cursor"])
        events = method.history(session, viewer, before, row, view)
        observed[viewer] = check_history(events, before, view, arrival)
    require(observed[A] == observed[B], "players disagree about the arrival, points or next choice")


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    require(len(args) == 3, "expected --prepare or --verify, a path and one method")
    if args[0] in MODES:
        args = [*args[1:], args[0]]
    action, filename, flag = args
    require(action in ("--prepare", "--verify") and flag in MODES, "expected one action and one method")
    arrival, path = MODES[flag], Path(filename)
    require(path.is_absolute() and re.fullmatch(arrival.prefix + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected private receipt")
    preparing = action == "--prepare"
    actors = (core.ADMIN, *PLAYERS) if preparing else PLAYERS
    tokens = [os.environ.get(core.TOKENS[p], "") for p in actors]
    require(len(set(tokens)) == len(actors) and all(re.fullmatch(r"[!-~]{1,256}", t) for t in tokens), "invalid credentials")
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(arrival), stream, allow_nan=False)
        if arrival == SQUAD:
            print("Strategic Reserves is the only method in Unreal.")
        else:
            label = "Deep Strike" if arrival == DEEP else "Strategic Reserves"
            print(f"Choose {label} in Unreal.")
        points = ", ".join(f"({x},{y})" for x, y in arrival.points)
        print(f"Place {points} in order at zero facing. Stop at unit selection.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()), arrival)
        print("PASS - both histories confirm one arrival, eleven unchanged models, unchanged CP and VP "
              "and A's unanswered choice of Scouts or Deep Strike Unit.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 reserve arrival failed - {type(error).__name__}") from None
