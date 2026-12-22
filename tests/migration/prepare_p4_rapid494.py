"""Prepare one fresh Fixed game at 127.0.0.1:19159 on Core 49.4.0.

Use one fresh absolute private .local/p4match494-<32 lowercase hex>.json.
--prepare stops at A's unanswered Rapid Ingress on B's second turn.
--until-order stops two choices earlier, before A orders the reactions.
Never resume or retry. Keep the receipt and all sidecars private.
"""

import http.client
import os
import re
import runpy
from pathlib import Path
from time import monotonic
from types import SimpleNamespace

observer = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("verify_p4_rapid494.py"))))
reply = SimpleNamespace(**runpy.run_path(str(observer.helpers / "prepare_p5_reply494.py")))
match, late, fresh, ow, core = reply.match, reply.late, reply.fresh, reply.ow, reply.core
opening, require, same = match.opening, observer.require, observer.same
A, B = match.PLAYERS
PREFIX = "p4rapid494-"
STEPS = (
    *reply.STEPS[:match.COUNTS["a2"]],
    (A, fresh.UNIT, match.VEHICLE), (A, match.first.ACTION, match.first.HOLD),
    (A, fresh.UNIT, match.DEEP), (A, match.first.ACTION, "ingress"), (A, match.PLACE, None),
    *reply.stationary(A), (B, ow.REACTION, None), (A, late.UNIT, opening.COMPLETE),
    *reply.stationary(B),
)
STAGES = {0: "prepare", 15: "checkpoint", 21: "turn", 25: "a2"}


def budget(deadline):
    require(monotonic() < deadline, "setup deadline reached")


def play(session, path, deadline, *, until_order=False):
    game = session.removeprefix("session-")
    previous = selected = None
    seen, last = set(), {}
    for count, (actor, kind, option) in enumerate(STEPS):
        budget(deadline)
        if count in STAGES:
            match.main(["--" + STAGES[count], str(path)])
        if count == 34:
            # Capture each viewer's own B2 cursor before the first Movement selection.
            checked, a2 = observer.checkpoint(path)
            require(checked == session, "wrong disposable game")
            b2 = observer.before_b(session, a2)
            opening.save(observer.files(path)["rapid-b2"], b2)
        revision, view, key = reply.current(session, actor, kind, option, last, seen)
        if option is None:
            payload = reply.proposal_body(view, actor, kind, previous, selected)
            submission = dict(submission_kind="parameterized_payload", payload=payload)
        else:
            require(view["pending_proposal"] is None, "unexpected proposal")
            if kind == fresh.UNIT:
                selected = option
            if count == 26:
                issued, = (o for o in view["pending_decision"]["options"] if o["option_id"] == option)
                same(issued["payload"], dict(unit_instance_id=match.VEHICLE, movement_phase_action=match.first.HOLD,
                     unit_location="strategic_reserves", movement_inches=0, model_movements=[], witness=None),
                     "wrong off-board action")
            if count == 33:
                done, _ = match.shooting(view["pending_decision"], match.turn(game, "a2"))
                require(set(done["skipped_unit_ids"]) == {match.SCOUT[A], match.DEEP}, "wrong skip inventory")
            submission = dict(submission_kind="finite_option", option_id=option)
        budget(deadline)
        ow.command(session, actor, revision, submission, key, prefix=PREFIX)
        previous = key

    budget(deadline)
    if until_order:
        # The GUI owns both the ordering and the Overwatch response on this path.
        ordered = observer.observe(session, b2, False, until_order=True)
        opening.save(observer.files(path)["rapid-order"], ordered)
        return

    # Read the issued participant and validate it again against the current player envelope.
    issued_rev, issued_view = core.projection(session, A)
    issued = issued_view["pending_decision"]
    option, contexts = observer.order(issued, game)
    choice = option["option_id"]
    revision, view, key = reply.current(session, A, observer.ORDER, choice, last, seen)
    require(type(issued_rev) is int and issued_rev == revision and view["pending_proposal"] is None
            and issued_view["projection_state_hash"] == view["projection_state_hash"], "ordering view changed")
    same(view["pending_decision"], issued, "ordering request changed")
    budget(deadline)
    ow.command(session, A, revision, dict(submission_kind="finite_option", option_id=choice), key, prefix=PREFIX)

    revision, view, key = reply.current(session, A, ow.REACTION, None, last, seen)
    same(view["pending_proposal"]["context"], contexts[observer.FIRE], "wrong selected reaction")
    payload = reply.proposal_body(view, A, ow.REACTION, None, None)
    same(payload, observer.DECLINE, "expected free Overwatch decline")
    budget(deadline)
    ow.command(session, A, revision, dict(submission_kind="parameterized_payload", payload=payload), key, prefix=PREFIX)
    budget(deadline)
    offer = observer.observe(session, b2, False)
    opening.save(observer.files(path)["rapid"], offer)


def main(argv=None):
    parser = opening.Parser(description=__doc__, allow_abbrev=False)
    modes = parser.add_mutually_exclusive_group(required=True)
    for flag in ("--prepare", "--until-order"):
        modes.add_argument(flag, action="append", type=Path)
    args = parser.parse_args(argv)
    paths = args.prepare or args.until_order
    require(len(paths) == 1 and match.VARIABLE not in os.environ and len(STEPS) == 36, "expected a fresh game")
    path = paths[0]
    sidecars = observer.files(path)
    files = (path, *sidecars.values(), *(path.with_suffix("." + stage + ".json") for stage in match.COUNTS))
    require(all(p.resolve() == p and not p.is_symlink() and not p.exists() for p in files), "existing receipt")
    tokens = [os.environ.get(k, "") for k in core.TOKENS.values()]
    require(len(set(tokens)) == 3 and all(re.fullmatch(r"[!-~]{1,256}", t) for t in tokens), "invalid credentials")
    deadline = monotonic() + reply.SETUP_SECONDS
    session = reply.create()
    os.environ[match.VARIABLE] = session
    try:
        play(session, path, deadline, until_order=bool(args.until_order))
    finally:
        del os.environ[match.VARIABLE]
    if args.until_order:
        print("36 decisions. A must order the reactions. Choose Overwatch first in Unreal and decline it once.")
    else:
        print("38 decisions. Both histories end at A's unanswered Rapid Ingress. Do not repeat setup.")


def run(argv=None):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, KeyError, TypeError, ValueError, IndexError, AttributeError,
            RuntimeError, OverflowError) as error:
        raise SystemExit(f"Rapid Ingress setup failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
