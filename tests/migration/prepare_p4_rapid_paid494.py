"""Prepare a fresh disposable Core 49.4.0 game through decision 39 on 127.0.0.1:19159.

--prepare-paid takes one new absolute private .local/p4match494-<32 lowercase hex>.json.
Use only for placement testing. Never resume preparation or retry a command.
To test the target confirmation in Unreal, use prepare_p4_rapid494.py --prepare instead.
"""

import http.client
import runpy
from contextlib import redirect_stdout
from pathlib import Path
from types import SimpleNamespace

setup = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_rapid494.py"))))
paid = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("verify_p4_rapid_paid494.py"))))


def main(argv=None):
    parser = paid.opening.Parser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--prepare-paid", required=True, action="append", type=Path)
    paths = parser.parse_args(argv).prepare_paid
    paid.require(len(paths) == 1, "expected one fresh receipt")
    path, = paths
    # The free setup checks freshness before creating anything. Its stop message belongs to decision 38.
    with redirect_stdout(None):
        setup.run(["--prepare", str(path)])
    session, revision, issued = paid.observe(path, "offer")
    submission = dict(submission_kind="parameterized_payload", payload=paid.target(issued))
    paid.ow.command(session, paid.A, revision, submission, issued["request_id"], prefix="p4rapidpaid494-")
    checked, _, _ = paid.observe(path, "paid")
    paid.require(checked == session, "wrong disposable game")
    print("39 recorded decisions. Both histories confirm one 1 CP spend. A's placement is unanswered.")


def run(argv=None):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, ValueError, TypeError, KeyError, IndexError, AttributeError,
            RuntimeError, OverflowError) as error:
        raise SystemExit(f"Paid Rapid Ingress setup failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
