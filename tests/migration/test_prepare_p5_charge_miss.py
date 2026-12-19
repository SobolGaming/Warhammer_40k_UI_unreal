"""Offline controls for one declined Charge re-roll and a recorded miss."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_charge_miss.py")))
fixture = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_charge.py")))
base, A, B, UNITS = fixture.base, fixture.A, fixture.B, fixture.UNITS
GAME = "p3rect-" + "a" * 32
SESSION = "session-" + GAME


def gain(player, active):
    shared = dict(player_id=player, battle_round=1, source_kind="command_phase_start",
                  source_id="gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-" + active)
    tx = dict(**shared, amount=1, cap_exempt=True, transaction_id="gain-" + active + "-" + player)
    return dict(**shared, status="applied", capped_reason=None, transaction=tx, requested_amount=1, applied_amount=1)


def history(viewer, faces=(3, 6)):
    previous, _, offer = fixture.history(viewer, faces)
    started = previous[3]["payload"]
    source, state = started["charge_roll_request"], started["charge_roll_state"]
    issued = base.decision(offer)
    ctx = issued["payload"]["stratagem_context"]
    source["game_id"] = ctx["game_id"] = issued["payload"]["opportunity_window"]["timing_window"]["game_id"] = GAME
    issued["options"][0]["payload"]["context"] = deepcopy(ctx)
    result = dict(actor_id=A, decision_type="use_stratagem", request_id=issued["request_id"],
                  result_id="decline-" + viewer, selected_option_id="decline_stratagem_window",
                  payload=deepcopy(issued["options"][1]["payload"]))
    record = dict(request=issued, result=result)
    declined = dict(game_id=GAME, battle_round=1, phase="charge", player_id=A, active_player_id=A,
                    trigger_kind="after_dice_roll", timing_window_id=ctx["timing_window_id"], decision_type="use_stratagem",
                    request_id=issued["request_id"], result_id=result["result_id"])
    total = sum(faces)
    raw = dict(roll_id=state["original_result"]["roll_id"], roll_type="charge_roll", value=total,
               component_values=list(faces), result_override=None)
    modified = dict(unmodified=raw, intrinsic_offset=0, modifiers=[], unbounded_value=total,
                    modified_value=total, final_value=total, applied_modifier_ids=[])
    budget = dict(modified_roll=deepcopy(modified), distance_modifiers=[], maximum_distance_inches=float(total),
                  roll_limit=None)
    settled = dict(request=source, roll_state=state, value=total, modified_roll=modified, movement_budget=budget,
                   reachable_target_distances_inches={}, move_available=False, status="no_move_possible")
    resolved = dict(phase="charge", unit_instance_id=UNITS[A], roll_result=settled, maximum_distance_inches=float(total),
                    charge_roll_modifiers=[], charge_move_available=False, reachable_target_unit_instance_ids=[],
                    reachable_target_distances_inches={}, phase_body_status="no_move_possible")
    view = base.opportunity(viewer)
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    rows[check.rect.MODELS[A]]["pose"]["position"]["x_inches"] = 21.5
    ledgers = check.roll.ledger_map(view)
    for player in (A, B):
        ledgers[player]["transactions"] = [gain(player, A)["transaction"]]
    original = dict(revision=base.REVISIONS[viewer], cursor="start-" + viewer, request=issued["request_id"],
                    faces=list(faces), source=check.digest(source), decision=check.digest(issued),
                    ledgers=check.digest(ledgers), rows=check.digest(rows))
    gains = [gain(player, B) for player in (A, B)]
    for item in gains:
        ledger = ledgers[item["player_id"]]
        ledger["command_points"] = 2
        ledger["transactions"].append(deepcopy(item["transaction"]))
    step = dict(game_id=GAME, phase="command", active_player_id=B, battle_round=1, command_point_gains=deepcopy(gains))
    view.update(game_id=GAME, current_battle_phase="movement", active_player_id=B)
    unit = dict(unit_location="battlefield", unit_instance_id=UNITS[B], component_unit_instance_ids=[UNITS[B]],
                model_instance_ids=[check.rect.MODELS[B]])
    request = view["pending_decision"]
    request.update(actor_id=B, decision_type="select_movement_unit", request_id="move-" + viewer,
                   payload=dict(game_id=GAME, phase="movement", active_player_id=B, battle_round=1),
                   options=[dict(option_id=UNITS[B], payload=unit)])
    completion = dict(game_id=GAME, battle_round=1, active_player_id=A, phase="charge",
                      phase_body_status="charge_phase_complete", skipped_unit_ids=[])
    records = [("decision_recorded", record), ("stratagem_window_declined", declined),
               ("charge_roll_resolved", resolved), ("charge_no_move_possible", deepcopy(resolved)),
               ("charge_phase_completed", completion), ("command_points_gained", gains[0]), ("command_points_gained", gains[1]),
               ("command_step_started", step), ("decision_requested", base.decision(request))]
    events = [dict(event_type=kind, event_id=f"{viewer}-{i}", sequence_number=original["revision"] + i, payload=body)
              for i, (kind, body) in enumerate(records, 1)]
    revision = original["revision"] + len(events)
    meta = base.base.metadata(view, revision)
    meta.update(session_id=SESSION, game_id=GAME)
    delta = dict(schema_version="event-delta-v6-viewer-identities", visibility_role="player", session_id=SESSION,
                 game_id=GAME, supplied_cursor=original["cursor"], from_revision=original["revision"], to_revision=revision,
                 has_more=False, resync_required=False, projection_state_hash=view["projection_state_hash"], events=events)
    return SimpleNamespace(original=original, revision=revision, view=view, meta=meta, delta=delta, events=events,
                           record=record, declined=declined, resolved=resolved, ledgers=ledgers, rows=rows, request=request)


class ChargeMissChecks(unittest.TestCase):
    def setUp(self):
        self.a, self.b = history(A), history(B)
        self.command = self.enterContext(patch.object(check.core, "command"))
        self.read = self.enterContext(patch.object(check.core, "projection"))
        self.get = self.enterContext(patch.object(check.core, "request"))

    def verify(self):
        self.read.side_effect = [(side.revision, side.view) for side in (self.a, self.b)]
        self.get.side_effect = [self.a.meta, self.a.delta, self.b.meta, self.b.delta]
        check.verify({"session_id": SESSION, "baseline": {A: self.a.original, B: self.b.original}})

    def reject(self, *mutations):
        for row, key, value in mutations:
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                self.verify()

    def test_prepare_stops_on_long_or_inconsistent_roll_without_retrying(self):
        for first, second in (([5, 6], [5, 6]), ([6, 6], [6, 6]), ([3, 6], [6, 3]), ([True, 4], [True, 4])):
            saved = {"baseline": {A: {"faces": first}, B: {"faces": second}}}
            with self.subTest(faces=first), patch.object(check.initial, "prepare", return_value=saved) as setup:
                with self.assertRaises(SystemExit):
                    check.prepare()
                setup.assert_called_once_with()
        self.command.assert_not_called()

    def test_short_roll_verifies_both_viewer_histories_without_commands(self):
        for faces in ((1, 1), (6, 4), (3, 6)):
            self.a, self.b = history(A, faces), history(B, faces)
            self.verify()
        self.assertEqual(self.read.call_args_list, [call(SESSION, A), call(SESSION, B)] * 3)
        self.command.assert_not_called()

    def test_decline_must_match_prepared_option_and_window(self):
        a = self.a
        result = a.record["result"]
        self.reject((a.original, "decision", "other"), (a.original, "request", "old"),
                    (result, "actor_id", B), (result, "selected_option_id", check.decl.REROLL),
                    (result, "payload", {}), (a.declined, "timing_window_id", "other"),
                    (a.declined, "result_id", "stale"), (a.declined, "trigger_kind", "other"))

    def test_identical_resolution_copies_still_require_the_original_roll_and_no_move(self):
        a = self.a
        settled = a.resolved["roll_result"]
        a.events[3]["payload"] = a.resolved
        self.reject((settled["request"], "request_id", "old"), (settled["request"], "source_decision_result_id", "stale"),
                    (settled["roll_state"], "current_values", [6, 3]), (settled["roll_state"], "rerolls", [{}]),
                    (settled["roll_state"]["original_result"], "roll_id", "other"), (settled, "value", 10),
                    (settled["movement_budget"], "maximum_distance_inches", 11.0), (settled, "move_available", True),
                    (settled["modified_roll"], "final_value", 10), (a.resolved, "charge_move_available", True),
                    (a.resolved, "reachable_target_unit_instance_ids", [UNITS[B]]), (settled, "status", "move_pending"))

    def test_partial_duplicate_or_extra_events_fail_for_either_viewer(self):
        for side in (self.a, self.b):
            events = side.events
            self.reject((events[4]["payload"], "game_id", "other"), (events[4]["payload"], "active_player_id", B),
                        (events[3]["payload"], "maximum_distance_inches", 7), (events[2], "sequence_number", 0),
                        (events[1], "event_id", events[0]["event_id"]), (side.delta, "supplied_cursor", "wrong"),
                        (side.delta, "has_more", True), (side.delta, "events", events[:-1]))
            for kind in ("command_points_spent", "stratagem_used", "dice_rolled", "charge_move_required",
                         "charge_targets_selected", "charge_move_completed", "decision_recorded"):
                extra = dict(event_type=kind, event_id="extra", sequence_number=side.revision, payload={})
                last = {**events[-1], "sequence_number": side.revision + 1}
                with self.subTest(kind=kind), self.assertRaises(SystemExit):
                    check.check_events([*events[:-1], extra, last], GAME, side.original, side.request, side.ledgers)

    def test_one_command_step_gain_per_player_and_unchanged_previous_ledger(self):
        b = self.b
        gains = [e["payload"] for e in b.events[5:7]]
        self.reject((b.events[7]["payload"], "active_player_id", A), (gains[1], "player_id", A),
                    (b.ledgers[A], "command_points", 1), (b.ledgers[B]["transactions"][0], "amount", 2),
                    (b.ledgers[B]["transactions"][-1], "transaction_id", "other"))
        b.events[7]["payload"]["command_point_gains"] = gains
        b.ledgers[A]["transactions"][-1] = gains[0]["transaction"]
        self.reject((gains[0], "applied_amount", True), (gains[0]["transaction"], "amount", -1),
                    (gains[0]["transaction"], "cap_exempt", False), (gains[0], "source_id", "other"))

    def test_both_projections_must_be_current_with_unchanged_models_and_b_movement(self):
        b = self.b
        self.reject((b.meta, "server_contract_version", "46.0.0"), (b.meta, "projection_state_hash", "a" * 64),
                    (b.meta, "session_revision", b.revision - 1), (b.view, "active_player_id", A),
                    (b.view, "current_battle_phase", "charge"), (b.view, "pending_proposal", {}),
                    (b.rows[check.rect.MODELS[A]], "extra", True), (b.request, "request_id", "different"))
        for key, value in (("actor_id", A), ("decision_type", "select_charge_targets")):
            with self.subTest(key=key), patch.dict(b.request, {key: value}), patch.dict(
                    b.events[-1]["payload"], {key: value}), self.assertRaises(SystemExit):
                self.verify()
        b.events[-1]["payload"]["options"] = b.request["options"]
        self.reject((b.request["options"][0]["payload"], "unit_instance_id", UNITS[A]))


if __name__ == "__main__":
    unittest.main()
