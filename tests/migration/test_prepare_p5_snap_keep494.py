"""Synthetic player deltas for keeping an Overwatch save. No files or transport."""

import importlib.util
import json
import runpy
import unittest
from contextlib import nullcontext
from copy import deepcopy
from io import StringIO
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("prepare_p5_snap_keep494", here / "prepare_p5_snap_keep494.py")
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)
armour = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_snap_armour494.py")))
order = armour.prior
A, B, GAME, SESSION = armour.A, armour.B, armour.GAME, armour.SESSION
VARIABLE = "WH_P5KEEP494_DISPOSABLE_SESSION"


def two_wounds(events, second):
    """Turn the earlier miss into a second wound in the same original pool."""
    _, die1, miss, hit, critical, die_w, wound, critical_w, allocation, save, asked, resume = events[-12:]
    context = miss["payload"]["attack_context_id"]

    def success(die, step, extra):
        die, step, extra = deepcopy((die, step, extra))
        die["payload"]["roll_id"] += "-zero"
        for event in (die, step, extra):
            event["event_id"] += "-zero"
        for event in (step, extra):
            event["payload"].update(attack_index=0, attack_context_id=context)
            event["payload"]["payload"]["roll_state"]["original_result"] = deepcopy(die["payload"])
        return die, step, extra

    die0, hit0, critical0 = success(die1, hit, critical)
    wound_die0, wound0, critical_w0 = success(die_w, wound, critical_w)
    allocation["payload"]["payload"]["attack_context_ids"].insert(0, context)
    later = deepcopy(save)
    later["event_id"] += "-later"
    later["payload"].update(roll_id=save["payload"]["roll_id"] + "-later", values=[second], total=second)
    events[-12:] = [die0, die1, hit0, critical0, hit, critical, wound_die0, die_w, wound0, critical_w0,
                    wound, critical_w, allocation, save, later, asked, resume]


def decline(viewer, events, end):
    issued, continued = (e["payload"] for e in events[-2:])
    skip, = (o for o in issued["options"] if o["option_id"] == "decline_stratagem_window")
    ids = dict(request_id=issued["request_id"], result_id=viewer + "-keep-result", decision_type="use_stratagem")
    result = dict(ids, actor_id=A, selected_option_id=skip["option_id"], payload=skip["payload"])
    record = dict(record_id=viewer + "-keep", request=issued, result=result)
    context = issued["payload"]["stratagem_context"]
    declined = dict(ids, player_id=A, active_player_id=A, game_id=GAME, phase="movement", battle_round=1,
                    trigger_kind="after_dice_roll", timing_window_id=context["timing_window_id"])
    resumed = dict(reaction_window=continued["reaction_window"], parent_phase="movement",
                   parent_step="end_movement_phase_reactions", decision_record=record)
    end["projection_state_hash"] = "5" * 64
    request = end["pending_decision"]
    request["request_id"] = viewer + "-next"
    if request["decision_type"] == order.ALLOCATE:
        body = request["payload"]
        body["attack_context"]["source_phase"] = "shooting"
        state = context["trigger_payload"]["dice_roll_state"]
        body["save_die"] = dict(attack_context=deepcopy(body["attack_context"]), roll_state=deepcopy(state),
                                value=state["current_total"])
        request["interaction"]["required_inputs"] = ["selected_entities"]
        request["interaction"]["constraints"]["entity_kinds"] = ["model"]
    else:
        later = deepcopy(events[-3])
        armour.offer(viewer + "-next", end, [later, {}, {}], later["payload"]["total"])
    for kind, payload in (("decision_recorded", record), ("stratagem_window_declined", declined),
                          ("reaction_window_resolved", resumed), ("reaction_parent_resumed", resumed),
                          ("decision_requested", check.ow.decision(request))):
        events.append(dict(event_type=kind, event_id=viewer + "-" + kind, payload=deepcopy(payload)))


class KeepTests(unittest.TestCase):
    projection = armour.ArmourTests.projection
    read = armour.ArmourTests.read
    submit = armour.ArmourTests.submit
    scenario = armour.ArmourTests.scenario

    def setUp(self):
        self.base, self.stage = {A: 88, B: 61}, 0
        self.views, self.events, self.delta = {}, {}, {}
        for viewer in (A, B):
            before, view, activation = order.prior.matrix(viewer, grouped=True)
            start, volley = order.prior.history(viewer, view, activation, grouped=True, copies=(0, 1))
            self.views[viewer] = [before, view, start, None]
            self.events[viewer] = [[], activation, volley, []]
        self.enterContext(patch.object(check.os, "environ", {VARIABLE: SESSION}))
        self.enterContext(patch.object(check.snap.use, "start", return_value=SESSION))
        self.projections = self.enterContext(patch.object(check.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(check.core, "request", side_effect=self.read))
        self.sent = self.enterContext(patch.object(check.ow, "command", side_effect=self.submit))

    def prepare(self, *, first=2, second=None, automatic=False):
        self.sent.reset_mock()
        self.stage = 0
        self.scenario(*(("miss", order.REROLL) if automatic else (order.REROLL, "miss")), face=first)
        if second is not None:
            for viewer in (A, B):
                two_wounds(self.events[viewer][3], second)
        self.automatic, self.second = automatic, second
        saved, summary = check.prepare()
        self.assertEqual(self.sent.call_count, 3)
        self.assertTrue(all(c.args[1] == B for c in self.sent.call_args_list))
        self.assertIn(f"Armour die {first}", summary)
        self.reads.reset_mock()
        self.projections.reset_mock()
        return json.loads(json.dumps(saved))

    def answer(self):
        for viewer in (A, B):
            view, events = self.views[viewer][3], self.events[viewer][3]
            if self.second is None:
                outcomes = ("miss", order.ALLOCATE) if self.automatic else (order.ALLOCATE, "miss")
                end, _ = order.resolved(viewer, self.views[viewer][2], self.events[viewer][2], *outcomes)
            else:
                end = deepcopy(view)
            decline(viewer, events, end)
            self.views[viewer][3] = end

    def test_only_unreal_declines_once_and_both_original_rifles_can_reach_either_branch(self):
        for automatic in (False, True):
            for second in (None, 2, 6):
                with self.subTest(automatic=automatic, second=second):
                    saved = self.prepare(automatic=automatic, second=second)
                    self.assertNotIn("roll_id", json.dumps(saved))
                    self.answer()
                    summary = check.verify(saved)
                    self.assertIn("Armour die 2 kept", summary)
                    self.assertIn("model selection" if second is None else f"second original die ({second})", summary)
                    self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
                    self.assertEqual(self.sent.call_count, 3)

    def test_no_answer_extra_event_reordered_event_omitted_event_or_new_dice(self):
        saved = self.prepare()
        with self.assertRaises(SystemExit):
            check.verify(saved)
        self.answer()
        for viewer in (A, B):
            history = self.events[viewer][3]
            record, declined, resolved, resumed, asked = history[-5:]
            reroll = dict(deepcopy(history[-8]), event_id="extra-die")
            extra = dict(deepcopy(record), event_id="extra-choice")
            for suffix in ([record, declined, resolved, resumed, asked, extra],
                           [record, declined, resolved, resumed, reroll, asked],
                           [record, declined, resolved, asked], [record, declined, resumed, resolved, asked]):
                self.events[viewer][3] = history[:-5] + suffix
                with self.assertRaises(SystemExit):
                    check.verify(saved)
            self.events[viewer][3] = history
        self.assertEqual(self.sent.call_count, 3)

    def test_wrong_result_context_or_reaction_in_either_view(self):
        saved = self.prepare()
        self.answer()
        for viewer in (A, B):
            history = self.events[viewer][3]
            record, declined, resolved, resumed, asked = (e["payload"] for e in history[-5:])
            for target, change in ((history[0], dict(event_id="changed-prefix")),
                                   (record["request"], dict(request_id="another")),
                                   (record["result"], dict(selected_option_id="use")),
                                   (record["result"], dict(actor_id=B)), (record["result"], dict(payload={})),
                                   (declined, dict(timing_window_id="another")),
                                   (declined, dict(battle_round=True)), (declined, dict(result_id="another")),
                                   (resolved, dict(reaction_window={})), (resumed, dict(parent_phase="shooting")),
                                   (asked, dict(request_id="another"))):
                with self.subTest(viewer=viewer, field=list(change)), patch.dict(target, change), self.assertRaises(SystemExit):
                    check.verify(saved)

    def test_changed_board_points_or_cursor(self):
        saved = self.prepare()
        self.answer()
        for viewer in (A, B):
            view = self.views[viewer][3]
            board = view["battlefield_view"]["authoritative"]["models_by_id"]
            for target, change in ((view["public_command_point_ledgers"][0], dict(command_points=0)),
                                   (view["public_victory_point_ledgers"][0], dict(victory_points=True)),
                                   (view["public_stratagem_use_records"][0], dict(command_point_cost=0)),
                                   (next(iter(board.values())), dict(state="destroyed")),
                                   (saved["baseline"][viewer], dict(events="f" * 64)),
                                   (saved["baseline"][viewer], dict(offered_revision=501))):
                with patch.dict(target, change), self.assertRaises(SystemExit):
                    check.verify(saved)
        with patch.dict(self.delta, has_more=True), self.assertRaises(SystemExit):
            check.verify(saved)

    def test_reject_model_selection_for_another_attack_die_or_unit_even_when_the_event_matches(self):
        saved = self.prepare(first=6, automatic=True)
        self.answer()
        for viewer in (A, B):
            request = self.views[viewer][3]["pending_decision"]
            payload = request["payload"]
            die = payload["save_die"]
            for target, change in ((request, dict(request_id=viewer + "-defend")),
                                   (payload, dict(legal_model_ids=[])), (die, dict(value=1)),
                                   (die["roll_state"], dict(rerolls=[{}])),
                                   (die["roll_state"]["original_result"], dict(roll_id="changed")),
                                   (payload["allocation_context"], dict(target_unit_instance_id=order.SHOOTER)),
                                   (payload["attack_context"], dict(attack_index=True)),
                                   (request["options"][0]["payload"], dict(selected_model_id="other"))):
                with patch.dict(target, change), patch.dict(self.events[viewer][3][-1],
                          payload=deepcopy(check.ow.decision(request))), self.assertRaises(SystemExit):
                    check.verify(saved)

    def test_reject_first_die_or_changed_second_die_even_when_both_faces_match(self):
        saved = self.prepare(second=2)
        self.answer()
        for viewer in (A, B):
            request = self.views[viewer][3]["pending_decision"]
            history = self.events[viewer][3]
            before = history[-7]["payload"]
            other = request["payload"]["opportunity_window"]
            for target, change in ((request, dict(before, request_id=request["request_id"])),
                                   (other, dict(anchor_event_ids=[history[-9]["event_id"]])),
                                   (request["payload"]["stratagem_context"]["trigger_payload"], dict(roll_id="wrong")),
                                   (other["legal_actions"][1], dict(cost=[]))):
                with patch.dict(target, change), patch.dict(history[-1], payload=deepcopy(check.ow.decision(request))), \
                        self.assertRaises(SystemExit):
                    check.verify(saved)

    def test_bad_profile_receipts_and_paths_are_rejected_before_reads(self):
        saved = self.prepare()
        for bad in (dict(version="49.3.0"), dict(build="wrong"), dict(session_id="wrong"), dict(rifles=True),
                    dict(baseline={A: saved["baseline"][B], B: saved["baseline"][A]})):
            with self.assertRaises(SystemExit):
                check.verify(dict(saved, **bad))
        with patch.dict(check.os.environ, {VARIABLE: "other"}), self.assertRaises(SystemExit):
            check.verify(saved)
        for path in ("p5keep494-" + "1" * 32 + ".json", str(check.core.LOCAL / ("p5armour494-" + "a" * 32 + ".json"))):
            with self.assertRaisesRegex(SystemExit, "private receipt"):
                check.main(["--verify", path])
        self.reads.assert_not_called()
        self.projections.assert_not_called()

    def test_cli_private_receipt_and_player_only_verification(self):
        self.scenario()
        self.second, self.automatic = None, False
        stream = StringIO()
        local = SimpleNamespace()
        local.resolve = lambda: local
        path = SimpleNamespace(name="p5keep494-" + "a" * 32 + ".json", parent=local, is_absolute=lambda: True,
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
        self.assertEqual(self.sent.call_count, 3)
        first, final = [c.args[0] for c in output.call_args_list]
        self.assertIn("Decline once as A", first)
        self.assertIn("model selection", final)
        for line in (first, final):
            for private in (SESSION, GAME, armour.TARGET, "synthetic-secret", path.name, "-save-window", "\n"):
                self.assertNotIn(private, line)


if __name__ == "__main__":
    unittest.main()
