"""Observe a disposable match created in the ordinary 49.3.0 Unreal HUD on 127.0.0.1:19159.

Use --prepare before A's first choice and --verify after A's five-model Normal Move.
Both modes only read player endpoints. Keep the local receipt private.
"""

import argparse
import getpass
import hashlib
import http.client
import json
import os
import re
import warnings
from pathlib import Path
from urllib.parse import urlencode

LOCAL = Path(__file__).resolve().parents[2] / ".local"
BUILD = "warhammer40k-core-v2:runtime-tree-sha256-v1:c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f"
VARIABLE = "WH_P4FRESH_DISPOSABLE_SESSION"
SESSION = r"session-unreal-live-[a-fA-F0-9]{32}"
SHA = r"[0-9a-f]{64}"
A, B = PLAYERS = ("player-a", "player-b")
TOKENS = {A: "WH_CORE_PLAYER_TOKEN", B: "WH_CORE_PLAYER_B_TOKEN"}
ARMY = {A: "army-alpha", B: "army-beta"}
SCOUT = {p: ARMY[p] + ":scout-redeploy-unit" for p in PLAYERS}
DEEP, STRATEGIC = "army-alpha:deep-strike-unit", "army-alpha:strategic-reserve-unit"
RESERVES = {DEEP: "deep_strike", STRATEGIC: "strategic_reserves"}
FIXED = "fixed:assassination:bring_it_down"
MISSIONS = "select_secondary_missions"
SUBMIT = "submit_parameterized_payload"
PLACE = "submit_deployment_placement"
UNIT = "select_movement_unit"
MOVE = "submit_movement_proposal"
NORMAL = "normal_move"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 fresh match failed - {reason}")


def digest(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True, allow_nan=False).encode()).hexdigest()


def matches(value, target):
    # JSON integer and floating-point poses are equivalent. Booleans are never coordinates.
    if isinstance(target, dict):
        return isinstance(value, dict) and value.keys() == target.keys() and all(
            matches(value[k], v) for k, v in target.items())
    if isinstance(target, list):
        return isinstance(value, list) and len(value) == len(target) and all(
            matches(a, b) for a, b in zip(value, target))
    if type(target) in (float, int):
        return type(value) in (int, float) and value == target
    return type(value) is type(target) and value == target


def get(player, path):
    connection = http.client.HTTPConnection("127.0.0.1", 19159, timeout=30)
    try:
        token = os.environ[TOKENS[player]]
        connection.request("GET", path, headers={"Authorization": "Bearer " + token})
        response = connection.getresponse()
        require(response.status == 200, f"HTTP {response.status}")
        body = response.read(8 * 1024 * 1024 + 1)
        require(len(body) <= 8 * 1024 * 1024, "oversized reply")
        return json.loads(body)
    finally:
        connection.close()


def pose(actor, i, moved=False, projected=False):
    x = (3 if actor == B else 6 if moved else 2) + 1.8 * (i // 3)
    y = (3 if actor == B else 50) + 1.8 * (i % 3)
    angle = 180 if actor == B else 0
    if projected:
        return dict(position=dict(x_inches=x, y_inches=y, z_inches=0), facing_degrees=angle)
    return dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=angle))


def roster(view, after):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    units = {unit: [] for unit in (*SCOUT.values(), DEEP, STRATEGIC)}
    for model, row in rows.items():
        unit = row["unit_instance_id"]
        actor = B if unit == SCOUT[B] else A
        # Opposing formation membership stays private until Core reveals it.
        # The physical roster remains comparable across viewers and phases.
        expected_rules_unit = unit if after or actor == view["viewer_player_id"] else None
        require(model.strip() and row["entity_kind"] == "model" and row["model_instance_id"] == model
                and row["rules_unit_instance_id"] == expected_rules_unit and row["owner_player_id"] == actor
                and unit in units,
                "unexpected model identity")
        units[unit].append(model)
        reserve = RESERVES.get(unit) if after else None
        state = "undeployed" if not after else "reserves" if reserve else "placed"
        require(row["state"] == state and (state == "placed" or row["pose"] is None)
                and row["state_context"] == dict(reserve_kind=reserve, transport_unit_instance_id=None),
                "unexpected placement or reserve")
    require([len(ids) for ids in units.values()] == [5, 5, 3, 1], "wrong model inventory")
    for ids in units.values():
        ids.sort()
    if after:
        for actor in PLAYERS:
            for i, model in enumerate(units[SCOUT[actor]]):
                require(matches(rows[model]["pose"], pose(actor, i, moved=True, projected=True)),
                        "unexpected final scout pose")
    return units


def decision(request):
    return {k: request[k] for k in ("actor_id", "decision_type", "request_id", "options", "payload")}


def snapshot(session, viewer, *, after):
    meta = get(viewer, f"/sessions/{session}")
    scope = dict(role="player", player_id=viewer, delay_revisions=0, omniscient=False,
                 may_submit_decision=True, may_mutate_lifecycle=False)
    require(meta["schema_version"] == "session-metadata-v47-contract"
            and meta["server_contract_version"] == "49.3.0" and meta["engine_build_id"] == BUILD
            and meta["session_id"] == session and meta["game_id"] == session.removeprefix("session-")
            and meta["session_state"] == "active" and meta["terminal_reason"] is None
            and digest(meta["visibility"]) == digest(scope), "wrong player, session, state or Core")
    data = get(viewer, f"/sessions/{session}/projection")
    view, revision, cursor = data["projection"], meta["session_revision"], meta["event_cursor"]
    require(data["schema_version"] == "session-projection-v10-viewer-identities"
            and data["session_id"] == session and data["visibility_role"] == "player"
            and data["game_id"] == view["game_id"] == meta["game_id"]
            and type(revision) is int and type(data["session_revision"]) is int
            and data["session_revision"] == revision > 0 and cursor.strip() and len(cursor) <= 2048
            and data["event_cursor"].strip() and re.fullmatch(SHA, view["projection_state_hash"])
            and meta["projection_state_hash"] == data["projection_state_hash"] == view["projection_state_hash"]
            and view["projection_schema"] == "game-view-v14-viewer-identities" and view["viewer_role"] == "player"
            and view["viewer_player_id"] == viewer and view["player_ids"] == list(PLAYERS),
            "wrong or inconsistent projection")
    request, status = view["pending_decision"], meta["lifecycle_status"]
    hidden = not after and viewer == B
    kind = UNIT if after else "hidden_decision" if hidden else MISSIONS
    require(status["status_kind"] == "waiting_for_decision"
            and status["stage"] == view["stage"] == ("battle" if after else "setup")
            and view["current_setup_step"] == (None if after else MISSIONS)
            and view["current_battle_phase"] == ("movement" if after else None)
            and view["active_player_id"] == (A if after else None)
            and type(view["battle_round"]) is int and view["battle_round"] == int(after)
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is False and request["request_id"].strip()
            and request["actor_id"] == status["actor_id"] == (None if hidden else A)
            and request["decision_type"] == status["decision_type"] == kind
            and status["pending_request_id"] == (None if hidden else request["request_id"])
            and view["pending_proposal"] is None and view["nested_interaction_requests"] == [],
            "wrong stage or decision")
    options = [option["option_id"] for option in request["options"]]
    if hidden:
        require(request["request_id"] == "hidden-request" and request["interaction"] is None
                and not options and digest(request["payload"]) == digest(dict(hidden=True, secret=True))
                and status["message"] is status["payload"] is None, "unredacted initial choice")
    elif after:
        require(sorted(options) == sorted(RESERVES), "wrong remaining choices")
    else:
        require(options.count(FIXED) == 1 and request["payload"]["secret"] is True, "missing Fixed choice")
    ledgers = view["public_command_point_ledgers"]
    require(len(ledgers) == 2 and {ledger["player_id"] for ledger in ledgers} == set(PLAYERS)
            and all(type(ledger["command_points"]) is int and ledger["command_points"] == int(after)
                    and isinstance(ledger["transactions"], list) and len(ledger["transactions"]) == int(after)
                    for ledger in ledgers), "wrong CP ledger")
    units = roster(view, after)
    row = dict(revision=revision, cursor=cursor, projection=view["projection_state_hash"],
               decision=digest(decision(request)), roster=digest(units))
    return row, view, units


def history(session, viewer, old, current, view):
    query = urlencode(dict(cursor=old["cursor"], limit=500))
    delta = get(viewer, f"/sessions/{session}/events?{query}")
    events = delta["events"]
    require(delta["schema_version"] == "event-delta-v6-viewer-identities" and delta["session_id"] == session
            and delta["visibility_role"] == "player" and delta["game_id"] == view["game_id"]
            and delta["supplied_cursor"] == old["cursor"] and delta["next_cursor"].strip()
            and type(delta["from_revision"]) is int and delta["from_revision"] == old["revision"]
            and type(delta["to_revision"]) is int and delta["to_revision"] == current["revision"]
            and delta["projection_state_hash"] == view["projection_state_hash"]
            and delta["resync_required"] is delta["has_more"] is False and delta["resync_reason"] is None
            and isinstance(events, list) and len(events) == current["revision"] - old["revision"]
            and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() and type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, old["revision"] + 1)), "incomplete or stale player history")
    return events


def steps(viewer):
    # Neither player's history includes the other player's secret decisions.
    yield viewer, MISSIONS, FIXED
    if viewer == A:
        yield A, "select_reserve_declaration", "declare_strategic_reserves:" + STRATEGIC
        yield A, "select_reserve_declaration", "declare_deep_strike:" + DEEP
    for actor in (B, A):
        yield actor, "select_deployment_unit", "deploy:" + SCOUT[actor]
        yield actor, PLACE, SUBMIT
    for actor in PLAYERS:
        yield actor, "select_redeploy_unit", "complete_redeploys"
    for actor in PLAYERS:
        yield actor, "select_prebattle_action", "complete_prebattle_actions"
    yield A, UNIT, SCOUT[A]
    yield A, "select_movement_action", NORMAL
    yield A, MOVE, SUBMIT


def check_deployment(record, effect, actor, ids, game):
    request, result = record["request"], record["result"]
    proposal = request["payload"]["proposal_request"]
    unit = SCOUT[actor]
    placements = [dict(army_id=ARMY[actor], player_id=actor, unit_instance_id=unit,
                       model_instance_id=model, pose=pose(actor, i)) for i, model in enumerate(ids)]
    require(proposal["request_id"] == request["request_id"] == result["payload"]["proposal_request_id"]
            and proposal["model_instance_ids"] == ids and proposal["player_id"] == actor
            and proposal["unit_instance_id"] == unit and proposal["game_id"] == game
            and result["payload"]["proposal_kind"] == "deployment_placement"
            and matches(result["payload"]["model_placements"], placements)
            and effect["game_id"] == game and effect["player_id"] == actor and effect["unit_instance_id"] == unit
            and effect["source_decision_record_id"] == record["record_id"]
            and effect["resolution"]["is_valid"] is True
            and matches(effect["resolution"]["proposal"], result["payload"]), "wrong deployment")


def check_move(action, record, activation, ids, game):
    request = record["request"]
    proposal = request["payload"]["proposal_request"]
    witness = dict(model_paths=[dict(model_id=model, poses=[pose(A, i), pose(A, i, moved=True)])
                                for i, model in enumerate(ids)])
    path = dict(unit_instance_id=SCOUT[A], proposal_request_id=request["request_id"],
                movement_phase_action=NORMAL, movement_mode="normal", witness=witness)
    require(proposal["request_id"] == request["request_id"] and proposal["game_id"] == game
            and proposal["unit_instance_id"] == action["request"]["payload"]["unit_instance_id"] == SCOUT[A]
            and proposal["proposal_kind"] == proposal["movement_phase_action"] == NORMAL
            and proposal["source_decision_request_id"] == action["request"]["request_id"] == activation["request_id"]
            and proposal["source_decision_result_id"] == action["result"]["result_id"] == activation["result_id"]
            and matches(record["result"]["payload"], dict(path, proposal_kind=NORMAL))
            and matches({k: activation[k] for k in path}, path) and activation["game_id"] == game
            and activation["displacement_kind"] == NORMAL and activation["active_player_id"] == A
            and activation["phase"] == "movement" and type(activation["battle_round"]) is int
            and activation["battle_round"] == 1, "wrong Normal Move or path")
    batch = activation["transition_batch"]
    moves = {item["model_instance_id"]: item for item in batch["displacements"]}
    require(batch["placements"] == batch["removals"] == [] and len(batch["displacements"]) == 5
            and sorted(moves) == ids and all(matches(moves[model]["start_pose"], pose(A, i))
            and matches(moves[model]["end_pose"], pose(A, i, moved=True)) for i, model in enumerate(ids)),
            "wrong public displacements")


def check_events(events, viewer, before, current, view, units):
    game = view["game_id"]
    plan = list(steps(viewer))
    records = [e["payload"] for e in events if e["event_type"] == "decision_recorded"]
    tracked = {"decision_requested", "decision_recorded", "deployment_unit_placed", "secondary_missions_revealed",
               "battle_formations_revealed", "command_points_gained", "command_points_spent", "movement_activation_completed"}
    expected = []
    for i, (actor, kind, _) in enumerate(plan):
        if actor == B and kind == "select_deployment_unit":
            expected.append("battle_formations_revealed")
        if kind == UNIT:
            expected.extend(["command_points_gained"] * 2)
        if i or viewer == B:
            expected.append("decision_requested")
        expected.append("decision_recorded")
        if kind == MISSIONS:
            expected.append("secondary_missions_revealed")
        elif kind == PLACE:
            expected.append("deployment_unit_placed")
    expected.extend(["movement_activation_completed", "decision_requested"])
    require([e["event_type"] for e in events if e["event_type"] in tracked] == expected
            and events[-1]["event_type"] == "decision_requested", "unexpected setup or Movement history")
    issued = [digest(e["payload"]) for e in events if e["event_type"] == "decision_requested"]
    if viewer == A:
        issued.insert(0, before["decision"])
    require(issued == [digest(r["request"]) for r in records] + [current["decision"]]
            and len(set(issued)) == len(issued), "mismatched issued decisions")
    keys = [view["pending_decision"]["request_id"]]
    for (actor, kind, choice), record in zip(plan, records, strict=True):
        request, result = record["request"], record["result"]
        keys.extend([record["record_id"], request["request_id"], result["result_id"]])
        selected = [opt for opt in request["options"] if opt["option_id"] == choice]
        require(request["request_id"] == result["request_id"] and request["actor_id"] == result["actor_id"] == actor
                and request["decision_type"] == result["decision_type"] == kind and len(selected) == 1
                and result["selected_option_id"] == choice
                and (choice == SUBMIT or digest(result["payload"]) == digest(selected[0]["payload"])),
                "unexpected or mismatched decision")
        if kind == UNIT:
            require(sorted(o["option_id"] for o in request["options"]) == sorted([SCOUT[A], *RESERVES]),
                    "wrong first Movement choice")
    require(len(set(keys)) == len(keys) and all(key.strip() for key in keys), "duplicate or missing identities")

    def payloads(kind):
        return [e["payload"] for e in events if e["event_type"] == kind]

    missions, = payloads("secondary_missions_revealed")
    formations, = payloads("battle_formations_revealed")
    require(missions["game_id"] == formations["game_id"] == game
            and missions["choices"] == [dict(player_id=p, mode="fixed", fixed_mission_ids=["assassination", "bring_it_down"])
                                        for p in PLAYERS]
            and sorted((s["player_id"], s["unit_instance_id"], s["reserve_kind"]) for s in formations["reserve_states"])
            == sorted((A, unit, kind) for unit, kind in RESERVES.items()), "wrong public reveals")
    placements = [r for r in records if r["request"]["decision_type"] == PLACE]
    for actor, record, effect in zip((B, A), placements, payloads("deployment_unit_placed"), strict=True):
        check_deployment(record, effect, actor, units[SCOUT[actor]], game)
    ledgers = {ledger["player_id"]: ledger for ledger in view["public_command_point_ledgers"]}
    for actor, gain in zip(PLAYERS, payloads("command_points_gained"), strict=True):
        tx = gain["transaction"]
        require(gain["player_id"] == tx["player_id"] == actor and tx["source_kind"] == "command_phase_start"
                and gain["status"] == "applied" and type(gain["applied_amount"]) is int
                and type(tx["amount"]) is int and tx["amount"] == gain["applied_amount"] == 1
                and digest(ledgers[actor]["transactions"]) == digest([tx]), "wrong CP gain")
    check_move(records[-2], records[-1], payloads("movement_activation_completed")[0], units[SCOUT[A]], game)


def prepare():
    session = os.environ.get(VARIABLE)
    if session is None:
        with warnings.catch_warnings():
            warnings.simplefilter("error", getpass.GetPassWarning)
            session = getpass.getpass("Disposable Unreal session ID (private): ")
    require(re.fullmatch(SESSION, session), "expected a disposable Unreal session")
    baseline = {viewer: snapshot(session, viewer, after=False)[0] for viewer in PLAYERS}
    return dict(session_id=session, baseline=baseline)


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "baseline"} and re.fullmatch(SESSION, session)
            and os.environ.get(VARIABLE, session) == session and set(baseline) == set(PLAYERS)
            and all(set(row) == {"revision", "cursor", "decision", "roster", "projection"}
                    and type(row["revision"]) is int and row["revision"] > 0
                    and row["cursor"].strip() and len(row["cursor"]) <= 2048
                    and all(re.fullmatch(SHA, row[k]) for k in ("projection", "decision", "roster"))
                    for row in baseline.values()), "invalid or mismatched receipt")
    for viewer in PLAYERS:
        old = baseline[viewer]
        current, view, units = snapshot(session, viewer, after=True)
        require(current["revision"] > old["revision"] and current["projection"] != old["projection"]
                and current["roster"] == old["roster"],
                "stale projection or changed roster")
        events = history(session, viewer, old, current, view)
        check_events(events, viewer, old, current, view, units)


class PrivateParser(argparse.ArgumentParser):
    def error(self, message):
        raise SystemExit("Expected --prepare or --verify and a private receipt path.")


def main(argv=None):
    parser = PrivateParser(description=__doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args(argv)
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(r"p4fresh-[0-9a-f]{32}\.json", path.name)
            and path.parent == LOCAL == LOCAL.resolve() and path.resolve() == path, "invalid private receipt path")
    for key in TOKENS.values():
        token = os.environ.get(key, "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        require(not path.exists(), "receipt already exists")
        saved = prepare()
        with path.open("x", encoding="utf-8") as stream:
            json.dump(saved, stream, allow_nan=False)
        print("Recorded both initial player views. A's first choice is unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both histories confirm setup, A's Normal Move, B unchanged, 1 CP each and two reserve choices.")


def run(argv=None):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, IndexError,
            EOFError, getpass.GetPassWarning, RuntimeError, OverflowError) as error:
        raise SystemExit(f"P4 fresh match failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
