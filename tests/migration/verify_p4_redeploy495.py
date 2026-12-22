"""Observe a disposable Standard 49.5.0 game on 127.0.0.1:19159 via player GETs.

Use --prepare at A's first redeployment, optionally --after-a before B acts,
then --verify while A's first Scout choice is unanswered. Keep the receipt private.
"""

import getpass
import http.client
import json
import os
import re
import runpy
import sys
import warnings
from pathlib import Path
from types import SimpleNamespace
from urllib.parse import urlencode

# Reuse only the loopback GET transport and viewer-neutral helpers.
fresh = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_fresh_match.py"))))
A, B = PLAYERS = fresh.PLAYERS
SCOUT, DEEP, VEHICLE = fresh.SCOUT, fresh.DEEP, fresh.STRATEGIC
LOCAL, digest, matches = fresh.LOCAL, fresh.digest, fresh.matches
BUILD = "warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326"
CATALOG = dict(catalog_id="phase9a-canonical", source_package_id="data-package:core-v2:phase9a-canonical:0.1.0")
LAYOUT = "take-and-hold-vs-purge-the-foe-layout-3"
MISSION = dict(mission_pack_id="11e-warhammer-event-companion-2026-07", terrain_layout_id=LAYOUT,
               deployment_map_id=LAYOUT + "-deployment")
ABILITY = "datasheet:core-intercessor-like-infantry:ability:setup-smoke-scouts-6"
REDEPLOY, PREBATTLE = "redeploy_units", "resolve_prebattle_actions"
SELECT, NEXT = "select_redeploy_unit", "select_prebattle_action"
PASS = "complete_redeploys"
CURSOR = r"[a-zA-Z0-9_-]{64}"


def require(ok, message):
    if not ok:
        raise SystemExit("P4 RD495 failed - " + message)


def fields(data, expected):
    return matches({key: data[key] for key in expected}, expected)


def board(view):
    # This fixture has one profile per unit. Check positions in issued model order.
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    groups = {}
    for owner, unit, profile, count in (
        (A, SCOUT[A], "core-intercessor-like", 5), (B, SCOUT[B], "core-intercessor-like", 5),
        (A, DEEP, "core-deep-strike-model", 3), (A, VEHICLE, "core-vehicle-monster", 1),
    ):
        members = sorted(key for key, row in rows.items() if row["unit_instance_id"] == unit)
        require(members == [f"{unit}:{profile}:{i:03}" for i in range(1, count + 1)], "wrong Standard members")
        groups[unit] = members
        reserve = unit == VEHICLE
        context = dict(transport_unit_instance_id=None, reserve_kind="strategic_reserves" if reserve else None)
        for key in members:
            row = rows[key]
            require(fields(row, dict(model_instance_id=key, entity_kind="model", rules_unit_instance_id=unit,
                    owner_player_id=owner, state_context=context, state="reserves" if reserve else "placed"))
                    and "split_origin" not in row and (row["pose"] is None) == reserve, "wrong model or reserve")
    require(len(rows) == 14, "unexpected model count")
    scout_y = rows[groups[SCOUT[A]][0]]["pose"]["position"]["y_inches"]
    require(scout_y in (44, 50), "unexpected A Scout start")
    deep_y = 44 if scout_y == 50 else 50
    for unit, x, y, angle in ((SCOUT[B], 3, 3, 180), (SCOUT[A], 2, scout_y, 0), (DEEP, 2, deep_y, 0)):
        for i, key in enumerate(groups[unit]):
            position = dict(x_inches=x + 1.8 * (i // 3), y_inches=y + 1.8 * (i % 3), z_inches=0)
            require(matches(rows[key]["pose"], dict(position=position, facing_degrees=angle)), "wrong ground pose")
    return digest(rows), groups


def offer(request, game, rules, groups, index):
    # Index 0 and 1 are the public A and B offers. Index 2 must remain unanswered.
    scout = index == 2
    actor = (A, B, A)[index]
    step, kind = (PREBATTLE, NEXT) if scout else (REDEPLOY, SELECT)
    complete = "complete_prebattle_actions" if scout else PASS
    action = "scout_move" if scout else "redeploy"
    unit = SCOUT[actor]
    members = groups[unit]
    base = dict(game_id=game, setup_step=step, player_id=actor, ruleset_descriptor_hash=rules)
    done = dict(base, submission_kind=kind, action_kind=complete)
    other = dict(base, **MISSION, submission_kind=kind, action_kind=action, unit_instance_id=unit,
                 is_attached_rules_unit=False, component_unit_instance_ids=[unit], model_instance_ids=members,
                 deployment_zone_ids=[LAYOUT + ("-attacker" if actor == A else "-defender")],
                 source_rule_id="core_rules:scouts" if scout else "core_rules:redeploy",
                 proposal_kind="scout_move" if scout else "redeploy_placement", scout_distance_inches=6,
                 scout_ability_instances=[dict(model_instance_id=m, distance_inches=6, source_id=ABILITY)
                                          for m in members])
    options = [dict(option_id=complete, label="Complete Pre-battle Actions" if scout else "Complete Redeploys",
                    payload=done),
               dict(option_id=action + ":" + unit, label=f"Scout Move {unit} (6 inches)" if scout else f"Redeploy {unit}",
                    payload=other)]
    key = request["request_id"]
    require(re.fullmatch("view-request-" + fresh.SHA, key)
            and matches(request, dict(request_id=key, actor_id=actor, decision_type=kind, payload=base, options=options)),
            "unexpected finite request, alias or option")
    return done


def snapshot(session, viewer, index):
    game = session.removeprefix("session-")
    meta = fresh.get(viewer, f"/sessions/{session}")
    scope = dict(role="player", player_id=viewer, delay_revisions=0, omniscient=False,
                 may_submit_decision=True, may_mutate_lifecycle=False)
    rules, revision, cursor = meta["ruleset_descriptor_hash"], meta["session_revision"], meta["event_cursor"]
    require(fields(meta, dict(CATALOG, schema_version="session-metadata-v47-contract", server_contract_version="49.5.0",
            engine_build_id=BUILD, session_id=session, game_id=game, session_state="active", terminal_reason=None,
            visibility=scope)) and type(revision) is int and revision > 0 and re.fullmatch(CURSOR, cursor)
            and re.fullmatch(fresh.SHA, rules) and re.fullmatch(fresh.SHA, meta["source_hash"]),
            "unexpected session, viewer or Core")
    data = fresh.get(viewer, f"/sessions/{session}/projection")
    view = data["projection"]
    projection = view["projection_state_hash"]
    scout = index == 2
    require(re.fullmatch(fresh.SHA, projection) and projection == meta["projection_state_hash"]
            and type(data["session_revision"]) is int and fields(data, dict(session_id=session, game_id=game,
            visibility_role="player", schema_version="session-projection-v10-viewer-identities",
            session_revision=revision, event_cursor=cursor, projection_state_hash=projection))
            and fields(view["rules_catalog"], dict(CATALOG, source_hash=meta["source_hash"]))
            and fields(view["mission_setup"], MISSION) and type(view["battle_round"]) is int
            and fields(view, dict(projection_schema="game-view-v14-viewer-identities", viewer_player_id=viewer,
            viewer_role="player", game_id=game, player_ids=list(PLAYERS), stage="setup", battle_round=0,
            current_setup_step=PREBATTLE if scout else REDEPLOY, current_battle_phase=None, active_player_id=None,
            pending_proposal=None, nested_interaction_requests=[], public_stratagem_use_records=[])),
            "wrong setup stage, player or stale projection")
    require(matches(view["public_secondary_mission_choices"], [
        dict(player_id=A, selected=True, hidden=False, mode="tactical", fixed_mission_ids=[]),
        dict(player_id=B, selected=True, hidden=False, mode="fixed", fixed_mission_ids=["bring_it_down", "cleanse"]),
    ]), "unexpected public missions")
    for name in ("command", "victory"):
        key = name + "_points"
        ledgers = view[f"public_{name}_point_ledgers"]
        require([row["player_id"] for row in ledgers] == list(PLAYERS)
                and all(type(row[key]) is int and row[key] == 0 and row["transactions"] == [] for row in ledgers),
                "expected zero points and no transactions")
    poses, groups = board(view)
    pending = view["pending_decision"]
    request = fresh.decision(pending)
    offer(request, game, rules, groups, index)
    status = dict(actor_id=request["actor_id"], decision_type=request["decision_type"], stage="setup",
                  status_kind="waiting_for_decision", pending_request_id=request["request_id"], message=None, payload=None)
    ids = [o["option_id"] for o in request["options"]]
    interaction = pending["interaction"]
    refs = [] if scout else [dict(reference_kind="decision_option", reference_id=key) for key in ids]
    require(matches(meta["lifecycle_status"], status)
            and matches(pending, dict(request, schema_version="decision-request-view-v6-viewer-identities",
                        is_parameterized=False, interaction=interaction))
            and fields(interaction, dict(interaction_kind="finite_option_list" if scout else "entity_selection",
                       submission_kind="finite", proposal_kind=None, selected_entity_ids=[]))
            and interaction["constraints"]["candidate_option_ids"] == ids
            and fields(view["battlefield_view"]["interaction"], dict(request_id=request["request_id"],
                       selected_or_acting_entity_ids=[], legal_candidate_refs=refs)), "mismatched pending offer")
    row = dict(viewer=viewer, revision=revision, cursor=cursor, projection=projection, board=poses,
               decision=digest(request), rules=rules, source=meta["source_hash"])
    return row, request, groups


def history(session, old, current, pending, groups, count):
    game = session.removeprefix("session-")
    viewer = old["viewer"]
    query = urlencode(dict(cursor=old["cursor"], limit=500))
    delta = fresh.get(viewer, f"/sessions/{session}/events?{query}")
    events = delta["events"]
    expected = dict(schema_version="event-delta-v6-viewer-identities", session_id=session, game_id=game,
                    visibility_role="player", from_revision=old["revision"], to_revision=current["revision"],
                    projection_state_hash=current["projection"], supplied_cursor=old["cursor"],
                    next_cursor=current["cursor"], has_more=False, resync_required=False, resync_reason=None,
                    command_id=None)
    limits = ("retention_limit", "revision_retention_limit")
    require(set(delta) == {*expected, "events", *limits}
            and all(type(delta[key]) is int and delta[key] > 0 for key in limits)
            and fields(delta, expected) and type(delta["from_revision"]) is type(delta["to_revision"]) is int
            and isinstance(events, list) and len(events) == current["revision"] - old["revision"]
            and len(events) == (3 if count == 1 else 8), "incomplete or stale history")
    seen = set()

    def unique(key, family):
        require(re.fullmatch(f"view-{family}-" + fresh.SHA, key) and key not in seen, "missing or repeated viewer alias")
        seen.add(key)

    stream = iter(enumerate(events, old["revision"] + 1))

    def take(kind):
        number, event = next(stream)
        unique(event["event_id"], "event")
        require(set(event) == {"sequence_number", "event_id", "event_type", "payload"}
                and type(event["sequence_number"]) is int and event["sequence_number"] == number
                and event["event_type"] == kind, "unexpected public event or sequence")
        return event["payload"]

    issued = old["decision"]
    for index, actor in enumerate(PLAYERS[:count]):
        record = take("decision_recorded")
        request, result = record["request"], record["result"]
        selected = offer(request, game, old["rules"], groups, index)
        unique(request["request_id"], "request")
        unique(record["record_id"], "record")
        unique(result["result_id"], "result")
        require(set(record) == {"record_id", "request", "result"} and digest(request) == issued
                and matches(result, dict(request_id=request["request_id"], result_id=result["result_id"],
                            actor_id=actor, decision_type=SELECT, selected_option_id=PASS, payload=selected)),
                "completion did not match the issued choice")
        require(matches(take("prebattle_redeploys_completed"),
                        dict(game_id=game, setup_step=REDEPLOY, player_id=actor)), "missing completion effect")
        if actor == B:
            for step, following in ((REDEPLOY, "determine_first_turn"), ("determine_first_turn", PREBATTLE)):
                effect = take("setup_step_completed")
                require(type(effect["battle_round"]) is int and matches(effect, dict(game_id=game, stage="setup",
                        step=step, next_setup_step=following, battle_round=0, active_player_id=None, battle_phase=None)),
                        "unexpected setup transition")
        issued = digest(take("decision_requested"))
    unique(pending["request_id"], "request")
    require(issued == digest(pending) and next(stream, None) is None, "next choice changed or was answered")


def prepare():
    with warnings.catch_warnings():
        warnings.simplefilter("error", getpass.GetPassWarning)
        session = getpass.getpass("Disposable Unreal session ID (hidden) ")
    require(re.fullmatch(fresh.SESSION, session), "expected a disposable Unreal session")
    baseline = {viewer: snapshot(session, viewer, 0)[0] for viewer in PLAYERS}
    require(baseline[A]["board"] == baseline[B]["board"], "players disagree on the deployed board")
    return dict(session_id=session, baseline=baseline)


def verify(saved, count):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "baseline"} and re.fullmatch(fresh.SESSION, session)
            and set(baseline) == set(PLAYERS) and type(count) is int and count in (1, 2), "invalid receipt")
    hashes = ("board", "decision", "rules", "projection", "source")
    for viewer in PLAYERS:
        old = baseline[viewer]
        require(set(old) == {"viewer", "revision", "cursor", *hashes} and old["viewer"] == viewer
                and type(old["revision"]) is int and old["revision"] > 0 and re.fullmatch(CURSOR, old["cursor"])
                and all(re.fullmatch(fresh.SHA, old[key]) for key in hashes), "invalid player receipt")
    require(baseline[A]["board"] == baseline[B]["board"], "inconsistent receipt")
    for viewer in PLAYERS:
        old = baseline[viewer]
        row, pending, groups = snapshot(session, viewer, count)
        require(row["revision"] > old["revision"] and row["cursor"] != old["cursor"]
                and row["projection"] != old["projection"]
                and all(row[key] == old[key] for key in ("board", "rules", "source")), "unchanged view or altered board")
        history(session, old, row, pending, groups, count)


def run(argv):
    try:
        require(len(argv) == 2 and argv[0] in ("--prepare", "--after-a", "--verify"),
                "supply --prepare, --after-a or --verify and the private receipt path")
        path = Path(argv[1])
        require(path.is_absolute() and re.fullmatch(r"p4rd495-[a-f0-9]{32}\.json", path.name)
                and path.parent == LOCAL == LOCAL.resolve() and path.resolve() == path, "invalid private receipt path")
        for name in fresh.TOKENS.values():
            token = os.environ.get(name, "")
            require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid player credentials")
        if argv[0] == "--prepare":
            require(not path.exists(), "receipt already exists")
            saved = prepare()
            with path.open("x", encoding="utf-8") as stream:
                json.dump(saved, stream, allow_nan=False)
            print("Recorded both deployed boards at A's first redeployment.")
        else:
            require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
            after_a = argv[0] == "--after-a"
            verify(json.loads(path.read_bytes()), 1 if after_a else 2)
            print("Both histories confirm A completed redeployment. B has yet to choose." if after_a else
                  "PASS - both histories confirm A then B completed redeployment, 13 unchanged poses, "
                  "the reserved vehicle, zero CP and VP each and A's unanswered first Scout choice.")
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, IndexError, AttributeError,
            EOFError, getpass.GetPassWarning, RuntimeError, OverflowError, StopIteration) as error:
        raise SystemExit("P4 RD495 failed - " + type(error).__name__) from None


if __name__ == "__main__":
    run(sys.argv[1:])
