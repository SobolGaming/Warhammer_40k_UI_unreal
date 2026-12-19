"""One Forgefiend Normal Move on dedicated Core 49.3.0 at 127.0.0.1:19159.

--prepare stops before the direct ground path from (11.5, 58) to (17.5, 58)
with facing 0. --verify reads both player histories after client confirmation.
Keep the receipt private. Never retry a command or answer the Shooting choice.
"""

import http.client
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

helpers = Path(__file__).resolve().parent
move = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_rect_move.py")))
oval = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p3_oval.py")))
core, rect = oval.core, oval.rect
A, B = oval.PLAYERS
PREFIX = "p4ovalmv-"
SESSION = "session-" + PREFIX + r"[0-9a-f]{32}"
ROUTE = move.VehicleMove(oval.complete, oval.check_models, SESSION, oval.POSES[A], (17.5, 58, 0))


def configure(payload):
    oval.configure(payload)
    config = payload["config"]
    move.require(re.fullmatch(oval.SESSION, "session-" + config["game_id"]), "wrong oval game")
    config["game_id"] = PREFIX + config["game_id"].removeprefix("p3oval-")


def prepare():
    return move.prepare(ROUTE, equipment=configure)


def verify(saved):
    move.verify(saved, ROUTE)


def main():
    move.run_cli(__doc__, PREFIX, core, prepare, verify)


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 oval Normal Move failed - {type(error).__name__}") from None
