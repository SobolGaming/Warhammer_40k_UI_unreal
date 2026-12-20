"""Synthetic Swift controls. No private data, Core process or network."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

helpers = Path(__file__).resolve().parent
swift = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_swift.py")))
base = SimpleNamespace(**runpy.run_path(str(helpers / "test_prepare_p4_flitting.py")))
focus, rifle = swift.focus, swift.rifle
A, B, HOOK = swift.A, swift.B, focus.SWIFT
GAME = "p4swift-" + "d" * 32
SESSION = "session-" + GAME


def fixture(viewer):
    # Reuse the grant inventory, five-model Normal Move witness and movement end events.
    with patch.dict(base.base.bf.POINTS, rifle.POINTS), patch.dict(base.focus.POINTS, rifle.POINTS):
        old = base.fixture(viewer)
    grant, after, first, moves = json.loads(json.dumps([
        old.views[0], old.views[2], old.histories[0], old.histories[1][:5]
    ]).replace(base.GAME, GAME))
    for view in (grant, after):
        view["public_victory_point_ledgers"] = [dict(player_id=p, victory_points=0) for p in (A, B)]
        view["model_display_by_id"] = {
            model: dict(wounds_remaining=12 if model == focus.FORGE else 1)
            for model in view["battlefield_view"]["authoritative"]["models_by_id"]
        }
    choice, resolved, path = (event["payload"] for event in first[:3])
    option = next(o for o in choice["request"]["options"] if o["option_id"] == HOOK)
    selected = option["payload"]["selected_movement_action_grants"]
    choice["record_id"] = viewer + "-record-grant"
    choice["result"].update(selected_option_id=HOOK, payload=deepcopy(option["payload"]))
    resolved.update(selected_option_id=HOOK, selected_grants=deepcopy(selected))
    spend, bonus = resolved["persisting_effects"]
    spend["effect_payload"] = deepcopy(selected[0]["decision_effect_payload"])
    bonus.update(effect_payload=deepcopy(selected[0]["unit_effect_payload"]),
                 expiration=dict(phase="movement", battle_round=1, player_id=A, expiration_kind="end_phase"))
    path["payload"]["proposal_request"]["context"].update(
        selected_movement_action_grants=deepcopy(selected), selected_movement_action_grant_hook_ids=[HOOK])
    moves[0]["payload"]["request"] = deepcopy(path)

    timing = deepcopy(moves[-1]["payload"]["timing_window"])
    timing["window_id"] = window = viewer + "-overwatch"
    reaction = dict(eligible_player_ids=[B], blocks_parent=True, timing_window=timing)
    parent = dict(phase="movement", step="end_movement_phase_reactions")
    context = dict(game_id=GAME, active_player_id=A, battle_round=1, player_id=B, phase="movement",
                   trigger_kind="end_phase", timing_window_id=window,
                   trigger_payload=dict(timing_window_id=window, trigger_window="end_opponent_movement_phase"))
    target = dict(enumerable=False, target_kind="friendly_unit", target_policy_id="out_of_phase_shooting_unit")
    catalog = dict(disabled=False, definition=dict(stratagem_id="fire-overwatch", command_point_cost=1, target_spec=target))
    who = dict(actor_id=B, decision_type="submit_stratagem_target_proposal", request_id=viewer + "-reply")
    proposal = dict(who, proposal_kind="stratagem_target_binding", catalog_record=catalog,
                    context=context, target_binding=None, effect_selection=None)
    window_payload = dict(reaction_window=reaction, declinable=True, interrupts_parent=True, parent=parent,
                          proposal_request=deepcopy(proposal),
                          handler_payload=dict(declinable=True, proposal_request=deepcopy(proposal)))
    request = dict(who, payload=window_payload, is_parameterized=True,
                   schema_version="decision-request-view-v6-viewer-identities", options=[dict(
                       label="Submit Parameterized Payload", option_id="submit_parameterized_payload",
                       payload=dict(submission_kind="parameterized"))])
    after.update(current_battle_phase="movement", pending_decision=request, pending_proposal=proposal)
    opened = dict(parent_phase=parent["phase"], parent_step=parent["step"],
                  reaction_window=deepcopy(reaction), request_id=who["request_id"])
    return [grant, after], first + moves + [
        dict(event_id=viewer + "-open", event_type="reaction_window_opened", payload=opened),
        dict(event_id=viewer + "-issue", event_type="decision_requested", payload=deepcopy(rifle.ranger.decision(request)))]


class SwiftTests(unittest.TestCase):
    def setUp(self):
        self.a, self.b = fixture(A), fixture(B)
        self.views = {A: self.a[0], B: self.b[0]}
        self.events = {A: self.a[1], B: self.b[1]}
        self.revisions = {A: 82, B: 55}
        self.index = 0
        self.enterContext(patch.object(focus, "start", return_value=(SESSION, 82, A + "-grant")))
        self.enterContext(patch.object(swift.core, "command", side_effect=AssertionError("unexpected command")))
        self.enterContext(patch.object(swift.core, "projection", side_effect=self.projection))
        self.enterContext(patch.object(swift.core, "request", side_effect=self.metadata))
        self.reads = self.enterContext(patch.object(rifle.multi, "viewer_events", side_effect=self.delta))
        self.saved = swift.prepare()
        self.index = 1

    def projection(self, session, viewer):
        self.assertEqual(session, SESSION)
        return self.revisions[viewer] + 11 * self.index, self.views[viewer][self.index]

    def metadata(self, viewer, path):
        self.assertEqual(path, "/sessions/" + SESSION)
        revision, view = self.projection(SESSION, viewer)
        request = view["pending_decision"]
        status = dict(stage="battle", status_kind="waiting_for_decision", actor_id=request["actor_id"],
                      pending_request_id=request["request_id"], decision_type=request["decision_type"])
        return dict(schema_version="session-metadata-v47-contract", session_id=SESSION, game_id=GAME,
                    engine_build_id=swift.core.BUILD, server_contract_version="49.3.0", lifecycle_status=status,
                    session_state="active", visibility=dict(role="player", player_id=viewer),
                    projection_state_hash=view["projection_state_hash"], session_revision=revision, event_cursor=viewer + "-cursor")

    def delta(self, session, viewer, before, row, view):
        self.assertEqual(session, SESSION)
        self.assertEqual(before["cursor"], viewer + "-cursor")
        self.assertEqual(before["revision"], self.revisions[viewer])
        return self.events[viewer]

    def test_two_independent_histories(self):
        swift.verify(json.loads(json.dumps(self.saved)))
        self.assertEqual([c.args[1] for c in self.reads.call_args_list], [A, B])

    def test_swapped_receipts(self):
        self.saved["baseline"][A] = self.saved["baseline"][B]
        with self.assertRaises(SystemExit):
            swift.verify(self.saved)
        self.reads.assert_not_called()

    def test_alternate_grant_or_payment(self):
        events = self.events[B]
        resolved = events[1]["payload"]
        spend, bonus = resolved["persisting_effects"]
        for target, update in ((resolved, dict(selected_option_id=focus.GRANT)),
                               (spend["effect_payload"], dict(battle_focus_token_cost=2)),
                               (bonus["effect_payload"], dict(movement_bonus_inches=1)),
                               (bonus["expiration"], dict(expiration_kind="end_turn", phase=None)),
                               (bonus, dict(target_unit_instance_ids=[focus.UNITS[B]]))):
            with self.subTest(fields=list(update)), patch.dict(target, update), self.assertRaises(SystemExit):
                swift.verify(self.saved)

    def test_path_detached_from_grant(self):
        path = self.events[A][2]["payload"]["payload"]["proposal_request"]
        path["context"]["selected_movement_action_grant_hook_ids"] = [focus.GRANT]
        self.events[A][4]["payload"]["request"] = deepcopy(self.events[A][2]["payload"])
        with self.assertRaises(SystemExit):
            swift.verify(self.saved)

    def test_wrong_witness_or_activation(self):
        move, activation = (event["payload"] for event in self.events[B][4:6])
        for witness in (move["result"]["payload"]["witness"], activation["witness"]):
            with patch.dict(witness, model_paths=witness["model_paths"][:-1]), self.assertRaises(SystemExit):
                swift.verify(self.saved)

    def test_unchanged_balances_and_opponent(self):
        view = self.views[A][1]
        rows = view["battlefield_view"]["authoritative"]["models_by_id"]
        for target, update in ((view["public_command_point_ledgers"][1], dict(command_points=0)),
                               (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                               (rows[focus.FORGE]["pose"], dict(facing_degrees=0)),
                               (rows["ranger-1"], dict(pose=rows["ranger-2"]["pose"]))):
            with self.subTest(fields=list(update)), patch.dict(target, update), self.assertRaises(SystemExit):
                swift.verify(self.saved)

    def test_reaction_unbound_and_unanswered(self):
        view = self.views[B][1]
        events = self.events[B]
        opened = events[-2]["payload"]
        with patch.dict(opened, request_id="other"), self.assertRaises(SystemExit):
            swift.verify(self.saved)
        with patch.dict(view["pending_proposal"], target_binding=dict(unit_instance_id=focus.UNITS[B])), self.assertRaises(SystemExit):
            swift.verify(self.saved)
        events.append(deepcopy(events[0]))
        with self.assertRaises(SystemExit):
            swift.verify(self.saved)


if __name__ == "__main__":
    unittest.main()
