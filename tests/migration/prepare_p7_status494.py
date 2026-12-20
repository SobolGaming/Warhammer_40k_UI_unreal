"""Check two delayed setup views on dedicated Core 49.4.0 at 127.0.0.1:19159.

--prepare starts two disposable games and answers the first two secondary
choices in one. --verify makes reads only. Keep the receipt private.
Never resume preparation or retry a command.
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

wire = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_ow494.py"))))
core, setup = wire.core, wire.p4.setup
PREFIX = "p7status494-"
WATCH = "delayed_spectator"
READERS = (core.A, core.B, WATCH)
# This run_path instance owns its own role map. Only the metadata GET uses WATCH.
core.TOKENS[WATCH] = "WH_CORE_SPECTATOR_TOKEN"
SESSION = r"session-p7status494-[0-9a-f]{32}"
SHA = r"[0-9a-f]{64}"
METADATA_FIELDS = {
    "schema_version", "session_id", "game_id", "session_state", "session_revision", "ruleset_id",
    "ruleset_descriptor_hash", "rules_overlay_ids", "catalog_id", "source_package_id", "source_hash",
    "projection_state_hash", "event_cursor", "lifecycle_status", "terminal_reason", "created_at",
    "last_activity_at", "visibility", "server_contract_version", "engine_version", "engine_build_id",
}


def require(condition, reason):
    if not condition:
        raise SystemExit(f"P7 watch failed - {reason}")


def checkpoint(revision, data):
    require(type(revision) is int and 0 <= revision < 2**53
            and re.fullmatch(SHA, data["projection_state_hash"]), "invalid revision or projection hash")
    # Detect a change anywhere, including one that leaves the reported hash intact.
    encoded = json.dumps(data, sort_keys=True, allow_nan=False).encode()
    return dict(revision=revision, digest=hashlib.sha256(encoded).hexdigest())


def snapshot(session, state):
    require(re.fullmatch(SESSION, session) and state in ("created", "active"), "wrong watch session")
    game = session.removeprefix("session-")
    meta = core.request(WATCH, f"/sessions/{session}")
    require(set(meta) == METADATA_FIELDS and meta["schema_version"] == "session-metadata-v47-contract"
            and meta["server_contract_version"] == wire.VERSION and meta["engine_build_id"] == wire.BUILD
            and meta["session_id"] == session and meta["game_id"] == game and meta["session_state"] == state
            and meta["last_activity_at"] is None and meta["terminal_reason"] is None
            and 0 < len(meta["event_cursor"]) <= 2048 and meta["event_cursor"].strip(),
            "wrong delayed metadata or build")
    scope = meta["visibility"]
    require(set(scope) == {"role", "player_id", "delay_revisions", "may_mutate_lifecycle",
                           "may_submit_decision", "omniscient"}
            and scope["role"] == WATCH and scope["player_id"] is None
            and type(scope["delay_revisions"]) is int and scope["delay_revisions"] == 1
            and scope["may_submit_decision"] is False and scope["may_mutate_lifecycle"] is False
            and scope["omniscient"] is False, "wrong spectator scope")
    status = dict(stage="setup", status_kind="advanced", actor_id=None, pending_request_id=None,
                  decision_type=None, message=None, payload=None)
    if state == "active":
        status.update(status_kind="waiting_for_decision", decision_type="hidden_decision")
    require(meta["lifecycle_status"] == status, "unexpected delayed setup status")
    baseline = {WATCH: checkpoint(meta["session_revision"], meta)}
    for player in (core.A, core.B):
        revision, view = core.projection(session, player)
        require(view["game_id"] == game and view["stage"] == "setup"
                and view["player_ids"] == [core.A, core.B], "wrong player game or stage")
        if player == core.A:
            # Check the actual player stopping point independently of the delayed state.
            step = 0 if state == "created" else 2
            setup.check_offer(view, *core.STEPS[step])
        baseline[player] = checkpoint(revision, view)
    return baseline


def start(steps):
    # The creation bytes are shared with 49.3. All identities and command
    # receipts are checked by the existing 49.4 transport helper.
    require(steps in ((), core.STEPS[:2]), "unexpected setup steps")
    raw = (core.ROOT / "Content/RuntimeData/Core" / core.PIN / "session-create.json").read_bytes()
    require(hashlib.sha256(raw).hexdigest() == core.FIXTURE_SHA256, "creation fixture changed")
    payload = json.loads(raw)
    game = PREFIX + secrets.token_hex(16)
    session = "session-" + game
    payload["config"].update(game_id=game, private_rng_seed=secrets.token_hex(32))
    created = core.request(core.ADMIN, "/sessions", payload, expected=201)
    wire.metadata(created, session, core.ADMIN, "created")
    require(created["session_revision"] == 0, "unexpected creation revision")
    wire.command(session, core.ADMIN, created["session_revision"], dict(submission_kind="start_session"), prefix=PREFIX)
    for actor, decision, option in steps:
        revision, view = core.projection(session, actor)
        request_id = setup.check_offer(view, actor, decision, option)
        require(view["game_id"] == game and view["stage"] == "setup" and type(revision) is int
                and 0 <= revision < 2**53 and request_id.strip()
                and view["pending_decision"]["schema_version"] == "decision-request-view-v6-viewer-identities",
                "unexpected setup choice")
        wire.command(session, actor, revision, dict(submission_kind="finite_option", option_id=option),
                     request_id, prefix=PREFIX)
    return session


def prepare():
    created = start(())
    active = start(core.STEPS[:2])
    require(created != active, "expected two fresh games")
    return dict(session_id=active, created_session_id=created, version=wire.VERSION, build=wire.BUILD,
                baseline=snapshot(active, "active"), created_baseline=snapshot(created, "created"))


def verify(saved):
    require(set(saved) == {"session_id", "created_session_id", "baseline", "created_baseline", "version", "build"}
            and saved["version"] == wire.VERSION and saved["build"] == wire.BUILD
            and saved["session_id"] != saved["created_session_id"]
            and all(re.fullmatch(SESSION, saved[key]) for key in ("session_id", "created_session_id")),
            "invalid receipt sessions")
    for baseline in (saved["baseline"], saved["created_baseline"]):
        require(set(baseline) == set(READERS)
                and all(set(row) == {"revision", "digest"} and type(row["revision"]) is int
                        and 0 <= row["revision"] < 2**53 and re.fullmatch(SHA, row["digest"])
                        for row in baseline.values()), "invalid receipt baseline")
    require(snapshot(saved["session_id"], "active") == saved["baseline"]
            and snapshot(saved["created_session_id"], "created") == saved["created_baseline"],
            "a player projection, delayed metadata or viewer revision changed")


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(r"p7status494-[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path,
            "expected private watch receipt")
    for actor in (READERS if args.verify else (core.ADMIN, *READERS)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            saved = prepare()
            json.dump(saved, stream)
    else:
        require(path.is_file() and path.stat().st_size <= 4096, "missing or oversized receipt")
        saved = json.loads(path.read_bytes())
        verify(saved)
    print(f"PASS - delayed created setup revision {saved['created_baseline'][WATCH]['revision']}, "
          f"active setup revision {saved['baseline'][WATCH]['revision']}")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P7 watch failed - {type(error).__name__}") from None
