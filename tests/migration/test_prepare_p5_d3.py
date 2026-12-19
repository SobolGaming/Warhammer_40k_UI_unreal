"""Synthetic D3 controls. No server, credentials or private receipts."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).resolve().parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_d3.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_physical.py")))
A, B, UNIT = prior.A, prior.B, prior.UNIT
GAME = "p5d3-" + "a" * 32
SESSION = "session-" + GAME
DECLINE = "decline_stratagem_window"
USE = "use-stratagem:command-reroll:target:" + UNIT
ROLL = "number_of_attacks_roll"


def game(value):
    """Use the existing synthetic three-cannon case in this helper's namespace."""
    if isinstance(value, dict):
        return {k: game(v) for k, v in value.items()}
    if isinstance(value, list):
        return [game(v) for v in value]
    return {prior.GAME: GAME, prior.SESSION: SESSION}.get(value, value)


def history(player, face=2):
    view, delta = map(game, prior.history(player))
    dice, count, asked = delta["events"][-3:]
    die = dice["payload"]
    die["spec"].update(reroll_forbidden_rule_ids=[])
    die.update(values=[face], total=face, roll_id="count-" + player)
    roll = dict(original_result=deepcopy(die), current_values=[face], current_total=face, rerolls=[], result_override=None)
    count["payload"].update(value=face, roll_state=deepcopy(roll))
    request = view["pending_decision"]
    request["interaction"] = dict(interaction_kind="opportunity_window", submission_kind="finite",
                                  constraints=dict(candidate_option_ids=[USE, DECLINE]))
    payload = request["payload"]
    ctx = payload["stratagem_context"]
    target = dict(roll_id=die["roll_id"], roll_type=ROLL, affected_unit_instance_id=UNIT)
    ctx["trigger_payload"].update(target, dice_roll_state=deepcopy(roll))
    ctx["timing_window_id"] = "window-" + player
    descriptor = dict(phase="shooting", trigger_kind="after_dice_roll", source_step=ROLL,
                      source_rule_id="core:command-reroll", metadata=target)
    timing = dict(game(prior.CTX), descriptor=descriptor, trigger_event_id=dice["event_id"], window_id=ctx["timing_window_id"])
    skip = dict(action_id=DECLINE, label="Decline Command Re-roll", action_kind="pass", controller_id=None,
                source_id="core:pass", batching_mode="none", target_ids=[], target_spec=None, cost=[], payload={"pass": True})
    use = dict(action_id=USE, label="Command Re-roll", action_kind="reroll", controller_id=A,
               source_id="core:command-reroll", batching_mode="one_of", target_ids=[UNIT], target_spec=deepcopy(target),
               cost=[dict(resource="cp", amount=1)], payload=dict(stratagem_id="command-reroll", option_id=USE, roll_state=roll))
    authority = dict(window_id=timing["window_id"], state_hash="a" * 64, sequence_number=157, revision=1)
    window = dict(authority, timing_window=timing, anchor_event_ids=[dice["event_id"]], default_action_id=DECLINE,
                  metadata=dict(roll_id=die["roll_id"], roll_type=ROLL, phase="shooting"), acting_player_id=A,
                  priority_order=[A], eligible_player_ids=[A], legal_actions=[skip, use], closes_on="all_players_pass_current_revision")
    payload.update(opportunity_window=window, opportunity_window_id=authority["window_id"], legal_action_fingerprint="b" * 64)
    base = dict(authority, submission_kind="opportunity_action", legal_action_fingerprint="b" * 64)
    definition = dict(name="Command Re-roll", handler_id="core:command-reroll", stratagem_id="command-reroll",
                      command_point_cost=1,
                      timing=dict(phase=None, timing_window_id=None, trigger_kind="after_dice_roll"),
                      target_spec=dict(target_kind="friendly_unit"), eligible_roll_types=["hit_roll", ROLL])
    yes, no = request["options"]
    yes.update(label="Command Re-roll")
    yes["payload"].update(opportunity_submission=dict(base, action=deepcopy(use)), effect_selection=None,
                          target_binding=dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=UNIT),
                          catalog_record=dict(disabled=False, availability_kind="core", definition=definition), context=deepcopy(ctx))
    no.update(label="Decline Stratagem Window")
    no["payload"].update(opportunity_submission=dict(base, action=deepcopy(skip)))
    asked["payload"] = prior.issued(request)
    return view, delta


class InspectD3(unittest.TestCase):
    def setUp(self):
        self.command = self.enterContext(patch.object(check.core, "command"))
        self.read = self.enterContext(patch.object(check.core, "projection"))
        self.get = self.enterContext(patch.object(check.core, "request"))
        self.latest = game(prior.view(A, "pending"))
        self.after = {p: history(p) for p in (A, B)}

    def replies(self, setup=()):
        reads = list(setup)
        replies = [game(prior.metadata(v, rev)) for rev, v in reads]
        for p in (A, B):
            view, delta = self.after[p]
            rev = delta["to_revision"]
            reads.append((rev, view))
            replies.extend((game(prior.metadata(view, rev)), delta))
        self.read.side_effect, self.get.side_effect = reads, replies

    def prepare(self):
        setup = [(rev, game(prior.view(A, kind))) for rev, kind in ((81, "shooter"), (86, "before"), (90, "normal"))]
        setup.extend((prior.REVS[p], game(prior.view(p, "pending"))) for p in (A, B))
        self.replies([*setup, (prior.REVS[A], self.latest)])
        with patch.object(check.physical.rect, "prepare", return_value=SESSION) as create:
            saved = check.prepare()
        create.assert_called_once_with(equipment=check.configure)
        self.assertEqual(self.command.call_count, 4)
        self.assertEqual([c.args[3]["option_id"] for c in self.command.call_args_list[:3]], [UNIT, DECLINE, "normal"])
        expected = self.after[A][1]["events"][0]["payload"]["result"]["payload"]
        self.assertEqual(self.command.call_args_list[-1], call(SESSION, A, prior.REVS[A],
            dict(submission_kind="parameterized_payload", payload=expected), "declare-" + A))
        self.assertEqual([r["weapon_instance_id"] for r in expected["declarations"]], ["z-last", "m-middle"])
        self.command.reset_mock()
        self.read.reset_mock()
        self.get.reset_mock()
        return json.loads(json.dumps(saved))

    def verify(self, saved):
        self.replies()
        return check.verify(saved)

    def test_disposable_namespace_keeps_original_session_guard(self):
        config = dict(game_id=prior.oval.GAME)
        with patch.object(check.physical.oval, "configure") as configure:
            check.configure(dict(config=config))
        configure.assert_called_once()
        self.assertEqual(config["game_id"], GAME)
        with self.assertRaisesRegex(SystemExit, "invalid session"):
            check.physical.snapshot(SESSION, A, "use_stratagem")
        self.read.assert_not_called()

    def test_all_faces_one_submission_then_read_only_with_separate_aliases_and_revisions(self):
        for face in (1, 2, 3):
            with self.subTest(face=face):
                self.after = {p: history(p, face) for p in (A, B)}
                saved = self.prepare()
                self.assertEqual(saved["session_id"], SESSION)
                self.assertEqual(self.verify(saved), (face, face))
                self.assertEqual(self.read.call_args_list, [call(SESSION, p) for p in (A, B)])
                self.assertEqual(self.get.call_args_list, [call(p, f"/sessions/{SESSION}" + suffix)
                                 for p in (A, B) for suffix in ("", f"/events?cursor=cursor-{p}&limit=500")])
                self.command.assert_not_called()

    def test_recheck_before_declaration_and_never_retry_an_uncertain_submission(self):
        with patch.dict(self.latest["pending_decision"]["options"][0], label="changed"):
            with self.assertRaisesRegex(SystemExit, "declaration changed"):
                self.prepare()
        self.assertEqual(self.command.call_count, 3)
        self.command.reset_mock()
        self.command.side_effect = (None, None, None, TimeoutError())
        with self.assertRaises(TimeoutError):
            self.prepare()
        self.assertEqual(self.command.call_count, 4)
        self.assertEqual(self.command.call_args.args[3]["submission_kind"], "parameterized_payload")

    def test_reject_changed_projection_or_history_even_if_public_result_still_matches(self):
        saved = self.prepare()
        for p in (A, B):
            view, delta = self.after[p]
            for row, drift in ((view, dict(extra=True)), (delta["events"][0], dict(event_id="replaced"))):
                with self.subTest(player=p, drift=drift), patch.dict(row, drift), self.assertRaisesRegex(
                        SystemExit, "revision, projection or history changed"):
                    self.verify(saved)
        self.command.assert_not_called()

    def test_reject_mismatched_roll_wrong_scope_extra_answer_or_spend(self):
        saved = self.prepare()
        for p in (A, B):
            view, delta = self.after[p]
            events = delta["events"]
            for row, drift in (
                (view, dict(viewer_player_id=B if p == A else A)), (view["public_command_point_ledgers"][0], dict(command_points=0)),
                (delta, dict(supplied_cursor="other")), (delta, dict(has_more=True)),
                (events[0]["payload"]["result"]["payload"]["declarations"][0], dict(weapon_instance_id="a-first")),
                (events[-3]["payload"]["spec"]["expression"], dict(sides=6)), (events[-3]["payload"], dict(values=[True])),
                (events[-2]["payload"], dict(scope_id="ranged-gather:attack-sequence:pool-002:m-middle")),
                (delta, dict(events=events + [dict(event_type="decision_recorded", sequence_number=delta["to_revision"] + 1)],
                             to_revision=delta["to_revision"] + 1)),
            ):
                with self.subTest(player=p, drift=drift), patch.dict(row, drift), self.assertRaises(SystemExit):
                    self.verify(saved)
        self.after[B] = history(B, 1)
        with self.assertRaisesRegex(SystemExit, "different public D3 results"):
            self.verify(saved)
        self.command.assert_not_called()

    def test_match_catalog_timing_targets_and_both_issued_actions(self):
        saved = self.prepare()
        for p in (A, B):
            view, delta = self.after[p]
            request = view["pending_decision"]
            window = request["payload"]["opportunity_window"]
            yes, no = (o["payload"] for o in request["options"])
            for row, drift in (
                (window, dict(anchor_event_ids=["other"])), (window, dict(eligible_player_ids=[B])),
                (window, dict(default_action_id=USE)), (window, dict(revision=True)),
                (window["timing_window"]["descriptor"], dict(source_step="charge_roll")),
                (yes["catalog_record"]["definition"], dict(eligible_roll_types=["hit_roll"])),
                (yes["catalog_record"]["definition"], dict(command_point_cost=True)),
                (yes["target_binding"], dict(target_player_id=B)), (yes, dict(context={})),
                (yes["opportunity_submission"], dict(legal_action_fingerprint="f" * 64)),
                (no["opportunity_submission"], dict(window_id="stale")),
            ):
                with self.subTest(player=p, drift=drift), patch.dict(row, drift), patch.dict(
                        delta["events"][-1], payload=prior.issued(request)), self.assertRaisesRegex(SystemExit, "D3 inspection"):
                    self.verify(saved)
            skip, use = window["legal_actions"]
            for action, option, drift in ((use, yes, dict(cost=[dict(resource="cp", amount=True)])),
                                          (use, yes, dict(payload=dict(use["payload"], roll_state={}))),
                                          (skip, no, dict(controller_id=A)), (skip, no, dict(payload={"pass": 1}))):
                with self.subTest(player=p, drift=drift), patch.dict(action, drift), patch.dict(
                        option["opportunity_submission"], action=deepcopy(action)), patch.dict(
                        delta["events"][-1], payload=prior.issued(request)), self.assertRaisesRegex(SystemExit, "wrong .*action"):
                    self.verify(saved)
        self.command.assert_not_called()

    def test_cli_only_reports_the_checked_public_readout(self):
        data = json.dumps(self.prepare()).encode()
        self.replies()
        path = check.core.LOCAL / (GAME + ".json")
        with (
            patch("sys.argv", ["helper", "--verify", str(path)]),
            patch.object(check.os, "environ", {check.core.TOKENS[p]: "synthetic" for p in (A, B)}),
            patch.object(Path, "resolve", lambda value: value),
            patch.object(Path, "is_file", return_value=True),
            patch.object(Path, "stat", return_value=SimpleNamespace(st_size=len(data))),
            patch.object(Path, "read_bytes", return_value=data),
            patch("builtins.print") as report,
        ):
            check.main()
        report.assert_called_once_with("PASS - both player views unchanged, unanswered D3 Command Re-roll, die 2, total 2, 1 CP")
        self.command.assert_not_called()

    def test_bad_receipt_or_path_never_reads(self):
        saved = self.prepare()
        for row, drift in ((saved, dict(session_id=prior.SESSION)), (saved, dict(baseline={A: saved["baseline"][A]})),
                           (saved["baseline"][A], dict(revision=True)), (saved["declaration"][B], dict(expected="wrong"))):
            with self.subTest(drift=drift), patch.dict(row, drift), self.assertRaises(SystemExit):
                check.verify(saved)
        for path in (check.core.ROOT / (GAME + ".json"), check.core.LOCAL / (prior.GAME + ".json")):
            with patch("sys.argv", ["helper", "--verify", str(path)]), self.assertRaisesRegex(SystemExit, "expected private"):
                check.main()
        self.read.assert_not_called()
        self.get.assert_not_called()
        self.command.assert_not_called()


if __name__ == "__main__":
    unittest.main()
