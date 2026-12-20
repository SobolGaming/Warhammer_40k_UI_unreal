"""Inspect A's two reserve arrival methods on disposable 49.4.0 at 127.0.0.1:19159.

--prepare <path> stops at A's unanswered round-two placement. Never retry setup.
--verify <path> only reads A and B. Leave both methods unsubmitted. Keep the
absolute .local/p4method494-<32 lowercase hex>.json receipt private.
"""

import http.client
import json
import os
import re
import runpy
import secrets
import sys
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from typing import NamedTuple
from urllib.parse import urlencode

root = next(p for p in Path(__file__).resolve().parents if (p / "WarhammerClient.uproject").is_file())
helpers = root / "tests/migration"
old = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_ingress.py")))
scout = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_scout_reserve.py")))
ow = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p5_ow494.py")))
core, digest = ow.core, ow.digest
A, B = PLAYERS = ow.PLAYERS
VARIABLE = "WH_P4METHOD494_DISPOSABLE_SESSION"
UNIT = scout.RESERVE
MOVE = "select_movement_action"
SOURCE = "gw-11e-core-rules:movement-phase:move-units-step"
ACTION = dict(movement_phase_action="ingress", unit_instance_id=UNIT, unit_location="strategic_reserves",
              reserve_kind="strategic_reserves", reserve_origin="declare_battle_formations")
PLACEMENT = "submit_placement_proposal"
PROPOSAL = "strategic_reserves_placement"
SCHEMA = "proposal-payload.schema.json#/$defs/generic_placement"
EVENTS = ["decision_recorded", "reinforcement_unit_selected", "decision_requested", "placement_proposal_requested"]


class ReserveFixture(NamedTuple):
    game_prefix: str
    prefix: str
    count: int
    kinds: tuple[str, ...]

    @property
    def session_pattern(self):
        return "session-" + self.game_prefix + r"[0-9a-f]{32}"


DUAL = ReserveFixture("dual494-", "p4method494-", 3, ("deep_strike", "strategic_reserves"))
SQUAD = ReserveFixture("squad494-", "p4squad494-", 5, ("strategic_reserves",))


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 reserve method failed - {reason}")


def creation_payload(fixture=DUAL):
    # The pinned Scout helper checks the fixture, points and roster and replaces
    # the published seed with 32 secure bytes. Keep its reserve selection ID.
    body = scout.creation_payload()
    config = body["config"]
    a, b = config["army_muster_requests"]
    infantry, replacement, deep = a["unit_selections"]
    require(a["army_id"] + ":" + replacement["unit_selection_id"] == UNIT == old.VEHICLE
            and a["army_id"] + ":" + deep["unit_selection_id"] == old.DEEP
            and b["army_id"] + ":" + deep["unit_selection_id"] == old.B_DEEP
            and replacement == dict(infantry, unit_selection_id=replacement["unit_selection_id"])
            and replacement["model_profile_selections"][0]["model_count"] == SQUAD.count
            and deep["model_profile_selections"][0]["model_count"] == DUAL.count
            and len(b["unit_selections"]) == 1, "unexpected roster fixture")
    # The Scout helper already supplies the five-model infantry squad.
    if fixture == DUAL:
        a["unit_selections"][1] = dict(deepcopy(deep), unit_selection_id=replacement["unit_selection_id"])
    else:
        require(fixture == SQUAD, "unexpected reserve fixture")
    b["unit_selections"] = [deepcopy(deep)]
    config["game_id"] = fixture.game_prefix + secrets.token_hex(16)
    return body


def metadata(session, viewer, revision, view):
    meta = core.request(viewer, f"/sessions/{session}")
    ow.metadata(meta, session, viewer)
    status, request = meta["lifecycle_status"], view["pending_decision"]
    require(type(revision) is int and revision == meta["session_revision"] and view["game_id"] == meta["game_id"]
            and view["viewer_player_id"] == viewer and view["viewer_role"] == "player"
            and view["projection_state_hash"] == meta["projection_state_hash"]
            and status["stage"] == view["stage"] and status["status_kind"] == "waiting_for_decision"
            and status["actor_id"] == request["actor_id"] and status["decision_type"] == request["decision_type"]
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and status["pending_request_id"] == request["request_id"] and request["request_id"].strip(),
            "wrong player, revision or pending decision")
    return meta


def start(fixture=DUAL):
    body = creation_payload(fixture)
    session = "session-" + body["config"]["game_id"]
    created = core.request(core.ADMIN, "/sessions", body, expected=201)
    ow.metadata(created, session, core.ADMIN, "created")
    require(created["session_revision"] == 0, "unexpected creation revision")
    ow.command(session, core.ADMIN, 0, dict(submission_kind="start_session"), prefix=fixture.prefix)
    remaining = {A: ["declare_strategic_reserves:" + UNIT, "declare_deep_strike:" + old.DEEP],
                 B: ["declare_deep_strike:" + old.B_DEEP]}
    deployed = False
    for _ in range(48):
        actor, revision, view, request = old.current(session)
        metadata(session, actor, revision, view)
        key, kind = request["request_id"], request["decision_type"]
        if view["stage"] == "battle" and view["battle_round"] == 2:
            require(deployed and actor == view["active_player_id"] == A and view["current_battle_phase"] == "movement"
                    and kind == "select_movement_unit", "expected A's round-two unit selection")
            option = old.choose(request, (UNIT,))
            require(option["payload"]["unit_instance_id"] == UNIT
                    and option["payload"]["unit_location"] == "strategic_reserves", "wrong reserve unit")
            ow.command(session, actor, revision, dict(submission_kind="finite_option", option_id=option["option_id"]),
                       key, prefix=fixture.prefix)
            return session
        if kind == "submit_deployment_placement":
            proposal = view["pending_proposal"]
            require(view["stage"] == "setup" and actor == A and not deployed and not any(remaining.values())
                    and request["is_parameterized"] is True and proposal["game_id"] == view["game_id"]
                    and proposal["request_id"] == key and digest(proposal) == digest(request["payload"]["proposal_request"]),
                    "unexpected deployment")
            ow.command(session, actor, revision, old.setup.placement(actor, proposal), key, prefix=fixture.prefix)
            deployed = True
            continue
        if kind == "select_reserve_declaration":
            require(view["stage"] == "setup" and not deployed, "unexpected declaration timing")
            choices = remaining[actor]
            option = old.choose(request, choices or ("complete_reserve_declarations",))
            if choices:
                choices.remove(option["option_id"])
        else:
            require(view["stage"] == "setup" or (deployed and view["stage"] == "battle" and view["battle_round"] == 1),
                    "unexpected stage")
            if kind == "select_movement_unit":
                choices = (old.setup.UNITS[A], old.DEEP, UNIT) if actor == A else (old.B_DEEP,)
                option = old.choose(request, choices)
            else:
                require(kind in old.OPTIONS, "unexpected setup or round-one request")
                option = old.choose(request, (old.OPTIONS[kind],))
        ow.command(session, actor, revision, dict(submission_kind="finite_option", option_id=option["option_id"]),
                   key, prefix=fixture.prefix)
    raise SystemExit("P4 reserve method failed - decision limit reached")


def board(view, fixture=DUAL):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(len(rows) == 11 + fixture.count, "unexpected battlefield inventory")
    for actor, unit, count, kind in ((A, old.setup.UNITS[A], 5, None), (A, UNIT, fixture.count, "strategic_reserves"),
                                     (A, old.DEEP, 3, "deep_strike"), (B, old.B_DEEP, 3, "deep_strike")):
        group = {k: r for k, r in rows.items() if r["owner_player_id"] == actor and r["unit_instance_id"] == unit}
        require(len(group) == count and all(
            r["entity_kind"] == "model" and r["model_instance_id"] == k and r["rules_unit_instance_id"] == unit
            and r["geometry"]["support_shape"]["kind"] == "circle" and r["state_context"]["reserve_kind"] == kind
            and r["state_context"]["transport_unit_instance_id"] is None
            and ((r["state"] == "placed" and r["pose"] is not None) if kind is None else
                 (r["state"] == "reserves" and r["pose"] is None)) for k, r in group.items()), "wrong model state")
    return sorted(k for k, r in rows.items() if r["unit_instance_id"] == UNIT)


def turn(view):
    return dict(game_id=view["game_id"], phase="movement", active_player_id=A, battle_round=2)


def ingress(view):
    request = view["pending_decision"]
    option = old.choose(request, ("ingress",))
    require(request["decision_type"] == MOVE and view["pending_proposal"] is None
            and digest(request["payload"]) == digest(dict(turn(view), source_rule_id=SOURCE, unit_instance_id=UNIT))
            and {o["option_id"] for o in request["options"]} == {"ingress", "remain_stationary"}
            and digest(option["payload"]) == digest(ACTION), "expected an ordinary uncommitted Ingress")
    return option["option_id"]


def offer(view, members, fixture=DUAL):
    request, proposal = view["pending_decision"], view["pending_proposal"]
    require(request["decision_type"] == PLACEMENT and request["is_parameterized"] is True
            and [o["option_id"] for o in request["options"]] == [ow.SUBMIT]
            and request["options"][0]["payload"] == dict(submission_kind="parameterized")
            and digest(request["payload"]) == digest(dict(proposal_request=proposal))
            and proposal["request_id"] == request["request_id"] != proposal["source_decision_request_id"]
            and proposal["source_decision_request_id"].strip() and proposal["source_decision_result_id"].strip()
            and re.fullmatch(ow.SHA, proposal["spatial_context_hash"])
            and proposal["actor_id"] == A and proposal["decision_type"] == PLACEMENT
            and proposal["game_id"] == view["game_id"] and type(proposal["battle_round"]) is int
            and proposal["battle_round"] == 2 and proposal["phase"] == "movement"
            and proposal["unit_instance_id"] == UNIT and proposal["movement_phase_action"] is None
            and proposal["proposal_kind"] == PROPOSAL and proposal["placement_kinds"] == list(fixture.kinds),
            "wrong placement identity, copies or methods")
    ctx = proposal["context"]
    reserve = ctx["reserve_state"]
    require(set(ctx) == {"step", "component_unit_instance_ids", "model_instance_ids", "reserve_state"}
            and ctx["step"] == "move_units" and ctx["component_unit_instance_ids"] == [UNIT]
            and len(members) == fixture.count and ctx["model_instance_ids"] == members and reserve["unit_instance_id"] == UNIT
            and reserve["player_id"] == A and reserve["reserve_kind"] == "strategic_reserves"
            and reserve["reserve_origin"] == reserve["declared_during_step"] == "declare_battle_formations"
            and reserve["source_rule_ids"] == ["strategic_reserves"] and reserve["status"] == "in_reserves"
            and reserve["embarked_unit_instance_ids"] == [] and reserve["large_model_exception_used"] is False
            and all(reserve[k] is None for k in ("required_arrival_placement_kind", "required_arrival_battle_round",
                                                 "required_arrival_phase", "required_arrival_source_rule_id",
                                                 "arrived_phase", "arrived_battle_round")), "wrong reserve context")
    ui = request["interaction"]
    limits, variants = ui["constraints"], ui["submission_variants"]
    require(ui["schema_version"] == "interaction-descriptor-v2-variants" and ui["submission_kind"] == "parameterized"
            and ui["proposal_kind"] == PROPOSAL and ui["selected_entity_ids"] == [UNIT]
            and limits["candidate_option_ids"] == [ow.SUBMIT] and limits["entity_kinds"] == ["unit", "model"]
            and limits["placement_kinds"] == list(fixture.kinds) and limits["must_preserve_coherency"] is True
            and limits["exact_model_count"] is limits["minimum_selections"] is limits["maximum_selections"] is None
            and limits["submission_schema_ref"] == "parameterized-submission.schema.json"
            and len(variants) == 1 and variants[0]["variant_id"] == PROPOSAL
            and variants[0]["interaction_kind"] == ui["interaction_kind"] == "multi_model_placement"
            and variants[0]["required_inputs"] == ui["required_inputs"] == ["model_poses"]
            and variants[0]["proposal_schema_ref"] == limits["proposal_schema_ref"] == SCHEMA,
            "wrong reserve placement interaction")


def snapshot(session, viewer, *, before=False, fixture=DUAL):
    revision, view = core.projection(session, viewer)
    meta = metadata(session, viewer, revision, view)
    request = view["pending_decision"]
    require(revision > 0 and view["stage"] == "battle" and type(view["battle_round"]) is int
            and view["battle_round"] == 2 and view["current_battle_phase"] == "movement"
            and view["current_setup_step"] is None and request["actor_id"] == view["active_player_id"] == A
            and view["nested_interaction_requests"] == [] and view["public_stratagem_use_records"] == [],
            "expected A's second Movement phase")
    members = board(view, fixture)
    if before:
        ingress(view)
    else:
        offer(view, members, fixture)
    unchanged = [view["battlefield_view"]["authoritative"]["models_by_id"], view["public_command_point_ledgers"],
                 view["public_victory_point_ledgers"]]
    row = dict(viewer=viewer, revision=revision, cursor=meta["event_cursor"], request=request["request_id"],
               decision=digest(ow.decision(request)), projection=digest(view), unchanged=digest(unchanged))
    return row, view


def history(session, viewer, before, row, view):
    # This command produces four visible events. A later inspection produces
    # none. Read the complete delta from this player's original opaque cursor.
    query = urlencode(dict(cursor=before["cursor"], limit=len(EVENTS)))
    page = core.request(viewer, f"/sessions/{session}/events?{query}")
    events = page["events"]
    require(page["schema_version"] == "event-delta-v6-viewer-identities" and page["visibility_role"] == "player"
            and page["session_id"] == session and page["game_id"] == view["game_id"]
            and page["supplied_cursor"] == before["cursor"] and page["next_cursor"] == row["cursor"]
            and page["projection_state_hash"] == view["projection_state_hash"]
            and type(page["from_revision"]) is int and page["from_revision"] == before["revision"]
            and type(page["to_revision"]) is int and page["to_revision"] == row["revision"]
            and page["command_id"] is None and page["has_more"] is page["resync_required"] is False
            and page["resync_reason"] is None and isinstance(events, list)
            and len(events) == row["revision"] - before["revision"]
            and all(type(e["sequence_number"]) is int and e["sequence_number"] == n
                    for n, e in enumerate(events, before["revision"] + 1)), "invalid or incomplete player history")
    return events


def check_history(events, before, view, fixture=DUAL):
    require([e["event_type"] for e in events] == EVENTS and len({e["event_id"] for e in events}) == len(EVENTS)
            and all(e["event_id"].strip() for e in events), "expected one Ingress and an unanswered placement")
    record, selected, asked, placed = (e["payload"] for e in events)
    proposal = view["pending_proposal"]
    source, result = proposal["source_decision_request_id"], proposal["source_decision_result_id"]
    answer = dict(actor_id=A, decision_type=MOVE, request_id=source, result_id=result,
                  selected_option_id="ingress", payload=ACTION)
    require(source == before["request"] and digest(record["request"]) == before["decision"]
            and record["record_id"].strip() and digest(record["result"]) == digest(answer), "wrong Ingress record")
    scope = dict(turn(view), step="move_units", unit_instance_id=UNIT)
    choice = dict(scope, request_id=source, result_id=result, selected_move_type="ingress",
                  phase_body_status="reinforcement_unit_selected")
    expected = dict(scope, proposal_kind=PROPOSAL, placement_kinds=list(fixture.kinds), request_id=proposal["request_id"],
                    source_decision_request_id=source, source_decision_result_id=result,
                    spatial_context_hash=proposal["spatial_context_hash"], phase_body_status="placement_proposal_required")
    require(digest(selected) == digest(choice) and digest(asked) == digest(ow.decision(view["pending_decision"]))
            and digest(placed) == digest(expected), "wrong Ingress selection or pending proposal")


def prepare(fixture=DUAL):
    session = start(fixture)
    original = {viewer: snapshot(session, viewer, before=True, fixture=fixture) for viewer in PLAYERS}
    row, view = original[A]
    ow.command(session, A, row["revision"], dict(submission_kind="finite_option", option_id=ingress(view)),
               row["request"], prefix=fixture.prefix)
    baseline = {}
    for viewer in PLAYERS:
        previous, _ = original[viewer]
        row, view = snapshot(session, viewer, fixture=fixture)
        require(row["revision"] > previous["revision"] and row["unchanged"] == previous["unchanged"],
                "stale placement or changed models or points")
        check_history(history(session, viewer, previous, row, view), previous, view, fixture)
        baseline[viewer] = row
    return dict(session_id=session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(DUAL.session_pattern, session)
            and os.environ.get(VARIABLE, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong session or receipt")
    for viewer in PLAYERS:
        previous = baseline[viewer]
        require(set(previous) == {"viewer", "revision", "cursor", "request", "decision", "projection", "unchanged"}
                and previous["viewer"] == viewer and type(previous["revision"]) is int and previous["revision"] > 0
                and all(previous[k].strip() and len(previous[k]) <= 2048 for k in ("cursor", "request"))
                and all(re.fullmatch(ow.SHA, previous[k]) for k in ("decision", "projection", "unchanged")),
                "invalid viewer receipt")
    for viewer in PLAYERS:
        previous = baseline[viewer]
        row, view = snapshot(session, viewer)
        require(row == previous, "changed player projection, revision or cursor")
        # Native instrumentation must separately check HTTP dispatch attempts.
        require(history(session, viewer, previous, row, view) == [], "unexpected events")


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    require(len(args) == 2 and args[0] in ("--prepare", "--verify"), "expected a mode and a path")
    preparing = args[0] == "--prepare"
    path = Path(args[1])
    require(path.is_absolute() and re.fullmatch(DUAL.prefix + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected private receipt")
    actors = (core.ADMIN, *PLAYERS) if preparing else PLAYERS
    tokens = [os.environ.get(core.TOKENS[p], "") for p in actors]
    require(len(set(tokens)) == len(actors) and all(re.fullmatch(r"[!-~]{1,256}", t) for t in tokens), "invalid credentials")
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Inspect A's two arrival methods. Leave the placement unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both player histories are unchanged. A still has both arrival methods and all three models in reserve.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 reserve method failed - {type(error).__name__}") from None
