"""Offline synthetic player histories for a single rifle against Deep Strike."""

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
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_deep_save494.py")))
end = SimpleNamespace(**runpy.run_path(str(check.helpers / "test_prepare_p5_split_end494.py")))
split, prior, match, matrix = end.split, end.prior, end.match, end.matrix
A, B = PLAYERS = end.PLAYERS
DEEP, UNIT = end.DEEP, end.UNIT
DECLINE = "decline_stratagem_window"


class Journal(split.Journal):
    """Reuse the synthetic two-view setup and keep only the Deep Strike pair."""
    dice = ((1, 6), (5,), (2,))

    def resolve(self, rolls):
        before = deepcopy(self.pages["reply"])
        self.sequence = self.viewer + "-deep-sequence"
        super().resolve(rolls)
        record, accepted, offered = (e["payload"] for e in self.pages.pop("verify")[2]["events"])
        self.meta, self.envelope, _ = deepcopy(before)
        self.view = self.envelope["projection"]
        shot, _ = record["result"]["payload"]["declarations"]
        pool, _ = accepted["attack_pools"]
        record["result"]["payload"]["declarations"] = [shot]
        accepted["attack_pools"] = [pool]
        self.add("decision_recorded", record)
        self.add("shooting_declaration_accepted", accepted)
        self.sequence = offered["payload"]["sequence_id"]
        first, _ = offered["options"]
        self.issue(B, split.RESOLVE, dict(offered["payload"], target_unit_instance_ids=[DEEP]),
                   {first["option_id"]: first["payload"]})
        self.automatic(split.RESOLVE, first["option_id"])
        selected = dict(submission_kind=prior.GROUP, sequence_id=self.sequence, target_unit_instance_id=DEEP)
        context = dict(selected, game_id=match.GAME, battle_round=2, phase="shooting",
                       attacker_player_id=B, attacking_unit_instance_id=UNIT)
        with patch.dict(matrix.snap.group_request.__globals__, TARGET=DEEP):
            group = matrix.snap.group_request(self.viewer, {}, context, selected, [shot], [pool])
        option, = group["options"]
        key = option["option_id"]
        option["payload"]["gathered_group"]["signature"].update(shooting_type="normal", targeting_rule_ids=[])
        self.issue(B, prior.GROUP, dict(context, group_ids=[key]), {key: option["payload"]})
        self.automatic(prior.GROUP, key)

        end.Shot(self, 0, DEEP, self.dice)
        index = 0
        for number, event in enumerate(self.events):
            if event["event_type"] != "decision_requested":
                continue
            request = event["payload"]
            if request["decision_type"] not in ("use_stratagem", end.volley.ALLOCATE):
                continue
            if request["actor_id"] == B:
                stage = f"roll-{index}"
                index += 1
            else:
                stage = "verify" if "offer" in self.pages else "offer"
            self.pages[stage] = self.partial(before, number, request)
            if stage == "verify":
                return
        attack = dict(sequence_id=self.sequence, attacking_unit_instance_id=UNIT)
        self.add("attack_sequence_models_attacked", dict(matrix.PHASE, **attack, attack_phase="shooting",
                 model_instance_ids=[shot["attacker_model_instance_id"]]))
        self.add("attack_sequence_completed", dict(attack, attacker_player_id=B))
        self.add("shooting_phase_completed", dict(matrix.PHASE, phase_body_status="shooting_phase_complete",
                 skipped_unit_ids=[]))
        self.transition(B, 2)
        self.pages["offer"] = deepcopy(self.pages["verify"])

    automatic = end.Journal.automatic

    def partial(self, before, number, request):
        meta, envelope, evidence = deepcopy(before)
        revision = meta["session_revision"] + number + 1
        info = dict(session_revision=revision, projection_state_hash=check.digest([self.viewer, number]),
                    event_cursor=f"viewer-{self.viewer}-{number}")
        meta.update(info)
        envelope.update(info)
        meta["lifecycle_status"].update(actor_id=request["actor_id"], decision_type=request["decision_type"],
                                        pending_request_id=request["request_id"])
        if request["decision_type"] == end.volley.ALLOCATE:
            ui = dict(interaction_kind="entity_selection", submission_kind="finite", required_inputs=["selected_entities"],
                      constraints=dict(entity_kinds=["model"], candidate_option_ids=request["payload"]["legal_model_ids"]))
        else:
            sample = dict(pending_decision=deepcopy(request))
            prior.armour.offer(self.viewer, sample, [deepcopy(self.events[8]), {}, None], 4)
            ui = sample["pending_decision"]["interaction"]
            ui["constraints"]["candidate_option_ids"] = [o["option_id"] for o in request["options"]]
        pending = dict(request, schema_version="decision-request-view-v6-viewer-identities", is_parameterized=False,
                       interaction=ui)
        envelope["projection"].update(pending_decision=pending, pending_proposal=None,
                                      projection_state_hash=info["projection_state_hash"])
        old = before[0]
        evidence.update(supplied_cursor=old["event_cursor"], from_revision=old["session_revision"],
                        next_cursor=info["event_cursor"], to_revision=revision,
                        projection_state_hash=info["projection_state_hash"], events=self.events[:number+1])
        return deepcopy((meta, envelope, evidence))


class DeepSaveTests(unittest.TestCase):
    split = prior.ResolveTests.split

    def setUp(self):
        # Synthetic fixture helpers create private-format files. Keep them in this scratch folder.
        self.enterContext(patch.dict(prior.ResolveTests.setUp.__globals__, Journal=Journal, check=check.resolve))
        prior.ResolveTests.setUp(self)

    def observe(self, stage, reader=check.run):
        return split.SplitTests.observe(self, stage, reader)

    def play(self, session, path, deadline, points, readers):
        self.assertEqual(points[DEEP], split.LANDING)
        for count, (module, stage) in check.setup.CHECKPOINTS.items():
            if count < 43:
                self.observe(stage, readers.get(stage, module.main))
        replies = [*self.pages[A]["reply"], *self.pages[B]["reply"], *self.dispatch]
        for stage, page in self.pages[B].items():
            if stage.startswith("roll-"):
                replies.extend(page)
        replies.extend([*self.pages[B]["offer"], *self.pages[A]["offer"], *self.pages[B]["offer"]])
        response = self.http.return_value.getresponse.return_value
        response.read.side_effect = [json.dumps(body).encode() for body in replies]
        readers["reply"](["--reply", str(path)])

    def prepare(self):
        with redirect_stdout(io.StringIO()) as output:
            check.run(["--prepare", str(self.path)])
        record = self.pages[B]["offer"][2]["events"][0]["payload"]
        self.assertEqual(self.sent.call_args_list[0].args, (match.SESSION, B, self.dispatch[0]["session_revision"],
                         dict(submission_kind="parameterized_payload", payload=record["result"]["payload"]),
                         record["request"]["request_id"]))
        rolls = [page for name, page in self.pages[B].items() if name.startswith("roll-")]
        self.assertEqual(self.sent.call_count, 1 + len(rolls))
        for call, page in zip(self.sent.call_args_list[1:], rolls, strict=True):
            meta, envelope, _ = page
            self.assertEqual(call.args, (match.SESSION, B, meta["session_revision"],
                             dict(submission_kind="finite_option", option_id=DECLINE),
                             envelope["projection"]["pending_decision"]["request_id"]))
        self.assertNotIn(match.SESSION, output.getvalue())
        self.http.reset_mock()
        self.sent.reset_mock()
        del os.environ[check.setup.core.TOKENS[check.setup.core.ADMIN]]
        return output.getvalue()

    def rebuild(self, dice):
        with patch.dict(match.POINTS, {DEEP: split.LANDING}), patch.object(Journal, "dice", dice):
            self.pages = {p: Journal(p, match.prior.fixture(p)).pages for p in PLAYERS}
        self.dispatch = deepcopy(self.pages[B]["reply"])

    def test_second_attack_first_save_then_allocation_and_read_only_checks(self):
        self.assertIn("attack 2, armour die 2", self.prepare())
        before = {p: p.read_bytes() for p in self.path.parent.glob("*.json")}
        self.assertEqual(len(before), 8)
        for needle in (b"weapon_instance_id", b"legal_actions", b"target_unit_instance_id", b"test-player", b"seed"):
            self.assertNotIn(needle, before[self.file])
        for _ in range(2):
            self.assertIn("attack 2, armour die 2", self.observe("offer"))
            self.assertIn("allocation between the three Deep Strike models", self.observe("verify"))
        self.sent.assert_not_called()
        self.assertEqual(before, {p: p.read_bytes() for p in self.path.parent.glob("*.json")})

    def test_two_original_dice_with_same_value_use_distinct_anchors(self):
        self.rebuild(((3, 5), (6, 4), (3, 3)))
        self.assertIn("attack 1, armour die 3", self.prepare())
        self.assertIn("second save on attack 2, armour die 3", self.observe("verify"))
        meta, envelope, delta = self.pages[A]["verify"]
        payload = envelope["projection"]["pending_decision"]["payload"]
        first = self.pages[A]["offer"][2]["events"][-1]["payload"]["payload"]["opportunity_window"]
        payload["opportunity_window"]["anchor_event_ids"] = first["anchor_event_ids"]
        delta["events"][-1]["payload"]["payload"] = deepcopy(payload)
        with self.assertRaisesRegex(SystemExit, "anchor"):
            self.observe("verify")

    def test_missed_opportunity_preserved(self):
        self.rebuild(end.volley.FAILED_WOUND)
        self.assertIn("NO SAVE", self.prepare())
        self.assertEqual(json.loads(self.file.read_bytes())["status"], "missed")
        self.assertIn("NO SAVE", self.observe("verify"))
        with self.assertRaisesRegex(SystemExit, "no save opportunity"):
            self.observe("offer")
        self.sent.assert_not_called()

    def test_two_misses_no_fabricated_wound_or_save(self):
        self.rebuild(end.volley.MISSES)
        self.assertIn("NO SAVE - 46 decisions", self.prepare())
        self.assertIn("NO SAVE", self.observe("verify"))

    def test_changed_review_or_wrong_decline(self):
        self.prepare()
        with patch.dict(self.pages[B]["offer"][1]["projection"], changed=True), self.assertRaises(SystemExit):
            self.observe("offer")
        events = self.pages[A]["verify"][2]["events"]
        with patch.dict(events[-3]["payload"]["result"], actor_id=B), self.assertRaises(SystemExit):
            self.observe("verify")
        with patch.dict(events[1], event_id="other"), self.assertRaises(SystemExit):
            self.observe("verify")
        with patch.dict(self.pages[B], verify=self.pages[B]["offer"]), self.assertRaises(SystemExit):
            self.observe("verify")
        self.sent.assert_not_called()

    def test_allocation_must_match_all_three_models_and_the_original_die(self):
        self.prepare()
        _, view, delta = self.pages[B]["verify"]
        request = view["projection"]["pending_decision"]
        payload = request["payload"]
        for key, value in (("legal_model_ids", [*payload["legal_model_ids"][:2], "Scout"]),
                           ("save_die", dict(payload["save_die"], value=5)),
                           ("attack_context", dict(payload["attack_context"], target_unit_instance_id=split.TARGET))):
            with self.subTest(key=key), patch.dict(payload, {key: value}), \
                    patch.dict(delta["events"][-1]["payload"], payload=payload), self.assertRaises(SystemExit):
                self.observe("verify")

    def test_no_retry_when_declaring_is_uncertain(self):
        self.sent.side_effect = TimeoutError
        with self.assertRaisesRegex(SystemExit, "TimeoutError"):
            self.prepare()
        self.sent.assert_called_once()
        self.assertFalse(self.file.exists())

    def test_bad_option_cost_stops_before_first_attacker_decline(self):
        _, envelope, delta = self.pages[B]["roll-0"]
        request = envelope["projection"]["pending_decision"]
        free, = (o for o in request["options"] if o["option_id"] == DECLINE)
        free["payload"]["opportunity_submission"]["action"]["cost"] = [dict(resource="cp", amount=1)]
        delta["events"][-1]["payload"] = check.matrix.fresh.decision(request)
        with self.assertRaisesRegex(SystemExit, "decline"):
            self.prepare()
        self.sent.assert_called_once()
        self.assertFalse(self.file.exists())

    def test_changed_previous_answer_stops_before_next_attacker_decline(self):
        events = self.pages[B]["roll-1"][2]["events"]
        record = next(e["payload"] for e in events if e["event_type"] == "decision_recorded"
                      and e["payload"]["request"]["decision_type"] == "use_stratagem")
        record["result"]["selected_option_id"] = "other"
        with self.assertRaises(SystemExit):
            self.prepare()
        self.assertEqual(self.sent.call_count, 2)
        self.assertFalse(self.file.exists())

    def test_wrong_representative_never_becomes_a_verified_offer(self):
        events = self.pages[A]["offer"][2]["events"]
        events[-2]["payload"]["spec"]["reason"] = events[-2]["payload"]["spec"]["reason"].replace(
            match.MODELS[DEEP][0], match.MODELS[split.TARGET][0])
        with self.assertRaisesRegex(SystemExit, "representative"):
            self.prepare()
        self.assertFalse(self.file.exists())

    def test_changed_bearer_stops_before_the_first_roll(self):
        events = self.pages[B]["roll-0"][2]["events"]
        events[0]["payload"]["result"]["payload"]["declarations"][0]["attacker_model_instance_id"] = "other"
        with self.assertRaisesRegex(SystemExit, "bearer"):
            self.prepare()
        self.sent.assert_called_once()

    def test_repeated_or_wrong_mode_and_reused_receipt(self):
        for args in (["--verify", str(self.path)], ["--prep", str(self.path)], ["--prepare", "relative.json"],
                     ["--offer", str(self.path)] * 2, ["--offer", str(self.path), "--verify", str(self.path)]):
            with self.assertRaises(SystemExit):
                check.run(args)
        self.http.assert_not_called()
        self.sent.assert_not_called()
        self.prepare()
        with self.assertRaises(SystemExit):
            check.run(["--prepare", str(self.path)])
        self.http.assert_not_called()
        self.sent.assert_not_called()


if __name__ == "__main__":
    unittest.main()
