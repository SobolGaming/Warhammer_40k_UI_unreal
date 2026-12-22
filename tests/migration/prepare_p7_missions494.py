"""Check delayed secondary missions on dedicated Core 49.4.0 at 127.0.0.1:19159.

--prepare creates two disposable games. Never resume or retry a command.
--verify needs only the delayed spectator credential and performs only GETs.
Keep the absolute .local receipt private.
"""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

audit = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p7_watch494.py"))))
core, wire, WATCH = audit.core, audit.wire, audit.WATCH
ORDER = (core.A, core.B)
SETUP_ROLES = (core.ADMIN, *ORDER)
SESSION = "session-" + audit.PREFIX + r"[0-9a-f]{32}"
RECEIPT = r"p7missions494-[0-9a-f]{32}\.json"
HIDDEN, RELEASED = 3, 4  # Setup steps in the audit, never viewer revisions.


def require(condition, reason):
    if not condition:
        raise SystemExit(f"P7 delayed missions failed - {reason}")


def checkpoint(session, step):
    # The audit checks two identical projections around metadata, including
    # viewer, build, revision, cursor, hash, redactions, choices and scoring.
    require(step in (HIDDEN, RELEASED), "unexpected setup boundary")
    frame = audit.snapshot(session, ORDER, WATCH, step)
    view = frame.view
    setup_step = audit.SELECT if step == HIDDEN else "declare_battle_formations"
    require(frame.revision > 0 and view["current_setup_step"] == setup_step
            and type(view["battle_round"]) is int and view["battle_round"] == 0
            and view["active_player_id"] is None and view["current_battle_phase"] is None,
            "wrong delayed setup boundary")
    if step == RELEASED:
        cards = sorted(view["public_secondary_mission_card_states"], key=lambda row: row["secondary_mission_id"])
        expected = [dict(player_id=core.A, mode="fixed", status="active", hidden=False, battle_round=1,
                         secondary_mission_id=mission, selection_payload=None, source_result_id=None,
                         discarded_result_id=None, scored_transaction_id=None)
                    for mission in ("assassination", "bring-it-down")]
        require(audit.digest(cards) == audit.digest(expected), "unexpected released card data")
    # Do not retain projections, event cursors, credentials or private player state.
    return {WATCH: dict(revision=frame.revision, digest=frame.fingerprint)}


def start(*, release):
    session, revision = audit.create(ORDER)
    wire.command(session, core.ADMIN, revision, dict(submission_kind="start_session"), prefix=audit.PREFIX)
    for step, (actor, kind, option) in enumerate((
        (core.A, audit.SELECT, core.FIXED),
        (core.B, audit.SELECT, "tactical"),
        (core.A, audit.RESERVE, audit.COMPLETE),
    ), 1):
        frame = audit.snapshot(session, ORDER, actor, step)
        pending = frame.view["pending_decision"]
        ids = [row["option_id"] for row in pending["options"]]
        require(pending["actor_id"] == actor and pending["decision_type"] == kind
                and all(audit.text(key) for key in ids) and len(set(ids)) == len(ids) and option in ids,
                "missing or ambiguous setup choice")
        if step == HIDDEN:
            hidden = checkpoint(session, HIDDEN)
            if not release:
                return session, hidden
        wire.command(session, actor, frame.revision, dict(submission_kind="finite_option", option_id=option),
                     pending["request_id"], prefix=audit.PREFIX)
    # Confirm the next deployment offer belongs to B. Leave it unanswered.
    audit.snapshot(session, ORDER, core.B, RELEASED)
    released = checkpoint(session, RELEASED)
    require(released[WATCH]["revision"] > hidden[WATCH]["revision"], "delayed viewer did not advance")
    return session, released


def prepare():
    hidden_session, hidden = start(release=False)
    session, released = start(release=True)
    require(session != hidden_session, "expected two fresh games")
    return dict(version=wire.VERSION, build=wire.BUILD, session_id=session, baseline=released,
                hidden_session_id=hidden_session, hidden_baseline=hidden)


def unique_fields(items):
    row = dict(items)
    require(len(row) == len(items), "duplicate receipt field")
    return row


def verify(saved):
    require(set(saved) == {"version", "build", "session_id", "baseline", "hidden_session_id", "hidden_baseline"}
            and saved["version"] == wire.VERSION and saved["build"] == wire.BUILD
            and saved["session_id"] != saved["hidden_session_id"]
            and all(re.fullmatch(SESSION, saved[field]) for field in ("session_id", "hidden_session_id")),
            "invalid receipt identity")
    for baseline in (saved["hidden_baseline"], saved["baseline"]):
        require(set(baseline) == {WATCH}, "invalid receipt viewer")
        row = baseline[WATCH]
        require(set(row) == {"revision", "digest"} and type(row["revision"]) is int
                and 0 < row["revision"] < 2**53 and re.fullmatch(wire.SHA, row["digest"]),
                "invalid receipt checkpoint")
    require(checkpoint(saved["hidden_session_id"], HIDDEN) == saved["hidden_baseline"]
            and checkpoint(saved["session_id"], RELEASED) == saved["baseline"],
            "delayed projection or metadata changed")


class Arguments(argparse.ArgumentParser):
    def error(self, message):
        raise SystemExit("Expected --prepare or --verify and a private receipt path.")


def run():
    parser = Arguments(description=__doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(RECEIPT, path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path,
            "invalid private receipt path")
    if args.verify:
        require(all(core.TOKENS[role] not in os.environ for role in SETUP_ROLES),
                "verification requires spectator isolation")
    roles = (WATCH,) if args.verify else (*SETUP_ROLES, WATCH)
    credentials = [os.environ.get(core.TOKENS[actor], "") for actor in roles]
    require(len(set(credentials)) == len(roles)
            and all(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token) for token in credentials),
            "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            saved = prepare()
            json.dump(saved, stream)
    else:
        require(path.is_file() and path.stat().st_size <= 4096, "missing or oversized receipt")
        saved = json.loads(path.read_bytes(), object_pairs_hook=unique_fields)
        verify(saved)
    print(f"PASS - hidden delayed revision {saved['hidden_baseline'][WATCH]['revision']}, "
          f"released delayed revision {saved['baseline'][WATCH]['revision']}")


def main():
    try:
        run()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P7 delayed missions failed - {type(error).__name__}") from None


if __name__ == "__main__":
    main()
