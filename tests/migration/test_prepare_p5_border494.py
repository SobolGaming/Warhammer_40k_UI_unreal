"""Synthetic B weapon orders and hit offers. No live host or real credentials."""

import importlib.util
import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("prepare_p5_border494", here / "prepare_p5_border494.py")
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_bshoot494.py")))
A, B, SESSION = prior.A, prior.B, prior.SESSION
VARIABLE = "WH_P5BORDER494_DISPOSABLE_SESSION"


def resolved(viewer, groups, faces=(2, 5), offered=0):
    # As in the A fixture, pool 1 is first for A and second for B. Change
    # only the acting side and its friendly re-roll target, preserving aliases.
    end, events = prior.prior.volley.order.resolved(viewer, groups, faces, offered)
    events[0]["payload"]["result"]["actor_id"] = B
    for event in events[1:3]:
        event["payload"]["spec"]["actor_id"] = B
    offer = json.dumps(end["pending_decision"]).replace(json.dumps(A), json.dumps(B))
    end["pending_decision"] = json.loads(offer.replace(prior.TARGET, prior.UNIT))
    events[-1]["payload"] = deepcopy(check.ow.decision(end["pending_decision"]))
    return end, events


class BOrderTests(unittest.TestCase):
    reset = prior.BNormalTests.reset
    projection = prior.BNormalTests.projection
    read = prior.BNormalTests.read

    def setUp(self):
        self.enterContext(patch.object(check.http.client, "HTTPConnection", side_effect=AssertionError("unexpected HTTP")))
        self.enterContext(patch.object(check.squad.os, "environ", {VARIABLE: SESSION}))
        self.base = {A: 105, B: 65}
        self.views, self.events, self.delta = {}, {}, {}
        self.reset()
        self.enterContext(patch.object(check.use, "prepare", side_effect=self.opening))
        self.sent = self.enterContext(patch.object(check.ow, "command", side_effect=self.advance))
        self.reads = self.enterContext(patch.object(check.core, "request", side_effect=self.read))
        self.projections = self.enterContext(patch.object(check.core, "projection", side_effect=self.projection))

    def opening(self):
        baseline = {viewer: check.use.before_use(SESSION, viewer)[0] for viewer in (A, B)}
        return dict(session_id=SESSION, version="49.4.0", build=check.ow.BUILD, baseline=baseline)

    def advance(self, session, actor, revision, submission, key, *, prefix):
        self.assertLess(self.stage, len(self.views[B]) - 1, "unexpected group or hit submission")
        expected, view = self.projection(session, actor)
        request = view["pending_decision"]
        self.assertEqual((actor, revision, key), (request["actor_id"], expected, request["request_id"]))
        if request["decision_type"] == "submit_shooting_declaration":
            body = self.events[B][-1][0]["payload"]["result"]["payload"]
            self.assertEqual((actor, prefix), (B, "p5border494-"))
            self.assertEqual(submission, dict(submission_kind="parameterized_payload", payload=body))
        else:
            self.assertEqual(prefix, "p5bshoot494-")
        self.stage += 1

    def prepare(self):
        saved = json.loads(json.dumps(check.prepare()))
        self.assertEqual(self.stage, len(self.views[B]) - 1)
        self.assertEqual(self.sent.call_count, self.stage)
        self.assertNotIn("weapon_instance_id", json.dumps(saved))
        self.assertNotIn("legal_actions", json.dumps(saved))
        self.groups = {p: self.views[p][-1] for p in (A, B)}
        self.reads.reset_mock()
        self.projections.reset_mock()
        return saved

    def play(self, viewer, faces=(2, 5), offered=0):
        end, suffix = resolved(viewer, self.groups[viewer], faces, offered)
        self.views[viewer][-1] = end
        # Verification starts at the same pre-declaration cursor in each history.
        self.events[viewer][-1][6:] = suffix

    def selected(self):
        saved = self.prepare()
        for viewer in (A, B):
            self.play(viewer)
        return saved

    def test_stops_at_groups_then_only_reads_both_histories(self):
        saved = self.prepare()
        self.assertEqual(len(self.sent.call_args_list), 8)
        for viewer in (A, B):
            self.assertEqual(self.groups[viewer]["pending_decision"]["decision_type"], "select_attack_weapon_group")
            self.play(viewer)
        self.assertEqual(check.verify(saved), (2, 5))
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.assertEqual(self.sent.call_count, 8)

    def test_missing_a_reaction_stops_before_declaration(self):
        self.reset(reaction=False)
        with self.assertRaisesRegex(SystemExit, "unexpected phase, acting player or request"):
            check.prepare()
        self.assertEqual(self.sent.call_count, 4)
        self.assertEqual(self.stage, 4)

    def test_stale_authority_or_changed_board_never_declared(self):
        start = check.shoot.prepare
        for change in (dict(revision=1), dict(decision="a" * 64), dict(expected="b" * 64), dict(models="c" * 64)):
            def stale():
                saved = start()
                saved["baseline"][B].update(change)
                return saved

            self.stage = 0
            self.sent.reset_mock()
            with self.subTest(keys=list(change)), patch.object(check.shoot, "prepare", side_effect=stale):
                with self.assertRaises(SystemExit):
                    check.prepare()
            self.assertEqual(self.sent.call_count, 7)

    def test_bad_group_offer_stops_without_retry(self):
        self.events[B][-1][-1]["payload"]["actor_id"] = A
        with self.assertRaises(SystemExit):
            check.prepare()
        self.assertEqual(self.sent.call_count, 8)

    def test_wrong_build_session_viewer_or_unchecked_declaration_rejected_before_reads(self):
        saved = self.selected()
        rows = saved["baseline"]
        for change in (dict(build="other"), dict(version="49.3.0"), dict(session_id="session-p5owuse494-" + "c" * 32),
                       dict(session_id="session-p5border494-" + "a" * 32), dict(baseline={A: rows[B], B: rows[A]}),
                       dict(declarations={}), dict(declarations={A: "x", B: "y"})):
            with self.subTest(keys=list(change)), self.assertRaises(SystemExit):
                check.verify(dict(saved, **change))
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_wrong_rifle_foreign_option_or_stale_group_result(self):
        saved = self.selected()
        for viewer, other in ((A, B), (B, A)):
            record = self.events[viewer][-1][-4]["payload"]
            result = record["result"]
            wrong, = (o for o in record["request"]["options"] if o["option_id"] != result["selected_option_id"])
            foreign = self.events[other][-1][-4]["payload"]["result"]["selected_option_id"]
            for obj, change in (
                (result, dict(selected_option_id=wrong["option_id"], payload=wrong["payload"])),
                (result, dict(selected_option_id=foreign)), (result, dict(actor_id=A)), (result, dict(payload=wrong["payload"])),
                (result, dict(request_id=viewer + "-target")), (result, dict(result_id=viewer + "-shot")),
                (record["request"], dict(options=[])), (record, dict(record_id=viewer + "-declaration")),
            ):
                with self.subTest(viewer=viewer, keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                    check.verify(saved)

    def test_changed_declaration_repeated_event_extra_choice_or_truncated_history(self):
        saved = self.selected()
        history = self.events[A][-1]
        with patch.dict(history[1]["payload"], attack_pools=[]), self.assertRaises(SystemExit):
            check.verify(saved)
        with patch.dict(history[-2], event_id=history[0]["event_id"]), self.assertRaises(SystemExit):
            check.verify(saved)
        for change in (dict(has_more=True), dict(resync_required=True), dict(supplied_cursor="other")):
            with self.subTest(keys=list(change)), patch.dict(self.delta, change), self.assertRaises(SystemExit):
                check.verify(saved)
        for kind in ("decision_recorded", "command_points_spent", "attack_sequence_step", "dice_rolled"):
            history.append(dict(event_type=kind))
            with self.subTest(kind=kind), self.assertRaises(SystemExit):
                check.verify(saved)
            history.pop()

    def test_wrong_pool_attack_actor_or_reused_die(self):
        saved = self.selected()
        first, second = (e["payload"] for e in self.events[B][-1][-3:-1])
        spec = second["spec"]
        reason = spec["reason"]
        for obj, change in (
            (second, dict(roll_id=first["roll_id"])), (second, dict(total=True, values=[True])),
            (second, dict(source="manual")), (spec, dict(actor_id=A)), (spec, dict(roll_type="attack_sequence.wound")),
            (spec, dict(reroll_forbidden_rule_ids=["core:snap-shooting"])),
            (spec, dict(reason=reason.replace("pool-002", "pool-001"))),
            (spec, dict(reason=reason.replace("attack-002", "attack-001"))),
        ):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                check.verify(saved)

    def test_equal_faces_still_require_first_die_and_both_viewers_must_agree(self):
        saved = self.prepare()
        for viewer in (A, B):
            self.play(viewer, (6, 6))
        self.assertEqual(check.verify(saved), (6, 6))
        for faces, offered in (((6, 6), 1), ((5, 6), 0), ((6, 5), 0)):
            self.play(B, faces, offered)
            with self.subTest(faces=faces, offered=offered), self.assertRaises(SystemExit):
                check.verify(saved)

    def test_unchanged_cp_vp_scouts_and_b_turn_required_for_each_viewer(self):
        saved = self.selected()
        for viewer in (A, B):
            view = self.views[viewer][-1]
            models = view["battlefield_view"]["authoritative"]["models_by_id"]
            for obj, change in (
                (view, dict(active_player_id=A)), (view, dict(current_battle_phase="movement")),
                (view, dict(public_stratagem_use_records=[{}])), (models["reserve-0"], dict(state="placed")),
                (view["model_display_by_id"][prior.snap.SCOUTS[B][0]], dict(wounds_remaining=1)),
                (view["public_command_point_ledgers"][0], dict(command_points=1)),
                (view["public_command_point_ledgers"][1], dict(transactions=[])),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
            ):
                with self.subTest(viewer=viewer, keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                    check.verify(saved)

    def test_wrong_hit_offer_even_when_request_and_history_agree(self):
        saved = self.selected()
        request = self.views[A][-1]["pending_decision"]
        payload = request["payload"]
        window = payload["opportunity_window"]
        trigger = payload["stratagem_context"]["trigger_payload"]
        paid, decline = (o["payload"] for o in request["options"])
        for obj, change in (
            (request, dict(actor_id=A)), (request["interaction"], dict(submission_kind="parameterized")),
            (window, dict(anchor_event_ids=[A + "-die-2"])), (window, dict(eligible_player_ids=[A])),
            (trigger, dict(affected_unit_instance_id=prior.TARGET)), (trigger, dict(source_phase="movement")),
            (window["legal_actions"][1], dict(controller_id=A)), (window["legal_actions"][1], dict(cost=[])),
            (decline["opportunity_submission"], dict(revision=2)), (paid["target_binding"], dict(target_player_id=A)),
            (paid["catalog_record"]["definition"], dict(eligible_roll_types=["save_roll"])),
            (paid["opportunity_submission"], dict(legal_action_fingerprint="f" * 64)),
        ):
            with self.subTest(keys=list(change)), patch.dict(obj, change), patch.dict(
                    self.events[A][-1][-1], payload=deepcopy(check.ow.decision(request))), self.assertRaises(SystemExit):
                check.verify(saved)

    def test_private_receipt_is_exclusive_and_verification_only_needs_players(self):
        env = check.squad.os.environ
        env.update({name: "synthetic" for name in check.core.TOKENS.values()})
        with TemporaryDirectory(dir=here) as temp, patch.object(check.core, "LOCAL", Path(temp).resolve()), patch("builtins.print"):
            path = check.core.LOCAL / ("p5border494-" + "c" * 32 + ".json")
            check.main(["--prepare", str(path)])
            with self.assertRaises(FileExistsError):
                check.main(["--prepare", str(path)])
            self.groups = {p: self.views[p][-1] for p in (A, B)}
            for viewer in (A, B):
                self.play(viewer)
            del env[check.core.TOKENS[check.core.ADMIN]]
            check.main(["--verify", str(path)])
            for args in (["--verify", path.name], ["--verify", str(path.parent.parent / path.name)],
                         ["--verify", str(path).replace("p5border494-", "p5bshoot494-")], ["--submit", str(path)]):
                with self.subTest(mode=args[0]), self.assertRaises(SystemExit):
                    check.main(args)
            self.assertEqual(self.sent.call_count, 8)


if __name__ == "__main__":
    unittest.main()
