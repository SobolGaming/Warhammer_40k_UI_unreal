"""Prepare B's normal Fight activation. Verify one selection up to B's Apoplectic Clarity offer."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

hack = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_fight_stratagem.py"))))
A, B, units, core = hack.A, hack.B, hack.units, hack.core
pile, roll, digest = hack.pile, hack.roll, hack.digest
ACTIVATE, USE, DECLINE = hack.ACTIVATE, hack.USE, hack.DECLINE
TRIGGER = "just_after_friendly_unit_selected_to_fight"
KINDS = ["decision_recorded", "fight_activation_selected", "decision_requested", "selected_to_fight_stratagem_window_opened"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Fight activation failed — {reason}")


def prepare(*, decline_terror=False):
    saved = hack.prepare(decline_terror=decline_terror)
    session, original = saved["session_id"], saved["baseline"][B]
    row, view, request = pile.snapshot(session, B, True)
    require(all(row[key] == original[key] for key in ("revision", "request", "decision", "rows", "ledgers")),
            "stale Fight stratagem offer")
    hack.check_offer(roll.decision_fields(request), view["game_id"])
    decline, = (o for o in request["options"] if o["payload"]["submission_kind"] == DECLINE)
    core.command(session, B, row["revision"], dict(submission_kind="finite_option", option_id=decline["option_id"]),
                 row["request"])
    hack.verify(saved)

    # Tie each fresh cursor to the verified decline before leaving the choice to the client.
    baseline = {}
    for viewer in (A, B):
        before = saved["baseline"][viewer]
        row, view, request = pile.snapshot(session, viewer, True, following=ACTIVATE)
        require(row["rows"] == before["rows"] and row["ledgers"] == before["ledgers"],
                "unexpected model or CP change after declining")
        events = pile.multi.viewer_events(session, viewer, before, row, view)
        hack.check_events(events, view["game_id"], before, request)
        row.update(summary=before["summary"], option=request["options"][0]["option_id"])
        baseline[viewer] = row
    return {"session_id": session, "baseline": baseline}


def check_selection(record, selected, game, original):
    issued, result = record["request"], record["result"]
    choices = issued["options"]
    require(issued["actor_id"] == B and issued["decision_type"] == ACTIVATE and len(choices) == 1
            and choices[0]["option_id"].strip() and choices[0]["option_id"] == original["option"],
            "wrong actor or issued Fight option")
    turn = dict(game_id=game, phase="fight", battle_round=1, active_player_id=B, player_id=B, ordering_band="fights_first")
    reasons = ["charged_this_turn", "engaged_at_fight_step_start", "currently_engaged"]
    eligible = dict(battle_round=1, player_id=B, unit_instance_id=units[B], ordering_band="fights_first",
                    eligibility_reasons=reasons, closest_enemy_distance_inches=0.25,
                    more_than_pass_distance_from_all_enemies=False)
    payload = dict(turn, submission_kind=ACTIVATE, fight_type="normal", unit_instance_id=units[B],
                   eligibility_context=eligible)
    expected = dict(request_id=original["request"], result_id=result["result_id"], actor_id=B,
                    decision_type=ACTIVATE, selected_option_id=original["option"], payload=payload)
    steps = [dict(step="start", status="complete"), dict(step="pile_in", status="complete"),
             dict(step="fight", status="active"), dict(step="consolidate", status="pending"),
             dict(step="end", status="pending")]
    request = dict(turn, eligible_contexts=[eligible], eligible_pass_available=False, step_states=steps)
    require(digest(issued["payload"]) == digest(request) and choices[0]["label"] == units[B] + " normal"
            and digest(choices[0]["payload"]) == digest(payload)
            and record["record_id"].strip() and result["result_id"].strip() and digest(result) == digest(expected),
            "wrong recorded normal Fight choice")
    selection = dict(request_id=original["request"], result_id=result["result_id"], battle_round=1, player_id=B,
                     unit_instance_id=units[B], ordering_band="fights_first", eligibility_reasons=reasons,
                     fight_type="normal", interrupt_id=None)
    event = dict(game_id=game, battle_round=1, phase="fight", phase_body_status="fight_activation_recorded",
                 activation_selection=selection)
    require(digest(selected) == digest(event), "wrong Fight selection or binding to result")
    return selection


def check_clarity(asked, opened, request, game, selection):
    ctx = asked["payload"]["stratagem_context"]
    turn = dict(game_id=game, phase="fight", battle_round=1, active_player_id=B, player_id=B)
    trigger = dict(activation_selection=selection, selected_to_fight_unit_instance_id=units[B],
                   selected_unit_instance_id=units[B])
    expected = dict(turn, timing_window_id=ctx["timing_window_id"], trigger_kind=TRIGGER, trigger_payload=trigger)
    window = dict(turn, request_id=asked["request_id"], stratagem_context=expected,
                  phase_body_status="selected_to_fight_stratagem_pending")
    require(request["is_parameterized"] is False and digest(asked) == digest(roll.decision_fields(request))
            and asked["actor_id"] == B and asked["decision_type"] == USE and asked["request_id"].strip()
            and asked["request_id"] != selection["request_id"] and asked["payload"]["finite"] is True
            and ctx["timing_window_id"].strip() and digest(ctx) == digest(expected) and digest(opened) == digest(window),
            "wrong pending selected-to-fight window")
    options = asked["options"]
    decline = dict(option_id=DECLINE, label="Decline Stratagem Window", payload=dict(submission_kind=DECLINE))
    require(len(options) == 2 and decline in options and len({o["option_id"] for o in options}) == 2,
            "wrong selected-to-fight choices")
    choice, = (o for o in options if o != decline)
    use = choice["payload"]
    catalog = use["catalog_record"]
    definition = catalog["definition"]
    require(choice["option_id"].strip() and choice["label"] == definition["name"] == "Apoplectic Clarity"
            and use["submission_kind"] == USE and use["effect_selection"] is None and digest(use["context"]) == digest(ctx)
            and use["target_binding"] == dict(target_kind="friendly_unit", target_player_id=B, target_unit_instance_id=units[B])
            and catalog["availability_kind"] == "detachment" and catalog["disabled"] is False
            and catalog["detachment_id"] == "brazen-engines" and definition["stratagem_id"] == "apoplectic-clarity"
            and definition["source_id"] == "gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:apoplectic-clarity"
            and definition["timing"] == dict(phase="fight", trigger_kind=TRIGGER, timing_window_id=None)
            and type(definition["command_point_cost"]) is int and definition["command_point_cost"] == 1
            and definition["target_spec"]["target_policy_id"] == "selected_to_fight_unit",
            "wrong Apoplectic Clarity offer or target")


def check_events(events, game, original, request):
    record, selected, asked, opened = pile.history(events, original, KINDS)
    selection = check_selection(record, selected, game, original)
    check_clarity(asked, opened, request, game, selection)


def verify(saved):
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[a-f0-9]{32}", session) and set(before) == {A, B}, "invalid session")
    for viewer in (A, B):
        original = before[viewer]
        require(type(original["revision"]) is int and original["revision"] >= 0 and original["cursor"].strip()
                and original["request"].strip() and original["option"].strip(), "invalid receipt")
        row, view, request = pile.snapshot(session, viewer, True, following=USE)
        require(row["rows"] == original["rows"] and row["ledgers"] == original["ledgers"],
                "unexpected model or CP ledger change")
        events = pile.multi.viewer_events(session, viewer, original, row, view)
        check_events(events, view["game_id"], original, request)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    require(path.is_absolute() and re.fullmatch(r"p5fighter-[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected an absolute private Fight activation receipt path")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — B selected once at Fights First, both boards and CP ledgers unchanged, Apoplectic Clarity pending")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print("Prepared B's pending normal Fight activation")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Fight activation failed — {type(error).__name__}") from None
