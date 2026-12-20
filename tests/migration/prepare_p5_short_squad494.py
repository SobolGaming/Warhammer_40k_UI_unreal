"""Three eligible Normal Scout rifles on disposable Core 49.4.0 at 127.0.0.1:19159.

Use --prepare or --verify with an absolute .local/p5shortsquad494-<32 lowercase hex>.json path.
Preparation moves one Scout a shorter distance, declines B's Fire Overwatch and
stops at A's declaration. Only the client declares. Verification reads both
public histories through A's unanswered weapon groups. Never retry a command.
"""

import http.client
import json
import runpy
import sys
from pathlib import Path
from types import SimpleNamespace

squad = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_normal_squad494.py"))))
PREFIX = "p5shortsquad494-"
VARIABLE = "WH_P5SHORTSQUAD494_DISPOSABLE_SESSION"


def prepare():
    saved = squad.use.prepare(short=True)
    return squad.begin_shooting(saved, PREFIX, "normal", short=True)


def verify(saved):
    squad.verify_shooting(saved, VARIABLE, "normal", short=True)


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    path, preparing = squad.receipt_path(args, PREFIX)
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Check three eligible rifles and two out of range at Y 42.6. Declare only A's Normal rifles "
              "at (1, 40.8) and (1, 39). Leave the weapon group choice unanswered.")
    else:
        verify(json.loads(path.read_bytes()))
        print("PASS - both players' histories confirm one Normal declaration with the selected two rifles, "
              "unchanged points and models, and A's unanswered weapon groups.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Scout shooting failed - {type(error).__name__}") from None
