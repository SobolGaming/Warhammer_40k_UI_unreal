"""A's first Tactical draw on disposable Core 49.4.0 at 127.0.0.1:19159.

--prepare stops at the two-card offer. Draw once as A in Unreal and leave
the next decision unanswered. --verify only reads player views and events.
Keep .local/p5tactical494-<32 lowercase hex>.json private. Never retry setup.
"""

import http.client
import json
import os
import re
import runpy
import sys
from pathlib import Path
from types import SimpleNamespace

ow = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_ow494.py"))))
core, digest = ow.core, ow.digest
A, B = PLAYERS = ow.PLAYERS
PREFIX = "p5tactical494-"
VARIABLE = "WH_P5TACTICAL494_DISPOSABLE_SESSION"
SELECT = "select_secondary_missions"
DRAW = "draw_tactical_secondary_missions"
SHUFFLE = "tactical_secondary_when_drawn_shuffled"
SCHEMA = "decision-request-view-v6-viewer-identities"
HIDDEN = dict(schema_version=SCHEMA, request_id="hidden-request", decision_type="hidden_decision", actor_id=None,
              payload=dict(secret=True, hidden=True), options=[], is_parameterized=False, interaction=None)
TITLES = {title.lower().replace("'", "").replace(" ", "-"): title for title in (
    "A Grievous Blow", "A Tempting Target", "Assassination", "Beacon", "Behind Enemy Lines",
    "Bring It Down", "Burden of Trust", "Centre Ground", "Cleanse", "Defend Stronghold",
    "Display of Might", "Engage on All Fronts", "Forward Position", "No Prisoners", "Outflank",
    "Overwhelming Force", "Plunder", "Secure No Man's Land",
)}


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Tactical draw failed - {reason}")


def snapshot(session, viewer):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    ow.metadata(meta, session, viewer)
    request, status = view["pending_decision"], meta["lifecycle_status"]
    require(type(revision) is int and revision == meta["session_revision"] and revision > 0
            and view["game_id"] == meta["game_id"] and view["viewer_player_id"] == viewer
            and view["projection_state_hash"] == meta["projection_state_hash"]
            and view["stage"] == status["stage"] == "battle" and view["current_setup_step"] is None
            and view["current_battle_phase"] == "command" and view["active_player_id"] == A
            and type(view["battle_round"]) is int and view["battle_round"] == 1
            and status["status_kind"] == "waiting_for_decision" and isinstance(request, dict)
            and request["schema_version"] == SCHEMA and request["decision_type"] == status["decision_type"]
            and request["actor_id"] == status["actor_id"], "inconsistent Command projection")
    if request["decision_type"] == "hidden_decision":
        require(digest(request) == digest(HIDDEN) and status["pending_request_id"] is None
                and status["message"] is status["payload"] is view["pending_proposal"] is None
                and view["nested_interaction_requests"] == [], "invalid hidden decision")
    else:
        require(request["request_id"].strip() and request["request_id"] == status["pending_request_id"]
                and request["request_id"] != "hidden-request" and request["decision_type"].strip()
                and request["actor_id"] in PLAYERS, "unbound decision")
    require(view["public_stratagem_use_records"] == [], "unexpected stratagem use")
    cp, vp = view["public_command_point_ledgers"], view["public_victory_point_ledgers"]
    for rows, key, value in ((cp, "command_points", 1), (vp, "victory_points", 0)):
        require(len(rows) == 2 and {r["player_id"] for r in rows} == set(PLAYERS)
                and all(type(r[key]) is int and r[key] == value for r in rows), "unexpected points")
    fixed, active = public_cards(view, viewer)
    models = view["battlefield_view"]["authoritative"]["models_by_id"]
    row = dict(viewer=viewer, revision=revision, cursor=meta["event_cursor"], request=request["request_id"],
               decision=digest(ow.decision(request)), unchanged=digest([models, cp, vp, fixed]))
    return row, view, active


def public_cards(view, viewer):
    choices = [dict(player_id=A, selected=True, hidden=False, mode="tactical", fixed_mission_ids=[]),
               dict(player_id=B, selected=True, hidden=False, mode="fixed",
                    fixed_mission_ids=["assassination", "bring_it_down"])]
    require(digest(sorted(view["public_secondary_mission_choices"], key=lambda c: c["player_id"])) == digest(choices),
            "unexpected mission choices")
    fixed, active = {}, {}
    for card in view["public_secondary_mission_card_states"]:
        owner = card["player_id"]
        require(card["hidden"] is False and (viewer == owner or card["selection_payload"] is None), "unrevealed card")
        key = card_id(card, owner)
        require(key not in (active if owner == A else fixed), "duplicate card")
        if owner == A:
            active[key] = card["source_result_id"]
        else:
            fixed[key] = card
    require(set(fixed) == {"assassination", "bring-it-down"}, "unexpected Fixed inventory")
    return fixed, active


def card_id(card, owner):
    key, source = card["secondary_mission_id"], card["source_result_id"]
    require(owner in PLAYERS and card["player_id"] == owner and key in TITLES and card.get("hidden", False) is False
            and card["mode"] == ("tactical" if owner == A else "fixed") and card["status"] == "active"
            and type(card["battle_round"]) is int and card["battle_round"] == 1
            and card["discarded_result_id"] is card["scored_transaction_id"] is None
            and (isinstance(source, str) and source.strip() if owner == A else source is None), "invalid active card")
    return key


def offer(view):
    request = view["pending_decision"]
    payload = dict(battle_round=1, draw_count=2)
    require(request["decision_type"] == DRAW and request["actor_id"] == A and request["is_parameterized"] is False
            and view["pending_proposal"] is None and view["nested_interaction_requests"] == []
            and digest(request["payload"]) == digest(dict(payload, game_id=view["game_id"], phase="command"))
            and len(request["options"]) == 1 and request["options"][0]["option_id"] == "draw"
            and digest(request["options"][0]["payload"]) == digest(payload), "expected A's first two-card draw")
    ui = request["interaction"]
    limits, variants = ui["constraints"], ui["submission_variants"]
    require(ui["schema_version"] == "interaction-descriptor-v2-variants" and ui["submission_kind"] == "finite"
            and ui["proposal_kind"] is None and ui["selected_entity_ids"] == []
            and limits["candidate_option_ids"] == ["draw"] and limits["entity_kinds"] == []
            and limits["submission_schema_ref"] == "finite-submission.schema.json"
            and all(type(limits[k]) is int and limits[k] == 1 for k in ("minimum_selections", "maximum_selections"))
            and len(variants) == 1 and variants[0]["variant_id"] == "finite_option"
            and variants[0]["proposal_schema_ref"] is limits["proposal_schema_ref"] is None
            and variants[0]["interaction_kind"] == ui["interaction_kind"] == "confirmation"
            and variants[0]["required_inputs"] == ui["required_inputs"] == ["selected_option"], "wrong draw interaction")


def prepare():
    # This isolated run_path instance keeps ow.start's session prefix, fixture,
    # fresh secure seed and deployment. Stop immediately after prebattle.
    steps = ow.p4.normal.STEPS
    require(ow.VERSION == "49.4.0" and steps[:2] == ((A, SELECT, core.FIXED), (B, SELECT, core.FIXED))
            and steps[-1] == (B, "select_prebattle_action", "complete_prebattle_actions")
            and all(kind not in (DRAW, "select_movement_unit") for _, kind, _ in steps), "unexpected setup route")
    ow.p4.STEPS = ((A, SELECT, "tactical"), *steps[1:])
    session, scouts = ow.start()
    baseline = {}
    for viewer in PLAYERS:
        row, view, active = snapshot(session, viewer)
        require(not active, "already holding cards")
        ow.p4.normal.check_board(view, scouts, after=False, picked=False)
        offer(view)
        baseline[viewer] = row
    return dict(session_id=session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)


def check_history(events, old, view, active):
    viewer, request = old["viewer"], view["pending_decision"]
    hidden = request["decision_type"] == "hidden_decision"
    kinds = ["decision_recorded", "tactical_secondary_missions_drawn"]
    # Automatic mandatory shuffles are visible only to A. The other player
    # also gets no decision_requested event for a secret next choice.
    shuffled = viewer == A and len(events) > 2 and events[2]["event_type"] == SHUFFLE
    if shuffled:
        kinds.append(SHUFFLE)
    if not hidden:
        kinds.append("decision_requested")
    require([e["event_type"] for e in events] == kinds and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() for e in events), "expected one draw and no further answers")
    record, drawn = events[0]["payload"], events[1]["payload"]
    issued, result = record["request"], record["result"]
    source = result["result_id"]
    expected = dict(request_id=old["request"], decision_type=DRAW, actor_id=A, result_id=source,
                    selected_option_id="draw", payload=dict(battle_round=1, draw_count=2))
    require(record["record_id"].strip() and source.strip() and digest(issued) == old["decision"]
            and issued["decision_type"] == DRAW and issued["actor_id"] == A
            and issued["request_id"] == old["request"] and digest(result) == digest(expected), "wrong draw result")
    turn = dict(game_id=view["game_id"], player_id=A, phase="command", battle_round=1)
    cards = drawn["secondary_mission_card_states"]
    initial = {card_id(c, A): c for c in cards}
    require(digest(drawn) == digest(dict(turn, draw_count=2, secondary_mission_card_states=cards))
            and len(cards) == len(initial) == len(active) == 2
            and all(c["source_result_id"] == source and c["selection_payload"] is None for c in cards),
            "unbound draw or wrong card count")
    expected_cards = {key: source for key in initial}
    if shuffled:
        change = events[2]["payload"]
        removed, replacement = change["secondary_mission_id"], change["result_id"]
        fresh = change["drawn_secondary_mission_card_states"]
        require(removed == "defend-stronghold" and removed in initial and len(fresh) == 1
                and replacement.strip() and replacement != source and fresh[0]["source_result_id"] == replacement
                and card_id(fresh[0], A) not in initial and fresh[0]["selection_payload"] is None
                and digest(change) == digest(dict(turn, active_player_id=A, mandatory=True, hidden=True,
                    action="shuffle", result_id=replacement, secondary_mission_id=removed,
                    secondary_mission_card_state=initial[removed], drawn_secondary_mission_card_states=fresh)),
                "unbound mandatory shuffle")
        del expected_cards[removed]
        expected_cards[fresh[0]["secondary_mission_id"]] = replacement
    require((viewer == B or active == expected_cards)
            and all((key in initial) == (origin == source) for key, origin in active.items()), "wrong active cards")
    if hidden:
        followup = "hidden"
    else:
        secret = request["payload"].get("secret", False)
        require(request["decision_type"] != DRAW and request["request_id"] != old["request"]
                and digest(events[-1]["payload"]) == digest(ow.decision(request))
                and (secret is False or (secret is True and request["actor_id"] == viewer)), "wrong follow-up")
        followup = "secret" if secret else (request["decision_type"], request["actor_id"])
    return sorted(initial), sorted(active), followup


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(ow.SESSION, session)
            and os.environ.get(VARIABLE, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong session or receipt")
    for viewer in PLAYERS:
        old = baseline[viewer]
        require(set(old) == {"viewer", "revision", "cursor", "request", "decision", "unchanged"}
                and old["viewer"] == viewer and type(old["revision"]) is int and old["revision"] > 0
                and old["request"].strip() and old["cursor"].strip() and len(old["cursor"]) <= 2048
                and all(re.fullmatch(ow.SHA, old[k]) for k in ("decision", "unchanged")), "invalid player receipt")
    observed = {}
    for viewer in PLAYERS:
        old = baseline[viewer]
        row, view, active = snapshot(session, viewer)
        require(row["revision"] > old["revision"] and row["unchanged"] == old["unchanged"],
                "stale projection or changed models, points or Fixed cards")
        events = ow.multi.viewer_events(session, viewer, old, row, view)
        observed[viewer] = check_history(events, old, view, active)
    a, b = observed[A][2], observed[B][2]
    require(observed[A][:2] == observed[B][:2]
            and ((isinstance(a, tuple) and a == b) or {a, b} == {"hidden", "secret"}), "inconsistent public histories")
    return tuple(TITLES[key] for key in observed[A][1])


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    require(len(args) == 2 and args[0] in ("--prepare", "--verify"), "expected a mode and a path")
    preparing = args[0] == "--prepare"
    path = Path(args[1])
    require(path.is_absolute() and re.fullmatch(PREFIX + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected private receipt")
    actors = (core.ADMIN, *PLAYERS) if preparing else PLAYERS
    tokens = [os.environ.get(core.TOKENS[p], "") for p in actors]
    require(len(set(tokens)) == len(actors) and all(re.fullmatch(r"[!-~]{1,256}", t) for t in tokens), "invalid credentials")
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Draw two Tactical missions once as A. Leave the next decision unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        first, second = verify(json.loads(path.read_bytes()))
        print(f"PASS - both histories confirm one draw. A holds {first} and {second}. Unchanged 1 CP and 0 VP each.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Tactical draw failed - {type(error).__name__}") from None
