"""Synthetic player projections for the public Counteroffensive diagnostic. No host or real command."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_counteroffensive.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_melee_damage.py")))
A, B, GAME, SESSION = prior.A, prior.B, prior.GAME, prior.SESSION
models, units, digest = prior.models, prior.units, prior.digest
TRIGGER = "just_after_enemy_unit_has_fought"
TYPE = "submit_stratagem_target_proposal"
SUBMIT = "submit_parameterized_payload"
KIND = "stratagem_target_binding"


def opening(viewer):
    # History references differ by viewer. Players and units are common.
    actor = dict(request_id="activate-" + viewer, result_id="selected-" + viewer, player_id=B, unit_instance_id=units[B],
                 battle_round=1, ordering_band="fights_first", fight_type="normal", interrupt_id=None,
                 eligibility_reasons=["charged_this_turn", "engaged_at_fight_step_start", "currently_engaged"])
    id_ = "proposal-" + viewer
    window = "window-" + viewer
    fought = "fought-" + viewer
    trigger = dict(fought_unit_instance_id=units[B], fought_selection=actor, trigger_event_id=fought,
                   eligible_unit_instance_ids=[units[A]])
    descriptor = dict(descriptor_id="core-counteroffensive-after-enemy-fought", source_rule_id="core:counteroffensive",
                      phase="fight", source_step="fight", trigger_kind=TRIGGER, metadata=trigger)
    timing = dict(prior.TURN, window_id=window, descriptor=descriptor, trigger_event_id=fought)
    reaction = dict(timing_window=timing, eligible_player_ids=[A], blocks_parent=True)
    context = dict(prior.TURN, player_id=A, trigger_kind=TRIGGER, timing_window_id=window, trigger_payload=trigger)
    target = dict(target_kind="friendly_unit", target_policy_id="counteroffensive_unit", enumerable=False,
                  required_keywords=[], required_keywords_any=[], required_faction_keywords=[],
                  excluded_keywords=[], excluded_faction_keywords=[])
    definition = dict(stratagem_id="counteroffensive", name="Counteroffensive", command_point_cost=2,
                      category="strategic_ploy", source_id="gw-11e-core-stratagems:core:counteroffensive",
                      handler_id="core:counteroffensive", eligible_roll_types=[], target_spec=target,
                      timing=dict(trigger_kind=TRIGGER, phase="fight", timing_window_id=None),
                      restriction_policy=dict(same_stratagem_per_phase=True), effect_payload=dict(requires_opponent_turn=True))
    catalog = dict(record_id="record-" + viewer, disabled=False, availability_kind="core",
                   detachment_id=None, definition=definition)
    proposal = dict(request_id=id_, actor_id=A, decision_type=TYPE, proposal_kind=KIND, context=context,
                    catalog_record=catalog, target_binding=None, effect_selection=None)
    handler = dict(proposal_request=proposal, declinable=True)
    payload = dict(handler, handler_payload=deepcopy(handler), reaction_window=deepcopy(reaction), interrupts_parent=True,
                   parent=dict(phase="fight", step="fight"))
    option = dict(option_id=SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    constraints = dict(candidate_option_ids=[SUBMIT], entity_kinds=["target"], minimum_selections=1, maximum_selections=1,
                       submission_schema_ref="parameterized-submission.schema.json",
                       proposal_schema_ref="proposal-payload.schema.json#/$defs/stratagem_target_binding")
    interaction = dict(interaction_kind="entity_selection", submission_kind="parameterized", proposal_kind=KIND,
                       selected_entity_ids=[], required_inputs=["selected_entities"], constraints=constraints)
    request = dict(actor_id=A, request_id=id_, decision_type=TYPE, options=[option], payload=payload, interaction=interaction,
                   schema_version="decision-request-view-v6-viewer-identities", is_parameterized=True)
    phase = dict(game_id=GAME, phase="fight", battle_round=1, activation_selection=actor)
    common = dict(phase, attack_sequence_id="seq")
    rows = [
        ("melee_attack_sequence_completed", dict(phase, phase_body_status="melee_attack_sequence_completed")),
        ("fight_selection_completed", dict(common, has_fought=True, phase_body_status="fight_selection_completed")),
        ("unit_has_fought", dict(common, phase_body_status="unit_fought")),
        ("fight_activation_completed", actor),
        ("reaction_window_opened", dict(reaction_window=reaction, parent_phase="fight", parent_step="fight", request_id=id_)),
        ("decision_requested", prior.fields(request))]
    return request, rows, fought


def board():
    shape = dict(kind="rectangle", radius_inches=None, vertices=[], center=dict(x_inches=0, y_inches=0),
                 rotation_degrees=0, length_inches=7.5, width_inches=5)
    rows = {}
    for actor, x, angle in ((A, 21.5, 0), (B, 29.25, 180)):
        pose = dict(position=dict(x_inches=x, y_inches=57.46, z_inches=0.0), facing_degrees=angle)
        rows[models[actor]] = dict(entity_kind="model", model_instance_id=models[actor], owner_player_id=actor,
                                   unit_instance_id=units[actor], rules_unit_instance_id=units[actor], state="placed",
                                   state_context=dict(reserve_kind=None, transport_unit_instance_id=None), pose=pose,
                                   geometry=dict(support_shape=shape, measurement_shapes=[shape]))
    return rows


def fixture(mode="wounded"):
    saved, events, view = prior.history(mode)
    history, views, metadata = {}, {}, {}
    ledgers = deepcopy(prior.LEDGERS)
    ledgers[A]["command_points"] = 2
    rows = board()
    original = dict(prior.view(), public_command_point_ledgers=list(ledgers.values()))
    original["battlefield_view"]["authoritative"]["models_by_id"] = rows
    for viewer in (A, B):
        before = saved["baseline"][viewer]
        before.update(ledgers=digest(ledgers), rows=digest(rows),
                      removed=digest({**rows, models[A]: dict(rows[models[A]], state="destroyed", pose=None)}))
        log = deepcopy(events)
        current = deepcopy(view)
        current.update(public_command_point_ledgers=deepcopy(list(ledgers.values())), viewer_player_id=viewer,
                       current_battle_phase="fight", active_player_id=B, battle_round=1)
        models_by_id = deepcopy(rows)
        if mode == "destroyed":
            models_by_id[models[A]].update(state="destroyed", pose=None)
        else:
            pending, tail, fought = opening(viewer)
            current.update(pending_decision=pending, pending_proposal=deepcopy(pending["payload"]["proposal_request"]))
            log = log[:-2]
            for kind, payload in tail:
                n = log[-1]["sequence_number"] + 1
                ident = fought if kind == "unit_has_fought" else f"tail-{viewer}-{n}"
                log.append(dict(event_type=kind, event_id=ident, payload=deepcopy(payload), sequence_number=n))
        current["battlefield_view"]["authoritative"]["models_by_id"] = models_by_id
        revision = log[-1]["sequence_number"]
        metadata[viewer] = dict(schema_version="session-metadata-v47-contract", session_id=SESSION, game_id=GAME,
                                session_revision=revision, event_cursor="after-" + viewer, session_state="active",
                                projection_state_hash=current["projection_state_hash"], server_contract_version="49.3.0",
                                engine_build_id=check.core.BUILD, visibility=dict(role="player", player_id=viewer))
        history[viewer], views[viewer] = log, current
    last = prior.preparation()[4][-1]
    return saved, (deepcopy(saved["baseline"][A]), original, last), history, views, metadata


def run_fixture(data, saved=None, *, delta=None):
    initial, last, history, views, metadata = data

    def projection(session, viewer):
        return metadata[viewer]["session_revision"], views[viewer]

    def stream(session, viewer, before, row, view):
        if saved is None:
            return history[viewer]
        return delta if delta is not None and viewer == B else []

    with patch.object(check.damage, "prepare", return_value=deepcopy(initial)), \
            patch.object(check.pile, "snapshot", return_value=last), \
            patch.object(check.core, "projection", side_effect=projection), \
            patch.object(check.core, "request", side_effect=lambda viewer, path: metadata[viewer]), \
            patch.object(check.pile.multi, "viewer_events", side_effect=stream) as reads, \
            patch.object(check.core, "command") as sent:
        if saved is None:
            result = check.prepare()
            choice = dict(submission_kind="finite_option", option_id=check.damage.melee.DECLINE)
            sent.assert_called_once_with(SESSION, A, last[0]["revision"], choice, last[0]["request"])
            return result
        check.verify(saved)
        sent.assert_not_called()
        if [call.args[1] for call in reads.call_args_list] != [A, B]:
            raise AssertionError("Expected each viewer's public delta")


class CounteroffensiveTests(unittest.TestCase):
    def setUp(self):
        self.data = fixture()
        self.saved = run_fixture(self.data)
        self.views, self.meta = self.data[-2:]

    def test_opens_at_counteroffensive_and_verify_never_retries(self):
        encoded = json.dumps(self.saved)
        self.assertLess(len(encoded.encode()), 8192)
        self.assertNotIn("catalog_record", encoded)
        self.assertNotIn("reaction_window", encoded)
        before = self.saved["baseline"]
        self.assertNotEqual(before[A]["request"], before[B]["request"])
        self.assertNotEqual(before[A]["decision"], before[B]["decision"])
        self.assertEqual((before[A]["balance"], before[A]["cost"]), (2, 2))
        self.assertEqual(before[A]["health"], {A: [5, 2], B: [7, 7]})
        run_fixture(self.data, json.loads(encoded))
        run_fixture(fixture("saved"))

    def test_destroyed_is_untested(self):
        with self.assertRaisesRegex(SystemExit, "UNTESTED.*destroyed"):
            run_fixture(fixture("destroyed"))

    def test_reject_wrong_actor_target_window_or_cost(self):
        request = self.views[A]["pending_decision"]
        payload = request["payload"]
        proposal = payload["proposal_request"]
        context = proposal["context"]
        trigger = context["trigger_payload"]
        definition = proposal["catalog_record"]["definition"]
        for obj, key, bad in (
                (request, "actor_id", B),
                (payload, "declinable", False),
                (payload["handler_payload"], "declinable", False),
                (payload["parent"], "resume_token", "unexpected"),
                (payload["reaction_window"], "eligible_player_ids", [B]),
                (proposal, "target_binding", {"target_player_id": A}),
                (context, "active_player_id", A),
                (context, "timing_window_id", "stale"),
                (trigger, "eligible_unit_instance_ids", [units[B]]),
                (trigger, "fought_unit_instance_id", units[A]),
                (trigger["fought_selection"], "fight_type", "overrun"),
                (definition, "command_point_cost", 1),
                (definition, "handler_id", "other"),
                (definition["target_spec"], "target_kind", "enemy_unit"),
                (request["interaction"]["constraints"], "minimum_selections", True)):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                check.offer(request, GAME)

    def test_reject_wrong_history_or_stale_last_save(self):
        history = self.data[2][B]
        for obj, key, bad in (
                (self.data[1][0], "revision", 0),
                (history[-5]["payload"], "attack_sequence_id", "unrelated"),
                (history[-4], "event_id", "unrelated"),
                (history[-3]["payload"], "player_id", A),
                (history[-2]["payload"], "parent_phase", "shooting"),
                (history[-2], "event_type", "other_action"),
                (history[-1]["payload"], "actor_id", B)):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                run_fixture(self.data)

    def test_reject_changed_pending_status_revision_and_board(self):
        view = self.views[B]
        models_by_id = view["battlefield_view"]["authoritative"]["models_by_id"]
        for obj, key, bad in (
                (self.meta[B], "session_revision", 0),
                (self.meta[A], "event_cursor", "stale"),
                (self.meta[B], "projection_state_hash", "a" * 64),
                (view, "active_player_id", A),
                (view, "pending_proposal", None),
                (view["model_display_by_id"][models[A]], "wounds_remaining", 4),
                (view["pending_decision"]["interaction"], "selected_entity_ids", [units[A]]),
                (models_by_id[models[B]]["pose"]["position"], "x_inches", 29.0),
                (view["public_command_point_ledgers"][0], "transactions", [{"amount": -1}])):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                run_fixture(self.data, self.saved)
        with self.assertRaisesRegex(SystemExit, "unexpected viewer events"):
            run_fixture(self.data, self.saved, delta=[{"event_type": "decision_recorded"}])

    def test_reject_an_unaffordable_offer(self):
        ledger, = (item for item in self.views[A]["public_command_point_ledgers"] if item["player_id"] == A)
        with patch.dict(ledger, command_points=1), self.assertRaisesRegex(SystemExit, "insufficient"):
            run_fixture(self.data, self.saved)


if __name__ == "__main__":
    unittest.main()
