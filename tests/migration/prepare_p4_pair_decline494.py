"""Decline a Charge Move with two committed targets on disposable Core 49.4.0.

--prepare commits both issued targets and stops at B's optional Charge Move.
Only Unreal may decline it. --verify reads each player's public history and
leaves A's round-two Blessings choice unanswered. Never retry a command.
"""

import http.client
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

here = Path(__file__).resolve().parent
move = SimpleNamespace(**runpy.run_path(str(here / "prepare_p4_charge_pair494.py")))
single = SimpleNamespace(**runpy.run_path(str(here / "prepare_p4_ch494.py")))
pair, core, co, ow, digest = move.pair, move.core, move.co, move.ow, move.digest
A, B = PLAYERS = pair.PLAYERS
PREFIX = "p4pairdecline494-"
ENV = "WH_P4PAIRDECLINE494_DISPOSABLE_SESSION"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 Charge pair decline failed - {reason}")


def prepare():
    # The existing route verifies both target-selection histories, including
    # the empty required-target list, before returning the Charge Move receipt.
    return move.prepare()


def after(session, viewer, before):
    frame = co.pending(co.read(session, viewer))
    view, req = frame.view, frame.request
    require(frame.revision > before["revision"] and view["stage"] == "battle" and view["current_setup_step"] is None
            and type(view["battle_round"]) is int and view["battle_round"] == 2
            and view["current_battle_phase"] == "command" and view["active_player_id"] == req["actor_id"] == A
            and req["decision_type"] == single.NEXT and req["is_parameterized"] is False
            and view["nested_interaction_requests"] == [] and view["public_stratagem_use_records"] == [],
            "wrong round, actor, next choice or spend")
    pair.capture_board(frame)
    require(all(before[k] == frame.row[k] for k in pair.SHARED), "changed models, wounds, objectives, CP or VP")
    return frame


def history(events, before, frame):
    offer = single.check_history(events, before, frame, blessings_targets=pair.PAIR)
    record = events[0]["payload"]
    proposal = record["request"]["payload"]["proposal_request"]
    context = proposal["context"]
    require(proposal["game_id"] == frame.view["game_id"] and proposal["actor_id"] == B
            and co.fight.distinct([before["request"], record["result"]["result_id"], frame.row["request"]])
            and proposal["unit_instance_id"] == context["target_selection"]["unit_instance_id"] == pair.CHARGER
            and proposal["proposal_kind"] == proposal["movement_phase_action"] == "charge_move"
            and context["movement_mode"] == "charge"
            and context["reachable_target_unit_instance_ids"] == context["target_selection"]["target_ids"] == pair.PAIR
            and digest(pair.public_summary(context, frame.points)) == before["summary"],
            "wrong recorded Charge Move, target pair or public roll")
    blessings = frame.issued["payload"]
    require(digest(blessings["dice_values"]) == digest(blessings["roll_state"]["current_values"]),
            "wrong dice in the next Blessings offer")
    return offer


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(pair.SESSION, session)
            and os.environ.get(ENV, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong receipt or session")
    hashes = ("decision", "summary", *pair.SHARED)
    for viewer in PLAYERS:
        row = baseline[viewer]
        require(set(row) == {"viewer", "revision", "cursor", "request", *hashes}
                and row["viewer"] == viewer and type(row["revision"]) is int and row["revision"] > 0
                and row["cursor"].strip() and len(row["cursor"]) <= 2048 and row["request"].strip()
                and all(re.fullmatch(ow.SHA, row[k]) for k in hashes), "invalid viewer receipt")
    require(baseline[A]["summary"] == baseline[B]["summary"], "inconsistent public receipt")
    offers = {}
    for viewer in PLAYERS:
        before = baseline[viewer]
        frame = after(session, viewer, before)
        events = ow.multi.viewer_events(session, viewer, before, frame.row, frame.view)
        offers[viewer] = history(events, before, frame)
    require(offers[A] == offers[B], "public Blessings offers disagree")


def main():
    if single.run_cli(__doc__, PREFIX, prepare, verify):
        print("As B, decline the Charge Move against both targets once. Leave A's round-two Blessings unanswered.")
    else:
        print("PASS - both histories confirm one decline, unchanged models, wounds, CP and VP, "
              "no Fights First and A's unanswered Blessings choice.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Charge pair decline failed - {type(error).__name__}") from None
