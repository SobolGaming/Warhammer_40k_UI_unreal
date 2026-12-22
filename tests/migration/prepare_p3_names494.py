"""Verify placed names without answering A's interrupted Charge on Core 49.4.0.

Use --verify with the private receipt from prepare_p5_heroic_single494.py --prepare.
This helper only reads player projections, metadata and events on 127.0.0.1:19159.
"""

import http.client
import json
import re
import runpy
import sys
from pathlib import Path
from types import SimpleNamespace

root = next(p for p in Path(__file__).resolve().parents if (p / "WarhammerClient.uproject").is_file())
charge = SimpleNamespace(**runpy.run_path(str(root / "tests/migration/prepare_p5_heroic_single494.py")))
pair, paid = charge.pair, charge.paid
A, B = PLAYERS = charge.PLAYERS
EXPECTED = {
    pair.HERO: (A, "Khârn The Betrayer"),
    pair.LORD: (A, "Khorne Lord of Skulls"),
    pair.CHARGER: (B, "Khorne Lord of Skulls"),
}


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P3 placed names 49.4 failed - {reason}")


def check_names(view):
    # paid.history already checked each placed model, owner, unit, datasheet and pose.
    units, models = view["unit_display_by_id"], view["model_display_by_id"]
    require(set(units) == set(EXPECTED), "wrong unit inventory")
    for unit, (owner, name) in EXPECTED.items():
        model = pair.MODELS[unit]
        card, member = units[unit], models[model]
        for item in (card, member):
            require(item["visible_status"] == "visible" and item["redaction"]["hidden"] is False
                    and item["redaction"]["reason"] is None, "hidden or redacted card")
        require(card["unit_instance_id"] == unit and card["owner_player_id"] == owner
                and card["model_instance_ids"] == [model] and card["datasheet_id"] == member["datasheet_id"]
                and card.get("unit_display_name") == name, "wrong unit, owner, model or display name")


def verify(saved):
    paid.check_receipt({k: v for k, v in saved.items() if k != "payments"})
    payments = saved.get("payments")
    require(type(payments) is dict and set(payments) == set(PLAYERS)
            and all(type(value) is str and re.fullmatch(charge.ow.SHA, value) for value in payments.values()),
            "wrong payment receipt")
    summaries = {}
    for viewer in PLAYERS:
        before = saved["baseline"][viewer]
        frame, events = charge.pending(saved["session_id"], viewer, before, pair.CHOOSE)
        # Compare the entire delta, including its original request, with this viewer's payment.
        require(charge.digest(events) == payments[viewer], "history changed after payment")
        summaries[viewer] = paid.history(events, before, frame)
        check_names(frame.view)
    require(summaries[A] == summaries[B], "public charging-unit offers disagree")


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    require(len(args) == 2 and args[0] == "--verify", "expected --verify and a private receipt")
    path = Path(args[1])
    local = charge.hi.single.core.LOCAL
    require(path.is_absolute() and re.fullmatch(charge.PREFIX + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == local == local.resolve() and path.resolve() == path, "expected a private receipt")
    charge.hi.single.credentials(PLAYERS)
    require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
    verify(json.loads(path.read_bytes()))
    print("PASS - both projections show Khârn The Betrayer and two distinct Khorne Lord of Skulls units, "
          "one per player. Both histories are unchanged since payment. A's charging-unit choice is unanswered.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P3 placed names 49.4 failed - {type(error).__name__}") from None
