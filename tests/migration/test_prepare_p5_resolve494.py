"""Synthetic viewer-specific split, automatic group and hit histories."""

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
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_resolve494.py")))
split = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_split494.py")))
prior, armour = split.prior, split.base.volley.order.armour
A, B = PLAYERS = split.PLAYERS
SCOUTS, UNIT = split.TARGET, split.UNIT
GROUP = "select_attack_weapon_group"


class Journal(split.Journal):
    faces = (2, 5)
    offered = 0
    scout_pool = 0

    def targets(self, proposal, reply):
        super().targets(proposal, reply)
        # The observed split has Scouts first in B's rifle order, second in
        # the target offer. Also exercise the opposite order from the old test.
        if reply and self.viewer == B and self.scout_pool == 0:
            proposal["available_weapons"].reverse()

    def resolve(self, rolls):
        super().resolve(rolls)
        self.pages["order"] = self.pages.pop("verify")
        before = self.pages["order"][2]
        declaration, accepted, request = (e["payload"] for e in before["events"])
        shots = declaration["result"]["payload"]["declarations"]
        pools = accepted["attack_pools"]
        if self.scout_pool == 0:
            shots.reverse()
            pools.reverse()
        self.answer(request["options"][1]["option_id"])
        sequence = request["payload"]["sequence_id"]
        selected = dict(submission_kind=GROUP, sequence_id=sequence, target_unit_instance_id=SCOUTS)
        context = dict(selected, game_id=prior.GAME, battle_round=2, phase="shooting",
                       attacker_player_id=B, attacking_unit_instance_id=UNIT)
        offered = split.base.snap.group_request(self.viewer, {}, context, selected, shots, pools)
        option, = (o for o in offered["options"] if o["payload"]["gathered_group"]["pool_indices"] == [self.scout_pool])
        key = option["option_id"]
        option["payload"]["gathered_group"]["signature"].update(shooting_type="normal", targeting_rule_ids=[])
        self.issue(B, GROUP, dict(context, group_ids=[key]), {key: option["payload"]})
        ids = self.answer(key)
        self.add("attack_sequence_auto_selection_recorded", dict(ids, decision_type=GROUP, selected_option_id=key))
        self.hit(sequence)
        self.save("verify", self.view["pending_decision"]["interaction"])
        meta, _, delta = self.pages["verify"]
        meta["lifecycle_status"]["actor_id"] = B
        delta.update(supplied_cursor=before["supplied_cursor"], from_revision=before["from_revision"],
                     events=deepcopy(before["events"]) + delta["events"])

    def hit(self, sequence):
        for n, face in enumerate(self.faces, 1):
            attack = f"{sequence}:pool-{self.scout_pool + 1:03d}:attack-{n:03d}"
            spec = dict(actor_id=B, roll_type="attack_sequence.hit", expression=dict(quantity=1, sides=6, modifier=0),
                        reason=f"Hit roll for core-bolt-rifle:standard attack {attack}", reroll_forbidden_rule_ids=[])
            self.add("dice_rolled", dict(roll_id=self.viewer + f"-hit-{n}", spec=spec, source="rng", total=face, values=[face]))
        trigger = self.events[-2 + self.offered]
        request = self.view["pending_decision"]
        request.update(request_id=self.viewer + "-hit", decision_type="use_stratagem")
        with patch.dict(armour.offer.__globals__, A=B, B=A, TARGET=UNIT, GAME=prior.GAME):
            armour.offer(self.viewer, self.view, [deepcopy(trigger), {}, None], self.faces[self.offered])
        encoded = json.dumps(request).replace('"movement"', '"shooting"').replace(armour.ROLL, "attack_sequence.hit")
        encoded = encoded.replace('"battle_round": 1', '"battle_round": 2')
        self.view["pending_decision"] = json.loads(encoded.replace("synthetic save", trigger["payload"]["spec"]["reason"]))
        self.pending = prior.check.fresh.decision(self.view["pending_decision"])
        self.add("decision_requested", self.pending)


class ResolveTests(unittest.TestCase):
    split = split.SplitTests.split

    def setUp(self):
        with patch.dict(split.SplitTests.setUp.__globals__, Journal=Journal, check=check.split):
            split.SplitTests.setUp(self)
        self.file = self.path.with_suffix(".matrix-reply.json")
        self.dispatch = deepcopy(self.pages[B]["reply"])
        self.sent = self.enterContext(patch.object(check.setup.ow, "command"))
        self.enterContext(patch.dict(check.setup.main.__globals__, create=lambda: prior.SESSION, play=self.play))

    def observe(self, stage, reader=check.run):
        return split.SplitTests.observe(self, stage, reader)

    def play(self, session, path, deadline, points, readers):
        # Replay all setup checkpoints. Replace the earlier 43 player commands,
        # then inspect the one real declaration assembled by this helper.
        self.assertEqual(points[split.DEEP], split.LANDING)
        for count, (module, stage) in check.setup.CHECKPOINTS.items():
            if count < 43:
                self.observe(stage, readers.get(stage, module.main))
        replies = [*self.pages[A]["reply"], *self.pages[B]["reply"], *self.dispatch,
                   *self.pages[A]["order"], *self.pages[B]["order"]]
        response = self.http.return_value.getresponse.return_value
        response.read.side_effect = [json.dumps(body).encode() for body in replies]
        readers["reply"](["--reply", str(path)])

    def prepare(self):
        with redirect_stdout(io.StringIO()) as output:
            check.run(["--prepare", str(self.path)])
        self.assertIn("44 decisions", output.getvalue())
        record = self.pages[B]["order"][2]["events"][0]["payload"]
        self.sent.assert_called_once_with(prior.SESSION, B, self.dispatch[0]["session_revision"],
            dict(submission_kind="parameterized_payload", payload=record["result"]["payload"]),
            record["request"]["request_id"], prefix="p5resolve494-")
        self.assertNotIn(check.match.VARIABLE, os.environ)
        self.http.reset_mock()

    def reject(self, stage, cases):
        for row, key, value in cases:
            with self.subTest(stage=stage, key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                self.observe(stage)

    def test_only_the_split_command_then_repeated_player_gets(self):
        self.prepare()
        del os.environ[check.setup.core.TOKENS[check.setup.core.ADMIN]]
        files = {p: p.read_bytes() for p in self.path.parent.glob("*.json")}
        self.assertEqual(len(files), 8)
        for key in (b"weapon_instance_id", b"legal_actions", b"target_unit_instance_id", b"test-player"):
            self.assertNotIn(key, files[self.file])
        for _ in range(2):
            self.assertIn("44 decisions", self.observe("order"))
            self.assertIn("45 decisions", self.observe("verify"))
        self.assertEqual({p: p.read_bytes() for p in self.path.parent.glob("*.json")}, files)
        self.sent.assert_called_once()

    def test_bearer_order_can_differ_without_changing_the_target_order(self):
        with patch.dict(prior.POINTS, {split.DEEP: split.LANDING}), patch.object(Journal, "scout_pool", 1):
            self.pages = {p: Journal(p, prior.prior.fixture(p)).pages for p in PLAYERS}
        self.dispatch = deepcopy(self.pages[B]["reply"])
        self.prepare()
        self.assertIn("45 decisions", self.observe("verify"))

    def test_duplicate_mode_missing_or_unsafe_receipt(self):
        for args in ([], ["--prep", str(self.path)], ["--order", str(self.path)] * 2,
                     ["--prepare", str(self.path), "--verify", str(self.path)], ["--prepare", "private.json"],
                     ["--verify", str(self.path)], ["--order", self.path.name], ["--reply", str(self.path)]):
            with self.assertRaises(SystemExit) as caught:
                check.run(args)
            self.assertNotIn("private.json", str(caught.exception))
            self.assertNotIn(str(self.path), str(caught.exception))
        self.http.assert_not_called()
        self.sent.assert_not_called()

    def test_changed_authority_stops_before_declaring(self):
        for row in (self.dispatch[0], self.dispatch[1], self.dispatch[1]["projection"], self.dispatch[2]):
            row["projection_state_hash"] = "e" * 64
        with self.assertRaisesRegex(SystemExit, "declaration changed"):
            self.prepare()
        self.sent.assert_not_called()
        self.assertFalse(self.file.exists())
        with self.assertRaises(SystemExit):
            self.prepare()
        self.sent.assert_not_called()

    def test_invalid_split_order_never_retries(self):
        self.pages[A]["order"][2]["events"][1]["payload"]["attack_pools"].reverse()
        with self.assertRaisesRegex(SystemExit, "accepted attack pool"):
            self.prepare()
        self.sent.assert_called_once()
        self.assertFalse(self.file.exists())

    def test_wrong_chain_and_legacy_stage(self):
        self.prepare()
        saved = json.loads(self.file.read_bytes())
        for row, key, value in ((saved["reply"], "stage", "split"), (saved["reply"]["pages"][A], "viewer", B),
                                (saved["order"][B], "history", "short"), (saved, "order", {})):
            with patch.dict(row, {key: value}):
                self.file.write_text(json.dumps(saved))
                for stage in ("order", "verify"):
                    with self.assertRaises(SystemExit):
                        self.observe(stage)
                    self.http.assert_not_called()

    def test_both_readers_bind_each_prior_projection_to_its_history(self):
        self.prepare()
        saved = json.loads(self.file.read_bytes())
        for row, key in ((saved["reply"]["pages"][B], "projection"), (saved["order"][A], "snapshot")):
            with patch.dict(row, {key: "e" * 64}):
                self.file.write_text(json.dumps(saved))
                for stage in ("order", "verify"):
                    with self.subTest(stage=stage, key=key), self.assertRaises(SystemExit):
                        self.observe(stage)

    def test_changed_order_or_events_cannot_replace_the_checkpoint(self):
        self.prepare()
        saved = self.file.read_bytes()
        meta, page, delta = self.pages[B]["order"]
        with patch.dict(delta["events"][0], event_id="changed"), self.assertRaisesRegex(SystemExit, "changed during"):
            self.observe("order")
        for row in (meta, page, page["projection"], delta):
            row["projection_state_hash"] = "e" * 64
        with self.assertRaisesRegex(SystemExit, "changed during"):
            self.observe("order")
        self.assertEqual(saved, self.file.read_bytes())

    def test_second_target_is_required_even_when_first_is_legal(self):
        self.prepare()
        events = self.pages[B]["verify"][2]["events"]
        first, second = events[2]["payload"]["options"]
        record = events[3]["payload"]
        result = record["result"]
        with patch.dict(result, selected_option_id=first["option_id"], payload=first["payload"]), self.assertRaises(SystemExit):
            self.observe("verify")
        self.reject("verify", [(events[0], "event_id", "changed"), (events[2]["payload"], "options", [second, first]),
                               (result, "actor_id", A), (result, "selected_option_id", first["option_id"]),
                               (result, "payload", first["payload"]), (record["request"], "request_id", "stale"),
                               (result, "request_id", "stale"), (result, "result_id", events[0]["payload"]["result"]["result_id"])])

    def test_automatic_group_matches_accepted_pool_and_attestation(self):
        self.prepare()
        events = self.pages[A]["verify"][2]["events"]
        choice, record, auto = (e["payload"] for e in events[4:7])
        record["request"] = choice
        data = record["result"]["payload"] = choice["options"][0]["payload"]
        group = data["gathered_group"]
        context = choice["payload"]
        self.reject("verify", [(events[6], "event_type", "decision_recorded"), (auto, "selected_option_id", "other"),
                               (auto, "request_id", "other"), (context, "sequence_id", "old"),
                               (context, "target_unit_instance_id", split.DEEP), (data, "target_unit_instance_id", split.DEEP),
                               (group, "pool_indices", [1]), (group, "total_attacks", 3), (group, "group_id", "foreign"),
                               (group["signature"], "target_in_range_model_ids", []),
                               (group["contributions"][0], "weapon_instance_id", B + "-copy-0")])

    def test_wrong_dice_and_first_hit_offer(self):
        self.prepare()
        _, page, delta = self.pages[B]["verify"]
        events = delta["events"]
        first, second = [e["payload"] for e in events[7:9]]
        request = page["projection"]["pending_decision"]
        payload = request["payload"] = events[-1]["payload"]["payload"]
        window = payload["opportunity_window"]
        trigger = payload["stratagem_context"]["trigger_payload"]
        self.reject("verify", [(second, "roll_id", first["roll_id"]), (second, "source", "manual"),
                               (second["spec"], "actor_id", A), (second["spec"], "reason", first["spec"]["reason"]),
                               (second["spec"], "reason", second["spec"]["reason"].replace("pool-001", "pool-002")),
                               (request["interaction"], "submission_kind", "parameterized"),
                               (window, "anchor_event_ids", [events[8]["event_id"]]),
                               (window["legal_actions"][1], "cost", []), (trigger, "affected_unit_instance_id", SCOUTS),
                               (trigger, "roll_id", second["roll_id"]), (trigger, "roll_type", "attack_sequence.wound")])

    def test_identical_faces_still_require_first_roll_and_matching_histories(self):
        self.prepare()
        for faces, offered in (((6, 6), 0), ((6, 5), 0), ((6, 6), 1)):
            with patch.dict(prior.POINTS, {split.DEEP: split.LANDING}), patch.object(Journal, "faces", faces), \
                    patch.object(Journal, "offered", offered):
                self.pages[A] = Journal(A, prior.prior.fixture(A)).pages
                if faces == (6, 6) and offered == 0:
                    self.pages[B] = Journal(B, prior.prior.fixture(B)).pages
                    self.assertIn("rolled 6 and 6", self.observe("verify"))
                else:
                    with self.assertRaises(SystemExit):
                        self.observe("verify")

    def test_one_choice_only_and_unchanged_points_board_and_health(self):
        self.prepare()
        meta, page, delta = self.pages[A]["verify"]
        view = page["projection"]
        model = prior.MODELS[SCOUTS][0]
        self.reject("verify", [(delta, "has_more", True), (delta, "supplied_cursor", "wrong"),
                               (meta["visibility"], "player_id", B), (view, "viewer_player_id", B),
                               (view, "battle_round", 3), (view, "active_player_id", A),
                               (view["public_command_point_ledgers"][0], "command_points", 3),
                               (view["public_victory_point_ledgers"][1], "victory_points", 1),
                               (view["model_display_by_id"][model], "wounds_remaining", 1),
                               (view["battlefield_view"]["authoritative"]["models_by_id"][model], "pose", None)])
        delta["to_revision"] += 1
        meta["session_revision"] = page["session_revision"] = delta["to_revision"]
        delta["events"].append(dict(event_id="extra", event_type="stratagem_window_declined", payload={},
                                    sequence_number=delta["to_revision"]))
        with self.assertRaises(SystemExit):
            self.observe("verify")


if __name__ == "__main__":
    unittest.main()
