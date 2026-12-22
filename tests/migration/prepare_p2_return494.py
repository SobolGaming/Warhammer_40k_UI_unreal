"""Observe Return to Start on disposable Core 49.4.0 at 127.0.0.1:19159.

Use the same absolute .local/p2return494-<32 lowercase hex>.json path for
--first after ordinary Create, --prepare after Two Warlords and --verify
after reopening. Leave both initial choices unanswered. Keep the receipt
and its .first.json checkpoint private. Only player GETs are issued.
"""

import argparse
import getpass
import http.client
import json
import os
import re
import runpy
import warnings
from pathlib import Path
from types import SimpleNamespace

here = Path(__file__).resolve().parent
standard = SimpleNamespace(**runpy.run_path(str(here / "prepare_p4_fresh_turn494.py")))
warlords = SimpleNamespace(**runpy.run_path(str(here / "prepare_p2_warlord494.py")))
fresh, ow = standard.fresh, standard.ow
LOCAL, PLAYERS = fresh.LOCAL, fresh.PLAYERS
GAMES = {"standard": standard, "warlords": warlords}


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P2 Return to Start failed - {reason}")


def session_id(name):
    session = os.environ.get(GAMES[name].VARIABLE)
    if session is None:
        with warnings.catch_warnings():
            warnings.simplefilter("error", getpass.GetPassWarning)
            session = getpass.getpass(f"Disposable {name} session ID (private): ")
    require(re.fullmatch(fresh.SESSION, session), "invalid Unreal session")
    return session


def disclosures(name, view):
    armies = fresh.ARMY if name == "standard" else warlords.pledge.ARMY
    rows = view["public_army_rosters"]
    require(len(rows) == 2 and {r["player_id"]: r["army_id"] for r in rows} == armies,
            "wrong initial armies")
    for row in rows:
        visible = [] if row["player_id"] == view["viewer_player_id"] else None
        require(row["attachment_declarations"] == row["dedicated_transport_manifests"] == visible,
                "wrong initial formation disclosure")
    require(view["public_secondary_mission_choices"] == view["public_secondary_mission_card_states"] == [],
            "unexpected secondary choice or card")
    request = view["pending_decision"]
    if view["viewer_player_id"] == fresh.B:
        # Both snapshot readers validate the redacted values. Reject extra fields too.
        require(set(request) == {"schema_version", "request_id", "decision_type", "actor_id", "payload",
                                 "options", "is_parameterized", "interaction"} and request["options"] == [],
                "unexpected hidden decision details")
    else:
        ids = [option["option_id"] for option in request["options"]]
        require(request["request_id"] != "hidden-request" and len(set(ids)) == len(ids)
                and all(option.strip() for option in ids), "invalid issued choice identities")


def observe(name, session, baseline=None):
    players = {}
    for viewer in PLAYERS:
        row, view = GAMES[name].snapshot(session, viewer, after=False)[:2]
        disclosures(name, view)
        # Core's state hash and the complete viewer response are independent checks.
        # The cursor is opaque. Poll the saved cursor even if the latest one differs.
        state = dict(viewer=viewer, revision=row["revision"], projection=row["projection"],
                     decision=row["decision"], view=fresh.digest(view))
        if baseline is not None:
            old = baseline[viewer]
            require(old == dict(state, cursor=old["cursor"]), "changed opening projection or request")
            require(not fresh.history(session, viewer, old, row, view), "unexpected player events")
        players[viewer] = dict(state, cursor=row["cursor"])
    return dict(session_id=session, players=players)


def load(path, names):
    require(path.is_file() and path.stat().st_size <= 65536, "missing or oversized receipt")
    saved = json.loads(path.read_bytes())
    require(set(saved) == {"version", "build", *names} and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD, "mismatched receipt")
    # Validate both session IDs and every viewer before using any saved value in a GET.
    for name in names:
        game = saved[name]
        session = game["session_id"]
        require(set(game) == {"session_id", "players"} and re.fullmatch(fresh.SESSION, session)
                and os.environ.get(GAMES[name].VARIABLE, session) == session
                and set(game["players"]) == set(PLAYERS), "mismatched session")
        for viewer, row in game["players"].items():
            hashes = ("projection", "decision", "view")
            require(set(row) == {"viewer", "revision", "cursor", *hashes} and row["viewer"] == viewer
                    and type(row["revision"]) is int and row["revision"] > 0
                    and row["cursor"].strip() and len(row["cursor"]) <= 2048
                    and all(re.fullmatch(fresh.SHA, row[h]) for h in hashes), "invalid viewer receipt")
    require(len({saved[n]["session_id"] for n in names}) == len(names), "reused session")
    return saved


class PrivateParser(argparse.ArgumentParser):
    def error(self, message):
        raise SystemExit("Expected --first, --prepare or --verify and a private receipt path.")


def main(argv=None):
    parser = PrivateParser(description=__doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group(required=True)
    for flag in ("--first", "--prepare", "--verify"):
        mode.add_argument(flag, type=Path)
    args = parser.parse_args(argv)
    path = args.first or args.prepare or args.verify
    first = path.with_suffix(".first.json")
    require(path.is_absolute() and re.fullmatch(r"p2return494-[0-9a-f]{32}\.json", path.name)
            and path.parent == LOCAL == LOCAL.resolve() and path.resolve() == path
            and first.resolve() == first, "invalid private receipt path")
    for key in fresh.TOKENS.values():
        token = os.environ.get(key, "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if not args.verify:
        require(not path.exists(), "receipt already exists")
    if args.first:
        require(not first.exists(), "checkpoint already exists")
        saved = dict(version=ow.VERSION, build=ow.BUILD, standard=observe("standard", session_id("standard")))
    else:
        names = ("standard",) if args.prepare else tuple(GAMES)
        saved = load(first if args.prepare else path, names)
        second = session_id("warlords") if args.prepare else None
        if second is not None:
            require(second != saved["standard"]["session_id"], "reused session")
        for name in names:
            game = saved[name]
            observe(name, game["session_id"], game["players"])
        if second is None:
            print("PASS - both games retain both opening views and no new player events.")
            return
        saved["warlords"] = observe("warlords", second)
    with (first if args.first else path).open("x", encoding="utf-8") as stream:
        json.dump(saved, stream, allow_nan=False)
    print("Recorded the first game." if args.first else "First game unchanged. Recorded both games.")


def run(argv=None):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, IndexError,
            EOFError, getpass.GetPassWarning, RuntimeError, OverflowError) as error:
        raise SystemExit(f"P2 Return to Start failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
