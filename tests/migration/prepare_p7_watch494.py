"""Audit two disposable 49.4.0 games on dedicated 127.0.0.1:19159.

Run only via Test-DelayedSecondary494.ps1. No receipts, retries or command
recovery. Both games stop at the first unanswered deployment selection.
"""

import argparse
import hashlib
import http.client
import json
import os
import re
import runpy
import secrets
from pathlib import Path
from types import SimpleNamespace
from urllib.parse import urlencode


# Each run_path instance has an isolated role map. Only audit GETs use WATCH.
helpers = Path(__file__).resolve().parent
wire = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p5_ow494.py")))
core, digest = wire.core, wire.digest
A, B, WATCH = core.A, core.B, "delayed_spectator"
READERS = (A, B, WATCH)
core.TOKENS[WATCH] = "WH_CORE_SPECTATOR_TOKEN"
PREFIX = "p7watch494-"
SELECT = "select_secondary_missions"
RESERVE = "select_reserve_declaration"
COMPLETE = "complete_reserve_declarations"
DEPLOY = "select_deployment_unit"
REVEAL = "secondary_missions_revealed"
HIDDEN = dict(schema_version="decision-request-view-v6-viewer-identities", request_id="hidden-request",
              decision_type="hidden_decision", actor_id=None, payload=dict(secret=True, hidden=True),
              options=[], is_parameterized=False, interaction=None)
PRIVATE = ("assassination", "bring_it_down", "bring-it-down", "cleanse", "fixed_mission_ids",
           "secondary_mission_id", "tactical_secondary", '"fixed"', '"tactical"', "fixed_choice_count",
           "mode_recorded", "secondary_mission_choice_recorded", REVEAL)
META_FIELDS = {
    "schema_version", "session_id", "game_id", "session_state", "session_revision", "ruleset_id",
    "ruleset_descriptor_hash", "rules_overlay_ids", "catalog_id", "source_package_id", "source_hash",
    "projection_state_hash", "event_cursor", "lifecycle_status", "terminal_reason", "created_at",
    "last_activity_at", "visibility", "server_contract_version", "engine_version", "engine_build_id",
}
COMMON = {"session_id", "game_id", "visibility_role", "schema_version", "projection_state_hash",
          "retention_limit", "revision_retention_limit"}
PROJECTION_FIELDS = COMMON | {"session_revision", "projection", "event_cursor"}
DELTA_FIELDS = COMMON | {"from_revision", "to_revision", "supplied_cursor", "next_cursor", "has_more",
                         "resync_required", "resync_reason", "command_id", "events"}


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P7 delayed secondary check failed - {reason}")


def text(value):
    return isinstance(value, str) and 0 < len(value) <= 2048 and value.strip() == value


def no_secondary_details(data):
    encoded = json.dumps(data, sort_keys=True, allow_nan=False).lower()
    require(not any(token in encoded for token in PRIVATE), "premature secondary disclosure")


def create(order):
    require(order in ((A, B), (B, A)), "invalid test order")
    raw = (core.ROOT / "Content/RuntimeData/Core" / core.PIN / "session-create.json").read_bytes()
    require(hashlib.sha256(raw).hexdigest() == core.FIXTURE_SHA256, "creation fixture mismatch")
    body = json.loads(raw)
    config = body["config"]
    armies = config["army_muster_requests"]
    require(config["player_ids"] == config["turn_order"] == [A, B]
            and [army["player_id"] for army in armies] == [A, B], "unexpected fixture order")
    if order == (B, A):
        # Keep each army and both mission roles bound to their original players.
        config["player_ids"].reverse()
        config["turn_order"].reverse()
        armies.reverse()
    game = PREFIX + secrets.token_hex(16)
    session = "session-" + game
    config.update(game_id=game, private_rng_seed=secrets.token_hex(32))
    reply = core.request(core.ADMIN, "/sessions", body, expected=201)
    wire.metadata(reply, session, core.ADMIN, "created")
    require(reply["session_revision"] == 0, "unexpected starting revision")
    return session, reply["session_revision"]


def visible_step(viewer, step):
    # Core selects the preceding distinct public boundary. The first private
    # answer does not by itself move the spectator past the created snapshot.
    return (0, 0, 0, 2, 3)[step] if viewer == WATCH else step


def expected_choices(order):
    return [dict(player_id=order[0], mode="fixed", fixed_mission_ids=["assassination", "bring_it_down"]),
            dict(player_id=order[1], mode="tactical", fixed_mission_ids=[])]


def check_choices(view, order, viewer, boundary):
    first = order[0]
    choices = view["public_secondary_mission_choices"]
    cards = view["public_secondary_mission_card_states"]
    visible = boundary >= 3 or (boundary == 2 and viewer == first)
    expected = []
    if visible:
        count = 2 if boundary >= 3 else 1
        expected = [dict(row, hidden=False, selected=True) for row in expected_choices(order)[:count]]
    elif boundary == 2:
        expected = [dict(player_id=first, hidden=True, selected=True)]
    # Core sorts choices by player ID independently of the order of selection.
    require(isinstance(choices, list) and digest(sorted(choices, key=lambda row: row["player_id"]))
            == digest(sorted(expected, key=lambda row: row["player_id"])), "wrong secondary choices")
    if visible:
        require(isinstance(cards, list) and len(cards) == 2
                and {c["secondary_mission_id"] for c in cards} == {"assassination", "bring-it-down"}
                and all(c["player_id"] == first and c["hidden"] is False and c["mode"] == "fixed"
                        and c["status"] == "active" and c["selection_payload"] is None for c in cards),
                "wrong public fixed cards")
    else:
        require(cards == [], "hidden fixed cards disclosed")
    ledgers = view["public_victory_point_ledgers"]
    require(len(ledgers) == 2 and {row["player_id"] for row in ledgers} == {A, B}
            and all(type(row["victory_points"]) is int and row["victory_points"] == 0
                    and row["transactions"] == [] for row in ledgers), "unexpected setup scoring")


def check_pending(view, status, order, viewer, boundary):
    pending = view["pending_decision"]
    require(view["pending_proposal"] is None and view["nested_interaction_requests"] == [],
            "unexpected proposal or nested interaction")
    expected = dict(stage="setup", status_kind="advanced", decision_type=None, actor_id=None,
                    pending_request_id=None, message=None, payload=None)
    if not boundary:
        require(pending is None, "pending request before start")
    else:
        expected["status_kind"] = "waiting_for_decision"
        actor, kind = ((order[0], SELECT), (order[1], SELECT), (A, RESERVE), (B, DEPLOY))[boundary - 1]
        if actor != viewer and kind != DEPLOY:
            require(digest(pending) == digest(HIDDEN), "invalid hidden decision")
            expected["decision_type"] = "hidden_decision"
        else:
            require(pending["schema_version"] == HIDDEN["schema_version"] and pending["actor_id"] == actor
                    and pending["decision_type"] == kind and pending["is_parameterized"] is False
                    and text(pending["request_id"]) and pending["request_id"] != HIDDEN["request_id"]
                    and isinstance(pending["options"], list) and pending["options"], "unexpected finite decision")
            expected.update(actor_id=actor, decision_type=kind, pending_request_id=pending["request_id"])
    require(status == expected, "inconsistent lifecycle visibility")


def snapshot(session, order, viewer, step):
    boundary = visible_step(viewer, step)
    role = WATCH if viewer == WATCH else "player"
    player = None if viewer == WATCH else viewer
    base = f"/sessions/{session}"
    envelope = core.request(viewer, base + "/projection")
    meta = core.request(viewer, base)
    resumed = core.request(viewer, base + "/projection")
    game = session.removeprefix("session-")
    scope = dict(role=role, player_id=player, delay_revisions=int(viewer == WATCH),
                 may_submit_decision=viewer != WATCH, may_mutate_lifecycle=False, omniscient=False)
    revision, anchor, cursor = meta["session_revision"], meta["projection_state_hash"], meta["event_cursor"]
    require(set(meta) == META_FIELDS and meta["schema_version"] == "session-metadata-v47-contract"
            and meta["server_contract_version"] == wire.VERSION and meta["engine_build_id"] == wire.BUILD
            and meta["session_id"] == session and meta["game_id"] == game
            and meta["session_state"] == ("active" if boundary else "created")
            and meta["last_activity_at"] is None and meta["terminal_reason"] is None
            and digest(meta["visibility"]) == digest(scope) and text(cursor)
            and type(revision) is int and 0 <= revision < 2**53 and re.fullmatch(wire.SHA, anchor),
            "wrong metadata identity, scope or version")
    view = envelope["projection"]
    require(set(envelope) == PROJECTION_FIELDS and envelope["schema_version"] == "session-projection-v10-viewer-identities"
            and envelope["session_id"] == session and envelope["game_id"] == view["game_id"] == game
            and envelope["visibility_role"] == view["viewer_role"] == role and view["viewer_player_id"] == player
            and view["projection_schema"] == "game-view-v14-viewer-identities" and view["player_ids"] == list(order)
            and view["stage"] == "setup" and type(envelope["session_revision"]) is int
            and envelope["session_revision"] == revision and envelope["event_cursor"] == cursor
            and envelope["projection_state_hash"] == view["projection_state_hash"] == anchor
            and digest(envelope) == digest(resumed), "mixed or unstable viewer snapshots")
    check_pending(view, meta["lifecycle_status"], order, viewer, boundary)
    check_choices(view, order, viewer, boundary)
    if viewer == WATCH and boundary < 3:
        no_secondary_details([envelope, meta])
    return SimpleNamespace(session=session, game=game, viewer=viewer, role=role, revision=revision,
                           anchor=anchor, cursor=cursor, view=view, fingerprint=digest([envelope, meta]))


def page(before, after):
    require(before.viewer == after.viewer and before.session == after.session, "cross-viewer cursor")
    query = urlencode(dict(cursor=before.cursor, limit=500))
    delta = core.request(after.viewer, f"/sessions/{after.session}/events?{query}")
    events = delta["events"]
    # Each interval is small enough for one complete page, including the empty
    # polling control from the latest projection cursor. No gaps or resync.
    require(set(delta) == DELTA_FIELDS and delta["schema_version"] == "event-delta-v6-viewer-identities"
            and delta["visibility_role"] == after.role and delta["session_id"] == after.session
            and delta["game_id"] == after.game and delta["supplied_cursor"] == before.cursor
            and delta["next_cursor"] == after.cursor and delta["projection_state_hash"] == after.anchor
            and type(delta["from_revision"]) is int and delta["from_revision"] == before.revision
            and type(delta["to_revision"]) is int and delta["to_revision"] == after.revision
            and delta["has_more"] is False and delta["resync_required"] is False
            and delta["resync_reason"] is None and delta["command_id"] is None
            and isinstance(events, list) and len(events) == after.revision - before.revision
            and all(set(event) == {"event_type", "event_id", "payload", "sequence_number"}
                    and text(event["event_id"]) and text(event["event_type"])
                    and type(event["sequence_number"]) is int and event["sequence_number"] == number
                    for number, event in enumerate(events, before.revision + 1)),
            "inconsistent event history")
    return events


def history(order, step, before, after, events):
    first, second = order
    viewer = after.viewer
    if viewer == second and step in (1, 2):
        # The second player may see the available options in their own
        # request. Other events must not expose the first player's choice.
        no_secondary_details([event for event in events if event["event_type"] != "decision_requested"])
    if viewer == WATCH and step < 4:
        no_secondary_details(events)
    if viewer == WATCH and step in (1, 2):
        require(before.fingerprint == after.fingerprint and not events, "early observer advance")
    reveals, choices, requested, recorded = [], [], [], []
    for event in events:
        kind, payload = event["event_type"], event["payload"]
        if kind == REVEAL:
            reveals.append(payload)
        if kind == "secondary_mission_choice_recorded":
            require(payload["player_id"] == viewer and payload["game_id"] == after.game
                    and payload["setup_step"] == SELECT and payload["mode_recorded"] is True
                    and payload["fixed_choice_count"] == (2 if viewer == first else 0),
                    "another player's private choice record")
            choices.append(viewer)
        if kind not in ("decision_requested", "decision_recorded"):
            continue
        request = payload if kind == "decision_requested" else payload["request"]
        require(request["decision_type"] != "hidden_decision", "hidden placeholder in event stream")
        if request["decision_type"] not in (SELECT, RESERVE):
            continue
        require(viewer in (A, B) and request["actor_id"] == viewer, "private decision in another history")
        if kind == "decision_requested":
            require(request["request_id"] == after.view["pending_decision"]["request_id"], "unmatched request")
            requested.append(request["decision_type"])
        else:
            result, issued = payload["result"], before.view["pending_decision"]
            option = COMPLETE if request["decision_type"] == RESERVE else (core.FIXED if viewer == first else "tactical")
            require(request["request_id"] == issued["request_id"] == result["request_id"]
                    and request["decision_type"] == issued["decision_type"] == result["decision_type"]
                    and result["actor_id"] == viewer
                    and result["selected_option_id"] == option, "unmatched private submission")
            recorded.append(request["decision_type"])
    # Each issued secret decision appears once in its own history and never
    # becomes a public request or record when the choices are revealed.
    actor, decision = ((first, SELECT), (second, SELECT), (A, RESERVE), (None, None))[step - 1]
    prior_actor, prior_kind = ((None, None), (first, SELECT), (second, SELECT), (A, RESERVE))[step - 1]
    require(requested == ([decision] if viewer == actor else [])
            and recorded == ([prior_kind] if viewer == prior_actor else [])
            and choices == ([viewer] if viewer == prior_actor and prior_kind == SELECT else []),
            "missing or repeated private decision event")
    reveal_step = 4 if viewer == WATCH else 3
    require(len(reveals) == int(step == reveal_step), "early, missing or repeated reveal")
    if reveals:
        row = reveals[0]
        require(row["game_id"] == after.game and row["setup_step"] == SELECT
                and sorted(row["choices"], key=lambda item: item["player_id"])
                == sorted(expected_choices(order), key=lambda item: item["player_id"])
                and after.anchor != before.anchor, "incorrect public reveal")


def read_all(session, order, step, previous):
    current = {}
    for viewer in READERS:
        frame = snapshot(session, order, viewer, step)
        frame.event_digests = []
        if step:
            before = previous[viewer]
            events = page(before, frame)
            history(order, step, before, frame, events)
            frame.event_digests = before.event_digests + [digest(event) for event in events]
        require(page(frame, frame) == [], "events after current cursor")
        current[viewer] = frame
    return current


def audit(order):
    session, revision = create(order)
    initial = read_all(session, order, 0, {})
    wire.command(session, core.ADMIN, revision, dict(submission_kind="start_session"), prefix=PREFIX)
    current = read_all(session, order, 1, initial)
    for step, (actor, decision, option) in enumerate((
        (order[0], SELECT, core.FIXED), (order[1], SELECT, "tactical"), (A, RESERVE, COMPLETE),
    ), 2):
        frame = current[actor]
        request = frame.view["pending_decision"]
        ids = [row["option_id"] for row in request["options"]]
        require(frame.viewer == actor == request["actor_id"] and request["decision_type"] == decision
                and ids.count(option) == 1, "required option missing or ambiguous")
        wire.command(session, actor, frame.revision, dict(submission_kind="finite_option", option_id=option),
                     request["request_id"], prefix=PREFIX)
        current = read_all(session, order, step, current)
    # Re-read each viewer's history from creation after reveal. Previously
    # omitted secret requests must stay omitted, including at earlier offsets.
    for viewer in READERS:
        events = page(initial[viewer], current[viewer])
        require([digest(event) for event in events] == current[viewer].event_digests
                and len({event["event_id"] for event in events}) == len(events),
                "changed or repeated history after reveal")
    return session


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--probe", action="store_true", required=True)
    parser.parse_args()
    credentials = [os.environ.get(core.TOKENS[actor], "") for actor in (core.ADMIN, *READERS)]
    require(len(set(credentials)) == 4 and all(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token)
                                              for token in credentials), "invalid test credentials")
    first = audit((A, B))
    require(audit((B, A)) != first, "games were not distinct")
    print("PASS - Core 49.4.0 delayed secondary setup in both orders, three independent viewer histories per game")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, AttributeError, ValueError, KeyError, TypeError, IndexError,
            OverflowError, RecursionError, RuntimeError) as error:
        raise SystemExit(f"P7 delayed secondary check failed - {type(error).__name__}") from None
