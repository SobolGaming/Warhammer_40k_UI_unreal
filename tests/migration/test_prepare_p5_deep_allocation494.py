"""Synthetic two-player histories only. No live server, game, tokens or client."""

import io
import json
import os
import runpy
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).resolve().parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_deep_allocation494.py")))
base = SimpleNamespace(**runpy.run_path(str(check.helpers / "test_prepare_p5_deep_save494.py")))
end, split, match = base.end, base.split, base.match
A, B = PLAYERS = base.PLAYERS
DEEP = base.DEEP
TWO_PASSES = ((5, 6), (4, 6), (6, 5))


class Journal(base.Journal):
    """Keep the original synthetic rolls and expose the later decisions as pages."""

    answer_both = False

    def save(self, stage, *args):
        if stage == "a3":
            unit, = (o for o in self.pending["options"] if o["option_id"] == DEEP)
            display = self.view["model_display_by_id"]
            unit["payload"]["model_instance_ids"] = [m for m in match.MODELS[DEEP] if display[m]["wounds_remaining"]]
        super().save(stage, *args)

    def resolve(self, rolls):
        super().resolve(rolls)
        if not self.dice[2]:
            return
        self.pages["save-0"] = self.pages.pop("offer")
        if len(self.dice[2]) == 2:
            self.pages["save-1"] = self.pages.pop("verify")
        for number, event in enumerate(self.events):
            request = event["payload"]
            if event["event_type"] != "decision_requested" or request["decision_type"] != end.volley.ALLOCATE:
                continue
            page = self.partial(self.pages["reply"], number, request)
            view = page[1]["projection"]
            ui = view["pending_decision"]["interaction"]
            variant = dict(variant_id="finite_option", interaction_kind="entity_selection", proposal_schema_ref=None,
                           required_inputs=["selected_entities"])
            ui.update(schema_version="interaction-descriptor-v2-variants", submission_variants=[variant],
                      selected_entity_ids=[], proposal_kind=None)
            ui["constraints"].update(minimum_selections=1, maximum_selections=1, proposal_schema_ref=None,
                                     submission_schema_ref="finite-submission.schema.json")
            refs = [dict(reference_kind="decision_option", reference_id=o["option_id"]) for o in request["options"]]
            view["battlefield_view"]["interaction"] = dict(request_id=request["request_id"], legal_candidate_refs=refs,
                                                          selected_or_acting_entity_ids=[], path_overlays=[], measurement_overlays=[])
            if "offer" in self.pages:
                if self.answer_both:
                    break
                self.pages["verify"] = page
                return
            self.pages["offer"] = page
        shot, = self.events[1]["payload"]["attack_pools"]
        attack = dict(sequence_id=self.sequence, attacking_unit_instance_id=base.UNIT)
        self.add("attack_sequence_models_attacked", dict(base.matrix.PHASE, **attack, attack_phase="shooting",
                 model_instance_ids=[shot["attacker_model_instance_id"]]))
        self.add("attack_sequence_completed", dict(attack, attacker_player_id=B))
        self.add("shooting_phase_completed", dict(base.matrix.PHASE, phase_body_status="shooting_phase_complete",
                 skipped_unit_ids=[]))
        self.transition(B, 2)


class DeepAllocationTests(unittest.TestCase):
    split = base.prior.ResolveTests.split

    def setUp(self):
        self.enterContext(patch.dict(base.prior.ResolveTests.setUp.__globals__, Journal=Journal, check=check.deep.resolve))
        base.prior.ResolveTests.setUp(self)
        self.dispatch_save = None

    def rebuild(self, dice):
        with patch.dict(match.POINTS, {DEEP: split.LANDING}), patch.object(Journal, "dice", dice):
            self.pages = {p: Journal(p, match.prior.fixture(p)).pages for p in PLAYERS}
        self.dispatch = deepcopy(self.pages[B]["reply"])

    def play(self, session, path, deadline, points, readers):
        self.assertEqual(points[DEEP], split.LANDING)
        for count, (module, stage) in check.setup.CHECKPOINTS.items():
            if count < 43:
                self.observe(stage, readers.get(stage, module.main))
        a, b = self.pages[A], self.pages[B]
        responses = [*a["reply"], *b["reply"], *self.dispatch]
        for name, page in b.items():
            if name.startswith("roll-"):
                responses.extend(page)
        responses.extend(b.get("save-0", b["offer"]))
        for stage in ("save-0", "save-1"):
            if stage in a:
                reread = self.dispatch_save if stage == "save-0" and self.dispatch_save else a[stage]
                responses.extend([*a[stage], *b[stage], *reread])
        responses.extend([*a["offer"], *b["offer"]])
        response = self.http.return_value.getresponse.return_value
        response.read.side_effect = [json.dumps(body).encode() for body in responses]
        readers["reply"](["--reply", str(path)])

    def prepare(self):
        with redirect_stdout(io.StringIO()) as output:
            check.run(["--prepare", str(self.path)])
        b = self.pages[B]
        record = b["offer"][2]["events"][0]["payload"]
        self.assertEqual(self.sent.call_args_list[0].args, (match.SESSION, B, self.dispatch[0]["session_revision"],
                         dict(submission_kind="parameterized_payload", payload=record["result"]["payload"]),
                         record["request"]["request_id"]))
        expected = [(B, page) for name, page in b.items() if name.startswith("roll-")]
        expected.extend((A, page) for name, page in self.pages[A].items() if name.startswith("save-"))
        for call, (player, (meta, envelope, _)) in zip(self.sent.call_args_list[1:], expected, strict=True):
            self.assertEqual(call.args, (match.SESSION, player, meta["session_revision"],
                             dict(submission_kind="finite_option", option_id=base.DECLINE),
                             envelope["projection"]["pending_decision"]["request_id"]))
        self.assertNotIn(match.SESSION, output.getvalue())
        self.http.reset_mock()
        self.sent.reset_mock()
        del os.environ[check.setup.core.TOKENS[check.setup.core.ADMIN]]
        return output.getvalue()

    def observe(self, stage, reader=check.run):
        if stage != "verify" or "save-0" not in self.pages[A]:
            return split.SplitTests.observe(self, stage, reader)
        # One authenticated A metadata read chooses the following phase reader.
        a, b = (self.pages[p]["verify"] for p in PLAYERS)
        self.http.reset_mock()
        client = self.http.return_value
        response = client.getresponse.return_value
        response.read.side_effect = [json.dumps(body).encode() for body in (a[0], *a, *b)]
        with redirect_stdout(io.StringIO()) as output:
            reader(["--verify", str(self.path)])
        for call, viewer in zip(client.request.call_args_list, (A, A, A, A, B, B, B), strict=True):
            self.assertEqual(call.args[0], "GET")
            self.assertEqual(call.kwargs["headers"], {"Authorization": "Bearer test-" + viewer})
        self.assertEqual(client.close.call_count, 7)
        self.assertNotIn(match.SESSION, output.getvalue())
        self.assertNotIn("test-player", output.getvalue())
        self.sent.assert_not_called()
        return output.getvalue()

    def test_second_attack_single_wound_and_read_only_rechecks(self):
        summary = self.prepare()
        self.assertIn("Attack 2, armour die 2", summary)
        self.assertIn("14 placed. 4 CP and 0 VP each", summary)
        self.assertIn("(1, 36), (1, 34), (1, 32)", summary)
        files = {p: p.read_bytes() for p in self.path.parent.glob("*.json")}
        self.assertEqual(len(files), 8)
        for private in (b"seed", b"test-player", b"weapon_instance_id", b"selected_model_id", b"legal_model_ids"):
            self.assertNotIn(private, files[self.file])
        for _ in range(2):
            self.assertEqual(self.observe("offer"), summary)
            result = self.observe("verify")
            self.assertIn("49 decisions", result)
            self.assertIn("A chose (1, 36) once", result)
            self.assertIn("1 of 2 wounds", result)
            self.assertIn("14 placed. 5 CP and 0 VP each", result)
        self.assertEqual(files, {p: p.read_bytes() for p in files})

    def test_two_saves_lowest_first_then_second_allocation_unanswered(self):
        self.rebuild(TWO_PASSES)
        self.assertIn("Attack 2, armour die 5", self.prepare())
        result = self.observe("verify")
        for text in ("51 decisions", "2 of 2 wounds", "Attack 1, armour die 6", "4 CP and 0 VP",
                     "second allocation unanswered"):
            self.assertIn(text, result)

    def test_second_player_choice_already_answered_is_out_of_scope(self):
        with patch.object(Journal, "answer_both", True):
            self.rebuild(TWO_PASSES)
        self.prepare()
        with self.assertRaises(SystemExit):
            self.observe("verify")
        self.sent.assert_not_called()

    def test_even_a_consistent_nonfirst_choice_cannot_pass(self):
        self.rebuild(TWO_PASSES)
        self.prepare()
        other = match.MODELS[DEEP][1]
        for player in PLAYERS:
            events = self.pages[player]["verify"][2]["events"]
            record = events[-4]["payload"]
            choice, = (o for o in record["request"]["options"] if o["option_id"] == other)
            record["result"].update(selected_option_id=other, payload=choice["payload"])
            events[-3]["payload"]["payload"]["allocated_model_id"] = other
        with self.assertRaisesRegex(SystemExit, "wrong actor or choice"):
            self.observe("verify")

    def test_after_a_successful_single_save_damage_is_not_invented(self):
        self.rebuild(((4, 1), (5,), (6,)))
        self.prepare()
        self.assertIn("2 of 2 wounds", self.observe("verify"))
        view = self.pages[B]["verify"][1]["projection"]
        with patch.dict(view["model_display_by_id"][match.MODELS[DEEP][0]], wounds_remaining=1), \
                self.assertRaisesRegex(SystemExit, "wrong projected wounds"):
            self.observe("verify")

    def test_first_failure_second_save_is_automatic(self):
        self.rebuild(end.volley.SAVES)
        self.assertIn("Attack 2, armour die 2", self.prepare())
        result = self.observe("verify")
        self.assertIn("51 decisions", result)
        self.assertIn("failed, saved", result)
        self.assertIn("Movement unanswered", result)

    def test_distinct_tied_dice_casualty_and_last_pose(self):
        self.rebuild(end.volley.CASUALTY)
        self.assertIn("Attack 1, armour die 2", self.prepare())
        result = self.observe("verify")
        for text in ("51 decisions", "A chose (1, 36) once", "0 of 2 wounds", "13 placed. 5 CP"):
            self.assertIn(text, result)
        events = self.pages[B]["verify"][2]["events"]
        death, = (e["payload"] for e in events if e["event_type"] == "model_destroyed")
        with patch.dict(death["destroyed_model_placement"]["pose"]["position"], y=32), self.assertRaises(SystemExit):
            self.observe("verify")

    def test_no_save_preserved_and_never_counts_as_allocation(self):
        self.rebuild(end.volley.FAILED_WOUND)
        self.assertIn("NO SAVE", self.prepare())
        self.assertEqual(json.loads(self.file.read_bytes())["status"], "missed")
        self.assertIn("NO SAVE", self.observe("verify"))
        with self.assertRaisesRegex(SystemExit, "no allocation"):
            self.observe("offer")
        self.sent.assert_not_called()

    def test_unanswered_choice_and_wrong_actor_or_option_cannot_pass(self):
        self.prepare()
        with patch.dict(self.pages[A], verify=self.pages[A]["offer"]), self.assertRaises(SystemExit):
            self.observe("verify")
        for player in PLAYERS:
            events = self.pages[player]["verify"][2]["events"]
            record, = (e["payload"] for e in events if e["event_type"] == "decision_recorded"
                       and e["payload"]["request"]["decision_type"] == end.volley.ALLOCATE)
            for field, value in (("actor_id", B), ("selected_option_id", match.MODELS[DEEP][1]),
                                 ("request_id", "changed")):
                with self.subTest(player=player, field=field), patch.dict(record["result"], {field: value}), \
                        self.assertRaises(SystemExit):
                    self.observe("verify")
        self.sent.assert_not_called()

    def test_changed_snapshot_or_history_during_review(self):
        self.prepare()
        with patch.dict(self.pages[B]["offer"][1]["projection"], changed=True), self.assertRaises(SystemExit):
            self.observe("offer")
        with patch.dict(self.pages[A]["verify"][2]["events"][1], event_id="other"), self.assertRaisesRegex(
                SystemExit, "changed original history"):
            self.observe("verify")
        self.sent.assert_not_called()

    def test_stop_on_changed_save_before_declining(self):
        self.dispatch_save = deepcopy(self.pages[A]["save-0"])
        self.dispatch_save[1]["projection"]["changed"] = True
        with self.assertRaisesRegex(SystemExit, "changed save"):
            self.prepare()
        self.assertTrue(all(call.args[1] == B for call in self.sent.call_args_list))
        self.assertFalse(self.file.exists())

    def test_bad_second_free_action_stops_after_one_defender_decline(self):
        self.rebuild(TWO_PASSES)
        _, envelope, delta = self.pages[A]["save-1"]
        request = envelope["projection"]["pending_decision"]
        free, = (o for o in request["options"] if o["option_id"] == base.DECLINE)
        free["payload"]["opportunity_submission"]["action"]["cost"] = [dict(resource="cp", amount=1)]
        delta["events"][-1]["payload"] = check.matrix.fresh.decision(request)
        with self.assertRaisesRegex(SystemExit, "decline"):
            self.prepare()
        self.assertEqual(sum(c.args[1] == A for c in self.sent.call_args_list), 1)
        self.assertFalse(self.file.exists())

    def test_uncertain_defender_decline_is_never_retried(self):
        def uncertain(session, player, *args, **kwargs):
            if player == A:
                raise TimeoutError
        self.sent.side_effect = uncertain
        with self.assertRaisesRegex(SystemExit, "TimeoutError"):
            self.prepare()
        self.assertEqual(sum(c.args[1] == A for c in self.sent.call_args_list), 1)
        self.assertFalse(self.file.exists())

    def test_wrong_battlefield_ref_does_not_create_checkpoint(self):
        refs = self.pages[A]["offer"][1]["projection"]["battlefield_view"]["interaction"]["legal_candidate_refs"]
        refs.reverse()
        with self.assertRaisesRegex(SystemExit, "battlefield options"):
            self.prepare()
        self.assertFalse(self.file.exists())

    def test_invalid_modes_and_receipt_reuse_stop_before_network(self):
        for args in (["--offer", "relative.json"], ["--prep", str(self.path)],
                     ["--verify", str(self.path)] * 2, ["--prepare", str(self.path), "--verify", str(self.path)]):
            with self.assertRaises(SystemExit):
                check.run(args)
        self.http.assert_not_called()
        self.prepare()
        with self.assertRaises(SystemExit):
            check.run(["--prepare", str(self.path)])
        self.http.assert_not_called()
        self.sent.assert_not_called()


if __name__ == "__main__":
    unittest.main()
