"""Synthetic two-rifle decisions and histories. No Core, transport, credentials or private files."""

import importlib.util
import json
import runpy
import unittest
from contextlib import nullcontext
from copy import deepcopy
from io import StringIO
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("prepare_p5_snap_armour494", here / "prepare_p5_snap_armour494.py")
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_snap_order494.py")))
A, B, GAME, SESSION = prior.A, prior.B, prior.GAME, prior.SESSION
TARGET = prior.TARGET
ROLL = "attack_sequence.save.armour"
DECLINE = "decline_stratagem_window"
VARIABLE = "WH_P5ARMOUR494_DISPOSABLE_SESSION"


def offer(viewer, view, events, face):
    """Complete the smaller pair fixture with the public opportunity and both nested submissions."""
    dice, asked = events[-3:-1]
    die = dice["payload"]
    die.update(values=[face], total=face)
    die["spec"]["reason"] = "synthetic save"
    roll = dict(original_result=deepcopy(die), current_values=[face], current_total=face, rerolls=[], result_override=None)
    target = dict(roll_type=ROLL, roll_id=die["roll_id"], affected_unit_instance_id=TARGET)
    trigger = dict(target, source_phase="shooting", dice_roll_state=deepcopy(roll))
    key = viewer + "-save-window"
    turn = dict(game_id=GAME, active_player_id=A, battle_round=1)
    context = dict(turn, phase="movement", player_id=A, timing_window_id=key,
                   trigger_kind="after_dice_roll", trigger_payload=trigger)
    descriptor = dict(descriptor_id=viewer + "-timing", source_rule_id="core:command-reroll", source_step=ROLL,
                      trigger_kind="after_dice_roll", phase="shooting", metadata=deepcopy(target))
    timing = dict(turn, phase="shooting", descriptor=descriptor, window_id=key, trigger_event_id=dice["event_id"])
    use_id = "use-stratagem:command-reroll:target:" + TARGET
    skip = dict(action_id=DECLINE, label="Decline Command Re-roll", source_id="core:pass", action_kind="pass",
                target_ids=[], target_spec=None, controller_id=None, batching_mode="none", payload={"pass": True}, cost=[])
    act = dict(action_id=use_id, label="Command Re-roll", source_id="core:command-reroll", action_kind="reroll",
               controller_id=A, batching_mode="one_of", target_ids=[TARGET], target_spec=target,
               cost=[dict(resource="cp", amount=1)], payload=dict(stratagem_id="command-reroll", option_id=use_id, roll_state=roll))
    authority = dict(window_id=key, state_hash="a" * 64, sequence_number=189, revision=1)
    window = dict(authority, timing_window=timing, anchor_event_ids=[dice["event_id"]], acting_player_id=A,
                  eligible_player_ids=[A], priority_order=[A], legal_actions=[skip, act], default_action_id=DECLINE,
                  closes_on="all_players_pass_current_revision", metadata=dict(roll_id=die["roll_id"], roll_type=ROLL, phase="shooting"))
    payload = dict(finite=True, stratagem_context=context, submission_family="opportunity_window",
                   opportunity_window=window, opportunity_window_id=key, legal_action_fingerprint="b" * 64)
    base = dict(authority, submission_kind="opportunity_action", legal_action_fingerprint="b" * 64)
    definition = dict(name="Command Re-roll", stratagem_id="command-reroll", handler_id="core:command-reroll",
                      command_point_cost=1, timing=dict(trigger_kind="after_dice_roll", phase=None, timing_window_id=None),
                      target_spec=dict(target_kind="friendly_unit", enumerable=True, target_policy_id="command_reroll_unit"),
                      eligible_roll_types=["hit_roll", "save_roll", "wound_roll"])
    binding = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=TARGET)
    catalog = dict(disabled=False, availability_kind="core", definition=definition, detachment_id=None)
    use = dict(submission_kind="use_stratagem", context=deepcopy(context), catalog_record=catalog, target_binding=binding,
               effect_selection=None, opportunity_submission=dict(base, action=deepcopy(act)))
    no = dict(submission_kind=DECLINE, opportunity_submission=dict(base, action=deepcopy(skip)))
    options = [dict(option_id=use_id, label="Command Re-roll", payload=use),
               dict(option_id=DECLINE, label="Decline Stratagem Window", payload=no)]
    if viewer == B:
        options.reverse()
    limits = dict(candidate_option_ids=[o["option_id"] for o in options], entity_kinds=[], minimum_selections=1,
                  maximum_selections=1, maximum_distance_in=None, minimum_enemy_distance_in=None, exact_model_count=None,
                  must_preserve_coherency=None, may_enter_engagement_range=None, placement_kinds=[],
                  submission_schema_ref="finite-submission.schema.json", proposal_schema_ref=None)
    variant = dict(variant_id="finite_option", interaction_kind="opportunity_window", required_inputs=["selected_option"],
                   proposal_schema_ref=None, display_label="Resolve Opportunity")
    ui = dict(schema_version="interaction-descriptor-v2-variants", submission_kind="finite", proposal_kind=None,
              required_inputs=["selected_option"], selected_entity_ids=[], interaction_kind="opportunity_window",
              constraints=limits, submission_variants=[variant],
              display_hints=dict(confirm_label="Resolve Opportunity", decline_label="Decline"))
    view["pending_decision"].update(payload=payload, options=options, interaction=ui)
    asked["payload"] = deepcopy(prior.order.ow.decision(view["pending_decision"]))


class ArmourTests(unittest.TestCase):
    projection = prior.OrderCase.projection
    read = prior.OrderCase.read

    def setUp(self):
        self.base, self.stage = {A: 88, B: 61}, 0
        self.views, self.events, self.delta = {}, {}, {}
        for viewer in (A, B):
            before, view, activation = prior.prior.matrix(viewer, grouped=True)
            start, volley = prior.prior.history(viewer, view, activation, grouped=True, copies=(0, 1))
            # B's desired option comes second. Aliases are different in A's view.
            if viewer == B:
                request = start["pending_decision"]
                request["options"].reverse()
                prior.sync_ids(request)
                volley[-2]["payload"] = deepcopy(prior.order.ow.decision(request))
            self.views[viewer] = [before, view, start, None]
            self.events[viewer] = [[], activation, volley, []]
        self.scenario()
        self.enterContext(patch.object(check.os, "environ", {VARIABLE: SESSION}))
        self.start = self.enterContext(patch.object(check.snap.use, "start", return_value=SESSION))
        self.projections = self.enterContext(patch.object(check.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(check.core, "request", side_effect=self.read))
        self.sent = self.enterContext(patch.object(check.ow, "command", side_effect=self.submit))

    def scenario(self, outcome=prior.REROLL, last="miss", face=2):
        for viewer in (A, B):
            view, events = prior.resolved(viewer, self.views[viewer][2], self.events[viewer][2], outcome, last)
            if view["pending_decision"]["decision_type"] == prior.REROLL:
                offer(viewer, view, events, face)
            self.views[viewer][3], self.events[viewer][3] = view, events

    def submit(self, *args, **kwargs):
        self.assertLess(self.stage, 3, "unexpected answer to A's decision")
        self.stage += 1

    def test_first_and_automatic_rifle_all_faces_one_b_choice_then_only_reads(self):
        for automatic in (False, True):
            for face in range(1, 7):
                with self.subTest(automatic=automatic, face=face):
                    self.scenario(*(("miss", prior.REROLL) if automatic else (prior.REROLL, "miss")), face=face)
                    self.stage = 0
                    self.sent.reset_mock()
                    saved, summary = check.prepare()
                    self.assertEqual(self.sent.call_args_list[-1],
                                     call(SESSION, B, 77, dict(submission_kind="finite_option", option_id=B + "-weapon-group-0"),
                                          B + "-group", prefix="p5armour494-"))
                    self.assertIn(f"Armour die {face}", summary)
                    self.assertIn("automatic second rifle" if automatic else "selected rifle", summary)
                    self.assertIn("1 CP", summary)
                    self.assertNotIn("roll_id", json.dumps(saved))
                    self.reads.reset_mock()
                    self.assertEqual(check.verify(json.loads(json.dumps(saved))), summary)
                    self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
                    self.assertEqual(self.sent.call_count, 3)

    def test_select_anchored_first_save_even_if_the_last_die_differs(self):
        # Both hits and wounds succeed. Core publishes the two original saves
        # as a batch and offers the earlier one before either is consumed.
        for viewer in (A, B):
            events = self.events[viewer][3]
            record, die0, die1, hit0, hit1, critical1, wound_die1, wound1, wound_critical1, allocation, save, asked, resume = events
            roll = prior.rolled(viewer, "hit", 0, 6)
            die0["payload"] = deepcopy(roll["original_result"])
            hit0["payload"]["payload"].update(roll_state=roll, successful=True, critical=True, unmodified_roll=6)
            critical0 = deepcopy(hit0)
            critical0["event_id"] = "critical-hit-zero"
            critical0["payload"]["step"] = "critical_hit"
            wound_roll = prior.rolled(viewer, "wound", 0, 6)
            wound_die0 = dict(event_id="wound-die-zero", event_type="dice_rolled", payload=deepcopy(wound_roll["original_result"]))
            wound0 = deepcopy(wound1)
            wound0["event_id"] = "wound-zero"
            context = hit0["payload"]["attack_context_id"]
            wound0["payload"].update(attack_context_id=context, attack_index=0)
            wound0["payload"]["payload"]["roll_state"] = wound_roll
            wound_critical0 = deepcopy(wound0)
            wound_critical0["event_id"] = "critical-wound-zero"
            wound_critical0["payload"]["step"] = "critical_wound"
            allocation["payload"]["payload"]["attack_context_ids"].insert(0, context)
            later = deepcopy(save)
            later["event_id"] = "other-event"
            later["payload"].update(roll_id="other-roll", values=[6], total=6)
            self.events[viewer][3] = [record, die0, die1, hit0, critical0, hit1, critical1,
                                      wound_die0, wound_die1, wound0, wound_critical0, wound1, wound_critical1,
                                      allocation, save, later, asked, resume]
        saved, summary = check.prepare()
        self.assertIn("Armour die 2 (1 of 2", summary)
        self.assertEqual(check.verify(saved), summary)
        view, events = self.views[A][3], self.events[A][3]
        window = view["pending_decision"]["payload"]["opportunity_window"]
        window["anchor_event_ids"] = [events[-3]["event_id"]]
        with self.assertRaises(SystemExit):
            check.check_offer(view, events)

    def test_reject_changed_view_or_history_even_with_identical_public_result(self):
        saved, _ = check.prepare()
        for viewer in (A, B):
            with patch.dict(self.views[viewer][3], projection_state_hash="9" * 64), self.assertRaises(SystemExit):
                check.verify(saved)
            with patch.dict(self.events[viewer][3][-2], event_id="different"), self.assertRaises(SystemExit):
                check.verify(saved)
            with patch.dict(saved["baseline"][viewer], revision=400), self.assertRaises(SystemExit):
                check.verify(saved)
            with patch.dict(self.delta, has_more=True), self.assertRaises(SystemExit):
                check.verify(saved)
        self.assertEqual(self.sent.call_count, 3)

    def test_reject_wrong_ledger_extra_answer_changed_save_or_false_descriptor_in_either_view(self):
        saved, _ = check.prepare()
        for viewer in (A, B):
            view, events = self.views[viewer][3], self.events[viewer][3]
            with patch.dict(view["public_command_point_ledgers"][0], command_points=True), self.assertRaises(SystemExit):
                check.verify(saved)
            with patch.dict(view["pending_decision"]["interaction"], required_inputs=[]), self.assertRaises(SystemExit):
                check.verify(saved)
            with patch.dict(events[-3]["payload"]["spec"], actor_id=B), self.assertRaises(SystemExit):
                check.verify(saved)
            events.append(dict(event_id="answer", event_type="decision_recorded", payload={}))
            with self.assertRaises(SystemExit):
                check.verify(saved)
            events.pop()
        self.assertEqual(self.sent.call_count, 3)

    def test_reject_invalid_offer_even_when_decision_event_matches_projection(self):
        view, events = self.views[A][3], self.events[A][3]
        request = view["pending_decision"]
        payload = request["payload"]
        window, context = payload["opportunity_window"], payload["stratagem_context"]
        use, skip = [o["payload"] for o in request["options"]]
        catalog = use["catalog_record"]
        for obj, change in (
            (context, dict(phase="shooting")), (context, dict(active_player_id=B)),
            (context["trigger_payload"], dict(affected_unit_instance_id=prior.SHOOTER)),
            (context["trigger_payload"]["dice_roll_state"], dict(current_total=5)),
            (payload, dict(finite=1)), (payload, dict(legal_action_fingerprint="e" * 64)),
            (window, dict(anchor_event_ids=["wrong"])), (window, dict(revision=True)),
            (window["timing_window"], dict(trigger_event_id="wrong")),
            (window["timing_window"]["descriptor"], dict(source_step="attack_sequence.hit")),
            (window["legal_actions"][1], dict(cost=[dict(amount=True, resource="cp")])),
            (use["target_binding"], dict(target_player_id=B)), (catalog, dict(disabled=True)),
            (catalog["definition"], dict(eligible_roll_types=["hit_roll"])),
            (use["opportunity_submission"], dict(sequence_number=1)), (skip["opportunity_submission"], dict(action={})),
        ):
            self.stage = 0
            self.start.reset_mock()
            with self.subTest(change=list(change)), patch.dict(obj, change), \
                    patch.dict(events[-2], payload=deepcopy(check.ow.decision(request))), self.assertRaises(SystemExit):
                check.prepare()
            self.start.assert_called_once()

    def test_stale_b_offer_blocks_selection_and_never_starts_a_replacement_game(self):
        group_reads = 0

        def changed(session, viewer):
            nonlocal group_reads
            revision, view = self.projection(session, viewer)
            if self.stage == 2 and viewer == B:
                group_reads += 1
                if group_reads == 2:
                    return revision + 1, view
            return revision, view

        self.projections.side_effect = changed
        with self.assertRaisesRegex(SystemExit, "stale group"):
            check.prepare()
        self.start.assert_called_once()
        self.assertEqual(self.sent.call_count, 2)

    def test_no_retry_after_uncertain_group_command(self):
        def uncertain(*args, **kwargs):
            if self.stage == 2:
                raise TimeoutError()
            self.submit(*args, **kwargs)

        self.sent.side_effect = uncertain
        with self.assertRaises(TimeoutError):
            check.prepare()
        self.start.assert_called_once()
        self.assertEqual(self.sent.call_count, 3)

    def test_valid_alternative_requests_are_left_untouched(self):
        for outcome in ("miss", prior.ORDER, prior.ALLOCATE):
            self.stage = 0
            self.scenario(outcome)
            self.sent.reset_mock()
            pair = check.order.prepare(count=2)
            check.choose(pair)
            self.assertIsNone(check.capture(pair))
            self.assertEqual(self.sent.call_count, 3)

    def test_limit_only_fresh_games_after_verified_alternatives(self):
        games = [dict(session_id="private-session-" + str(i), baseline={}) for i in range(10)]
        with patch.object(check.order, "prepare", side_effect=games) as begin, patch.object(check, "choose") as choose, \
                patch.object(check, "capture", return_value=None), patch("builtins.print") as output:
            with self.assertRaisesRegex(SystemExit, "ten games"):
                check.prepare()
            self.assertEqual(begin.call_args_list, [call(count=2)] * 10)
            self.assertEqual(choose.call_args_list, [call(game) for game in games])
            self.assertEqual(output.call_count, 10)
            self.assertNotIn("private-session", str(output.call_args_list))
        with patch.object(check.order, "prepare", side_effect=games[:2]), patch.object(check, "choose"), \
                patch.object(check, "capture", side_effect=[None, ({}, "ready")]), patch("builtins.print"):
            saved, summary = check.prepare()
            self.assertEqual((saved["session_id"], summary), (games[1]["session_id"], "ready"))

    def test_bad_receipt_path_or_session_is_rejected_before_reads(self):
        saved, _ = check.prepare()
        self.projections.reset_mock()
        self.reads.reset_mock()
        for change in (dict(version="49.3.0"), dict(rifles=3), dict(groups={}), dict(session_id="other"), dict(baseline={})):
            with self.subTest(change=list(change)), self.assertRaises(SystemExit):
                check.verify(dict(saved, **change))
        with patch.dict(check.os.environ, {VARIABLE: "wrong"}), self.assertRaises(SystemExit):
            check.verify(saved)
        for name in ("p5armour494-" + "a" * 32 + ".json", str(check.core.LOCAL / ("p5pair494-" + "a" * 32 + ".json"))):
            with self.assertRaisesRegex(SystemExit, "private receipt"):
                check.main(["--prepare", name])
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_cli_returns_only_safe_die_summary(self):
        stream = StringIO()
        local = SimpleNamespace()
        local.resolve = lambda: local
        path = SimpleNamespace(name="p5armour494-" + "a" * 32 + ".json", parent=local, is_absolute=lambda: True,
                               is_file=lambda: True, read_bytes=lambda: stream.getvalue().encode(),
                               stat=lambda: SimpleNamespace(st_size=len(stream.getvalue())))
        path.resolve = lambda: path

        def create(mode, *, encoding):
            self.assertEqual((mode, encoding), ("x", "utf-8"))
            return nullcontext(stream)

        path.open = create
        self.enterContext(patch.object(check, "Path", return_value=path))
        self.enterContext(patch.object(check.core, "LOCAL", local))
        for variable in check.core.TOKENS.values():
            check.os.environ[variable] = "synthetic-secret"
        output = self.enterContext(patch("builtins.print"))
        check.main(["--prepare", "private"])
        del check.os.environ[check.core.TOKENS[check.core.ADMIN]]
        check.main(["--verify", "private"])
        self.assertEqual(self.sent.call_count, 3)
        self.assertEqual(output.call_count, 2)
        first, final = [c.args[0] for c in output.call_args_list]
        self.assertTrue(first.startswith("Prepared"))
        self.assertTrue(final.startswith("PASS"))
        for line in (first, final):
            self.assertIn("Armour die 2", line)
            for private in (SESSION, GAME, TARGET, "synthetic-secret", path.name, "-save-window", "\n"):
                self.assertNotIn(private, line)


if __name__ == "__main__":
    unittest.main()
