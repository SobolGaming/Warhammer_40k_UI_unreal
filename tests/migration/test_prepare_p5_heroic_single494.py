"""Synthetic interrupted Charge histories for Core 49.4.0. All transport is mocked."""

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
spec = importlib.util.spec_from_file_location("heroic_single494", here / "prepare_p5_heroic_single494.py")
ch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ch)
base = SimpleNamespace(**runpy.run_path(str(ch.root / "tests/migration/test_prepare_p5_heroic_paid494.py")))
hi = ch.hi
A, B, GAME, SESSION = base.A, base.B, base.GAME, base.SESSION
HERO, LORD, ENEMY = base.HERO, base.LORD, base.CHARGER


def targets(viewer, roll):
    ctx = dict(game_id=GAME, phase="charge", battle_round=1, unit_instance_id=HERO, action_id="action-" + viewer,
               source_rule_id="gw-11e-core-charge:modified-charge-targets-faq", charge_roll=roll,
               movement_budget=deepcopy(roll["movement_budget"]), reachable_target_distances_inches={ENEMY: 3.9607})
    options = [dict(option_id="charge-targets:0000", label=ENEMY, payload=dict(context=deepcopy(ctx), target_ids=[ENEMY])),
               dict(option_id="decline_charge_targets", label="Do not make a Charge move",
                    payload=dict(context=deepcopy(ctx), target_ids=None))]
    limits = dict(candidate_option_ids=[o["option_id"] for o in options], entity_kinds=[], minimum_selections=1,
                  maximum_selections=1, submission_schema_ref="finite-submission.schema.json", proposal_schema_ref=None)
    variant = dict(variant_id="finite_option", interaction_kind="finite_option_list", required_inputs=["selected_option"],
                   proposal_schema_ref=None)
    ui = dict(schema_version="interaction-descriptor-v2-variants", submission_kind="finite", proposal_kind=None,
              interaction_kind="finite_option_list", selected_entity_ids=[HERO], required_inputs=["selected_option"],
              constraints=limits, submission_variants=[variant])
    return dict(schema_version="decision-request-view-v6-viewer-identities", is_parameterized=False, interaction=ui,
                request_id="targets-" + viewer, actor_id=A, decision_type="select_charge_targets", payload=ctx,
                options=options)


def declaration(viewer, p, faces):
    req = p.final["pending_decision"]
    source = p.delta[4]["payload"]["source"]
    result = dict(actor_id=A, decision_type="select_charging_unit", request_id=req["request_id"],
                  result_id="declare-" + viewer, selected_option_id=HERO, payload=deepcopy(req["options"][0]["payload"]))
    record = dict(record_id="declared-" + viewer, request=hi.co.decision(req), result=result)
    origin = dict(source_decision_request_id=req["request_id"], source_decision_result_id=result["result_id"])
    selected = dict(origin, game_id=GAME, unit_instance_id=HERO, phase="charge", battle_round=1, active_player_id=A)
    spec = dict(actor_id=A, expression=dict(quantity=2, sides=6, modifier=0), roll_type="charge_roll",
                reason="Charge distance for " + HERO, reroll_forbidden_rule_ids=[])
    total = sum(faces)
    dice = dict(roll_id="hero-dice-" + viewer, spec=spec, values=list(faces), total=total, source="rng")
    request = dict(origin, game_id=GAME, request_id="hero-roll-" + viewer, player_id=A, battle_round=1,
                   unit_instance_id=HERO, spec=spec, take_to_the_skies=False, roll_modifiers=[])
    state = dict(original_result=dice, current_values=list(faces), current_total=total, rerolls=[], result_override=None)
    started = dict(charge_roll_request=request, charge_roll_state=state)
    raw = dict(roll_id=dice["roll_id"], roll_type="charge_roll", value=total, component_values=list(faces),
               result_override=None)
    modified = dict(unmodified=raw, modifiers=[], intrinsic_offset=0, unbounded_value=total, modified_value=total,
                    final_value=total, applied_modifier_ids=[])
    limit = dict(source_id="gw-11e-core-stratagems:core:heroic-intervention", maximum=6)
    budget = dict(modified_roll=deepcopy(modified), distance_modifiers=[], roll_limit=limit,
                  maximum_distance_inches=float(min(total, 6)))
    gaps = {ENEMY: 3.9607} if total >= 4 else {}
    status = "move_pending" if gaps else "no_move_possible"
    roll = dict(request=request, roll_state=state, modified_roll=modified, movement_budget=budget, value=min(total, 6),
                status=status, move_available=bool(gaps), reachable_target_distances_inches=gaps)
    resolved = dict(phase="charge", unit_instance_id=HERO, phase_body_status=status, roll_result=roll,
                    charge_roll_modifiers=[], reachable_target_unit_instance_ids=list(gaps),
                    reachable_target_distances_inches=gaps, charge_move_available=bool(gaps),
                    maximum_distance_inches=budget["maximum_distance_inches"])
    continued = dict(parent_phase="charge", parent_step="charge_phase_end_reactions", decision_record=record,
                     reaction_window=p.delta[7]["payload"]["reaction_window"])
    rows = [("decision_recorded", record), ("charging_unit_selected", selected), ("dice_rolled", dice),
            ("charge_roll_started", started), ("charge_roll_resolved", resolved)]
    if gaps:
        target = targets(viewer, roll)
        p.final["pending_decision"] = target
        continued["next_request_id"] = target["request_id"]
        rows.extend([("charge_move_required", resolved), ("decision_requested", hi.co.decision(target)),
                     ("reaction_window_continued", continued)])
    else:
        phase = dict(battle_round=1, active_player_id=A, phase_complete=False, selected_unit_ids=[HERO],
                     active_selection=None, target_selection=None, declared_target_unit_instance_ids_by_unit={},
                     distance_states=[dict(origin, roll_result=roll)], interruption=source)
        completed = dict(source=source, resolved_charge_phase=phase)
        rows.extend([("charge_no_move_possible", resolved), ("reaction_window_resolved", continued),
                     ("reaction_parent_resumed", continued), ("interrupted_charge_completed", completed)])
        # Reuse only the ordinary Charge completion, empty Fight and Blessings
        # handoff. Retain this game's paid CP ledger and stratagem use.
        ending = base.fixture(viewer, p.start)
        base.base.complete(viewer, ending)
        rows.extend((e["event_type"], e["payload"]) for e in ending.delta[4:])
        for key in ("active_player_id", "battle_round", "current_battle_phase", "pending_decision",
                    "public_victory_point_ledgers"):
            p.final[key] = ending.final[key]
    p.delta.extend(base.base.single.returned.events(rows, p.start + len(p.delta)))
    p.final["projection_state_hash"] = "e" * 64


class InterruptedChargeTests(unittest.TestCase):
    projection = base.PaidHeroicTests.projection
    read = base.PaidHeroicTests.read

    def setUp(self):
        self.players = {v: base.fixture(v, n) for v, n in ((A, 180), (B, 193))}
        self.step = "move"
        self.enterContext(patch.object(ch.paid, "os", SimpleNamespace(environ={ch.ENV: SESSION})))
        self.commands = self.enterContext(patch.object(hi.ow, "command", side_effect=self.command))
        self.projections = self.enterContext(patch.object(hi.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(hi.core, "request", side_effect=self.read))
        self.printed = self.enterContext(patch.object(ch, "print", create=True))
        moves = {}
        for viewer in (A, B):
            frame = hi.pair.snapshot(SESSION, viewer, hi.pair.MOVE)
            summary = hi.pair.public_summary(frame.view["pending_proposal"]["context"], frame.points)
            moves[viewer] = dict(frame.row, summary=hi.digest(summary))
        receipt = dict(session_id=SESSION, version="49.4.0", build=hi.ow.BUILD, baseline=moves)
        self.prior = self.enterContext(patch.object(hi.prior, "prepare", return_value=receipt))

    def command(self, session, actor, revision, submission, key, *, prefix):
        if self.step == "move":
            return base.PaidHeroicTests.command(self, session, actor, revision, submission, key, prefix=prefix)
        p = self.players[A]
        req = p.final["pending_decision"]
        self.assertEqual((session, actor, revision, key, prefix),
                         (SESSION, A, p.start + len(p.delta), req["request_id"], "p5herosingle494-"))
        offered = req["payload"]["proposal_request"]
        proposal = dict(proposal_kind="stratagem_target_binding", context=offered["context"],
                        catalog_record=offered["catalog_record"], effect_selection={"mode": "into_the_fray"},
                        target_binding=dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=HERO))
        self.assertEqual(submission, dict(submission_kind="parameterized_payload", payload=dict(proposal=proposal)))
        for viewer, player in self.players.items():
            base.complete(viewer, player)

    def ready(self, faces=(4, 5), other=None):
        self.saved = json.loads(json.dumps(ch.prepare()))
        self.prior.assert_called_once_with()
        self.assertEqual([c.args[1] for c in self.commands.call_args_list], [B, A])
        self.assertEqual(self.players[A].final["pending_decision"]["decision_type"], "select_charging_unit")
        for v, p in self.players.items():
            declaration(v, p, other if v == B and other else faces)
        self.commands.reset_mock()
        self.projections.reset_mock()
        self.reads.reset_mock()

    def reject(self, *changes):
        for row, key, value in changes:
            with self.subTest(key=key, value=value), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                ch.verify(self.saved)
        self.commands.assert_not_called()
        self.printed.assert_not_called()

    def passed(self, *details):
        ch.verify(self.saved)
        self.assertEqual(self.projections.call_args_list, [call(SESSION, A), call(SESSION, B)])
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.commands.assert_not_called()
        self.printed.assert_called_once()
        text = self.printed.call_args.args[0]
        for expected in ("one use of Into the Fray for 2 CP", "Khârn", "0 CP", "2 CP", "unanswered", *details):
            self.assertIn(expected, text)
        for secret in (SESSION, GAME, HERO, ENEMY, "action-", "roll-", "private-"):
            self.assertNotIn(secret, text)

    def test_success_keeps_b_turn_reports_cap_and_leaves_target_unanswered(self):
        self.ready()
        self.assertNotEqual(self.saved["payments"][A], self.saved["payments"][B])
        self.assertLess(len(json.dumps(self.saved)), 8192)
        for secret in ("catalog-", "roll_state", "proposal_request", "private-", "effect_selection"):
            self.assertNotIn(secret, json.dumps(self.saved))
        self.passed("4 + 5", "6 inch", "B still owns", "0 VP", "decline")

    def test_four_reaches_enemy_with_no_reduction(self):
        self.ready((1, 3))
        self.passed("1 + 3", "4 inch", "0 VP")

    def test_miss_restores_b_then_advances_to_round_two_blessings(self):
        self.ready((2, 1))
        self.passed("2 + 1", "3 inch", "No move possible", "4 VP", "Blessings")

    def test_stale_reaction_or_changed_board_prevents_payment(self):
        saved = ch.paid.prepare()
        self.commands.reset_mock()
        row = saved["baseline"][A]
        with patch.object(ch.paid, "prepare", return_value=saved):
            for k, v in (("revision", row["revision"] - 1), ("request", "stale"), ("cursor", "wrong"),
                         ("decision", "b" * 64), ("models", "d" * 64), ("cp", "f" * 64)):
                with self.subTest(field=k), patch.dict(row, {k: v}), self.assertRaises(SystemExit):
                    ch.prepare()
        self.commands.assert_not_called()

    def test_uncertain_payment_is_never_retried(self):
        saved = ch.paid.prepare()
        self.commands.reset_mock()
        self.commands.side_effect = OSError("interrupted")
        with patch.object(ch.paid, "prepare", return_value=saved), self.assertRaises(OSError):
            ch.prepare()
        self.commands.assert_called_once()

    def test_setup_checks_the_waiting_viewers_interaction_before_issuing_a_receipt(self):
        def changed(*args, **kwargs):
            self.command(*args, **kwargs)
            if args[1] == A:
                ui = self.players[B].final["pending_decision"]["interaction"]
                ui["constraints"]["candidate_option_ids"] = [LORD]

        self.commands.side_effect = changed
        with self.assertRaisesRegex(SystemExit, "charging-unit interaction"):
            ch.prepare()
        self.assertEqual([c.args[1] for c in self.commands.call_args_list], [B, A])

    def test_private_receipt_and_new_session_guard_checked_before_reads(self):
        self.ready()
        self.reject((self.saved, "session_id", "session-p5herosingle494-" + "a" * 32),
                    (ch.paid.os.environ, "WH_P5HEROSINGLE494_DISPOSABLE_SESSION", SESSION + "x"),
                    (self.saved, "build", "stale"), (self.saved, "version", "49.3.0"),
                    (self.saved["baseline"][B], "viewer", A), (self.saved["payments"], A, "bad"),
                    (self.saved, "payments", None))
        self.reads.assert_not_called()
        self.projections.assert_not_called()

    def test_setup_events_and_both_current_ledgers_remain_bound(self):
        self.ready()
        p = self.players[B]
        paid = p.delta[3]["payload"]
        ledger, opponent = p.final["public_command_point_ledgers"]
        self.reject((self.saved["payments"], B, self.saved["payments"][A]),
                    (paid, "targeted_unit_instance_ids", [LORD]), (paid, "command_point_cost", 1),
                    (p.delta[2]["payload"], "applied_amount", 1), (ledger, "command_points", 2),
                    (ledger, "transactions", ledger["transactions"] * 2), (opponent, "command_points", 1),
                    (p.final, "public_stratagem_use_records", [paid, paid]),
                    (p.final["public_victory_point_ledgers"][1], "victory_points", 1))

    def test_only_the_issued_selection_before_the_first_roll(self):
        self.ready()
        p = self.players[A]
        record, selected, dice, started = [e["payload"] for e in p.delta[8:12]]
        self.reject((record["request"], "request_id", "new"), (record["result"], "actor_id", B),
                    (record["result"], "selected_option_id", LORD),
                    (record["result"]["payload"], "unit_instance_id", ENEMY), (selected, "active_player_id", B),
                    (selected, "source_decision_request_id", "other"), (selected, "phase", "fight"),
                    (started["charge_roll_request"], "source_decision_result_id", "wrong"),
                    (started["charge_roll_request"], "take_to_the_skies", True),
                    (started["charge_roll_state"], "rerolls", [{}]), (dice["spec"], "actor_id", B),
                    (dice["spec"]["expression"], "quantity", 1), (dice, "values", [True, 2]),
                    (dice, "source", "manual"), (dice, "total", 4))

    def test_both_result_events_must_match_the_original_and_source_cap(self):
        self.ready()
        events = self.players[B].delta
        result, outcome = (e["payload"] for e in events[12:14])
        roll = result["roll_result"]
        budget = roll["movement_budget"]
        self.reject((result, "charge_move_available", False), (result, "reachable_target_unit_instance_ids", [LORD]),
                    (outcome, "maximum_distance_inches", 9.0), (roll, "value", 9),
                    (roll["modified_roll"], "final_value", 6), (budget, "maximum_distance_inches", 9.0),
                    (budget["roll_limit"], "maximum", 9), (budget["roll_limit"], "source_id", "other"),
                    (budget["modified_roll"], "modifiers", [1]), (budget, "distance_modifiers", [{}]))

    def test_wrong_projection_turn_actor_or_physical_membership(self):
        self.ready()
        view = self.players[A].final
        hero = hi.pair.MODELS[HERO]
        models = view["battlefield_view"]["authoritative"]["models_by_id"]
        body = models[hero]
        self.reject((view, "active_player_id", A), (view, "battle_round", True), (view, "current_battle_phase", "fight"),
                    (view["pending_decision"], "actor_id", B), (view, "nested_interaction_requests", [{}]),
                    (body, "rules_unit_instance_id", LORD), (body, "owner_player_id", B),
                    (body["pose"]["position"], "x_inches", 22), (view["model_display_by_id"][hero], "wounds_remaining", 4),
                    (models, "extra", deepcopy(body)))

    def test_matching_event_and_projection_still_require_the_real_target_and_decline(self):
        self.ready()
        p = self.players[B]
        req = p.final["pending_decision"]
        target, decline = req["options"]
        ui = req["interaction"]
        for row, key, value in ((req["payload"], "unit_instance_id", LORD), (req["payload"], "action_id", ""),
                                (target["payload"], "target_ids", [LORD]), (decline["payload"], "target_ids", []),
                                (target["payload"]["context"]["charge_roll"], "value", 9),
                                (req["payload"]["movement_budget"]["roll_limit"], "maximum", 8),
                                (target, "option_id", "charge-targets:0001"), (req, "options", [target])):
            with self.subTest(key=key), patch.dict(row, {key: value}), \
                    patch.dict(p.delta[-2], payload=deepcopy(hi.co.decision(req))), self.assertRaises(SystemExit):
                ch.verify(self.saved)
        self.reject((ui, "selected_entity_ids", [LORD]), (ui, "required_inputs", []),
                    (ui["constraints"], "candidate_option_ids", ["decline_charge_targets"]),
                    (ui["submission_variants"][0], "variant_id", "parameterized"),
                    (p.delta[-1]["payload"], "next_request_id", "other"))

    def test_miss_must_restore_original_phase_and_verify_award_and_blessings(self):
        self.ready((1, 1))
        p = self.players[B]
        resumed, completed = (e["payload"] for e in p.delta[15:17])
        award = next(row for row in p.final["public_victory_point_ledgers"] if row["player_id"] == B)
        self.reject((resumed, "parent_step", "wrong"), (completed["source"], "unit_instance_id", LORD),
                    (completed["resolved_charge_phase"], "active_player_id", B),
                    (completed["resolved_charge_phase"], "phase_complete", True),
                    (p.final, "battle_round", 1), (p.final, "active_player_id", B),
                    (award, "victory_points", 0), (award["transactions"][0], "amount", 5),
                    (p.delta[-3]["payload"], "total", 1), (p.delta[-1]["payload"], "actor_id", B))

    def test_a_short_roll_cannot_issue_a_target_even_if_both_copies_agree(self):
        self.ready((1, 2))
        p = self.players[A]
        roll = p.delta[12]["payload"]["roll_result"]
        target = targets(A, roll)
        for context in [target["payload"], *(o["payload"]["context"] for o in target["options"])]:
            context["reachable_target_distances_inches"] = {}
        p.final.update(battle_round=1, active_player_id=B, current_battle_phase="charge", pending_decision=target,
                       public_victory_point_ledgers=deepcopy(p.after["public_victory_point_ledgers"]))
        p.delta[13]["event_type"] = "charge_move_required"
        continued = dict(p.delta[14]["payload"], next_request_id=target["request_id"])
        p.delta[14:] = base.base.single.returned.events(
            [("decision_requested", hi.co.decision(target)), ("reaction_window_continued", continued)], p.start + 14)
        with self.assertRaisesRegex(SystemExit, "result disagrees"):
            ch.verify(self.saved)
        self.commands.assert_not_called()

    def test_extra_decision_duplicate_event_or_roll_after_stop_fails(self):
        self.ready()
        p = self.players[A]
        self.reject((p.delta[10], "sequence_number", 1), (p.delta[10], "event_id", p.delta[2]["event_id"]),
                    (p.delta[11], "event_type", "decision_requested"), (p.delta[12], "event_type", "dice_rolled"))
        p.delta.append(dict(p.delta[8], sequence_number=p.start + len(p.delta) + 1))
        with self.assertRaises(SystemExit):
            ch.verify(self.saved)

    def test_viewers_must_agree_on_public_dice_even_with_equal_budgets(self):
        self.ready((4, 5), other=(5, 4))
        with self.assertRaisesRegex(SystemExit, "results disagree"):
            ch.verify(self.saved)

    def test_cli_exclusive_private_receipt_and_sanitized_instructions(self):
        path = here / ("p5herosingle494-" + "c" * 32 + ".json")
        other = here / ("p5heroicpaid494-" + "c" * 32 + ".json")
        self.enterContext(patch.object(hi.single.core, "LOCAL", here))
        self.enterContext(patch.object(hi.single.os, "environ", {k: "synthetic" for k in hi.single.core.TOKENS.values()}))
        stream = self.enterContext(patch.object(Path, "open", mock_open()))
        with patch.object(sys, "argv", ["helper", "--prepare", str(other)]), self.assertRaises(SystemExit):
            ch.main()
        self.commands.assert_not_called()
        stream.assert_not_called()
        with patch.object(sys, "argv", ["helper", "--prepare", str(path)]):
            ch.main()
        stream.assert_called_once_with("x", encoding="utf-8")
        self.assertEqual(json.loads(stream.return_value.write.call_args.args[0])["session_id"], SESSION)
        self.assertNotIn(SESSION, self.printed.call_args.args[0])
        self.assertIn("unanswered", self.printed.call_args.args[0])

    def test_verification_cli_needs_only_the_two_players_and_never_submits(self):
        self.ready()
        path = here / ("p5herosingle494-" + "d" * 32 + ".json")
        blob = json.dumps(self.saved).encode()
        self.enterContext(patch.object(hi.single.core, "LOCAL", here))
        tokens = {hi.single.core.TOKENS[actor]: "synthetic" for actor in (A, B)}
        self.enterContext(patch.object(hi.single.os, "environ", tokens))
        self.enterContext(patch.object(Path, "is_file", return_value=True))
        self.enterContext(patch.object(Path, "stat", return_value=SimpleNamespace(st_size=len(blob))))
        receipt = self.enterContext(patch.object(Path, "read_bytes", return_value=blob))
        with patch.object(sys, "argv", ["helper", "--verify", str(path)]):
            ch.main()
        receipt.assert_called_once_with()
        self.commands.assert_not_called()
        self.assertIn("PASS", self.printed.call_args.args[0])


if __name__ == "__main__":
    unittest.main()
