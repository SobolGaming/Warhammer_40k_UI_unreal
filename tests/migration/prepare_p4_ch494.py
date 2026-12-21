"""Disposable optional Charge Move on Core 49.4.0 at 127.0.0.1:19159.

--prepare selects A's vehicle as B's target and leaves the move unanswered.
Only the client declines it. --verify reads each player's public history
through A's next Blessings offer. Never resume setup or retry a command.
"""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

co = SimpleNamespace(**runpy.run_path(str(Path(__file__).resolve().with_name("prepare_p5_co494.py"))))
core, ow, target, fight, digest = co.core, co.ow, co.target, co.fight, co.digest
A, B = PLAYERS = co.PLAYERS
units, models = co.units, co.models
PREFIX = "p4ch494-"
ENV = "WH_P4CH494_DISPOSABLE_SESSION"
SCHEMA = "proposal-payload.schema.json#/$defs/charge_move"
NEXT = fight.consolidate.NEXT
SHARED = ("ledgers", "models", "health", "objectives")
OPENING = ["decision_recorded", "charge_move_declined", "charge_phase_completed",
           "end_boundary_objective_control_determined", "timing_window_opened", "timing_window_resolved",
           "battle_phase_completed", "timing_window_opened", "timing_window_resolved", "fight_phase_started",
           "pile_in_step_completed", "fight_step_completed"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 Charge decline 49.4 failed - {reason}")


def snapshot(session, viewer, kind):
    frame = co.pending(co.read(session, viewer))
    view, req = frame.view, frame.request
    turn, actor, phase = (2, A, "command") if kind == NEXT else (1, B, "charge")
    require(view["stage"] == "battle" and view["current_setup_step"] is None
            and type(view["battle_round"]) is int and view["battle_round"] == turn
            and view["active_player_id"] == req["actor_id"] == actor and view["current_battle_phase"] == phase
            and req["decision_type"] == kind and req["is_parameterized"] is (kind == target.MOVE)
            and view["nested_interaction_requests"] == [], "wrong phase, player or decision")
    co.rect.POSES.update({A: target.A_END, B: target.END})
    co.rect.check_models(view)
    board = view["battlefield_view"]["authoritative"]
    health, ledgers = fight.damage.display(view), co.roll.ledger_map(view)
    require(all(health[p] == [24, 24] and ledgers[p]["command_points"] == 2 for p in PLAYERS)
            and view["public_stratagem_use_records"] == [], "unexpected damage, CP or stratagem use")
    frame.row = dict(viewer=viewer, revision=frame.revision, cursor=frame.meta["event_cursor"],
                     request=req["request_id"], decision=digest(frame.issued), ledgers=digest(ledgers),
                     models=digest(board["models_by_id"]), health=digest(health),
                     objectives=digest(board["objectives_by_id"]))
    return frame


class Preparation(co.Setup):
    """Capture both current target decisions before committing B's finite choice."""

    targets = None

    def command(self, session, actor, revision, submission, key):
        require(self.targets is None and self.frame is not None, "setup must stop after target selection")
        if self.frame.request["decision_type"] == target.TARGETS:
            self.targets = {}
            for viewer in PLAYERS:
                frame = snapshot(session, viewer, target.TARGETS)
                choice, = (o for o in frame.request["options"] if o["payload"]["target_ids"] == [units[A]])
                frame.row.update(option=choice["option_id"], summary=target.summarize(frame.request))
                self.targets[viewer] = frame.row
            before = self.targets[B]
            require(actor == B and revision == before["revision"] and key == before["request"]
                    and digest(self.frame.issued) == before["decision"]
                    and submission == dict(submission_kind="finite_option", option_id=before["option"]),
                    "stale or wrong target")
        super().command(session, actor, revision, submission, key)


def optional_move(frame):
    req, proposal = frame.request, frame.view["pending_proposal"]
    ctx = proposal["context"]
    choice = ctx["target_selection"]
    source = ctx["charge_roll"]["request"]
    key = req["request_id"]
    require(proposal["game_id"] == frame.view["game_id"] == source["game_id"]
            and proposal["phase"] == "charge" and type(proposal["battle_round"]) is int
            and proposal["battle_round"] == 1 and proposal["decision_type"] == req["decision_type"] == target.MOVE
            and proposal["actor_id"] == req["actor_id"] == source["player_id"] == B and proposal["request_id"] == key
            and proposal["unit_instance_id"] == choice["unit_instance_id"] == source["unit_instance_id"] == units[B]
            and proposal["proposal_kind"] == proposal["movement_phase_action"] == "charge_move"
            and proposal["placement_kinds"] == [] and re.fullmatch(ow.SHA, proposal["spatial_context_hash"])
            and ctx["movement_mode"] == "charge" and source["take_to_the_skies"] is False
            and ctx["charge_roll"]["move_available"] is True and ctx["source_selected_option_id"] == units[B]
            and ctx.get("charge_move_required_target_unit_instance_ids") == []
            and ctx["reachable_target_unit_instance_ids"] == choice["target_ids"] == [units[A]]
            and fight.distinct([key, choice["request_id"], choice["result_id"],
                                proposal["source_decision_request_id"], proposal["source_decision_result_id"]])
            and all(proposal[k] == source[k] for k in ("source_decision_request_id", "source_decision_result_id")),
            "expected an explicitly optional ground Charge Move for B")
    ui = req["interaction"]
    limits, variants = ui["constraints"], ui["submission_variants"]
    option = dict(option_id=ow.SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    require(req["options"] == [option] and req["is_parameterized"] is True
            and digest(req["payload"]) == digest(dict(proposal_request=proposal))
            and ui["schema_version"] == "interaction-descriptor-v2-variants"
            and ui["submission_kind"] == "parameterized" and ui["selected_entity_ids"] == [units[B]]
            and len(variants) == 1 and ui["proposal_kind"] == variants[0]["variant_id"] == "charge_move"
            and ui["interaction_kind"] == variants[0]["interaction_kind"] == "path_editor"
            and variants[0].get("display_label") == ui.get("display_hints", {}).get("confirm_label") == "Submit Paths"
            and ui["required_inputs"] == variants[0]["required_inputs"] == ["model_paths", "final_poses"]
            and limits["proposal_schema_ref"] == variants[0]["proposal_schema_ref"] == SCHEMA
            and limits["submission_schema_ref"] == "parameterized-submission.schema.json"
            and limits["candidate_option_ids"] == [ow.SUBMIT] and limits["entity_kinds"] == ["unit", "model"]
            and limits["must_preserve_coherency"] is True and limits["may_enter_engagement_range"] is True,
            "wrong 49.4 Charge descriptor")
    return proposal


def prepare():
    route = Preparation(co.create())
    selected = co.charge_target(route)
    require(route.targets is not None and selected["request_id"] == route.targets[B]["request"],
            "missing target selection")
    baseline = {}
    for viewer in PLAYERS:
        before = route.targets[viewer]
        frame = snapshot(route.session, viewer, target.MOVE)
        proposal = optional_move(frame)
        require(all(frame.row[k] == before[k] for k in SHARED), "board changed during target selection")
        events = ow.multi.viewer_events(route.session, viewer, before, frame.row, frame.view)
        target.check_events(events, route.game, before, frame.request, proposal)
        baseline[viewer] = frame.row
    require(all(baseline[A][k] == baseline[B][k] for k in SHARED)
            and digest(route.targets[A]["summary"]) == digest(route.targets[B]["summary"]),
            "public positions, CP or roll disagree")
    return dict(session_id=route.session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)


def decline(proposal):
    return dict(proposal_request_id=proposal["request_id"], proposal_kind=proposal["proposal_kind"],
                unit_instance_id=proposal["unit_instance_id"], movement_phase_action=proposal["movement_phase_action"],
                movement_mode=proposal["context"]["movement_mode"], charge_target_unit_instance_ids=[])


def check_decline(events, before, frame):
    game, key = frame.view["game_id"], before["request"]
    fight.history(events, before, frame.row)
    record, declined = (e["payload"] for e in events[:2])
    proposal = record["request"]["payload"]["proposal_request"]
    require(record["request"]["decision_type"] == target.MOVE and proposal["request_id"] == key
            and proposal["context"].get("charge_move_required_target_unit_instance_ids") == [],
            "wrong recorded Charge proposal")
    fight.choose(record, B, ow.SUBMIT, decline(proposal))
    turn = dict(game_id=game, active_player_id=B, battle_round=1)
    validation = dict(proposal_request_id=key, proposal_kind="charge_move", is_valid=True, status="valid", violations=[])
    expected = dict(turn, phase="charge", unit_instance_id=units[B], request_id=key, proposal_request_id=key,
                    phase_body_status="charge_move_declined", result_id=record["result"]["result_id"],
                    proposal_validation=validation)
    require(digest(declined) == digest(expected), "wrong Charge decline or validation")
    return turn


def check_history(events, before, frame):
    require([e["event_type"] for e in events] == OPENING[:2] + charge_end_events(frame.viewer),
            "unexpected decline or continuation events")
    turn = check_decline(events, before, frame)
    return check_charge_end(events[2:], turn, frame, [units[A]])


def charge_end_events(viewer):
    ending = fight.consolidate.KINDS[2:]
    if viewer == B:
        ending.insert(7, fight.consolidate.CHECKPOINT)
    return OPENING[2:] + ending


def check_charge_end(events, turn, frame, targets):
    """Charge completion through an empty Fight and A's unanswered round-two Blessings."""
    game = frame.view["game_id"]
    split = len(OPENING) - 2
    opening, tail = events[:split], events[split:]
    done, advanced = opening[0]["payload"], opening[4]["payload"]
    require(digest(done) == digest(dict(turn, phase="charge", phase_body_status="charge_phase_complete",
                                            skipped_unit_ids=[]))
            and digest(advanced) == digest(dict(turn, completed_phase="charge", next_phase="fight",
                                                phase_body_status="charge_phase_complete")),
            "wrong decline, validation or Charge completion")
    # Check the five public Fight snapshots, including both movement steps and the final registry.
    for event in (*opening[7:], tail[0], tail[3]):
        status = event["payload"]
        co.pile.impact.check_phase(status, game, "fight")
        state = status["fight_phase_state"]
        order = state["fight_order_state"]
        require(order["fights_first_registry"] == dict(sources=[]) and order["selected_to_fight_unit_ids"] == []
                and order["engaged_at_fight_step_start_unit_ids"] == [] and state["active_activation"] is None
                and order["activation_selections"] == [] and state["attack_sequence"] is None
                and state["pile_in_state"]["completed_unit_ids"] == state["consolidate_state"]["completed_unit_ids"] == [],
                "unexpected Fights First, engagement, activation or movement")
    if frame.viewer == B:
        commit = tail[7]["payload"]
        checkpoint = commit["checkpoint"]
        co.pile.impact.check_phase(checkpoint, game, "fight")
        require(commit["scoring_player_id"] == checkpoint["player_id"] == B
                and commit["objective_control_record_id"] in tail[5]["payload"]["record_ids"],
                "wrong player or objective for the end-turn checkpoint")
    transition = events[-5]["payload"]
    asked, notice = (e["payload"] for e in events[-2:])
    expected = dict(game_id=game, battle_round=2, active_player_id=A, completed_phase="fight", next_phase="command",
                    phase_body_status="fight_phase_complete")
    require(digest(transition) == digest(expected) and digest(asked) == frame.row["decision"]
            and digest(notice) == digest(dict(request_id=asked["request_id"], actor_id=A, game_id=game,
                                              battle_round=2, decision_type=NEXT)), "wrong round-two handoff")
    payload, ui = asked["payload"], frame.request["interaction"]
    ids = [o["option_id"] for o in asked["options"]]
    die = events[-3]["payload"]
    require(payload["game_id"] == game and payload["phase"] == "command"
            and type(payload["battle_round"]) is int and payload["battle_round"] == 2
            and payload["effect_kind"] == die["spec"]["roll_type"] == fight.consolidate.BLESSINGS
            and die["spec"]["actor_id"] == A and digest(payload["roll_state"]) == digest(fight.roll_state(events[-3]))
            and payload["target_unit_instance_ids"] == targets and payload["idol_source_model_ids"] == [models[A]]
            and fight.distinct(ids) and co.rect.CHOICES[NEXT] in ids and ui["submission_kind"] == "finite"
            and ui["interaction_kind"] == "opportunity_window" and ui["constraints"]["candidate_option_ids"] == ids,
            "wrong unanswered Blessings offer")
    return digest([dict(payload, roll_state=None), asked["options"]])


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(co.SESSION, session)
            and os.environ.get(ENV, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong receipt or session")
    for viewer in PLAYERS:
        row = baseline[viewer]
        require(set(row) == {"viewer", "revision", "cursor", "request", "decision", *SHARED}
                and row["viewer"] == viewer and type(row["revision"]) is int and row["revision"] > 0
                and row["cursor"].strip() and len(row["cursor"]) <= 2048 and row["request"].strip()
                and all(re.fullmatch(ow.SHA, row[k]) for k in ("decision", *SHARED)), "invalid viewer receipt")
    require(all(baseline[A][k] == baseline[B][k] for k in SHARED), "inconsistent public receipt")
    offers = {}
    for viewer in PLAYERS:
        before = baseline[viewer]
        frame = snapshot(session, viewer, NEXT)
        require(frame.revision > before["revision"] and all(before[k] == frame.row[k] for k in SHARED),
                "no advance or changed positions, wounds or CP")
        events = ow.multi.viewer_events(session, viewer, before, frame.row, frame.view)
        offers[viewer] = check_history(events, before, frame)
    require(offers[A] == offers[B], "public Blessings offers disagree")


def credentials(actors):
    for actor in actors:
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")


def run_cli(description, prefix, make_receipt, verify_receipt):
    parser = argparse.ArgumentParser(description=description, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(prefix + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected a private receipt")
    credentials(PLAYERS if args.verify else (core.ADMIN, *PLAYERS))
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            private = json.dumps(make_receipt(), allow_nan=False)
            require(len(private.encode()) <= 8192, "oversized receipt")
            stream.write(private)
        return True
    require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
    verify_receipt(json.loads(path.read_bytes()))
    return False


def main():
    if run_cli(__doc__, PREFIX, prepare, verify):
        print("Decline B's optional Charge Move once. Stop before A's round-two Blessings decision.")
    else:
        print("PASS - both histories confirm one decline, unchanged vehicles, no Fights First and A's next offer.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Charge decline 49.4 failed - {type(error).__name__}") from None
