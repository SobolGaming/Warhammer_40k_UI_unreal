"""Observe Unreal's Two Warlords game on Core 49.4.0 at 127.0.0.1:19159.

Use --prepare before A's first choice and --verify at A's unanswered pledge.
Both modes only GET player endpoints. Keep the absolute receipt path private
under .local as p2warlord494-<32 lowercase hex>.json. Public views cannot prove
the origin of the game or the randomness of the private seed. Check those in Unreal.
"""

import getpass
import http.client
import json
import os
import re
import runpy
import warnings
from collections import deque
from pathlib import Path
from types import SimpleNamespace

here = Path(__file__).resolve().parent
fresh = SimpleNamespace(**runpy.run_path(str(here / "prepare_p4_fresh_match.py")))
pledge = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_pledge494.py")))
ow, digest, matches = pledge.ow, fresh.digest, fresh.matches
A, B = PLAYERS = pledge.PLAYERS
LOCAL = fresh.LOCAL
VARIABLE = "WH_P2WARLORD494_DISPOSABLE_SESSION"
RESERVE, COMPLETE = "select_reserve_declaration", "complete_reserve_declarations"
SELECT, DEPLOY = "select_deployment_unit", "deploy_armies"
FORMATIONS = "declare_battle_formations"
RULESET = "da187189f7dadcc49b7681a3d81bdbb37b1587ce8e37ed54eb146f8d40e05465"
CONTEXT = dict(is_attached_rules_unit=False, source_rule_id="core_rules_deploy_armies")
FIXED = dict(mode="fixed", fixed_mission_ids=["assassination", "bring_it_down"])
REVEAL = [dict(FIXED, player_id=p) for p in PLAYERS]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P2 Two Warlords failed - {reason}")


def fields(data, expected, reason):
    require(digest({key: data[key] for key in expected}) == digest(expected), reason)


def check_missions(req, game):
    expected = dict(game_id=game, setup_step=fresh.MISSIONS, secret=True, fixed_choices_required=2)
    require(digest(req["payload"]) == digest(expected)
            and [o["payload"] for o in req["options"] if o["option_id"] == fresh.FIXED] == [FIXED],
            "missing Fixed choice")


def opening(view, status):
    viewer, req = view["viewer_player_id"], view["pending_decision"]
    hidden = viewer == B
    require(status["status_kind"] == "waiting_for_decision" and status["stage"] == view["stage"] == "setup"
            and view["current_setup_step"] == fresh.MISSIONS and view["current_battle_phase"] is None
            and view["active_player_id"] is None and view["pending_proposal"] is None
            and req["schema_version"] == "decision-request-view-v6-viewer-identities"
            and req["is_parameterized"] is False and req["request_id"].strip()
            and req["decision_type"] == status["decision_type"] == ("hidden_decision" if hidden else fresh.MISSIONS)
            and req["actor_id"] == status["actor_id"] == (None if hidden else A)
            and status["pending_request_id"] == (None if hidden else req["request_id"]), "wrong initial decision")
    if hidden:
        require(req["request_id"] == "hidden-request" and req["options"] == [] and req["interaction"] is None
                and digest(req["payload"]) == digest(dict(hidden=True, secret=True))
                and status["message"] is status["payload"] is None, "unredacted choice")
    else:
        check_missions(req, view["game_id"])


def board(view, *, placed, revealed):
    rows, cards = view["battlefield_view"]["authoritative"]["models_by_id"], view["model_display_by_id"]
    require(set(rows) == set(cards) == set(pledge.MODELS.values()), "wrong Warlord inventory")
    for player, model in pledge.MODELS.items():
        row, card = rows[model], cards[model]
        unit = pledge.UNITS[player]
        require(row["state_context"] == dict(reserve_kind=None, transport_unit_instance_id=None),
                "unexpected reserve or transport")
        if not placed:
            require(row["model_instance_id"] == card["model_instance_id"] == model and row["entity_kind"] == "model"
                    and row["owner_player_id"] == player and row["unit_instance_id"] == card["unit_instance_id"] == unit
                    and row["rules_unit_instance_id"] == (unit if revealed or player == view["viewer_player_id"] else None)
                    and row["state"] == "undeployed" and row["pose"] is None and card["datasheet_id"] == "000004077"
                    and card["visible_status"] == "visible"
                    and all(type(card[k]) is int and card[k] == 16 for k in ("starting_wounds", "wounds_remaining")),
                    "wrong undeployed Fulgrim, wounds or placement")
    if placed:
        pledge.check_board(view)
    else:
        vp = [dict(player_id=p, victory_points=0, transactions=[]) for p in PLAYERS]
        require(digest(view["public_victory_point_ledgers"]) == digest(vp)
                and view["public_stratagem_use_records"] == [], "unexpected starting VP or stratagem")
    ledgers = pledge.co.roll.ledger_map(view)
    require(all(row["command_points"] == 0 and row["transactions"] == [] for row in ledgers.values()),
            "unexpected CP before the pledge")


def projection(session, viewer, *, battle_round):
    meta = fresh.get(viewer, f"/sessions/{session}")
    ow.metadata(meta, session, viewer)
    scope = dict(role="player", player_id=viewer, delay_revisions=0, omniscient=False,
                 may_submit_decision=True, may_mutate_lifecycle=False)
    require(meta["terminal_reason"] is None and digest(meta["visibility"]) == digest(scope),
            "wrong session or permissions")
    data = fresh.get(viewer, f"/sessions/{session}/projection")
    view, revision, cursor = data["projection"], meta["session_revision"], meta["event_cursor"]
    require(data["schema_version"] == "session-projection-v10-viewer-identities" and data["session_id"] == session
            and data["visibility_role"] == "player" and data["game_id"] == view["game_id"] == meta["game_id"]
            and type(data["session_revision"]) is int and data["session_revision"] == revision > 0
            and len(cursor) <= 2048 and data["event_cursor"].strip() and len(data["event_cursor"]) <= 2048
            and data["projection_state_hash"] == view["projection_state_hash"] == meta["projection_state_hash"]
            and view["projection_schema"] == "game-view-v14-viewer-identities" and view["viewer_role"] == "player"
            and view["viewer_player_id"] == viewer and view["player_ids"] == list(PLAYERS)
            and type(view["battle_round"]) is int and view["battle_round"] == battle_round
            and view["nested_interaction_requests"] == [], "stale projection, wrong viewer or round")
    return meta, view


def checkpoint(meta, view):
    return dict(viewer=view["viewer_player_id"], revision=meta["session_revision"], cursor=meta["event_cursor"],
                projection=view["projection_state_hash"], decision=digest(fresh.decision(view["pending_decision"])),
                mission=digest(view["mission_setup"]))


def snapshot(session, viewer, *, after):
    meta, view = projection(session, viewer, battle_round=int(after))
    mission, req = view["mission_setup"], view["pending_decision"]
    fields(mission, dict(terrain_layout_id=pledge.LAYOUT, mission_pool_entry_id="mission-" + pledge.LAYOUT,
                         attacker_player_id=A, defender_player_id=B), "wrong mission")
    choices = [dict(choice, selected=True, hidden=False) for choice in REVEAL] if after else []
    require(digest(view["public_secondary_mission_choices"]) == digest(choices), "wrong visible secondaries")
    board(view, placed=after, revealed=after)
    if after:
        require(view["stage"] == "battle" and view["current_setup_step"] is None
                and view["current_battle_phase"] == "command" and view["active_player_id"] == A, "wrong phase")
        pledge.check_quantity(SimpleNamespace(view=view, request=req, meta=meta))
    else:
        opening(view, meta["lifecycle_status"])
    return checkpoint(meta, view), view


def take(queue, kind):
    require(queue and queue[0]["event_type"] == kind, f"expected {kind}")
    return queue.popleft()["payload"]


def source(record):
    return dict(source_decision_record_id=record["record_id"], source_decision_request_id=record["request"]["request_id"],
                source_decision_result_id=record["result"]["result_id"])


def deployment(queue, actor, selection, selected, record, view):
    game, unit, model = view["game_id"], pledge.UNITS[actor], pledge.MODELS[actor]
    req, result = record["request"], record["result"]["payload"]
    proposal = req["payload"]["proposal_request"]
    identity = dict(game_id=game, player_id=actor, setup_step=DEPLOY, ruleset_descriptor_hash=RULESET)
    fields(selection["request"]["payload"], dict(identity, terrain_layout_id=pledge.LAYOUT), "wrong deployment")
    member = dict(identity, unit_instance_id=unit, model_instance_ids=[model], terrain_layout_id=pledge.LAYOUT)
    fields(selection["result"]["payload"], dict(member, submission_kind=SELECT), "wrong deployment unit")
    fields(selected, dict(source(selection), game_id=game, player_id=actor, setup_step=DEPLOY, unit_instance_id=unit,
                          selected_option_id="deploy:" + unit, placement_request_id=req["request_id"]),
           "wrong deployment selection event")
    fields(proposal, dict(member, actor_id=actor, request_id=req["request_id"], decision_type=fresh.PLACE,
                          source_decision_request_id=selection["request"]["request_id"],
                          source_decision_result_id=selection["result"]["result_id"], mission_setup=view["mission_setup"],
                          placement_kind="deployment", proposal_kind="deployment_placement", context=CONTEXT),
           "wrong deployment proposal")
    x, y, angle = pledge.START[actor]
    pose = dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=angle))
    placement = dict(army_id=pledge.ARMY[actor], player_id=actor, unit_instance_id=unit,
                     model_instance_id=model, pose=pose)
    expected = dict(identity, unit_instance_id=unit, proposal_request_id=req["request_id"], placement_kind="deployment",
                    proposal_kind="deployment_placement", model_placements=[placement], context=CONTEXT)
    effect, placed = take(queue, "deployment_unit_placed"), take(queue, "battlefield_models_placed")
    resolution, batch = effect["resolution"], placed["transition_batch"]
    common = dict(game_id=game, setup_step=DEPLOY, battlefield_id=view["battlefield_view"]["battlefield_id"],
                  placement_kind="deployment", placed_model_count=1)
    fields(effect, dict(common, player_id=actor, unit_instance_id=unit, source_decision_record_id=record["record_id"]),
           "wrong deployment effect")
    fields(placed, common, "wrong battlefield placement")
    require(matches(result, expected) and matches(resolution["proposal"], expected)
            and resolution["is_valid"] is True and resolution["violations"] == []
            and digest(batch) == digest(resolution["transition_batch"])
            and len(batch["placements"]) == 1 and batch["removals"] == batch["displacements"] == [],
            "wrong placement, resolution or transition")
    entry = batch["placements"][0]
    require(entry["model_instance_id"] == model and entry["placement_kind"] == "deployment"
            and entry["source_step"] == DEPLOY and matches(entry["pose"], pose), "wrong model transition")


def check_events(events, old, view, *, until_deployment=False):
    # Automatic setup work can appear between these milestones. Both secret
    # decisions and their acknowledgements belong only to the owning viewer.
    tracked = {"decision_requested", "decision_recorded", "secondary_mission_choice_recorded",
               "secondary_missions_revealed", "reserve_declarations_completed", "battle_formations_revealed",
               "deployment_unit_selected", "deployment_unit_placed", "battlefield_models_placed", "battle_started",
               "battle_round_start_faction_rule_requested", "emperors_children_coterie_pledged",
               "command_points_gained", "command_points_spent", "reserve_unit_declared"}
    queue = deque(e for e in events if e["event_type"] in tracked)
    viewer, game = old["viewer"], view["game_id"]
    keys = [view["pending_decision"]["request_id"]]

    def round_start(kind, key):
        notice = take(queue, "battle_round_start_faction_rule_requested")
        expected = dict(game_id=game, actor_id=A, battle_round=1, decision_type=kind, request_id=key)
        require(digest(notice) == digest(expected), "wrong round-start notice")

    def decision(actor, kind, choice, initial=False):
        if initial:
            asked = old["decision"]
        else:
            issued = take(queue, "decision_requested")
            asked = digest(issued)
            if kind == pledge.ORDER:
                round_start(kind, issued["request_id"])
        record = take(queue, "decision_recorded")
        req = record["request"]
        keys.extend([req["request_id"], record["record_id"], record["result"]["result_id"]])
        require(digest(req) == asked and req["decision_type"] == kind
                and pledge.co.fight.distinct([o["option_id"] for o in req["options"]]), "wrong issued request")
        if kind == pledge.ORDER:
            # History contains the raw finite request, without projection-only interaction fields.
            frame = SimpleNamespace(view=view, request=dict(req, is_parameterized=False))
            choice = pledge.sequence_choice(frame)["option_id"]
        options = {o["option_id"]: o["payload"] for o in req["options"]}
        require(choice in options, "missing issued option")
        if choice == fresh.SUBMIT:
            require(options == {fresh.SUBMIT: dict(submission_kind="parameterized")}, "wrong placement option")
            payload = record["result"]["payload"]
        else:
            payload = options[choice]
        pledge.co.fight.choose(record, actor, choice, payload)
        return record

    missions = decision(viewer, fresh.MISSIONS, fresh.FIXED, initial=viewer == A)
    check_missions(missions["request"], game)
    fields(take(queue, "secondary_mission_choice_recorded"), dict(game_id=game, player_id=viewer, fixed_choice_count=2),
           "wrong Fixed selection")
    fields(take(queue, "secondary_missions_revealed"), dict(game_id=game, choices=REVEAL), "wrong Fixed reveal")
    reserve = decision(viewer, RESERVE, COMPLETE)
    req = reserve["request"]
    require(req["payload"]["secret"] is True, "public reserve decision")
    who = dict(game_id=game, player_id=viewer, setup_step=FORMATIONS)
    fields(req["payload"]["reserve_declaration_request"], dict(who, request_id=req["request_id"], actor_id=viewer,
           decision_type=RESERVE, ruleset_descriptor_hash=RULESET), "wrong reserve request")
    fields(reserve["result"]["payload"], dict(who, submission_kind=RESERVE, action_kind=COMPLETE, reserve_kind=None,
           unit_instance_id=None, ruleset_descriptor_hash=RULESET, points_after_declaration=0), "wrong reserve result")
    fields(take(queue, "reserve_declarations_completed"), dict(who, **source(reserve)), "wrong reserve completion")
    fields(take(queue, "battle_formations_revealed"), dict(game_id=game, player_ids=list(PLAYERS), setup_step=FORMATIONS,
           reserve_states=[], transport_cargo_states=[]), "wrong formations")
    if until_deployment:
        issued = take(queue, "decision_requested")
        require(not queue and events[-1]["event_type"] == "decision_requested" and pledge.co.fight.distinct(keys)
                and digest(issued) == digest(fresh.decision(view["pending_decision"])),
                "expected B's first deployment request with no selection or placement")
        return
    for actor in (B, A):
        selection = decision(actor, SELECT, "deploy:" + pledge.UNITS[actor])
        selected = take(queue, "deployment_unit_selected")
        record = decision(actor, fresh.PLACE, fresh.SUBMIT)
        deployment(queue, actor, selection, selected, record, view)
    fields(take(queue, "battle_started"), dict(game_id=game, ruleset_descriptor_hash=RULESET, battle_round=1,
           active_player_id=A, first_battle_phase="command", turn_order=list(PLAYERS)), "wrong battle start")
    decision(A, pledge.ORDER, None)
    require(pledge.co.fight.distinct(keys) and digest(take(queue, "decision_requested")) == digest(
            fresh.decision(view["pending_decision"])), "duplicate identity or stale pledge")
    round_start(pledge.QUANTITY, keys[0])
    require(not queue and [e["event_type"] for e in events[-3:]] == [
                "decision_recorded", "decision_requested", "battle_round_start_faction_rule_requested"],
            "expected an unanswered pledge immediately after sequencing")


def prepare(*, variable=VARIABLE, reader=snapshot):
    session = os.environ.get(variable)
    if session is None:
        with warnings.catch_warnings():
            warnings.simplefilter("error", getpass.GetPassWarning)
            session = getpass.getpass("Disposable Unreal session ID (private): ")
    require(re.fullmatch(fresh.SESSION, session), "expected a disposable Unreal session")
    baseline = {viewer: reader(session, viewer, after=False)[0] for viewer in PLAYERS}
    return dict(session_id=session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)


def verify(saved, *, variable=VARIABLE, reader=snapshot, until_deployment=False):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(fresh.SESSION, session)
            and os.environ.get(variable, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "mismatched receipt")
    hashes = ("decision", "projection", "mission")
    for viewer, old in baseline.items():
        require(set(old) == {"viewer", "revision", "cursor", *hashes} and old["viewer"] == viewer
                and type(old["revision"]) is int and old["revision"] > 0
                and old["cursor"].strip() and len(old["cursor"]) <= 2048
                and all(re.fullmatch(fresh.SHA, old[k]) for k in hashes), "invalid viewer receipt")
    for viewer, old in baseline.items():
        current, view = reader(session, viewer, after=True)
        require(0 < current["revision"] - old["revision"] <= 500 and current["projection"] != old["projection"]
                and current["mission"] == old["mission"], "stale projection or changed mission")
        # Only the original viewer cursor can prove this short interval. Reject
        # expiry, gaps and pagination instead of silently resetting the baseline.
        events = fresh.history(session, viewer, old, current, view)
        check_events(events, old, view, until_deployment=until_deployment)


def main(argv=None, *, fields_reader=None):
    # Keep the two read-only checks on separate receipt and session inputs.
    if fields_reader:
        prefix, variable, reader = "p2fields494", "WH_P2FIELDS494_DISPOSABLE_SESSION", fields_reader
    else:
        prefix, variable, reader = "p2warlord494", VARIABLE, snapshot
    parser = fresh.PrivateParser(description=reader.__doc__ or __doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args(argv)
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(prefix + r"-[0-9a-f]{32}\.json", path.name)
            and path.parent == LOCAL == LOCAL.resolve() and path.resolve() == path, "invalid private receipt path")
    for key in fresh.TOKENS.values():
        token = os.environ.get(key, "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        require(not path.exists(), "receipt already exists")
        saved = prepare(variable=variable, reader=reader)
        with path.open("x", encoding="utf-8") as stream:
            json.dump(saved, stream, allow_nan=False)
        print("Recorded both player views before A's first choice.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()), variable=variable, reader=reader, until_deployment=bool(fields_reader))
        if fields_reader:
            print("PASS - Layout C, four decisions, Fixed missions and no reserves. Both histories end at "
                  "B's unanswered deployment selection with two unplaced Warlords, 16 wounds, 0 CP and 0 VP each.")
        else:
            print("PASS - both histories confirm nine decisions, Fixed missions, no reserves, both Warlords "
                  "at 16 wounds, 0 CP and 0 VP each, and A's unanswered pledge.")


def run(argv=None, *, fields_reader=None):
    try:
        main(argv, fields_reader=fields_reader)
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, IndexError,
            EOFError, getpass.GetPassWarning, RuntimeError, OverflowError) as error:
        raise SystemExit(f"P2 Two Warlords failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
