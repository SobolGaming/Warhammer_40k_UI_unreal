"""Five Normal Scout groups on disposable Core 49.4.0 at 127.0.0.1:19159.

Use --prepare or --verify with an absolute .local/p5fullorder494-<32 lowercase hex>.json path.
Preparation declares all five rifles and stops at A's weapon group choice.
Only the client chooses the rifle at (1, 39). Verification reads both public
histories through A's unanswered first hit re-roll offer. Keep the receipt
private and never retry a command.
"""

import http.client
import json
import runpy
import sys
from pathlib import Path
from types import SimpleNamespace

order = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_normal_order494.py"))))
squad = order.squad
PREFIX = "p5fullorder494-"
VARIABLE = "WH_P5FULLORDER494_DISPOSABLE_SESSION"


def prepare():
    saved = squad.use.prepare(layout="full")
    ready = squad.begin_shooting(saved, PREFIX, "normal", layout="full", all_five=True)
    return order.declare(ready, PREFIX, "normal", all_five=True)


def verify(saved):
    return order.verify_order(saved, VARIABLE, "normal", all_five=True)


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    path, preparing = squad.receipt_path(args, PREFIX)
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Check all five Normal groups. Choose only A's rifle at (1, 39). Leave the hit offer unanswered.")
    else:
        first, second = verify(json.loads(path.read_bytes()))
        print(f"PASS - both histories confirm five Normal rifles, one group chosen at (1, 39), "
              f"hits rolled {first} and {second}, 1 CP each and A's unanswered Command Re-roll on {first}.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Scout order failed - {type(error).__name__}") from None
