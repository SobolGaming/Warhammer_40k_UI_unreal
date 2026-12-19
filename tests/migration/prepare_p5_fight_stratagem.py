"""Prepare B's early Fight stratagem and verify one decline through to the Fight activation."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

pile = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_fight_pile_in.py"))))
A, B, units, core = pile.A, pile.B, pile.units, pile.core
impact, roll, digest = pile.impact, pile.roll, pile.digest
USE, DECLINE = impact.USE, impact.DECLINE
ACTIVATE = "select_fight_activation"
KINDS = ["decision_recorded", "stratagem_window_declined", "decision_requested", "fight_activation_selection_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Fight stratagem failed — {reason}")


def prepare(*, decline_terror=False):
    saved = pile.prepare(decline_terror=decline_terror)
    session = saved["session_id"]
    # Play the verified Pile In example. Each command uses its own actor's current view.
    for actor in (B, A):
        rev, view = core.projection(session, actor)
        decision = roll.decision_fields(view["pending_decision"])
        p = pile.check_request(decision, view["game_id"], actor)
        require(view["viewer_player_id"] == actor and digest(p) == digest(view["pending_proposal"])
                and (actor != B or digest(decision) == saved["baseline"][B]["decision"]), "unexpected movement offer")
        payload = dict(proposal_kind="pile_in", unit_instance_id=units[actor], proposal_request_id=p["request_id"],
                       movement_phase_action="pile_in", movement_mode="pile_in")
        if actor == B:
            path = dict(model_id=pile.rect.MODELS[B], poses=[pile.pose(pile.START), pile.pose(pile.END)])
            payload.update(pile_in_target_unit_instance_ids=[units[A]], witness=dict(model_paths=[path]))
        core.command(session, actor, rev, dict(submission_kind="parameterized_payload", payload=payload), p["request_id"])
    pile.verify(saved)
    baseline = {}
    for viewer in (A, B):
        before = saved["baseline"][viewer]
        row, view, request = pile.snapshot(session, viewer, True)
        require(row["rows"] == before["expected_rows"] and row["ledgers"] == before["ledgers"],
                "unexpected model or CP change after Pile In")
        events = pile.multi.viewer_events(session, viewer, before, row, view)
        pile.check_events(events, view["game_id"], before, request)
        check_offer(roll.decision_fields(request), view["game_id"])
        row["summary"] = before["summary"]
        baseline[viewer] = row
    return {"session_id": session, "baseline": baseline}


def check_offer(issued, game):
    ctx = issued["payload"]["stratagem_context"]
    impact.check_phase(ctx, game, "fight")
    trigger = dict(eligible_unit_instance_ids=[units[B]], selected_to_fight_unit_instance_ids=[],
                   ordering_band="fights_first", next_player_id=B)
    require(issued["actor_id"] == ctx["player_id"] == B and issued["request_id"].strip()
            and issued["decision_type"] == USE and issued["payload"]["finite"] is True
            and ctx["timing_window_id"].strip() and ctx["trigger_kind"] == "during_phase"
            and ctx["trigger_payload"] == trigger, "wrong active Fight window")
    options = issued["options"]
    decline = dict(option_id=DECLINE, label="Decline Stratagem Window", payload=dict(submission_kind=DECLINE))
    require(len(options) == 2 and decline in options and len({o["option_id"] for o in options}) == 2,
            "wrong Fight stratagem choices")
    choice, = (o for o in options if o != decline)
    use = choice["payload"]
    record = use["catalog_record"]
    definition = record["definition"]
    effect = definition["effect_payload"]
    require(choice["label"] == definition["name"] == "Hack and Slash" and choice["option_id"].strip()
            and use["submission_kind"] == USE and use["effect_selection"] is None
            and digest(use["context"]) == digest(ctx) and record["disabled"] is False
            and record["availability_kind"] == "detachment" and record["detachment_id"] == "berzerker-warband"
            and definition["source_id"] == "40k.app:world-eaters:berzerker-warband:hack-and-slash"
            and type(definition["command_point_cost"]) is int and definition["command_point_cost"] == 1
            and definition["timing"] == dict(phase="fight", trigger_kind="during_phase", timing_window_id=None)
            and definition["effect_descriptor"] == "Improve the unit's melee AP by 1 for this phase."
            and effect["target_requires_charge_move_this_turn"] is True
            and effect["target_forbidden_if_selected_to_fight"] is True
            and use["target_binding"] == dict(target_kind="friendly_unit", target_player_id=B,
                                               target_unit_instance_id=units[B]), "wrong Hack and Slash offer")
    return ctx


def check_activation(asked, opened, request, game, previous):
    turn = dict(game_id=game, phase="fight", battle_round=1, active_player_id=B, player_id=B, ordering_band="fights_first")
    eligibility = dict(battle_round=1, closest_enemy_distance_inches=0.25, more_than_pass_distance_from_all_enemies=False,
                       eligibility_reasons=["charged_this_turn", "engaged_at_fight_step_start", "currently_engaged"],
                       ordering_band="fights_first", player_id=B, unit_instance_id=units[B])
    status = ["complete", "complete", "active", "pending", "pending"]
    steps = [dict(step=s, status=t) for s, t in zip(["start", "pile_in", "fight", "consolidate", "end"], status)]
    payload = dict(turn, eligible_contexts=[eligibility], eligible_pass_available=False, step_states=steps)
    option = dict(turn, eligibility_context=eligibility, submission_kind=ACTIVATE, fight_type="normal", unit_instance_id=units[B])
    choices = asked["options"]
    expected = dict(turn, eligible_pass_available=False, eligible_unit_ids=[units[B]],
                    request_id=asked["request_id"], phase_body_status="fight_activation_required")
    require(request["is_parameterized"] is False and digest(asked) == digest(roll.decision_fields(request))
            and asked["actor_id"] == B and asked["decision_type"] == ACTIVATE and asked["request_id"].strip()
            and asked["request_id"] != previous and digest(asked["payload"]) == digest(payload)
            and len(choices) == 1 and choices[0]["option_id"].strip() and choices[0]["label"] == units[B] + " normal"
            and digest(choices[0]["payload"]) == digest(option) and digest(opened) == digest(expected),
            "wrong next Fight activation")


def check_events(events, game, original, request):
    record, declined, asked, opened = pile.history(events, original, KINDS)
    ctx = check_offer(record["request"], game)
    result = record["result"]
    expected = dict(result_id=result["result_id"], actor_id=B, request_id=original["request"], decision_type=USE,
                    selected_option_id=DECLINE, payload=dict(submission_kind=DECLINE))
    require(record["record_id"].strip() and result["result_id"].strip() and digest(result) == digest(expected),
            "wrong recorded decline")
    window = {k: ctx[k] for k in ("game_id", "battle_round", "active_player_id", "player_id", "phase",
                                  "timing_window_id", "trigger_kind")}
    window.update({k: result[k] for k in ("request_id", "result_id", "decision_type")})
    require(digest(window) == digest(declined), "wrong window or decision binding")
    check_activation(asked, opened, request, game, original["request"])


def verify(saved):
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[a-f0-9]{32}", session) and set(before) == {A, B}, "invalid session")
    for viewer in (A, B):
        original = before[viewer]
        require(type(original["revision"]) is int and original["revision"] >= 0 and original["cursor"].strip()
                and original["request"].strip(), "invalid receipt")
        row, view, request = pile.snapshot(session, viewer, True, following=ACTIVATE)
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
    require(path.is_absolute() and re.fullmatch(r"p5hack-[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected an absolute private stratagem receipt path")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — B declined, CP and vehicles unchanged in both histories, normal Fight activation pending")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print("Prepared B's Hack and Slash offer")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Fight stratagem failed — {type(error).__name__}") from None
