"""Synthetic two-player Scout allocations. No Core, credentials, files or transport."""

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
spec = importlib.util.spec_from_file_location("prepare_p5_snap_allocate494", here / "prepare_p5_snap_allocate494.py")
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_snap_keep494.py")))
armour, order = prior.armour, prior.order
A, B, GAME, SESSION = prior.A, prior.B, prior.GAME, prior.SESSION
SCOUTS = order.SCOUTS
VARIABLE = "WH_P5ALLOCATE494_DISPOSABLE_SESSION"


def display():
    return {m: dict(model_instance_id=m, unit_instance_id=unit, visible_status="visible",
                    starting_wounds=2, wounds_remaining=2)
            for actor, unit in ((A, order.TARGET), (B, order.SHOOTER)) for m in SCOUTS[actor]}


def selection(viewer, request, model, passed):
    choice = check.ow.decision(request)
    option, = (o for o in choice["options"] if o["option_id"] == model)
    result = dict(actor_id=A, decision_type="select_damage_allocation_model", selected_option_id=model,
                  request_id=choice["request_id"], result_id=viewer + "-model-result", payload=option["payload"])
    record = dict(request=choice, result=result, record_id=viewer + "-selected")
    body = choice["payload"]
    attack = body["attack_context"]
    step = {k: attack[k] for k in ("attack_index", "pool_index", "attack_context_id", "sequence_id")}
    original = body["save_die"]
    save_option = dict(save_kind="armour", characteristic_target_number=3, target_number=4,
                       armor_penetration=-1, cover_applied=False, cover_result=None, source_rule_ids=[])
    throw = dict(save_kind="armour", roll_state=deepcopy(original["roll_state"]), unmodified_roll=original["value"],
                 target_number=3, final_roll=5 if passed else 1, successful=passed,
                 resolution_rule="armour_save" if passed else "failed", option=save_option)
    detail = dict(deepcopy(throw), weapon_profile_id=order.RIFLE, save_options=[deepcopy(save_option)],
                  allocated_model_id=model, allocation_group_id=body["allocation_group"]["group_id"])
    application = mitigation = None
    if not passed:
        application = dict(target_unit_instance_id=order.TARGET, model_instance_id=model, damage_kind="normal",
                           requested_damage=1, wounds_lost=1, excess_damage_lost=0, destroyed=False,
                           starting_wounds_remaining=2, final_wounds_remaining=1)
        mitigation = dict(requested_wounds=1, remaining_wounds=1, ignored_wounds=0, rolls=[], source=None)
    outcome = dict(weapon_profile_id=order.RIFLE, saving_throw=throw, damage_application=application, feel_no_pain=mitigation)
    return [dict(event_type="decision_recorded", event_id=viewer + "-model", payload=deepcopy(record)),
            dict(event_type="attack_sequence_step", event_id=viewer + "-save", payload=dict(step, step="save", payload=detail)),
            dict(event_type="attack_sequence_step", event_id=viewer + "-damage", payload=dict(step, step="damage", payload=outcome))]


class AllocateTests(unittest.TestCase):
    projection = prior.KeepTests.projection
    read = prior.KeepTests.read
    scenario = prior.KeepTests.scenario

    def setUp(self):
        self.base = {A: 88, B: 61}
        self.views, self.events, self.delta = {}, {}, {}
        for viewer in (A, B):
            before, view, activation = order.prior.matrix(viewer, grouped=True)
            start, volley = order.prior.history(viewer, view, activation, grouped=True, copies=(0, 1))
            start["model_display_by_id"] = display()
            self.views[viewer] = [before, view, start, None]
            self.events[viewer] = [[], activation, volley, []]
        self.enterContext(patch.object(check.os, "environ", {VARIABLE: SESSION}))
        self.start = self.enterContext(patch.object(check.snap.use, "start", return_value=SESSION))
        self.projections = self.enterContext(patch.object(check.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(check.core, "request", side_effect=self.read))
        self.sent = self.enterContext(patch.object(check.ow, "command", side_effect=self.submit))
        self.reset()

    def reset(self, *, automatic=False, passed=False):
        self.stage, self.second = 0, None
        self.automatic, self.passed = automatic, passed
        self.sent.reset_mock()
        self.scenario(*(("miss", order.REROLL) if automatic else (order.REROLL, "miss")), face=6 if passed else 2)

    def submit(self, *args, **kwargs):
        if self.stage < 3:
            self.assertEqual(args[1], B)
            self.stage += 1
            return
        self.assertEqual(self.sent.call_count, 4)
        self.assertEqual(args, (SESSION, A, self.projection(SESSION, A)[0],
                               dict(submission_kind="finite_option", option_id="decline_stratagem_window"), A + "-defend"))
        self.assertEqual(kwargs, dict(prefix="p5allocate494-"))
        prior.KeepTests.answer(self)
        for viewer in (A, B):
            req = self.views[viewer][3]["pending_decision"]
            req["request_id"] = viewer + "-allocation"
            if viewer == A:
                req["options"].reverse()  # The target is last in A's list.
                req["payload"]["legal_model_ids"].reverse()
            ids = [o["option_id"] for o in req["options"]]
            req["interaction"]["constraints"].update(candidate_option_ids=ids, minimum_selections=1, maximum_selections=1,
                                                      submission_schema_ref="finite-submission.schema.json")
            self.events[viewer][3][-1]["payload"] = deepcopy(check.ow.decision(req))

    def prepare(self):
        saved, summary = check.prepare()
        self.assertIn("automatic second rifle" if self.automatic else "selected rifle", summary)
        self.assertEqual(self.sent.call_count, 4)
        self.assertEqual(self.start.call_args, call())
        for viewer in (A, B):
            self.assertEqual(self.views[viewer][3]["pending_decision"]["decision_type"], order.ALLOCATE)
        for private in ("roll_id", "payload", "private_rng_seed", SCOUTS[A][0]):
            self.assertNotIn(private, json.dumps(saved))
        self.reads.reset_mock()
        self.projections.reset_mock()
        return json.loads(json.dumps(saved))

    def answer(self, last="miss", model=None):
        model = model or SCOUTS[A][0]
        self.cut = {}
        for viewer in (A, B):
            view, events = self.views[viewer][3], self.events[viewer][3]
            self.cut[viewer] = len(events)
            events.extend(selection(viewer, view["pending_decision"], model, self.passed))
            # Reuse only the remaining physical rifle and phase events. The
            # original decline has already resolved the parent reaction.
            end, other = order.resolved(viewer, self.views[viewer][2], self.events[viewer][2], "miss", last)
            completed = [i for i, e in enumerate(other) if e["event_type"] == "attack_sequence_models_attacked"]
            start = completed[1 if self.automatic else 0]
            for i, event in enumerate(other):
                event["event_id"] = f"{viewer}-follow-{i}"
            if last == order.REROLL:
                end["pending_decision"]["request_id"] = viewer + "-later-save"
                armour.offer(viewer + "-later", end, other, 4)
            events.extend(e for e in other[start:] if e["event_type"] not in (
                "reaction_window_resolved", "reaction_parent_resumed", "reaction_window_continued"))
            if not self.passed:
                end["model_display_by_id"][model]["wounds_remaining"] = 1
            self.views[viewer][3] = end

    def test_either_rifle_and_both_save_results_through_the_next_request(self):
        for automatic, last in ((False, "miss"), (False, "hit"), (False, order.REROLL), (True, "miss")):
            for passed in (False, True):
                with self.subTest(automatic=automatic, last=last, passed=passed):
                    self.reset(automatic=automatic, passed=passed)
                    saved = self.prepare()
                    self.answer(last)
                    summary = check.verify(saved)
                    self.assertIn("saved, 2 wounds" if passed else "failed, 1 wound", summary)
                    self.assertIn("next armour re-roll offer (die 4)" if last == order.REROLL else "Shooting unit", summary)
                    self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
                    self.assertEqual(self.sent.call_count, 4)

    def test_whole_game_cap_only_verified_alternatives_and_no_decline_for_two_saves(self):
        with patch.object(check.armour, "LIMIT", 1), patch("builtins.print"):
            for viewer in (A, B):
                prior.two_wounds(self.events[viewer][3], 5)
            with self.assertRaisesRegex(SystemExit, "without a single save"):
                check.prepare()
            self.assertEqual(self.sent.call_count, 3)
            self.reset()
            self.scenario("miss", "miss")
            with self.assertRaisesRegex(SystemExit, "without a single save"):
                check.prepare()
            self.assertEqual(self.sent.call_count, 3)
        pairs = [dict(session_id=f"session-p5owuse494-{i:032x}") for i in range(10)]
        with patch.object(check.order, "prepare", side_effect=pairs) as games, \
                patch.object(check.armour, "choose") as choose, \
                patch.object(check.armour, "capture", return_value=None) as capture, patch("builtins.print"):
            with self.assertRaisesRegex(SystemExit, "without a single save"):
                check.prepare()
            self.assertEqual(games.call_args_list, [call(count=2)] * 10)
            self.assertEqual(choose.call_args_list, [call(pair) for pair in pairs])
            self.assertEqual(capture.call_args_list, choose.call_args_list)

    def test_stale_or_inconsistent_data_stops_before_the_decline(self):
        capture = check.armour.capture

        def stale(pair):
            result = capture(pair)
            self.views[A][3]["projection_state_hash"] = "d" * 64
            return result

        with patch.object(check.armour, "capture", side_effect=stale), self.assertRaisesRegex(SystemExit, "changed offer"):
            check.prepare()
        self.assertEqual(self.sent.call_count, 3)
        self.start.assert_called_once()
        self.reset()
        self.views[B][3]["public_command_point_ledgers"][0]["command_points"] = 0
        with self.assertRaises(SystemExit):
            check.prepare()
        self.assertEqual(self.sent.call_count, 3)
        self.assertEqual(self.start.call_count, 2)

    def test_uncertain_decline_and_duplicate_sessions_are_never_retried(self):
        def interrupted(*args, **kwargs):
            if args[1] == A:
                raise TimeoutError
            self.submit(*args, **kwargs)

        self.sent.side_effect = interrupted
        with self.assertRaises(TimeoutError):
            check.prepare()
        self.assertEqual(self.sent.call_count, 4)
        self.start.assert_called_once()
        pair = dict(session_id=SESSION)
        with patch.object(check.order, "prepare", return_value=pair) as games, \
                patch.object(check.armour, "choose") as choose, \
                patch.object(check.armour, "capture", return_value=None), patch("builtins.print"):
            with self.assertRaisesRegex(SystemExit, "duplicate disposable session"):
                check.prepare()
            self.assertEqual(games.call_count, 2)
            choose.assert_called_once_with(pair)

    def test_missing_selection_or_consistent_but_wrong_scout(self):
        saved = self.prepare()
        with self.assertRaises(SystemExit):
            check.verify(saved)
        self.answer(model=SCOUTS[A][1])
        with self.assertRaisesRegex(SystemExit, "wrong Scout"):
            check.verify(saved)
        self.assertEqual(self.sent.call_count, 4)

    def test_changes_in_either_player_history_or_display_fail(self):
        saved = self.prepare()
        self.answer()
        for viewer in (A, B):
            view, events, cut = self.views[viewer][3], self.events[viewer][3], self.cut[viewer]
            record, save, damage, done = (e["payload"] for e in events[cut:cut + 4])
            detail, outcome = save["payload"], damage["payload"]
            app = outcome["damage_application"]
            display_rows = view["model_display_by_id"]
            for row, change in (
                (events[0], dict(event_id="changed")),
                (record["request"], dict(actor_id=B)),
                (record["result"], dict(request_id="wrong")),
                (record["result"], dict(selected_option_id=SCOUTS[A][1])),
                (record["result"]["payload"], dict(selected_model_id=SCOUTS[A][1])),
                (record, dict(record_id=events[0]["payload"]["record_id"])),
                (save, dict(attack_index=True)), (save, dict(attack_context_id="other")),
                (detail, dict(allocated_model_id=SCOUTS[A][2])), (detail, dict(allocation_group_id="wrong")),
                (detail, dict(save_kind="invulnerable")), (detail["roll_state"], dict(current_total=5)),
                (detail, dict(successful=True)), (detail, dict(final_roll=True)),
                (damage, dict(sequence_id="foreign")), (outcome["saving_throw"], dict(successful=True)),
                (app, dict(model_instance_id=SCOUTS[A][3])), (app, dict(target_unit_instance_id=order.SHOOTER)),
                (app, dict(wounds_lost=True)), (app, dict(final_wounds_remaining=0)), (app, dict(destroyed=True)),
                (outcome["feel_no_pain"], dict(ignored_wounds=1)),
                (done, dict(model_instance_ids=[SCOUTS[B][1]])),
                (display_rows[SCOUTS[A][0]], dict(wounds_remaining=2)),
                (display_rows[SCOUTS[A][1]], dict(wounds_remaining=1)),
                (display_rows[SCOUTS[B][2]], dict(wounds_remaining=1)),
                (view["public_command_point_ledgers"][0], dict(command_points=0)),
                (view["public_stratagem_use_records"][0], dict(effects_resolved=False)),
                (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                (events[-1]["payload"], dict(request_id="stale")),
            ):
                with self.subTest(viewer=viewer, field=list(change)), patch.dict(row, change), self.assertRaises(SystemExit):
                    check.verify(saved)
        self.assertEqual(self.sent.call_count, 4)

    def test_success_cannot_apply_damage_or_reopen_the_reaction(self):
        self.reset(automatic=True, passed=True)
        saved = self.prepare()
        self.answer()
        for viewer in (A, B):
            history, cut = self.events[viewer][3], self.cut[viewer]
            damage = history[cut + 2]["payload"]["payload"]
            for bad in (dict(damage_application={}), dict(feel_no_pain={})):
                with patch.dict(damage, bad), self.assertRaises(SystemExit):
                    check.verify(saved)
            extra = dict(deepcopy(history[cut]), event_id="extra")
            resumed = dict(deepcopy(history[cut - 2]), event_id="reopened")
            for changed in (history + [extra], history[:cut + 4] + [resumed] + history[cut + 4:],
                            history[:cut + 1] + history[cut + 2:], history[:-1]):
                self.events[viewer][3] = changed
                with self.assertRaises(SystemExit):
                    check.verify(saved)
            self.events[viewer][3] = history

    def test_reject_wrong_automatic_rifle_and_reused_or_mismatched_second_save(self):
        saved = self.prepare()
        self.answer(order.REROLL)
        for viewer in (A, B):
            events = self.events[viewer][3]
            tail = events[self.cut[viewer]:]
            auto = tail[5]["payload"]
            with patch.dict(auto["result"], selected_option_id="wrong"), self.assertRaises(SystemExit):
                check.verify(saved)
            with patch.dict(tail[-2]["payload"], roll_id="wrong"), self.assertRaises(SystemExit):
                check.verify(saved)
            request = self.views[viewer][3]["pending_decision"]
            opportunity = request["payload"]["opportunity_window"]
            with patch.dict(opportunity, anchor_event_ids=["wrong"]), \
                    patch.dict(tail[-1], payload=deepcopy(check.ow.decision(request))), self.assertRaises(SystemExit):
                check.verify(saved)
            with patch.dict(request, request_id=viewer + "-defend"), \
                    patch.dict(tail[-1], payload=deepcopy(check.ow.decision(request))), self.assertRaises(SystemExit):
                check.verify(saved)

    def test_bad_receipts_fail_before_reads(self):
        saved = self.prepare()
        for bad in (dict(version="49.3.0"), dict(build="old"), dict(session_id="other"), dict(rifles=True),
                    dict(baseline={A: saved["baseline"][B], B: saved["baseline"][A]})):
            with self.assertRaises(SystemExit):
                check.verify(dict(saved, **bad))
        with patch.dict(check.os.environ, {VARIABLE: "other"}), self.assertRaises(SystemExit):
            check.verify(saved)
        with patch.dict(saved["baseline"][A], allocated_revision=False), self.assertRaises(SystemExit):
            check.verify(saved)
        for path in ("p5allocate494-" + "1" * 32 + ".json", str(check.core.LOCAL / ("p5keep494-" + "a" * 32 + ".json"))):
            with self.assertRaisesRegex(SystemExit, "private receipt"):
                check.main(["--verify", path])
        self.reads.assert_not_called()
        self.projections.assert_not_called()

    def test_both_receipt_prefixes_and_complete_cursors_are_required(self):
        saved = self.prepare()
        self.answer()
        for viewer in (A, B):
            row = saved["baseline"][viewer]
            with patch.dict(row, events="9" * 64), self.assertRaises(SystemExit):
                check.verify(saved)
            with patch.dict(row, allocated_revision=row["allocated_revision"] - 1), self.assertRaises(SystemExit):
                check.verify(saved)
        with patch.dict(self.delta, has_more=True), self.assertRaises(SystemExit):
            check.verify(saved)

    def test_private_cli_and_player_only_verification(self):
        stream = StringIO()
        local = SimpleNamespace()
        local.resolve = lambda: local
        path = SimpleNamespace(name="p5allocate494-" + "a" * 32 + ".json", parent=local, is_absolute=lambda: True,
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
        self.answer()
        check.main(["--verify", "private"])
        self.assertEqual(self.sent.call_count, 4)
        first, final = [c.args[0] for c in output.call_args_list]
        self.assertIn("Choose A's Scout at (1, 39) once", first)
        self.assertIn("failed, 1 wound remains", final)
        for line in (first, final):
            for private in (SESSION, GAME, order.TARGET, "synthetic-secret", path.name, "-save-window", "\n"):
                self.assertNotIn(private, line)


if __name__ == "__main__":
    unittest.main()
