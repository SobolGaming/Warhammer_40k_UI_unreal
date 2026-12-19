"""Synthetic Battle Focus controls. No network, game process or private data."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

bf = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_focus.py"))))
A, B = bf.PLAYERS
UNIT = bf.UNITS[A]
GAME = "p4focus-" + "a" * 32
SESSION = "session-" + GAME
SOURCE = "phase17f:phase17e:aeldari:army-rule"


def board():
    rows = {}
    for owner in (A, B):
        for i, (x, y, angle) in enumerate(bf.POINTS[owner]):
            model = bf.FORGE if owner == B else f"ranger-{i}"
            rows[model] = dict(model_instance_id=model, owner_player_id=owner,
                               unit_instance_id=bf.UNITS[owner], rules_unit_instance_id=bf.UNITS[owner],
                               entity_kind="model", state="placed",
                               pose=dict(position=dict(x_inches=x, y_inches=y, z_inches=0), facing_degrees=angle))
    return dict(authoritative=dict(models_by_id=rows))


def fixture(viewer):
    # Request IDs, result IDs and cursors are deliberately viewer scoped.
    action = dict(unit_instance_id=UNIT, movement_phase_action="normal_move",
                  source_decision_request_id=viewer + "-movement", source_decision_result_id=viewer + "-original")
    common = dict(action, game_id=GAME, battle_round=1, phase="movement")
    prior = dict(movement_action_request_id=action["source_decision_request_id"],
                 movement_action_result_id=action["source_decision_result_id"], unit_instance_id=UNIT)
    grants = []
    options = [dict(option_id=bf.DECLINE, label="Decline Movement Action Grant",
                    payload=dict(action, submission_kind=bf.SELECT, movement_mode="normal",
                                 selected_movement_action_grants=[]))]
    for hook, label, maneuver, bonus, expiry, rule in (
        (bf.GRANT, "Flitting Shadows", "flitting_shadows", 0, "end_turn", dict(fire_overwatch_forbidden=True)),
        (bf.SWIFT, "Swift as the Wind", "swift_as_the_wind", 2, "end_phase", dict(movement_bonus_inches=2)),
    ):
        base = dict(prior, maneuver=maneuver, effect_kind="aeldari_agile_manoeuvre")
        grant = dict(hook_id=hook, label="Battle Focus: " + label, source_id=SOURCE,
                     movement_bonus_inches=bonus, automatic=False, granted_ranged_weapon_keywords=[],
                     movement_bonus_dice_expression=None, fixed_advance_inches=None,
                     ignores_vertical_distance=False, rule_frequency_usage=None,
                     replay_payload=dict(base, movement_phase_action="normal_move"),
                     decision_effect_payload=dict(prior, effect_kind="aeldari_battle_focus_token_spent",
                                                  maneuver=maneuver, battle_focus_token_cost=1, turn_player_id=A),
                     unit_effect_payload=dict(base, **rule), unit_effect_expiration=expiry)
        grants.append(grant)
        options.append(dict(option_id=hook, label=grant["label"], payload=dict(
            action, submission_kind=bf.SELECT, movement_mode="normal", selected_movement_action_grants=[grant])))
    metadata = dict(schema_version="decision-request-view-v6-viewer-identities", actor_id=A)
    grant_request = dict(metadata, decision_type=bf.SELECT, request_id=viewer + "-grant", is_parameterized=False,
                         options=options, payload=dict(common, active_player_id=A, timing_participant_id=viewer + "-rule",
                                                      available_grants=grants, movement_mode="normal"),
                         interaction=dict(interaction_kind="opportunity_window", submission_kind="finite",
                                          proposal_kind=None, selected_entity_ids=[UNIT], required_inputs=["selected_option"],
                                          constraints=dict(minimum_selections=1, maximum_selections=1,
                                                           candidate_option_ids=[o["option_id"] for o in options])))
    p = dict(common, request_id=viewer + "-move", actor_id=A, decision_type=bf.MOVE,
             proposal_kind="normal_move", placement_kinds=[],
             context=dict(source_selected_option_id="normal_move", movement_mode="normal",
                          selected_movement_action_grants=[grants[0]], selected_movement_action_grant_hook_ids=[bf.GRANT]))
    path_request = dict(metadata, decision_type=bf.MOVE, request_id=p["request_id"], is_parameterized=True,
                        options=[dict(option_id="submit_parameterized_payload")],
                        payload=dict(proposal_request=deepcopy(p)), interaction=dict(interaction_kind="path_editor"))
    shared = dict(viewer_player_id=viewer, viewer_role="player", game_id=GAME, stage="battle",
                  current_setup_step=None, current_battle_phase="movement", battle_round=1, active_player_id=A,
                  nested_interaction_requests=[], battlefield_view=board(), public_command_point_ledgers=[
                      dict(player_id=A, command_points=1), dict(player_id=B, command_points=1)])
    before = dict(deepcopy(shared), pending_decision=deepcopy(grant_request), pending_proposal=None,
                  projection_state_hash="a" * 64)
    after = dict(shared, pending_decision=deepcopy(path_request), pending_proposal=deepcopy(p),
                 projection_state_hash="b" * 64)
    result = dict(request_id=grant_request["request_id"], result_id=viewer + "-result", selected_option_id=bf.GRANT,
                  payload=options[1]["payload"], actor_id=A, decision_type=bf.SELECT)
    effects = [dict(effect_id=viewer + "-" + key, source_rule_id=SOURCE, owner_player_id=A,
                    target_unit_instance_ids=[UNIT], started_phase="movement", started_battle_round=1,
                    expiration=dict(expiration_kind=kind, player_id=player, phase=None, battle_round=1),
                    effect_payload=deepcopy(grants[0][key]))
               for key, kind, player in (("decision_effect_payload", "end_battle_round", None),
                                         ("unit_effect_payload", "end_turn", A))]
    history = [
        ("decision_recorded", dict(request=deepcopy(bf.ranger.decision(grant_request)), result=deepcopy(result))),
        ("movement_action_grant_decision_resolved", dict(
            common, active_player_id=A, request_id=result["request_id"], result_id=result["result_id"],
            timing_participant_id=viewer + "-rule", selected_option_id=bf.GRANT, selected_grants=[deepcopy(grants[0])],
            persisting_effects=effects)),
        ("decision_requested", bf.ranger.decision(path_request)),
        ("movement_proposal_requested", dict(common, active_player_id=A, proposal_kind="normal_move",
                                              phase_body_status="movement_proposal_required", request_id=p["request_id"])),
    ]
    events = [dict(event_id=viewer + str(i), event_type=kind, payload=payload)
              for i, (kind, payload) in enumerate(history)]
    return before, after, events


class FocusTests(unittest.TestCase):
    def setUp(self):
        self.views = {viewer: fixture(viewer) for viewer in (A, B)}
        self.revisions = {A: 77, B: 54}
        self.index = 0
        for obj, method, fn in (
            (bf.core, "projection", self.projection),
            (bf.core, "request", self.metadata),
            (bf.core, "command", self.forbidden),
            (bf.ranger.multi, "viewer_events", self.delta),
        ):
            context = patch.object(obj, method, side_effect=fn)
            context.start()
            self.addCleanup(context.stop)
        self.reads = []

    def forbidden(self, *args, **kwargs):
        self.fail("Preparation must stop before the grant. Verification cannot send commands.")

    def projection(self, session, viewer):
        self.assertEqual(session, SESSION)
        return self.revisions[viewer] + 4 * self.index, self.views[viewer][self.index]

    def metadata(self, viewer, path):
        self.assertEqual(path, "/sessions/" + SESSION)
        rev, view = self.projection(SESSION, viewer)
        return dict(schema_version="session-metadata-v47-contract", session_id=SESSION, game_id=GAME,
                    engine_build_id=bf.core.BUILD, server_contract_version="49.3.0",
                    session_state="active", visibility=dict(role="player", player_id=viewer),
                    projection_state_hash=view["projection_state_hash"], session_revision=rev, event_cursor=viewer + "-cursor")

    def delta(self, session, viewer, old, row, view):
        self.assertEqual(session, SESSION)
        self.assertEqual(old["cursor"], viewer + "-cursor")
        self.assertEqual(old["revision"], self.revisions[viewer])
        self.reads.append(viewer)
        return self.views[viewer][2]

    def prepare(self):
        with patch.dict(bf.prepare.__globals__, start=lambda: (SESSION, self.revisions[A], A + "-grant")):
            receipt = bf.prepare()
        self.index = 1
        return receipt

    def test_each_viewer_uses_own_history(self):
        receipt = self.prepare()
        self.assertNotEqual(receipt["baseline"][A]["decision"], receipt["baseline"][B]["decision"])
        bf.verify(receipt)
        self.assertEqual(self.reads, [A, B])

    def test_wrong_grant_or_cost(self):
        request = self.views[A][0]["pending_decision"]
        for key, value in (("battle_focus_token_cost", True), ("unit_instance_id", bf.UNITS[B]),
                           ("movement_action_result_id", "stale"), ("maneuver", "swift_as_the_wind")):
            with self.subTest(key=key), self.assertRaises(SystemExit):
                changed = deepcopy(request)
                changed["payload"]["available_grants"][0]["decision_effect_payload"][key] = value
                bf.offer(changed, GAME)

    def test_missing_grant_control(self):
        self.views[B][0]["pending_decision"]["interaction"]["constraints"]["candidate_option_ids"].pop()
        with self.assertRaises(SystemExit):
            self.prepare()

    def test_moved_model_after_grant(self):
        saved = self.prepare()
        self.views[A][1]["battlefield_view"]["authoritative"]["models_by_id"]["ranger-1"]["pose"]["position"]["x_inches"] += 1
        with self.assertRaises(SystemExit):
            bf.verify(saved)

    def test_unexpected_cp_change(self):
        saved = self.prepare()
        self.views[B][1]["public_command_point_ledgers"][0]["command_points"] = 0
        with self.assertRaises(SystemExit):
            bf.verify(saved)

    def test_wrong_actor_or_extra_decision(self):
        saved = self.prepare()
        events = self.views[A][2]
        events[0]["payload"]["result"]["actor_id"] = B
        with self.assertRaises(SystemExit):
            bf.verify(saved)
        events[0]["payload"]["result"]["actor_id"] = A
        events.append(deepcopy(events[0]))
        with self.assertRaises(SystemExit):
            bf.verify(saved)

    def test_swapped_viewer_receipts(self):
        saved = self.prepare()
        saved["baseline"][B] = saved["baseline"][A]
        with self.assertRaises(SystemExit):
            bf.verify(saved)
        self.assertFalse(self.reads)

    def test_missing_spend_or_swapped_effect(self):
        saved = self.prepare()
        effects = self.views[B][2][1]["payload"]["persisting_effects"]
        effects[1]["effect_payload"]["fire_overwatch_forbidden"] = False
        with self.assertRaises(SystemExit):
            bf.verify(saved)
        effects.pop(0)
        with self.assertRaises(SystemExit):
            bf.verify(saved)

    def test_grant_history_cannot_use_another_view(self):
        saved = self.prepare()
        self.views[B][2][:] = self.views[A][2]
        with self.assertRaises(SystemExit):
            bf.verify(saved)

    def test_mismatched_grant_or_action_on_path(self):
        saved = self.prepare()
        _, view, events = self.views[A]
        for change in ("source", "grant"):
            with self.subTest(change=change), self.assertRaises(SystemExit):
                for item in (view["pending_proposal"], view["pending_decision"]["payload"]["proposal_request"],
                             events[2]["payload"]["payload"]["proposal_request"]):
                    item["source_decision_request_id"] = A + "-movement" if change == "grant" else A + "-grant"
                    if change == "grant":
                        item["context"]["selected_movement_action_grant_hook_ids"] = [bf.SWIFT]
                bf.verify(saved)


if __name__ == "__main__":
    unittest.main()
