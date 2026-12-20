"""Synthetic two-view controls for the paid Overwatch armour re-roll. No Core or transport."""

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
spec = importlib.util.spec_from_file_location("prepare_p5_snap_reroll494", here / "prepare_p5_snap_reroll494.py")
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)
allocation = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_snap_allocate494.py")))
prior, order = allocation.prior, allocation.order
A, B, GAME, SESSION = prior.A, prior.B, prior.GAME, prior.SESSION
VARIABLE = "WH_P5REROLL494_DISPOSABLE_SESSION"


def pay(viewer, view, events, face, reused=None):
    # Adapt only the pending allocation and parent reaction from the earlier
    # fixture. Replace the entire decline with the one-command paid history.
    record, _, closed, resumed, _ = (e["payload"] for e in events[-5:])
    del events[-5:]
    issued = record["request"]
    pick, = (o for o in issued["options"] if o["payload"]["submission_kind"] == "use_stratagem")
    record["result"].update(selected_option_id=pick["option_id"], payload=pick["payload"])
    ctx = issued["payload"]["stratagem_context"]
    initial = ctx["trigger_payload"]["dice_roll_state"]
    original = initial["original_result"]
    use_id = viewer + ("-aaa" if viewer == A else "-zzz")
    tx = dict(player_id=A, battle_round=1, amount=-1, source_kind="stratagem_spend",
              source_id=use_id, transaction_id=viewer + "-new-debit", cap_exempt=False)
    spent = dict(player_id=A, battle_round=1, applied_amount=1, requested_amount=1, transaction=tx, status="applied",
                 source_id=use_id, source_kind="stratagem_spend", insufficient_reason=None)
    use = dict(player_id=A, active_player_id=A, battle_round=1, phase="movement", use_id=use_id,
               request_id=issued["request_id"], result_id=record["result"]["result_id"], selected_option_id=pick["option_id"],
               target_binding=pick["payload"]["target_binding"], timing_window_id=ctx["timing_window_id"],
               targeted_unit_instance_ids=[order.TARGET], affected_unit_instance_ids=[order.TARGET],
               handler_id="core:command-reroll", source_id="source", stratagem_id="command-reroll",
               command_point_cost=1, command_point_transaction_id=tx["transaction_id"], command_point_modifier_ids=[],
               command_point_modifier_source_ids=[], effects_resolved=True, effect_selection=None,
               effect_payload=None, unresolved_reason=None)
    ledger = view["public_command_point_ledgers"][0]
    ledger.update(command_points=0)
    ledger["transactions"].append(deepcopy(tx))
    view["public_stratagem_use_records"].append(deepcopy(use))
    view["public_stratagem_use_records"].sort(key=lambda u: u["use_id"])
    spec = dict(original["spec"], roll_type="attack_sequence.save.armour.reroll",
                reason="Reroll selected dice for synthetic save")
    die = dict(spec=spec, total=face, values=[face], source="rng", roll_id=reused or viewer + "-replacement")
    ids = dict(request_id=viewer + "-nested", actor_id=A, decision_type="select_dice_reroll")
    entry = dict(request_id=ids["request_id"], decision_id=viewer + "-picked", selected_indices=[0], replacement_result=die)
    state = dict(initial, current_values=[face], current_total=face, rerolls=[entry])
    permission = dict(owning_player_id=A, eligible_roll_type="attack_sequence.save.armour", source_id="source",
                      timing_window=ctx["timing_window_id"], component_selection_policy="whole_roll",
                      allowed_component_selections=None)
    body = dict(roll_id=original["roll_id"], roll_type="attack_sequence.save.armour", allowed_selections=[[0]],
                current_values=original["values"], permission=permission,
                command_reroll_context=dict(stratagem_context=ctx, stratagem_use=use, roll_state=initial))
    options = [dict(option_id="decline", label="Decline reroll", payload=dict(selected_indices=[])),
               dict(option_id="reroll:0", label="Reroll dice 0", payload=dict(selected_indices=[0]))]
    result = dict(ids, result_id=entry["decision_id"], selected_option_id="reroll:0", payload=dict(selected_indices=[0]))
    command = dict(game_id=GAME, battle_round=1, phase="movement", player_id=A, stratagem_use=use, updated_roll_state=state,
                   reroll_request=dict(ids, payload=body, options=options), reroll_result=result)
    closed.update(decision_record=record)
    resumed.update(decision_record=record)
    request = view["pending_decision"]
    request["payload"]["save_die"].update(value=face, roll_state=deepcopy(state))
    request["interaction"]["constraints"].update(minimum_selections=1, maximum_selections=1,
                                                   submission_schema_ref="finite-submission.schema.json")
    kinds = ["decision_recorded", "command_points_spent", "stratagem_used", "dice_rolled", "dice_reroll_resolved",
             "command_reroll_resolved", "reaction_window_resolved", "reaction_parent_resumed", "decision_requested"]
    payloads = [record, spent, use, die, state, command, closed, resumed, check.ow.decision(request)]
    for kind, payload in zip(kinds, payloads, strict=True):
        events.append(dict(event_id=viewer + "-paid-" + kind, event_type=kind, payload=deepcopy(payload)))


class RerollTests(unittest.TestCase):
    projection = prior.KeepTests.projection
    read = prior.KeepTests.read
    scenario = prior.KeepTests.scenario
    submit = prior.KeepTests.submit

    def setUp(self):
        self.base, self.delta = {A: 88, B: 61}, {}
        self.views, self.events = {}, {}
        for viewer in (A, B):
            before, view, activation = order.prior.matrix(viewer, grouped=True)
            start, volley = order.prior.history(viewer, view, activation, grouped=True, copies=(0, 1))
            start["model_display_by_id"] = allocation.display()
            self.views[viewer] = [before, view, start, None]
            self.events[viewer] = [[], activation, volley, []]
        self.enterContext(patch.object(check.os, "environ", {VARIABLE: SESSION}))
        self.enterContext(patch.object(check.snap.use, "start", return_value=SESSION))
        self.projections = self.enterContext(patch.object(check.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(check.core, "request", side_effect=self.read))
        self.sent = self.enterContext(patch.object(check.ow, "command", side_effect=self.submit))
        self.reset()

    def reset(self, automatic=False):
        self.stage, self.second, self.automatic = 0, None, automatic
        self.sent.reset_mock()
        self.scenario(*(("miss", order.REROLL) if automatic else (order.REROLL, "miss")), face=2)
        for viewer in (A, B):
            req = self.views[viewer][3]["pending_decision"]
            paid, = (o for o in req["options"] if o["payload"]["submission_kind"] == "use_stratagem")
            paid["payload"]["catalog_record"]["definition"].update(source_id="source")
            self.events[viewer][3][-2]["payload"] = deepcopy(check.ow.decision(req))

    def prepare(self):
        saved, summary = check.prepare()
        self.assertIn("Armour die 2", summary)
        self.assertEqual(self.sent.call_count, 3)
        self.assertTrue(all(c.args[1] == B for c in self.sent.call_args_list))
        for private in ("roll_id", "payload", "private_rng_seed", allocation.SCOUTS[A][0]):
            self.assertNotIn(private, json.dumps(saved))
        self.reads.reset_mock()
        self.projections.reset_mock()
        return json.loads(json.dumps(saved))

    def answer(self, face=5, *, replay=False, disagree=False):
        prior.KeepTests.answer(self)
        for viewer in (A, B):
            events = self.events[viewer][3]
            reused = events[-8]["payload"]["roll_id"] if replay else None
            pay(viewer, self.views[viewer][3], events, 1 if disagree and viewer == B else face, reused)

    def test_only_unreal_pays_once_for_either_rifle_and_equal_faces_are_valid(self):
        for automatic in (False, True):
            for face in (1, 2, 6):
                with self.subTest(automatic=automatic, face=face):
                    self.reset(automatic)
                    saved = self.prepare()
                    self.answer(face)
                    summary = check.verify(saved)
                    self.assertIn(f"Armour die 2 re-rolled to {face}", summary)
                    self.assertIn("five Scout", summary)
                    self.assertIn("0 CP", summary)
                    self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
                    self.assertEqual(self.sent.call_count, 3)

    def test_ten_games_total_no_payment_on_two_saves_no_retry_after_failure(self):
        for viewer in (A, B):
            prior.two_wounds(self.events[viewer][3], 4)
        with patch.object(check.armour, "LIMIT", 1), patch("builtins.print"), self.assertRaisesRegex(SystemExit, "single save"):
            check.prepare()
        self.assertEqual(self.sent.call_count, 3)
        pairs = [dict(session_id=f"session-p5owuse494-{i:032x}") for i in range(10)]
        with patch.object(check.order, "prepare", side_effect=pairs) as games, \
                patch.object(check.armour, "choose") as choose, patch.object(check, "single_save", return_value=None), \
                patch("builtins.print"), self.assertRaisesRegex(SystemExit, "ten games"):
            check.prepare()
        self.assertEqual(games.call_args_list, [call(count=2)] * 10)
        self.assertEqual(choose.call_args_list, [call(pair) for pair in pairs])
        with patch.object(check.order, "prepare", return_value=pairs[0]) as games, \
                patch.object(check.armour, "choose", side_effect=OSError), self.assertRaises(OSError):
            check.prepare()
        games.assert_called_once()

    def test_no_answer_reused_die_even_with_consistent_copies_or_viewers_disagree(self):
        saved = self.prepare()
        with self.assertRaises(SystemExit):
            check.verify(saved)
        self.answer(2, replay=True)
        with self.assertRaisesRegex(SystemExit, "reused identity"):
            check.verify(saved)
        self.reset()
        saved = self.prepare()
        self.answer(disagree=True)
        with self.assertRaisesRegex(SystemExit, "disagree"):
            check.verify(saved)

    def test_either_history_must_bind_the_exact_payment_die_reaction_and_offer(self):
        saved = self.prepare()
        self.answer()
        for viewer in (A, B):
            view, history = self.views[viewer][3], self.events[viewer][3]
            record, spend, use, die, state, command, closed, resumed, asked = (e["payload"] for e in history[-9:])
            nested = command["reroll_request"]
            ledger = view["public_command_point_ledgers"][0]
            board = view["battlefield_view"]["authoritative"]["models_by_id"]
            for target, change in ((history[0], dict(event_id="changed")), (record["request"], dict(request_id="wrong")),
                                   (record["result"], dict(actor_id=B)), (record["result"], dict(selected_option_id="decline")),
                                   (spend, dict(applied_amount=True)), (spend["transaction"], dict(amount=1)),
                                   (use, dict(targeted_unit_instance_ids=[])), (use, dict(command_point_cost=True)),
                                   (use, dict(timing_window_id="other")), (die, dict(total=True)), (die, dict(source="manual")),
                                   (state["rerolls"][0], dict(decision_id="other")), (command, dict(phase="shooting")),
                                   (nested["payload"]["permission"], dict(owning_player_id=B)),
                                   (command["reroll_result"], dict(selected_option_id="decline")),
                                   (closed, dict(reaction_window={})), (resumed, dict(parent_phase="shooting")),
                                   (asked, dict(actor_id=B)), (ledger, dict(command_points=False)),
                                   (ledger["transactions"][0], dict(amount=2)),
                                   (view["public_command_point_ledgers"][1], dict(command_points=1)),
                                   (view["model_display_by_id"][allocation.SCOUTS[A][2]], dict(wounds_remaining=1)),
                                   (board[allocation.SCOUTS[B][0]], dict(pose=None))):
                with self.subTest(viewer=viewer, field=list(change)), patch.dict(target, change), self.assertRaises(SystemExit):
                    check.verify(saved)
            for public in view["public_stratagem_use_records"]:
                with patch.dict(public, effects_resolved=False), self.assertRaises(SystemExit):
                    check.verify(saved)

    def test_wrong_offer_even_with_matching_event_or_extra_model_submission(self):
        saved = self.prepare()
        self.answer()
        for viewer in (A, B):
            req = self.views[viewer][3]["pending_decision"]
            history = self.events[viewer][3]
            body = req["payload"]
            for target, change in ((req, dict(actor_id=B)), (body["save_die"], dict(value=2)),
                                   (body["save_die"]["roll_state"], dict(rerolls=[])), (body, dict(legal_model_ids=[])),
                                   (body["attack_context"], dict(weapon_instance_id="wrong")),
                                   (req["options"][0]["payload"], dict(selected_model_id="other")),
                                   (req["interaction"]["constraints"], dict(maximum_selections=2))):
                with patch.dict(target, change), patch.dict(history[-1], payload=deepcopy(check.ow.decision(req))), \
                        self.assertRaises(SystemExit):
                    check.verify(saved)
            history.append(dict(event_id="extra", event_type="decision_recorded", payload={}))
            with self.assertRaises(SystemExit):
                check.verify(saved)
            history.pop()
        self.assertEqual(self.sent.call_count, 3)

    def test_bad_session_receipt_or_path_fails_before_reads(self):
        saved = self.prepare()
        for bad in (dict(version="49.3.0"), dict(build="wrong"), dict(rifles=True)):
            with self.assertRaises(SystemExit):
                check.verify(dict(saved, **bad))
        with patch.dict(check.os.environ, {VARIABLE: "other"}), self.assertRaises(SystemExit):
            check.verify(saved)
        with self.assertRaisesRegex(SystemExit, "private receipt"):
            check.main(["--verify", str(check.core.LOCAL / ("p5keep494-" + "1" * 32 + ".json"))])
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_cli_receipt_is_exclusive_and_verification_needs_only_player_credentials(self):
        stream = StringIO()
        local = SimpleNamespace()
        local.resolve = lambda: local
        path = SimpleNamespace(parent=local, is_absolute=lambda: True, is_file=lambda: True,
                               name="p5reroll494-" + "a" * 32 + ".json", read_bytes=lambda: stream.getvalue().encode(),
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
        first, last = [c.args[0] for c in output.call_args_list]
        self.assertIn("Pay once as A", first)
        self.assertIn("Armour die 2 re-rolled to 5.", last)
        for line in (first, last):
            for private in (SESSION, GAME, order.TARGET, "synthetic-secret", path.name, "-save-window", "\n"):
                self.assertNotIn(private, line)
        self.assertEqual(self.sent.call_count, 3)


if __name__ == "__main__":
    unittest.main()
