"""Synthetic paid Heroic Intervention histories. No live sessions, credentials or network."""

import importlib.util
import json
import runpy
import sys
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, mock_open, patch

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("heroic_paid494", here / "prepare_p5_heroic_paid494.py")
paid = importlib.util.module_from_spec(spec)
spec.loader.exec_module(paid)
base = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_heroic494.py")))
hi = paid.hi
A, B, GAME, SESSION = base.A, base.B, base.GAME, base.SESSION
HERO, LORD, CHARGER = base.HERO, base.LORD, base.CHARGER
SUBMIT = "submit_parameterized_payload"
EVENTS = ["decision_recorded", "stratagem_target_proposal_accepted", "command_points_spent", "stratagem_used",
          "interrupted_charge_started", "decision_requested", "charging_unit_selection_requested",
          "reaction_window_continued"]


def fixture(viewer, revision):
    p = base.fixture(viewer, revision)
    req = p.final["pending_decision"]
    payload = req["payload"]
    rule = payload["proposal_request"]["catalog_record"]["definition"]
    rule["effect_payload"] = dict(modes=[dict(mode="leap_to_defend", additional_command_point_cost=0),
                                        dict(mode="into_the_fray", additional_command_point_cost=1)])
    payload["handler_payload"]["proposal_request"] = deepcopy(payload["proposal_request"])
    p.delta[-1]["payload"] = deepcopy(hi.co.decision(req))
    return p


def next_choice(viewer):
    scope = dict(game_id=GAME, phase="charge", active_player_id=A, battle_round=1)
    candidate = dict(target_unit_instance_id=CHARGER, closest_distance_inches=3.9607, is_legal=True, violation_code=None)
    eligibility = dict(player_id=A, unit_instance_id=HERO, battle_round=1, ineligible_reason=None,
                       target_candidates=[candidate])
    data = dict(scope, submission_kind="select_charging_unit", unit_instance_id=HERO, eligibility_context=eligibility,
                take_to_the_skies=False, flying_model_instance_ids=[], flight_penalty_inches=0.0)
    option = dict(option_id=HERO, label="Khârn The Betrayer", payload=data)
    limits = dict(candidate_option_ids=[HERO], entity_kinds=["unit"], minimum_selections=1, maximum_selections=1,
                  proposal_schema_ref=None, submission_schema_ref="finite-submission.schema.json")
    variant = dict(variant_id="finite_option", interaction_kind="entity_selection", required_inputs=["selected_entities"],
                   proposal_schema_ref=None)
    ui = dict(schema_version="interaction-descriptor-v2-variants", interaction_kind="entity_selection",
              submission_kind="finite", proposal_kind=None, selected_entity_ids=[], required_inputs=["selected_entities"],
              submission_variants=[variant], constraints=limits)
    req = dict(schema_version="decision-request-view-v6-viewer-identities", request_id="choose-" + viewer,
               actor_id=A, decision_type="select_charging_unit", payload=scope, options=[option],
               is_parameterized=False, interaction=ui)
    return req, dict(scope, request_id=req["request_id"], legal_unit_count=1)


def interrupt(p, use):
    roll = deepcopy(p.after["pending_proposal"]["context"]["charge_roll"])
    distance = dict(roll_result=roll, source_decision_request_id=roll["request"]["source_decision_request_id"],
                    source_decision_result_id=roll["request"]["source_decision_result_id"])
    parent = dict(active_player_id=B, battle_round=1, phase_complete=True, interruption=None,
                  selected_unit_ids=[CHARGER], active_selection=None, distance_states=[distance],
                  target_selection=None, declared_target_unit_instance_ids_by_unit={CHARGER: []})
    source = dict(unit_instance_id=HERO, source_id=use["source_id"], source_request_id=use["request_id"],
                  source_result_id=use["result_id"], allowed_target_ids=None, target_range_inches=6.0,
                  roll_limit=dict(maximum=6, source_id=use["source_id"]), suspended_phase=parent)
    return dict(player_id=A, source=source)


def complete(viewer, p):
    req = p.final["pending_decision"]
    issued = req["payload"]["proposal_request"]
    rule = issued["catalog_record"]["definition"]
    binding = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=HERO)
    selection = dict(mode="into_the_fray")
    proposal = dict(proposal_kind="stratagem_target_binding", context=deepcopy(issued["context"]),
                    catalog_record=deepcopy(issued["catalog_record"]), target_binding=binding, effect_selection=selection)
    ids = dict(request_id=req["request_id"], result_id="paid-" + viewer)
    result = dict(ids, actor_id=A, decision_type="submit_stratagem_target_proposal", selected_option_id=SUBMIT,
                  payload=dict(proposal=proposal))
    record = dict(record_id="paid-record-" + viewer, request=deepcopy(hi.co.decision(req)), result=result)
    accepted = dict(ids, proposal=deepcopy(proposal))
    tx = dict(transaction_id="debit", player_id=A, amount=-2, battle_round=1, cap_exempt=False,
              source_id="use", source_kind="stratagem_spend")
    spend = dict(player_id=A, battle_round=1, applied_amount=2, requested_amount=2, status="applied",
                 source_id="use", source_kind="stratagem_spend", transaction=tx, insufficient_reason=None)
    use = dict(ids, use_id="use", player_id=A, active_player_id=B, battle_round=1, phase="charge",
               timing_window_id="window-" + viewer, selected_option_id=SUBMIT, stratagem_id="heroic-intervention",
               source_id=rule["source_id"], handler_id="core:heroic-intervention", target_binding=deepcopy(binding),
               targeted_unit_instance_ids=[HERO], affected_unit_instance_ids=[HERO], command_point_transaction_id="debit",
               command_point_cost=2, command_point_modifier_ids=[], command_point_modifier_source_ids=[],
               effects_resolved=True, effect_selection=deepcopy(selection), effect_payload=deepcopy(rule["effect_payload"]),
               unresolved_reason=None)
    next_req, notice = next_choice(viewer)
    continued = dict(reaction_window=deepcopy(req["payload"]["reaction_window"]), parent_phase="charge",
                     parent_step="charge_phase_end_reactions", decision_record=deepcopy(record),
                     next_request_id=next_req["request_id"])
    bodies = [record, accepted, spend, use, interrupt(p, use), deepcopy(hi.co.decision(next_req)), notice, continued]
    p.start += len(p.delta)
    p.delta = base.single.returned.events(zip(EVENTS, bodies, strict=True), p.start)
    p.final = dict(deepcopy(p.final), pending_decision=next_req, pending_proposal=None,
                   projection_state_hash="d" * 64, public_stratagem_use_records=[deepcopy(use)])
    ledger = p.final["public_command_point_ledgers"][0]
    ledger["command_points"] = 0
    ledger["transactions"].append(deepcopy(tx))


class PaidHeroicTests(unittest.TestCase):
    projection = base.HeroicDeclineTests.projection
    read = base.HeroicDeclineTests.read
    command = base.HeroicDeclineTests.command

    def setUp(self):
        self.players = {p: fixture(p, n) for p, n in ((A, 180), (B, 193))}
        self.step = "move"
        self.enterContext(patch.object(paid, "os", SimpleNamespace(environ={paid.ENV: SESSION})))
        self.commands = self.enterContext(patch.object(hi.ow, "command", side_effect=self.command))
        self.projections = self.enterContext(patch.object(hi.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(hi.core, "request", side_effect=self.read))
        moves = {}
        for viewer in (A, B):
            frame = hi.pair.snapshot(SESSION, viewer, hi.pair.MOVE)
            summary = hi.pair.public_summary(frame.view["pending_proposal"]["context"], frame.points)
            moves[viewer] = dict(frame.row, summary=hi.digest(summary))
        receipt = dict(session_id=SESSION, version="49.4.0", build=hi.ow.BUILD, baseline=moves)
        self.prior = self.enterContext(patch.object(hi.prior, "prepare", return_value=receipt))

    def ready(self):
        self.saved = json.loads(json.dumps(paid.prepare()))
        self.prior.assert_called_once_with()
        self.commands.assert_called_once()
        self.assertEqual(self.step, "final")
        for viewer, p in self.players.items():
            complete(viewer, p)
        self.commands.reset_mock()
        self.projections.reset_mock()
        self.reads.reset_mock()

    def reject(self, *changes):
        for row, key, value in changes:
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                paid.verify(self.saved)
        self.commands.assert_not_called()

    def test_setup_only_declines_b_move_and_verification_reads_both_histories(self):
        self.ready()
        rows = self.saved["baseline"]
        self.assertEqual([rows[p]["revision"] for p in (A, B)], [188, 201])
        self.assertEqual(rows[A]["summary"], rows[B]["summary"])
        for key in ("cursor", "decision", "request", "cp", "vp"):
            self.assertNotEqual(rows[A][key], rows[B][key])
        encoded = json.dumps(self.saved)
        self.assertLess(len(encoded), 8192)
        for text in ("catalog-", "private-", "proposal_request", "roll_state", "handler_payload", "into_the_fray"):
            self.assertNotIn(text, encoded)
        original = deepcopy(self.players)
        paid.verify(self.saved)
        self.assertEqual(self.players, original)
        self.assertEqual(self.projections.call_args_list, [call(SESSION, A), call(SESSION, B)])
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.commands.assert_not_called()

    def test_isolated_cli_receipt_no_session_in_output(self):
        path = here / ("p5heroicpaid494-" + "a" * 32 + ".json")
        other = here / ("p5heroic494-" + "a" * 32 + ".json")
        self.enterContext(patch.object(hi.single.core, "LOCAL", here))
        self.enterContext(patch.object(hi.single.os, "environ", {k: "synthetic" for k in hi.single.core.TOKENS.values()}))
        printed = self.enterContext(patch.object(paid, "print", create=True))
        stream = self.enterContext(patch.object(Path, "open", mock_open()))
        with patch.object(sys, "argv", ["helper", "--prepare", str(other)]), self.assertRaises(SystemExit):
            paid.main()
        stream.assert_not_called()
        self.commands.assert_not_called()
        with patch.object(sys, "argv", ["helper", "--prepare", str(path)]):
            paid.main()
        self.commands.assert_called_once()
        stream.assert_called_once_with("x", encoding="utf-8")
        instruction = printed.call_args.args[0]
        self.assertNotIn(SESSION, instruction)
        for text in ("Khârn", "Into the Fray", "2 CP", "unanswered"):
            self.assertIn(text, instruction)

    def test_free_setup_rejects_missing_or_wrong_mode_before_paid_handoff(self):
        for p in self.players.values():
            req = p.final["pending_decision"]
            payload = req["payload"]
            rule = payload["proposal_request"]["catalog_record"]["definition"]
            rule["effect_payload"]["modes"][1]["additional_command_point_cost"] = True
            payload["handler_payload"]["proposal_request"] = deepcopy(payload["proposal_request"])
            p.delta[-1]["payload"] = deepcopy(hi.co.decision(req))
        with self.assertRaisesRegex(SystemExit, "mode or cost"):
            paid.prepare()
        self.commands.assert_called_once()

    def test_stale_second_viewer_offer_stops_handoff_without_another_command(self):
        saved = hi.prepare()
        self.players[B].final["pending_decision"]["request_id"] = "new-reaction"
        with patch.object(hi, "prepare", return_value=saved), self.assertRaisesRegex(SystemExit, "reaction changed"):
            paid.prepare()
        self.commands.assert_called_once()

    def test_no_setup_retries_after_interruption(self):
        self.commands.side_effect = OSError("interrupted")
        with self.assertRaises(OSError):
            paid.prepare()
        self.commands.assert_called_once()

    def test_mismatched_receipt_rejected_before_reads(self):
        self.ready()
        row = self.saved["baseline"][B]
        self.reject((self.saved, "session_id", "session-p5heroicpaid494-" + "a" * 32),
                    (paid.os.environ, "WH_P5HEROICPAID494_DISPOSABLE_SESSION", SESSION + "x"),
                    (self.saved, "build", "wrong"), (self.saved, "version", "49.3.0"),
                    (row, "viewer", A), (row, "cursor", ""), (row, "decision", "wrong"),
                    (row, "revision", True), (row, "summary", "b" * 64))
        self.reads.assert_not_called()
        self.projections.assert_not_called()

    def test_viewer_aliases_and_original_summary_cannot_be_substituted(self):
        self.ready()
        a, b = (self.saved["baseline"][player] for player in (A, B))
        self.reject((b, "request", a["request"]), (b, "decision", a["decision"]),
                    (b, "cp", a["cp"]), (b, "vp", a["vp"]))
        with patch.dict(a, summary="a" * 64), patch.dict(b, summary="a" * 64), \
                self.assertRaisesRegex(SystemExit, "original offer"):
            paid.verify(self.saved)
        self.commands.assert_not_called()

    def test_only_issued_catalog_friendly_kharn_and_explicit_mode(self):
        self.ready()
        events = self.players[A].delta
        record, accepted = (e["payload"] for e in events[:2])
        result = record["result"]
        proposal = result["payload"]["proposal"]
        self.reject((result, "actor_id", B), (result, "request_id", "stale"), (result, "selected_option_id", HERO),
                    (result["payload"], "submission_kind", "decline_stratagem_window"),
                    (proposal, "target_binding", None), (proposal["target_binding"], "target_player_id", B),
                    (proposal["target_binding"], "target_unit_instance_id", LORD),
                    (proposal["target_binding"], "target_unit_instance_id", CHARGER),
                    (proposal["catalog_record"], "record_id", "catalog-" + B),
                    (proposal["context"], "timing_window_id", "window-" + B),
                    (proposal, "effect_selection", None), (proposal, "effect_selection", {}),
                    (proposal["effect_selection"], "mode", "leap_to_defend"),
                    (proposal["effect_selection"], "extra", 1), (accepted, "result_id", "other"),
                    (accepted["proposal"], "effect_selection", None))

    def test_linked_use_and_exactly_one_two_cp_payment(self):
        self.ready()
        p = self.players[B]
        spend, use = (e["payload"] for e in p.delta[2:4])
        a, b = p.final["public_command_point_ledgers"]
        tx = a["transactions"][-1]
        self.reject((spend, "requested_amount", 1), (spend, "applied_amount", 1), (spend, "source_id", "other"),
                    (spend["transaction"], "amount", -1), (tx, "transaction_id", "other"),
                    (a, "command_points", False), (b, "command_points", 0),
                    (a, "transactions", [tx]), (a, "transactions", [tx, tx]), (b, "transactions", [tx]),
                    (use, "command_point_cost", 1), (use, "effects_resolved", False), (use, "active_player_id", A),
                    (use, "effect_selection", None), (use, "affected_unit_instance_ids", [LORD]),
                    (use, "targeted_unit_instance_ids", [HERO, LORD]),
                    (p.final, "public_stratagem_use_records", [use, use]),
                    (p.final["public_stratagem_use_records"][0], "handler_id", "other"))

    def test_interrupt_links_source_limit_and_suspended_no_move(self):
        self.ready()
        started = self.players[B].delta[4]["payload"]
        source = started["source"]
        parent = source["suspended_phase"]
        previous = parent["distance_states"][0]
        roll = previous["roll_result"]
        self.reject((started, "player_id", B), (source, "source_request_id", "stale"),
                    (source, "source_result_id", "stale"), (source, "unit_instance_id", LORD),
                    (source, "allowed_target_ids", [CHARGER]), (source, "target_range_inches", 12.0),
                    (source["roll_limit"], "maximum", 12), (source["roll_limit"], "source_id", "other"),
                    (parent, "phase_complete", False), (parent, "active_player_id", A),
                    (parent, "selected_unit_ids", [HERO]), (parent, "distance_states", []),
                    (parent, "declared_target_unit_instance_ids_by_unit", {CHARGER: [HERO]}),
                    (previous, "source_decision_request_id", "wrong"),
                    (roll["request"], "player_id", A), (roll["request"]["spec"], "actor_id", A),
                    (roll["modified_roll"], "final_value", 5), (roll["movement_budget"], "distance_modifiers", [{}]),
                    (roll["movement_budget"], "roll_limit", dict(maximum=6)))

    def test_no_roll_or_other_response_and_one_continuation(self):
        self.ready()
        p = self.players[A]
        continued = p.delta[-1]["payload"]
        self.reject((continued, "parent_phase", "fight"), (continued, "parent_step", "other"),
                    (continued, "next_request_id", "stale"), (continued["reaction_window"], "eligible_player_ids", [B]),
                    (continued["decision_record"], "record_id", "stale"),
                    (p.delta[4], "event_id", p.delta[0]["event_id"]), (p.delta[-1], "sequence_number", 1),
                    (p.delta[-1], "event_type", "reaction_window_resolved"))
        for kind in ("dice_rolled", "decision_recorded", "command_points_spent", "stratagem_used",
                     "charge_move_completed", "reaction_parent_resumed"):
            extra = dict(event_type=kind, event_id="extra", sequence_number=p.start + len(p.delta) + 1, payload={})
            with self.subTest(kind=kind), patch.object(p, "delta", [*p.delta, extra]), self.assertRaises(SystemExit):
                paid.verify(self.saved)
        self.commands.assert_not_called()

    def test_b_turn_a_finite_unanswered_choice_and_unchanged_board(self):
        self.ready()
        for p in self.players.values():
            view = p.final
            req = view["pending_decision"]
            ui = req["interaction"]
            board = view["battlefield_view"]["authoritative"]
            self.reject((view, "battle_round", 2), (view, "active_player_id", A), (view, "current_battle_phase", "fight"),
                        (view, "pending_proposal", {}), (view, "nested_interaction_requests", [{}]),
                        (req, "decision_type", "select_charge_targets"), (req, "actor_id", B),
                        (ui, "submission_kind", "parameterized"), (ui["constraints"], "candidate_option_ids", [LORD]),
                        (ui["constraints"], "minimum_selections", True), (ui["submission_variants"][0], "variant_id", "other"),
                        (board["models_by_id"][hi.pair.MODELS[HERO]]["pose"]["position"], "x_inches", 25),
                        (board, "objectives_by_id", {}), (view["model_display_by_id"][hi.pair.MODELS[LORD]],
                                                           "wounds_remaining", 23),
                        (view["public_victory_point_ledgers"][0], "victory_points", 2),
                        (p.delta[5]["payload"], "request_id", "other"), (p.delta[6]["payload"], "legal_unit_count", True))

    def test_consistent_event_and_projection_still_require_only_kharn(self):
        self.ready()
        p = self.players[B]
        req = p.final["pending_decision"]
        option = req["options"][0]
        payload = option["payload"]
        eligible = payload["eligibility_context"]
        target = eligible["target_candidates"][0]
        extra = dict(option_id="complete_charge_phase", payload={})
        for row, key, value in ((req, "options", [option, extra]), (req["payload"], "active_player_id", B),
                                (option, "option_id", LORD), (option, "label", "Khorne Lord of Skulls"),
                                (payload, "unit_instance_id", LORD), (payload, "active_player_id", B),
                                (payload, "take_to_the_skies", True), (eligible, "player_id", B),
                                (eligible, "ineligible_reason", "unavailable"), (target, "is_legal", False),
                                (target, "target_unit_instance_id", HERO), (target, "closest_distance_inches", 10)):
            with self.subTest(key=key), patch.dict(row, {key: value}), \
                    patch.dict(p.delta[5], payload=deepcopy(hi.co.decision(req))), self.assertRaises(SystemExit):
                paid.verify(self.saved)
        with patch.dict(target, closest_distance_inches=3.962), \
                patch.dict(p.delta[5], payload=deepcopy(hi.co.decision(req))), \
                self.assertRaisesRegex(SystemExit, "public Charge details disagree"):
            paid.verify(self.saved)
        self.commands.assert_not_called()


if __name__ == "__main__":
    unittest.main()
