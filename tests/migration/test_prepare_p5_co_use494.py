"""Synthetic paid Counteroffensive histories. No host, live credentials or real mutation."""

import importlib.util
import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch
from urllib.parse import urlencode

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("prepare_p5_co_use494", here / "prepare_p5_co_use494.py")
paid = importlib.util.module_from_spec(spec)
spec.loader.exec_module(paid)
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_co494.py")))
co, returned = paid.co, prior.returned
A, B, GAME, SESSION, units = co.A, co.B, prior.GAME, prior.SESSION, co.units
SUBMIT = "submit_parameterized_payload"
EVENTS = ["decision_recorded", "stratagem_target_proposal_accepted", "command_points_spent", "stratagem_used",
          "counteroffensive_activation_selected", "decision_requested", "melee_declaration_requested",
          "reaction_window_continued"]


def melee(viewer, use):
    aliases = {returned.GAME: GAME, "activate": use["request_id"], "chosen": use["result_id"],
               "selection-context": "weapons-" + viewer}
    # Rebind just the issued return attack, before either profile has been chosen.
    issued = returned.rebind(returned.strike()[2][1], aliases)
    issued["request_id"] = issued["payload"]["proposal_request"]["request_id"] = "melee-" + viewer
    limits = dict(candidate_option_ids=[SUBMIT], entity_kinds=["attacking_model", "target_unit"],
                  submission_schema_ref="parameterized-submission.schema.json",
                  proposal_schema_ref="proposal-payload.schema.json#/$defs/melee_declaration")
    matrix = dict(interaction_kind="weapon_allocation_matrix", required_inputs=["weapon_allocations", "target_allocations"])
    variant = dict(matrix, variant_id="melee_declaration", proposal_schema_ref=limits["proposal_schema_ref"])
    interaction = dict(matrix, schema_version="interaction-descriptor-v2-variants", submission_kind="parameterized",
                       selected_entity_ids=[units[A]], proposal_kind="melee_declaration", constraints=limits,
                       submission_variants=[variant])
    return dict(issued, schema_version=prior.SCHEMA, interaction=interaction, is_parameterized=True)


def player(viewer, revision):
    data = prior.player(viewer, revision)
    request = data.before["pending_decision"]
    offered = request["payload"]["proposal_request"]
    definition = offered["catalog_record"]["definition"]
    binding = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=units[A])
    proposal = dict(proposal_kind="stratagem_target_binding", context=offered["context"],
                    catalog_record=offered["catalog_record"], target_binding=binding, effect_selection=None)
    ids = dict(request_id=request["request_id"], result_id="paid-" + viewer)
    result = dict(ids, actor_id=A, decision_type="submit_stratagem_target_proposal", selected_option_id=SUBMIT,
                  payload=dict(proposal=proposal))
    record = dict(record_id="paid-record-" + viewer, request=co.decision(request), result=result)
    accepted = dict(ids, proposal=proposal)
    tx = dict(transaction_id="debit", player_id=A, amount=-2, battle_round=1, cap_exempt=False,
              source_id="use", source_kind="stratagem_spend")
    spend = dict(player_id=A, battle_round=1, requested_amount=2, applied_amount=2, status="applied",
                 source_kind="stratagem_spend", source_id="use", transaction=tx, insufficient_reason=None)
    use = dict(ids, use_id="use", player_id=A, active_player_id=B, battle_round=1, phase="fight",
               timing_window_id="window-" + viewer, selected_option_id=SUBMIT, stratagem_id="counteroffensive",
               source_id=definition["source_id"], handler_id="core:counteroffensive", target_binding=binding,
               targeted_unit_instance_ids=[units[A]], affected_unit_instance_ids=[units[A]],
               command_point_cost=2, command_point_transaction_id="debit", command_point_modifier_ids=[],
               command_point_modifier_source_ids=[], effects_resolved=True, effect_selection=None,
               effect_payload=dict(requires_opponent_turn=True), unresolved_reason=None)
    selection = dict(ids, battle_round=1, player_id=A, unit_instance_id=units[A], ordering_band="fights_first",
                     fight_type="normal", interrupt_id="counteroffensive:use",
                     eligibility_reasons=["engaged_at_fight_step_start", "currently_engaged"])
    effect = dict(effect_id="use:counteroffensive:fights-first", source_rule_id=definition["source_id"],
                  owner_player_id=A, target_unit_instance_ids=[units[A]], started_phase="fight", started_battle_round=1,
                  expiration=dict(expiration_kind="end_phase", battle_round=1, phase="fight", player_id=B),
                  effect_payload=dict(effect_kind="fights_first", source_rule_id=definition["source_id"],
                                      stratagem_use_id="use"))
    scope = dict(game_id=GAME, phase="fight", battle_round=1, activation_selection=selection)
    selected = dict(scope, player_id=A, persisting_effect=effect, stratagem_use=use)
    next_request = melee(viewer, use)
    opened = dict(scope, request_id=next_request["request_id"], target_unit_instance_ids=[units[B]],
                  available_weapon_count=2, phase_body_status="melee_declaration_required")
    continuation = dict(parent_phase="fight", parent_step="fight", reaction_window=request["payload"]["reaction_window"],
                        decision_record=record, next_request_id=next_request["request_id"])
    bodies = [record, accepted, spend, use, selected, co.decision(next_request), opened, continuation]
    data.delta = returned.events(zip(EVENTS, bodies, strict=True), revision)
    data.after.update(pending_decision=next_request, pending_proposal=deepcopy(next_request["payload"]["proposal_request"]),
                      public_stratagem_use_records=[deepcopy(use)])
    data.after["public_command_point_ledgers"][0].update(command_points=0, transactions=[deepcopy(tx)])
    return data


class PaidCounteroffensiveTests(unittest.TestCase):
    def setUp(self):
        self.players = {A: player(A, 387), B: player(B, 415)}
        self.enterContext(patch.dict(paid.os.environ, WH_P5COUSE494_DISPOSABLE_SESSION=SESSION))
        self.enterContext(patch.object(co, "create", return_value=SESSION))
        self.enterContext(patch.object(co, "reach_sweep"))
        self.enterContext(patch.object(co, "finish_sweep", return_value={p: v.defense for p, v in self.players.items()}))
        self.enterContext(patch.object(co.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(co.core, "request", side_effect=self.read))
        self.commands = self.enterContext(patch.object(co.ow, "command"))
        self.meta_changes = {}
        self.delta_changes = {}
        self.ready = False
        self.saved = json.loads(json.dumps(paid.prepare()))
        self.reads.reset_mock()
        self.ready = True

    def projection(self, session, viewer):
        self.assertEqual(session, SESSION)
        data = self.players[viewer]
        return (data.revision + len(data.delta), data.after) if self.ready else (data.revision, data.before)

    def read(self, viewer, path):
        revision, view = self.projection(SESSION, viewer)
        data = self.players[viewer]
        if path == f"/sessions/{SESSION}":
            return dict(prior.metadata(viewer, revision, view), **self.meta_changes.get(viewer, {}))
        if self.ready:
            events, old, cursor = data.delta, data.revision, f"{viewer}-{data.revision}"
        else:
            events, old, cursor = data.opening, data.defense.row["revision"], data.defense.row["cursor"]
        self.assertEqual(path, f"/sessions/{SESSION}/events?" + urlencode(dict(cursor=cursor, limit=500)))
        delta = dict(schema_version="event-delta-v6-viewer-identities", visibility_role="player", session_id=SESSION,
                     game_id=GAME, supplied_cursor=cursor, from_revision=old, to_revision=revision, events=events,
                     has_more=False, resync_required=False, projection_state_hash=view["projection_state_hash"])
        return dict(delta, **self.delta_changes.get(viewer, {}))

    def reject(self, *changes):
        for obj, key, bad in changes:
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                paid.verify(self.saved)
        self.commands.assert_not_called()

    def test_private_baselines_and_read_only_verification(self):
        rows = self.saved["baseline"]
        self.assertEqual([rows[p]["revision"] for p in (A, B)], [387, 415])
        self.assertNotEqual(rows[A]["request"], rows[B]["request"])
        self.assertLess(len(json.dumps(self.saved)), 8192)
        self.assertNotIn("proposal_request", json.dumps(self.saved))
        self.assertEqual(paid.PREFIX, "p5couse494-")
        paid.verify(self.saved)
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.commands.assert_not_called()

    def test_foreign_receipt_rejected_before_reading(self):
        self.reject((self.saved, "session_id", "session-p5couse494-" + "1" * 32),
                    (self.saved, "version", "49.3.0"), (self.saved, "build", co.core.BUILD),
                    (self.saved["baseline"][B], "revision", True), (self.saved["baseline"][B], "viewer", A),
                    (self.saved["baseline"][B], "ledgers", "b" * 64),
                    (paid.os.environ, "WH_P5COUSE494_DISPOSABLE_SESSION", "session-p5co494-" + "2" * 32))
        self.reads.assert_not_called()

    def test_same_viewer_session_and_history_required(self):
        self.reject((self.meta_changes, B, dict(engine_build_id=co.core.BUILD)),
                    (self.meta_changes, B, dict(visibility=dict(role="player", player_id=A))),
                    (self.delta_changes, B, dict(supplied_cursor="player-a-387")),
                    (self.delta_changes, B, dict(has_more=True)), (self.delta_changes, B, dict(resync_required=True)))

    def test_only_one_nested_proposal_for_the_issued_eligible_unit(self):
        record, accepted = (e["payload"] for e in self.players[B].delta[:2])
        result = record["result"]
        proposal = result["payload"]["proposal"]
        self.reject((record["request"], "request_id", "proposal-" + A), (result, "actor_id", B),
                    (result, "payload", proposal), (result, "selected_option_id", "decline_stratagem_window"),
                    (result["payload"], "submission_kind", "decline_stratagem_window"),
                    (proposal, "request_id", result["request_id"]), (proposal, "effect_selection", {}),
                    (proposal["context"], "timing_window_id", "window-" + A),
                    (proposal["catalog_record"], "record_id", "stale"),
                    (proposal["target_binding"], "target_unit_instance_id", units[B]),
                    (proposal["target_binding"], "target_player_id", B),
                    (accepted, "result_id", "other"), (accepted["proposal"], "target_binding", None))

    def test_linked_use_debit_and_unmodified_other_ledger(self):
        spend, use = (e["payload"] for e in self.players[A].delta[2:4])
        view = self.players[A].after
        left, right = view["public_command_point_ledgers"]
        self.reject((spend, "requested_amount", 1), (spend["transaction"], "amount", -1),
                    (use, "request_id", "stale"), (use, "effects_resolved", False), (use, "command_point_cost", 1),
                    (use, "affected_unit_instance_ids", [units[B]]), (use, "command_point_transaction_id", "other"),
                    (view, "public_stratagem_use_records", [use, use]),
                    (view["public_stratagem_use_records"][0], "use_id", "different"),
                    (left, "command_points", False), (left, "transactions", left["transactions"] * 2),
                    (left["transactions"][0], "source_id", "different"),
                    (right, "command_points", 1), (right, "transactions", [dict(amount=-2)]))

    def test_same_interrupt_and_unanswered_melee(self):
        selected, asked, opened, continued = (e["payload"] for e in self.players[B].delta[4:])
        selection, effect = selected["activation_selection"], selected["persisting_effect"]
        self.reject((selection, "interrupt_id", None), (selection, "ordering_band", "remaining_combats"),
                    (selection, "unit_instance_id", units[B]), (effect["expiration"], "player_id", A),
                    (effect["effect_payload"], "stratagem_use_id", "other"),
                    (selected["stratagem_use"], "command_point_cost", 1),
                    (asked, "actor_id", B), (opened, "available_weapon_count", 1),
                    (opened["activation_selection"], "result_id", "other"),
                    (continued, "next_request_id", "melee-" + A), (continued, "parent_step", "consolidate"),
                    (continued["decision_record"]["result"], "actor_id", B))

    def test_stale_declaration_source_even_when_event_and_projection_agree(self):
        data = self.players[B]
        keys = [data.after["pending_proposal"], data.after["pending_decision"]["payload"]["proposal_request"],
                data.delta[5]["payload"]["payload"]["proposal_request"]]
        for proposal in keys:
            proposal["source_decision_result_id"] = "foreign"
        with self.assertRaises(SystemExit):
            paid.verify(self.saved)

    def test_board_and_interaction_remain_bound(self):
        view = self.players[A].after
        board = view["battlefield_view"]["authoritative"]
        ui = view["pending_decision"]["interaction"]
        self.reject((view, "current_battle_phase", "charge"), (view, "active_player_id", A),
                    (view["model_display_by_id"][co.models[A]], "wounds_remaining", 19),
                    (board["models_by_id"][co.models[B]], "pose", None), (board, "objectives_by_id", {}),
                    (view["pending_decision"], "actor_id", B), (ui, "selected_entity_ids", [units[B]]),
                    (ui["submission_variants"][0], "proposal_schema_ref", prior.SUBMISSION))

    def test_reject_extra_action_or_premature_resume(self):
        data = self.players[B]
        self.reject((data.delta[-1], "event_type", "reaction_parent_resumed"),
                    (data.delta[3], "event_id", data.delta[2]["event_id"]),
                    (data.delta[1], "sequence_number", data.delta[0]["sequence_number"]))
        for kind in ("decision_recorded", "command_points_spent", "stratagem_used", "stratagem_window_declined"):
            extra = dict(event_type=kind, event_id="extra", sequence_number=data.revision + len(data.delta) + 1, payload={})
            with self.subTest(kind=kind), patch.object(data, "delta", [*data.delta, extra]), self.assertRaises(SystemExit):
                paid.verify(self.saved)
        self.commands.assert_not_called()


if __name__ == "__main__":
    unittest.main()
