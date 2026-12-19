"""Synthetic offline controls for the selected fighter's Apoplectic Clarity decline."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_selected_fighter.py")))
activation = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_fight_activation.py")))
rect = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p3_rect.py")))
A, B, units = check.A, check.B, check.units
DECLINE, GAME = "decline_stratagem_window", rect.GAME


def clarity():
    events, before, pending = activation.history()
    choice = pending["options"][0]
    definition = choice["payload"]["catalog_record"]["definition"]
    description = "The selected Daemon Vehicle may ignore BS, WS, Hit and Wound modifiers."
    span = dict(start=0, end=len(description), text=description)
    kinds = ["ballistic_skill_characteristic", "weapon_skill_characteristic", "hit_roll", "wound_roll"]
    params = [dict(key="ability", value="modifier_ignore_permission"), dict(key="attack_role", value="attacker"),
              dict(key="modifier_kinds", value=kinds), dict(key="selection", value="any_or_all")]
    clause = dict(clause_id="apoplectic-clarity", template_id="phase17c:grant-ability", source_span=span,
                  conditions=[], diagnostics=[], trigger=None, unsupported_reason=None,
                  duration=dict(kind="until_timing_endpoint", parameters=[dict(key="endpoint", value="phase")], source_span=span),
                  target=dict(kind="friendly_unit", parameters=[], source_span=span),
                  effects=[dict(kind="grant_ability", parameters=params, source_span=span)])
    source = definition["source_id"]
    rule = dict(source_id=source, rule_id=source + ":rule", normalized_text=description, ir_hash="a" * 64,
                diagnostics=[], clauses=[clause])
    definition.update(handler_id="generic:rule-ir", effect_descriptor=description, effect_payload=dict(rule_ir=rule))
    definition["target_spec"].update(target_kind="friendly_unit", enumerable=True, required_keywords=["DAEMON", "VEHICLE"])
    events[2]["payload"] = deepcopy(check.roll.decision_fields(pending))
    pending["interaction"] = dict(interaction_kind="opportunity_window", submission_kind="finite",
                                  constraints=dict(candidate_option_ids=["offer", DECLINE]))
    return events, before, pending


def weapon(profile_id):
    profile = dict(profile_id=profile_id, range_profile=dict(kind="melee"), attack_profile=dict(fixed_attacks=3))
    target = dict(target_unit_instance_id=units[A], weapon_profile=deepcopy(profile))
    return dict(model_instance_id=rect.MODELS[B], wargear_id="gear", weapon_instance_id="weapon",
                engaged_target_unit_instance_ids=[units[A]], weapon_profile_id=profile_id, weapon_profile=profile,
                weapon_ability_selection_context=dict(weapon_instance_id="weapon", target_profiles=[target]),
                fixed_attacks=3, maximum_declared_targets=3, is_extra_attacks=False, required_weapon_ability_selections=[])


def history():
    _, _, pending = clarity()
    issued = check.roll.decision_fields(pending)
    ctx = issued["payload"]["stratagem_context"]
    ctx["game_id"] = issued["options"][0]["payload"]["context"]["game_id"] = GAME
    selection = ctx["trigger_payload"]["activation_selection"]
    result = dict(actor_id=B, decision_type="use_stratagem", selected_option_id=DECLINE,
                  request_id="clarity", result_id="decline", payload=dict(submission_kind=DECLINE))
    record = dict(record_id="record", request=issued, result=result)
    turn = dict(game_id=GAME, phase="fight", battle_round=1)
    declined = dict(turn, active_player_id=B, player_id=B, trigger_kind=activation.TRIGGER, timing_window_id="window",
                    decision_type="use_stratagem", request_id="clarity", result_id="decline")
    proposal = dict(turn, active_player_id=B, actor_id=B, unit_instance_id=units[B], request_id="melee",
                    decision_type="submit_melee_declaration", proposal_kind="melee_declaration",
                    source_decision_request_id="activate", source_decision_result_id="chosen", ruleset_descriptor_hash="b" * 64,
                    target_unit_instance_ids=[units[A]], available_weapons=[weapon("first"), weapon("second")])
    submit = dict(option_id="submit_parameterized_payload", label="Submit Parameterized Payload",
                  payload=dict(submission_kind="parameterized"))
    asked = dict(actor_id=B, decision_type="submit_melee_declaration", options=[submit], request_id="melee",
                 payload=dict(proposal_request=proposal, nested_interaction_requests=[]))
    opened = dict(turn, request_id="melee", phase_body_status="melee_declaration_required", available_weapon_count=2,
                  target_unit_instance_ids=[units[A]], activation_selection=deepcopy(selection))
    rows = [("decision_recorded", record), ("stratagem_window_declined", declined),
            ("decision_requested", asked), ("melee_declaration_requested", opened)]
    events = [dict(event_type=kind, event_id=f"event-{i}", sequence_number=i, payload=value)
              for i, (kind, value) in enumerate(rows, 26)]
    original = dict(revision=25, request="clarity", decision=check.digest(issued), selection=check.digest(selection))
    interaction = dict(interaction_kind="weapon_allocation_matrix", submission_kind="parameterized",
                       selected_entity_ids=[units[B]], proposal_kind="melee_declaration",
                       constraints=dict(candidate_option_ids=[submit["option_id"]]))
    request = dict(deepcopy(asked), is_parameterized=True, schema_version=rect.SCHEMA, interaction=interaction)
    return events, original, request, deepcopy(proposal)


class SelectedFighterTests(unittest.TestCase):
    def setUp(self):
        self.events, self.original, self.request, self.proposal = history()
        self.record, self.declined, self.asked, self.opened = (e["payload"] for e in self.events)
        self.issued, self.result = self.record["request"], self.record["result"]
        self.ctx = self.issued["payload"]["stratagem_context"]
        self.use = self.issued["options"][0]["payload"]
        self.p = self.asked["payload"]["proposal_request"]

    def reject(self, *changes, match_offer=False, match_pending=False):
        for row, key, value in changes:
            with self.subTest(field=key), patch.dict(row, {key: value}):
                # When testing semantics, keep the independent copies consistent.
                before = dict(self.original, decision=check.digest(self.issued)) if match_offer else self.original
                request = {**self.request, **self.asked} if match_pending else self.request
                with self.assertRaises(SystemExit):
                    check.check_events(self.events, GAME, before, request, self.p if match_pending else self.proposal)

    def test_one_decline_then_melee_request(self):
        check.check_events(self.events, GAME, self.original, self.request, self.proposal)

    def test_exact_events_and_receipt(self):
        self.reject((self.original, "request", "stale"), (self.original, "decision", "other"),
                    (self.original, "revision", 24), (self.original, "selection", "stale"),
                    (self.events[1], "event_type", "stratagem_used"), (self.events[2], "event_id", "event-26"),
                    (self.events[3], "sequence_number", 30))
        for events in (self.events[:-1], self.events + [dict(self.events[0], event_id="extra", sequence_number=30)]):
            with self.subTest(length=len(events)), self.assertRaises(SystemExit):
                check.check_events(events, GAME, self.original, self.request, self.proposal)

    def test_context_actor_target_and_choices(self):
        trigger = self.ctx["trigger_payload"]
        self.reject((self.issued, "actor_id", A), (self.issued["payload"], "finite", 1),
                    (self.ctx, "battle_round", True), (self.ctx, "active_player_id", A), (self.ctx, "trigger_kind", "other"),
                    (trigger, "selected_unit_instance_id", units[A]), (trigger["activation_selection"], "result_id", "stale"),
                    (self.use["context"], "player_id", A), (self.use["target_binding"], "target_unit_instance_id", units[A]),
                    (self.issued["options"][1], "option_id", "stale"), (self.use, "effect_selection", {}), match_offer=True)

    def test_integer_cost_and_modifier_permission(self):
        catalog = self.use["catalog_record"]
        definition = catalog["definition"]
        clause = definition["effect_payload"]["rule_ir"]["clauses"][0]
        params = clause["effects"][0]["parameters"]
        self.reject((catalog, "disabled", 0), (definition, "command_point_cost", True), (definition, "command_point_cost", 2),
                    (definition["timing"], "phase", "shooting"), (definition, "effect_descriptor", "wrong"),
                    (definition["target_spec"], "required_keywords", []), (clause, "conditions", ["other"]),
                    (clause["duration"]["parameters"][0], "value", "turn"), (params[1], "value", "defender"),
                    (params[2], "value", ["hit_roll"]), (params[3], "value", "all"), match_offer=True)

    def test_decline_is_bound_to_the_actual_window(self):
        self.reject((self.result, "actor_id", A), (self.result, "selected_option_id", "offer"),
                    (self.result, "request_id", "activate"), (self.result["payload"], "submission_kind", "use_stratagem"),
                    (self.declined, "result_id", "other"), (self.declined, "timing_window_id", "wrong"),
                    (self.declined, "player_id", A), (self.declined, "battle_round", True))

    def test_current_projection_and_melee_request(self):
        self.reject((self.request, "is_parameterized", 1), (self.request, "request_id", "wrong"),
                    (self.proposal, "request_id", "stale"), (self.request["interaction"], "selected_entity_ids", [units[A]]))
        self.reject((self.asked, "actor_id", A), (self.asked, "request_id", "clarity"),
                    (self.asked["options"][0], "option_id", "other"), (self.asked["payload"], "nested_interaction_requests", [{}]),
                    (self.p, "battle_round", True), (self.p, "actor_id", A), (self.p, "active_player_id", A),
                    (self.p, "proposal_kind", "other"), (self.p, "unit_instance_id", units[A]), match_pending=True)

    def test_melee_references_activation_instead_of_decline(self):
        self.reject((self.p, "source_decision_request_id", "clarity"), (self.p, "source_decision_result_id", "decline"),
                    (self.opened["activation_selection"], "request_id", "stale"), (self.opened, "available_weapon_count", 1),
                    (self.opened, "target_unit_instance_ids", [units[B]]), match_pending=True)

    def test_model_profile_and_target_agree(self):
        weapon = self.p["available_weapons"][0]
        ctx = weapon["weapon_ability_selection_context"]
        self.reject((weapon, "model_instance_id", rect.MODELS[A]), (weapon, "weapon_profile_id", "second"),
                    (weapon, "is_extra_attacks", 0), (weapon, "fixed_attacks", True), (weapon, "maximum_declared_targets", 2),
                    (weapon, "engaged_target_unit_instance_ids", []), (ctx, "weapon_instance_id", "stale"),
                    (ctx["target_profiles"][0], "target_unit_instance_id", units[B]), match_pending=True)

    def test_prepare_activates_once_as_b_and_keeps_each_viewers_summary(self):
        events, original, pending = clarity()
        before = {p: dict(original, summary={"viewer": p}) for p in (A, B)}
        saved = dict(session_id=rect.SESSION, baseline=before)
        offer = dict(events[0]["payload"]["request"], is_parameterized=False)
        view = dict(game_id="game")
        row = dict(self.original, rows="board", ledgers="balances", decision=check.digest(check.roll.decision_fields(pending)))
        reads = [(before[B], view, offer)] + [(dict(row, cursor=p), view, pending) for p in (A, B)]
        with patch.object(check.activation, "prepare", return_value=saved), patch.object(check.activation, "verify") as verify, \
                patch.object(check.pile, "snapshot", side_effect=reads), patch.object(check.core, "command") as command, \
                patch.object(check.pile.multi, "viewer_events", return_value=events):
            after = check.prepare()
        command.assert_called_once_with(rect.SESSION, B, original["revision"],
                                        dict(submission_kind="finite_option", option_id=original["option"]), original["request"])
        verify.assert_called_once_with(saved)
        for viewer in (A, B):
            self.assertEqual(after["baseline"][viewer]["summary"], before[viewer]["summary"])
            self.assertEqual(after["baseline"][viewer]["cursor"], viewer)
            self.assertEqual(after["baseline"][viewer]["selection"], check.digest(events[1]["payload"]["activation_selection"]))

    def test_stale_activation_never_submits(self):
        _, original, _ = clarity()
        saved = dict(session_id=rect.SESSION, baseline={B: original})
        with patch.object(check.activation, "prepare", return_value=saved), patch.object(check.core, "command") as command, \
                patch.object(check.pile, "snapshot", return_value=(dict(original, revision=22), {}, {})):
            with self.assertRaises(SystemExit):
                check.prepare()
        command.assert_not_called()

    def test_both_viewers_must_keep_board_and_cp_unchanged(self):
        view = rect.shooting(A)
        view.update(current_battle_phase="fight", active_player_id=B, pending_decision=self.request,
                    pending_proposal=self.proposal, public_command_point_ledgers=[
                        dict(player_id=p, command_points=2, transactions=[]) for p in (A, B)])
        models = view["battlefield_view"]["authoritative"]["models_by_id"]
        for p, (x, y, facing) in ((A, check.pile.impact.target.A_END), (B, check.pile.END)):
            models[rect.MODELS[p]]["pose"] = dict(position=dict(x_inches=x, y_inches=y, z_inches=0), facing_degrees=facing)
        before = {p: dict(self.original, revision=rev, cursor=p, rows=check.digest(models),
                          ledgers=check.digest(check.roll.ledger_map(view))) for p, rev in ((A, 90), (B, 25))}
        saved = dict(session_id=rect.SESSION, baseline=before)

        def read(session, viewer):
            return before[viewer]["revision"] + 4, dict(view, viewer_player_id=viewer)

        def metadata(viewer, path):
            return dict(game_id=GAME, session_state="active", projection_state_hash=view["projection_state_hash"],
                        session_revision=before[viewer]["revision"] + 4)

        def events(session, viewer, original, row, projection):
            self.assertIs(original, before[viewer])
            return [dict(e, sequence_number=i) for i, e in enumerate(self.events, original["revision"] + 1)]

        with patch.object(check.core, "projection", side_effect=read) as projection, patch.object(check.core, "check_metadata"), \
                patch.object(check.core, "request", side_effect=metadata), patch.object(check.core, "command") as command, \
                patch.object(check.pile.multi, "viewer_events", side_effect=events):
            check.verify(saved)
            self.assertEqual(projection.call_args_list, [call(rect.SESSION, p) for p in (A, B)])
            for viewer in (A, B):
                for key in ("rows", "ledgers"):
                    with self.subTest(viewer=viewer, key=key), patch.dict(before[viewer], {key: "f" * 64}):
                        with self.assertRaises(SystemExit):
                            check.verify(saved)
            command.assert_not_called()


if __name__ == "__main__":
    unittest.main()
