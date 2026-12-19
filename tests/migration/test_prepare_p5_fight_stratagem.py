"""Synthetic offline controls for B declining Hack and Slash before choosing a Fight activation."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_fight_stratagem.py")))
pile = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_fight_pile_in.py")))
A, B, units = check.A, check.B, check.units
DECLINE = "decline_stratagem_window"
ACTIVATE = "select_fight_activation"


def history():
    issued, _ = pile.stratagem()
    use = issued["options"][1]["payload"]
    use["context"] = deepcopy(use["context"])
    catalog = use["catalog_record"]
    catalog.update(record_id="catalog", detachment_id="berzerker-warband")
    catalog["definition"].update(
        stratagem_id="000008431003", source_id="40k.app:world-eaters:berzerker-warband:hack-and-slash",
        handler_id="generic:rule-ir", category="battle_tactic",
        effect_descriptor="Improve the unit's melee AP by 1 for this phase.",
        effect_payload=dict(target_requires_charge_move_this_turn=True, target_forbidden_if_selected_to_fight=True))
    result = dict(actor_id=B, decision_type="use_stratagem", request_id=issued["request_id"], result_id="result",
                  selected_option_id=DECLINE, payload=dict(submission_kind=DECLINE))
    record = dict(record_id="record", request=issued, result=result)
    declined = dict(pile.TURN, player_id=B, trigger_kind="during_phase", timing_window_id="window",
                    decision_type="use_stratagem", request_id=issued["request_id"], result_id="result")

    common = dict(pile.TURN, player_id=B, ordering_band="fights_first")
    eligible = dict(battle_round=1, player_id=B, unit_instance_id=units[B], ordering_band="fights_first",
                    closest_enemy_distance_inches=0.25, more_than_pass_distance_from_all_enemies=False,
                    eligibility_reasons=["charged_this_turn", "engaged_at_fight_step_start", "currently_engaged"])
    steps = [dict(step="start", status="complete"), dict(step="pile_in", status="complete"),
             dict(step="fight", status="active"), dict(step="consolidate", status="pending"),
             dict(step="end", status="pending")]
    activation = dict(common, submission_kind=ACTIVATE, fight_type="normal", unit_instance_id=units[B],
                      eligibility_context=deepcopy(eligible))
    option = dict(option_id="fight:normal:" + units[B], label=units[B] + " normal", payload=activation)
    asked = dict(actor_id=B, decision_type=ACTIVATE, request_id="activate", options=[option],
                 payload=dict(common, eligible_contexts=[eligible], eligible_pass_available=False, step_states=steps))
    opened = dict(common, request_id="activate", eligible_unit_ids=[units[B]], eligible_pass_available=False,
                  phase_body_status="fight_activation_required")
    rows = [("decision_recorded", record), ("stratagem_window_declined", declined),
            ("decision_requested", asked), ("fight_activation_selection_requested", opened)]
    events = [dict(event_type=kind, event_id=f"event-{i}", sequence_number=i, payload=value)
              for i, (kind, value) in enumerate(rows, 18)]
    original = dict(revision=17, request=issued["request_id"], decision=check.digest(issued))
    return events, original, dict(deepcopy(asked), is_parameterized=False)


class FightStratagemHistoryTests(unittest.TestCase):
    def setUp(self):
        self.events, self.original, self.pending = history()
        self.record, self.declined, self.asked, self.opened = (e["payload"] for e in self.events)
        self.issued = self.record["request"]
        self.use = self.issued["options"][1]["payload"]

    def verify(self):
        check.check_events(self.events, "game", self.original, self.pending)

    def reject(self, *changes, match_offer=False, match_pending=False):
        for row, key, value in changes:
            with self.subTest(key=key, value=value), patch.dict(row, {key: value}):
                # Keep the independent copies consistent when testing the meaning of a decision.
                original = dict(self.original, decision=check.digest(self.issued)) if match_offer else self.original
                pending = dict(deepcopy(self.asked), is_parameterized=False) if match_pending else self.pending
                with self.assertRaises(SystemExit):
                    check.check_events(self.events, "game", original, pending)

    def test_b_declines_and_stops_at_normal_fight_activation(self):
        self.verify()

    def test_exact_four_event_history_bound_to_original_request(self):
        self.reject((self.original, "revision", 16), (self.original, "request", "stale"),
                    (self.original, "decision", "stale"), (self.events[1], "event_type", "stratagem_used"),
                    (self.events[2], "event_id", self.events[1]["event_id"]), (self.events[3], "sequence_number", 22))
        extra = dict(self.events[0], event_id="extra", sequence_number=22)
        for events in (self.events[:-1], self.events + [extra]):
            with self.subTest(length=len(events)), self.assertRaises(SystemExit):
                check.check_events(events, "game", self.original, self.pending)

    def test_offer_belongs_to_b_and_targets_only_bs_unit(self):
        binding = self.use["target_binding"]
        self.reject((self.issued, "actor_id", A), (self.issued["payload"], "finite", False),
                    (binding, "target_player_id", A), (binding, "target_unit_instance_id", units[A]),
                    (binding, "target_kind", "enemy_unit"), (self.use, "effect_selection", {}), match_offer=True)

    def test_catalog_identity_integer_cost_and_effect(self):
        catalog = self.use["catalog_record"]
        definition = catalog["definition"]
        flags = definition["effect_payload"]
        self.reject((catalog, "detachment_id", "other"), (catalog, "disabled", True),
                    (definition, "source_id", "other"), (definition, "command_point_cost", True),
                    (definition, "command_point_cost", 2), (definition, "effect_descriptor", "Other effect"),
                    (flags, "target_requires_charge_move_this_turn", False),
                    (flags, "target_forbidden_if_selected_to_fight", False), match_offer=True)

    def test_only_the_issued_decline_counts(self):
        result = self.record["result"]
        self.reject((result, "actor_id", A), (result, "request_id", "stale"), (result, "selected_option_id", "hack"),
                    (result["payload"], "submission_kind", "use_stratagem"), (self.declined, "result_id", "other"),
                    (self.declined, "request_id", "other"), (self.declined, "player_id", A))
        self.reject((self.issued["options"][0], "option_id", "other"), match_offer=True)

    def test_timing_and_declined_window_must_match_the_offer(self):
        timing = self.use["catalog_record"]["definition"]["timing"]
        self.reject((timing, "phase", "charge"), (self.use["context"], "timing_window_id", "other"),
                    (self.use["context"]["trigger_payload"], "eligible_unit_instance_ids", [units[A]]),
                    (self.declined, "timing_window_id", "stale"), (self.declined, "trigger_kind", "end_phase"),
                    (self.declined, "active_player_id", A), match_offer=True)

    def test_activation_event_and_pending_request_agree_on_b(self):
        self.reject((self.pending, "request_id", "other"), (self.pending, "is_parameterized", True),
                    (self.opened, "request_id", "other"), (self.opened, "player_id", A),
                    (self.opened, "eligible_unit_ids", [units[A]]), (self.opened, "eligible_pass_available", True))
        self.reject((self.asked, "actor_id", A), (self.asked, "decision_type", "use_stratagem"), match_pending=True)

    def test_only_normal_fight_for_bs_eligible_unit(self):
        payload = self.asked["payload"]
        activation = self.asked["options"][0]["payload"]
        self.reject((payload, "eligible_pass_available", True), (payload, "ordering_band", "remaining"),
                    (payload["eligible_contexts"][0], "unit_instance_id", units[A]),
                    (activation, "unit_instance_id", units[A]), (activation, "fight_type", "pass"),
                    (activation["eligibility_context"], "player_id", A), match_pending=True)
