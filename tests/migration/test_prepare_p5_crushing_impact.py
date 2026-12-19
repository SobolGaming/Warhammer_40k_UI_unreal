"""Offline controls for one Crushing Impact decline and the pending Fight decision."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_crushing_impact.py")))
base = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_declaration.py")))
A, B, UNITS, MODELS = base.A, base.B, base.UNITS, base.MODELS
GAME, SESSION = base.base.GAME, base.base.SESSION
TURN = dict(game_id=GAME, battle_round=1, active_player_id=B)
DECLINE = "decline_stratagem_window"
FIGHT = "select_faction_rule_fight_phase_start_option"
TRIGGER = "after_unit_ends_charge_move"


def offer(viewer):
    ctx = dict(**TURN, phase="charge", player_id=B, trigger_kind=TRIGGER, timing_window_id="impact-" + viewer,
               trigger_payload=dict(triggering_unit_instance_id=UNITS[B], trigger_event_id="move-" + viewer))
    definition = dict(name="Crushing Impact", stratagem_id="crushing-impact", handler_id="core:crushing-impact",
                      source_id="gw-11e-core-stratagems:core:crushing-impact", command_point_cost=1,
                      timing=dict(trigger_kind=TRIGGER, phase="charge"))
    choice = dict(submission_kind="use_stratagem", context=deepcopy(ctx),
                  catalog_record=dict(availability_kind="core", disabled=False, definition=definition),
                  target_binding=dict(target_kind="friendly_unit", target_player_id=B, target_unit_instance_id=UNITS[B]),
                  effect_selection=dict(model_instance_id=MODELS[B], enemy_target_unit_instance_id=UNITS[A]))
    use = dict(option_id="use-" + viewer, label="Crushing Impact", payload=choice)
    decline = dict(option_id=DECLINE, label="Decline Stratagem Window", payload=dict(submission_kind=DECLINE))
    return dict(actor_id=B, request_id="request-" + viewer, decision_type="use_stratagem", options=[use, decline],
                payload=dict(finite=True, timing_participant_id="participant-" + viewer, stratagem_context=ctx))


def fight(viewer):
    common = dict(**TURN, phase="fight", player_id=B, optional=True, ability_name="Terror of Khorne",
                  source_unit_instance_id=UNITS[B], source_model_instance_id=None, hook_id="catalog-ir:selected-target-effect",
                  submission_kind="catalog_selected_target_fight_start_effect")
    selected = dict(option_id="select-" + viewer, target_unit_instance_id=UNITS[A])
    ctx = dict(**common, available_target_unit_instance_ids=[UNITS[A]], available_catalog_selected_target_options=[selected])
    use = dict(option_id=selected["option_id"], label="Select " + UNITS[A],
               payload=dict(**common, use_ability=True, selected_catalog_target_effect=deepcopy(selected)))
    decline = dict(option_id="pass-" + viewer, label="Do not use this ability",
                   payload=dict(**common, use_ability=False, selected_catalog_target_effect=None))
    return dict(actor_id=B, request_id="fight-" + viewer, decision_type=FIGHT, options=[use, decline], payload=ctx)


def history(viewer):
    issued, asked = offer(viewer), fight(viewer)
    result = dict(request_id=issued["request_id"], result_id="result-" + viewer, actor_id=B, decision_type="use_stratagem",
                  selected_option_id=DECLINE, payload=dict(submission_kind=DECLINE))
    declined = dict(**TURN, phase="charge", player_id=B, trigger_kind=TRIGGER, timing_window_id="impact-" + viewer,
                    request_id=issued["request_id"], result_id=result["result_id"], decision_type="use_stratagem")
    done = dict(**TURN, phase="charge", phase_body_status="charge_phase_complete", skipped_unit_ids=[])
    control = dict(game_id=GAME, battle_round=1, phase="charge", record_ids=["record-" + viewer])
    end = dict(timing_window=dict(**TURN, phase="charge", window_id="end-" + viewer,
                                  descriptor=dict(phase="charge", trigger_kind="end_phase")))
    advance = dict(**TURN, completed_phase="charge", next_phase="fight", phase_body_status="charge_phase_complete")
    start = dict(timing_window=dict(**TURN, phase="fight", window_id="start-" + viewer,
                                    descriptor=dict(phase="fight", trigger_kind="start_phase")))
    opened = dict(**TURN, phase="fight", decision_type=FIGHT, actor_id=B, request_id=asked["request_id"])
    records = [("decision_recorded", dict(request=issued, result=result)), ("stratagem_window_declined", declined),
               ("charge_phase_completed", done), ("end_boundary_objective_control_determined", control),
               ("timing_window_opened", end), ("timing_window_resolved", deepcopy(end)),
               ("battle_phase_completed", advance), ("timing_window_opened", start),
               ("decision_requested", asked), ("fight_phase_start_faction_rule_requested", opened)]
    view = base.shooting(viewer)
    view.update(game_id=GAME, active_player_id=B, current_battle_phase="fight",
                public_command_point_ledgers=[dict(player_id=p, command_points=2, transactions=[]) for p in (A, B)])
    view["pending_decision"].update(deepcopy(asked))
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    for player, x in ((A, 21.5), (B, 29.5)):
        rows[MODELS[player]]["pose"]["position"].update(x_inches=x, y_inches=57.46)
    before = base.REVISIONS[viewer]
    original = dict(revision=before, cursor="before-" + viewer, request=issued["request_id"],
                    decision=check.digest(issued), ledgers=check.digest(check.roll.ledger_map(view)), rows=check.digest(rows))
    events = [dict(event_type=kind, event_id=f"event-{viewer}-{i}", sequence_number=before + i, payload=body)
              for i, (kind, body) in enumerate(records, 1)]
    revision = before + len(events)
    meta = base.metadata(view, revision)
    meta.update(game_id=GAME, session_id=SESSION)
    delta = dict(schema_version="event-delta-v6-viewer-identities", session_id=SESSION, visibility_role="player",
                 game_id=GAME, supplied_cursor=original["cursor"], from_revision=before, to_revision=revision,
                 events=events, has_more=False, resync_required=False, projection_state_hash=view["projection_state_hash"])
    return SimpleNamespace(original=original, issued=issued, result=result, declined=declined, events=events,
                           asked=asked, opened=opened, revision=revision, view=view, meta=meta, delta=delta, rows=rows)


class CrushingImpactChecks(unittest.TestCase):
    def setUp(self):
        self.a, self.b = history(A), history(B)
        self.command = self.enterContext(patch.object(check.core, "command"))
        self.read = self.enterContext(patch.object(check.core, "projection"))
        self.get = self.enterContext(patch.object(check.core, "request"))

    def verify(self):
        self.read.side_effect = [(s.revision, s.view) for s in (self.a, self.b)]
        self.get.side_effect = [self.a.meta, self.a.delta, self.b.meta, self.b.delta]
        check.verify(dict(session_id=SESSION, baseline={A: self.a.original, B: self.b.original}))

    def reject(self, *mutations):
        for row, key, value in mutations:
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                self.verify()

    def test_both_viewer_histories_stop_before_fight_without_submissions(self):
        self.verify()
        self.assertEqual(self.read.call_args_list, [call(SESSION, A), call(SESSION, B)])
        self.command.assert_not_called()

    def test_charge_offer_binds_visible_charger_enemy_model_and_integer_base_cost(self):
        issued = self.b.issued
        payload = issued["payload"]
        option = issued["options"][0]["payload"]
        definition = option["catalog_record"]["definition"]
        for row, key, value in ((option["target_binding"], "target_player_id", A),
                                (option["target_binding"], "target_unit_instance_id", UNITS[A]),
                                (option["effect_selection"], "model_instance_id", MODELS[A]),
                                (option["effect_selection"], "enemy_target_unit_instance_id", UNITS[B]),
                                (option["effect_selection"], "extra", True), (definition, "command_point_cost", True),
                                (definition, "command_point_cost", 2), (definition, "handler_id", "other"),
                                (payload, "timing_participant_id", ""), (option["context"], "timing_window_id", "stale"),
                                (issued["options"][1], "option_id", "another"), (issued, "actor_id", A)):
            # A matching digest alone cannot establish that this was a valid offer.
            with self.subTest(key=key), patch.dict(row, {key: value}), patch.dict(
                    self.b.original, decision=check.digest(issued)), self.assertRaises(SystemExit):
                self.verify()

    def test_recorded_option_and_decline_match_original_request_window_and_result(self):
        a = self.a
        self.reject((a.original, "decision", "other"), (a.original, "request", "stale"),
                    (a.result, "actor_id", A), (a.result, "decision_type", "other"),
                    (a.result, "request_id", "other"), (a.result, "result_id", ""),
                    (a.result, "selected_option_id", a.issued["options"][0]["option_id"]), (a.result, "payload", {}),
                    (a.declined, "timing_window_id", "other"), (a.declined, "trigger_kind", "after_dice_roll"),
                    (a.declined, "battle_round", True), (a.declined, "player_id", A), (a.declined, "result_id", "old"))

    def test_incomplete_duplicate_cross_viewer_or_extra_history_fails(self):
        a = self.a
        self.reject((a.delta, "events", a.events[:-1]), (a.delta, "has_more", True), (a.delta, "supplied_cursor", "other"),
                    (a.events[1], "sequence_number", a.events[0]["sequence_number"]),
                    (a.events[2], "event_id", a.events[1]["event_id"]), (a.events[3], "event_id", ""),
                    (a.events[0], "payload", self.b.events[0]["payload"]))
        for kind in ("stratagem_used", "command_points_spent", "crushing_impact_resolved", "decision_recorded"):
            extra = dict(event_type=kind, event_id="extra", sequence_number=a.revision + 1, payload={})
            with self.subTest(kind=kind), self.assertRaises(SystemExit):
                check.check_events([*a.events, extra], GAME, a.original, a.view["pending_decision"])

    def test_charge_and_fight_boundaries_must_be_from_the_same_turn(self):
        done, control, start, end, advance, fight = [e["payload"] for e in self.b.events[2:8]]
        self.reject((done, "skipped_unit_ids", [UNITS[B]]), (control, "game_id", "other"),
                    (end["timing_window"], "window_id", "other"), (advance, "active_player_id", A),
                    (advance, "next_phase", "command"), (fight["timing_window"]["descriptor"], "trigger_kind", "end_phase"),
                    (fight["timing_window"], "window_id", start["timing_window"]["window_id"]))

    def test_both_ledgers_and_vehicle_rows_must_stay_unchanged(self):
        for side in (self.a, self.b):
            for ledger in side.view["public_command_point_ledgers"]:
                self.reject((ledger, "command_points", 1), (ledger, "transactions", [{"amount": -1}, {"amount": 1}]))
            self.reject((side.rows[MODELS[B]], "extra", True), (side.view, "current_battle_phase", "charge"),
                        (side.view, "pending_proposal", {}), (side.meta, "session_revision", side.revision - 1))

    def test_fight_request_binds_the_pending_unit_ability_and_one_enemy(self):
        b = self.b
        self.reject((b.opened, "request_id", "other"), (b.opened, "actor_id", A), (b.asked, "request_id", "stale"))
        # Alter both the event and projection to exercise the independent ability checks.
        b.view["pending_decision"].update(b.asked)
        ctx = b.asked["payload"]
        use, decline = b.asked["options"]
        self.reject((ctx, "ability_name", "other"), (ctx, "source_unit_instance_id", UNITS[A]),
                    (ctx, "source_model_instance_id", MODELS[B]), (ctx, "optional", 1),
                    (ctx, "available_target_unit_instance_ids", [UNITS[B]]), (decline, "option_id", use["option_id"]),
                    (decline["payload"], "use_ability", True), (use["payload"], "selected_catalog_target_effect", None))


if __name__ == "__main__":
    unittest.main()
