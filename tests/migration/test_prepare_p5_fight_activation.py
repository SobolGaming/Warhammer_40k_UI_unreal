"""Synthetic offline controls for the normal Fight activation and Apoplectic Clarity handoff."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_fight_activation.py")))
hack = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_fight_stratagem.py")))
A, B, units = check.A, check.B, check.units
TRIGGER = "just_after_friendly_unit_selected_to_fight"
SESSION = "session-p3rect-" + "a" * 32


def history():
    _, _, activation = hack.history()
    issued = check.roll.decision_fields(activation)
    option, = issued["options"]
    option["option_id"] = "opaque choice"
    result = dict(actor_id=B, request_id=issued["request_id"], decision_type="select_fight_activation",
                  selected_option_id=option["option_id"], result_id="chosen", payload=deepcopy(option["payload"]))
    record = dict(record_id="record", request=issued, result=result)
    selection = dict(request_id="activate", result_id="chosen", player_id=B, unit_instance_id=units[B],
                     fight_type="normal", interrupt_id=None, battle_round=1, ordering_band="fights_first",
                     eligibility_reasons=["charged_this_turn", "engaged_at_fight_step_start", "currently_engaged"])
    selected = dict(game_id="game", phase="fight", battle_round=1, phase_body_status="fight_activation_recorded",
                    activation_selection=selection)
    turn = dict(game_id="game", phase="fight", battle_round=1, active_player_id=B, player_id=B)
    trigger = dict(activation_selection=deepcopy(selection), selected_to_fight_unit_instance_id=units[B],
                   selected_unit_instance_id=units[B])
    ctx = dict(turn, timing_window_id="window", trigger_kind=TRIGGER, trigger_payload=trigger)
    definition = dict(name="Apoplectic Clarity", command_point_cost=1, stratagem_id="apoplectic-clarity",
                      source_id="gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:apoplectic-clarity",
                      timing=dict(phase="fight", trigger_kind=TRIGGER, timing_window_id=None),
                      target_spec=dict(target_policy_id="selected_to_fight_unit"))
    catalog = dict(definition=definition, detachment_id="brazen-engines", availability_kind="detachment", disabled=False)
    binding = dict(target_kind="friendly_unit", target_player_id=B, target_unit_instance_id=units[B])
    use = dict(submission_kind="use_stratagem", target_binding=binding, effect_selection=None,
               catalog_record=catalog, context=deepcopy(ctx))
    decline = dict(option_id="decline_stratagem_window", label="Decline Stratagem Window",
                   payload=dict(submission_kind="decline_stratagem_window"))
    options = [dict(option_id="offer", label="Apoplectic Clarity", payload=use), decline]
    asked = dict(actor_id=B, decision_type="use_stratagem", request_id="clarity", options=options,
                 payload=dict(finite=True, stratagem_context=ctx))
    opened = dict(turn, request_id="clarity", stratagem_context=deepcopy(ctx),
                  phase_body_status="selected_to_fight_stratagem_pending")
    rows = [("decision_recorded", record), ("fight_activation_selected", selected),
            ("decision_requested", asked), ("selected_to_fight_stratagem_window_opened", opened)]
    events = [dict(event_type=kind, event_id=f"event-{i}", sequence_number=i, payload=value)
              for i, (kind, value) in enumerate(rows, 22)]
    original = dict(revision=21, request="activate", option=option["option_id"], decision=check.digest(issued),
                    rows="board", ledgers="balances", cursor="cursor")
    return events, original, dict(deepcopy(asked), is_parameterized=False)


class FightActivationTests(unittest.TestCase):
    def setUp(self):
        self.events, self.original, self.pending = history()
        self.record, self.selected, self.asked, self.opened = (e["payload"] for e in self.events)
        self.issued, self.result = self.record["request"], self.record["result"]
        self.selection = self.selected["activation_selection"]
        self.ctx = self.asked["payload"]["stratagem_context"]
        self.use = self.asked["options"][0]["payload"]

    def reject(self, *changes, match_offer=False, match_pending=False):
        for row, key, value in changes:
            with self.subTest(key=key, value=value), patch.dict(row, {key: value}):
                before = dict(self.original, decision=check.digest(self.issued)) if match_offer else self.original
                pending = dict(deepcopy(self.asked), is_parameterized=False) if match_pending else self.pending
                with self.assertRaises(SystemExit):
                    check.check_events(self.events, "game", before, pending)

    def test_one_opaque_normal_choice_then_clarity(self):
        check.check_events(self.events, "game", self.original, self.pending)

    def test_exact_viewer_history(self):
        self.reject((self.original, "revision", 20), (self.original, "decision", "stale"),
                    (self.events[1], "event_type", "eligible_to_fight_pass_recorded"),
                    (self.events[2], "event_id", self.events[1]["event_id"]), (self.events[3], "sequence_number", 31))
        extra = dict(self.events[0], event_id="extra", sequence_number=26)
        for events in (self.events[:-1], self.events + [extra]):
            with self.subTest(length=len(events)), self.assertRaises(SystemExit):
                check.check_events(events, "game", self.original, self.pending)

    def test_normal_fights_first_for_b_only(self):
        payload = self.issued["payload"]
        choice = self.issued["options"][0]["payload"]
        self.reject((self.issued, "actor_id", A), (payload, "eligible_pass_available", True),
                    (payload, "ordering_band", "remaining"), (payload["eligible_contexts"][0], "player_id", A),
                    (payload["step_states"][2], "status", "complete"), (payload, "battle_round", True),
                    (choice, "fight_type", "pass"), (choice, "unit_instance_id", units[A]),
                    (choice["eligibility_context"], "closest_enemy_distance_inches", 2), match_offer=True)

    def test_result_must_use_exact_request_option_and_payload(self):
        self.reject((self.original, "request", "stale"), (self.original, "option", "stale"),
                    (self.result, "actor_id", A), (self.result, "request_id", "other"),
                    (self.result, "selected_option_id", "normal"), (self.result, "result_id", ""),
                    (self.result["payload"], "fight_type", "pass"), (self.result["payload"], "battle_round", True))

    def test_selection_tracks_the_accepted_choice(self):
        self.reject((self.selected, "game_id", "other"), (self.selected, "phase", "charge"),
                    (self.selected, "phase_body_status", "other"), (self.selection, "player_id", A),
                    (self.selection, "unit_instance_id", units[A]), (self.selection, "request_id", "other"),
                    (self.selection, "result_id", "other"), (self.selection, "interrupt_id", "interrupt"),
                    (self.selection, "eligibility_reasons", []), (self.selection, "ordering_band", "remaining"))

    def test_following_trigger_binds_the_same_selection(self):
        trigger = self.ctx["trigger_payload"]
        self.reject((self.ctx, "trigger_kind", "during_phase"), (self.ctx, "timing_window_id", ""),
                    (trigger, "selected_to_fight_unit_instance_id", units[A]), (trigger, "selected_unit_instance_id", units[A]),
                    (trigger["activation_selection"], "result_id", "other"), (self.use["context"], "player_id", A),
                    (self.opened["stratagem_context"], "timing_window_id", "other"), match_pending=True)

    def test_b_has_a_new_finite_window_and_current_projection(self):
        self.reject((self.pending, "request_id", "other"), (self.pending, "is_parameterized", True),
                    (self.opened, "request_id", "other"), (self.opened, "player_id", A))
        self.reject((self.asked, "actor_id", A), (self.asked, "request_id", "activate"),
                    (self.asked["payload"], "finite", False), (self.asked["options"][0], "option_id", check.DECLINE),
                    (self.asked["options"][1]["payload"], "submission_kind", "use_stratagem"), match_pending=True)

    def test_only_apoplectic_clarity_for_the_selected_friendly_unit(self):
        binding = self.use["target_binding"]
        catalog = self.use["catalog_record"]
        definition = catalog["definition"]
        self.reject((binding, "target_player_id", A), (binding, "target_unit_instance_id", units[A]),
                    (binding, "target_kind", "enemy_unit"), (catalog, "disabled", True),
                    (definition, "name", "Hack and Slash"), (definition, "source_id", "other"),
                    (definition, "command_point_cost", True), (definition["timing"], "phase", "shooting"),
                    (definition["target_spec"], "target_policy_id", "other"), match_pending=True)

    def test_prepare_declines_once_as_b_and_retains_each_summary(self):
        events, original, pending = hack.history()
        offer = dict(events[0]["payload"]["request"], is_parameterized=False)
        before = {p: dict(original, rows="board", ledgers="balances", summary={"viewer": p}) for p in (A, B)}
        saved = dict(session_id=SESSION, baseline=before)
        view = dict(game_id="game")
        row = dict(self.original, decision=check.digest(check.roll.decision_fields(pending)))
        reads = [(before[B], view, offer)] + [(dict(row, cursor=p), view, pending) for p in (A, B)]
        with patch.object(check.hack, "prepare", return_value=saved), patch.object(check.hack, "verify") as verify, \
                patch.object(check.pile, "snapshot", side_effect=reads), patch.object(check.core, "command") as command, \
                patch.object(check.pile.multi, "viewer_events", return_value=events):
            after = check.prepare()
        command.assert_called_once_with(SESSION, B, original["revision"],
                                        dict(submission_kind="finite_option", option_id=check.DECLINE), original["request"])
        verify.assert_called_once_with(saved)
        for viewer, row in after["baseline"].items():
            self.assertEqual(row["summary"], before[viewer]["summary"])
            self.assertEqual(row["cursor"], viewer)
            self.assertEqual(row["option"], pending["options"][0]["option_id"])

    def test_stale_decline_never_submits(self):
        before = dict(self.original)
        saved = dict(session_id=SESSION, baseline={B: before})
        with patch.object(check.hack, "prepare", return_value=saved), patch.object(check.core, "command") as command, \
                patch.object(check.pile, "snapshot", return_value=(dict(before, revision=22), {}, {})):
            with self.assertRaises(SystemExit):
                check.prepare()
        command.assert_not_called()

    def test_each_viewer_uses_own_history_and_unchanged_board_and_ledgers(self):
        before = {p: dict(self.original, cursor=p) for p in (A, B)}
        saved = dict(session_id=SESSION, baseline=before)
        row = dict(rows="board", ledgers="balances")
        view = dict(game_id="game")
        before[A]["revision"] = 83
        history_a = [dict(event, sequence_number=i) for i, event in enumerate(self.events, 84)]

        def events(session, viewer, original, snapshot, projection):
            return history_a if viewer == A else self.events

        with patch.object(check.pile, "snapshot", return_value=(row, view, self.pending)), \
                patch.object(check.pile.multi, "viewer_events", side_effect=events) as read:
            check.verify(saved)
            self.assertEqual(read.call_args_list, [call(SESSION, p, before[p], row, view) for p in (A, B)])
            for p in (A, B):
                for key in ("rows", "ledgers"):
                    with self.subTest(viewer=p, field=key), patch.dict(before[p], {key: "changed"}):
                        with self.assertRaises(SystemExit):
                            check.verify(saved)
