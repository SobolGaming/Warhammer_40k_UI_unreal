"""Synthetic split-fire histories with per-viewer copies, requests and cursors."""

import io
import json
import os
import runpy
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).resolve().parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_split494.py")))
base = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_matrix494.py")))
prior = base.prior
A, B = PLAYERS = prior.PLAYERS
UNIT, TARGET, DEEP = base.SHOOTER, base.TARGET, prior.DEEP
RESOLVE = "select_resolve_target_unit"
LANDING = [(1, 32), (1, 34), (1, 36)]


class Journal(base.Journal):
    def save(self, stage, *args):
        if stage in ("declaration", "reply"):
            proposal = self.pending["payload"]["proposal_request"]
            self.targets(proposal, stage == "reply")
            self.events[-2]["payload"] = deepcopy(self.pending)
            args = (args[0], deepcopy(proposal))
        super().save(stage, *args)

    def targets(self, p, reply):
        for c in p["target_candidates"]:
            key = c["weapon_instance_id"]
            index = int(key[-1])
            target = c["target_unit_instance_id"]
            if target == prior.VEHICLE or (target != DEEP and index == 2):
                continue
            weapon, = (w for w in p["available_weapons"] if w["weapon_instance_id"] == key)
            observer = weapon["model_instance_id"]
            ids = prior.MODELS[target]
            if target == DEEP:
                visible, ranged = 3, 3
            else:
                visible = (2, 2, 0, 0, 0)[index] if reply else (0, 0, 0, 3, 3)[index]
                ranged = (4, 2, 0, 4, 2)[index]
            full = 3 if target == DEEP and index < 3 else 0
            records = [dict(target_model_id=m, model_visible=i < visible, model_fully_visible=i < full)
                       for i, m in enumerate(ids)]
            los = dict(observer_model_id=observer, unit_visible=bool(visible), unit_fully_visible=bool(full),
                       target_model_ids=ids, visible_model_ids=ids[:visible], fully_visible_model_ids=ids[:full],
                       model_records=records, los_cache_key=p["visibility_cache_key"],
                       ruleset_descriptor_hash=p["ruleset_descriptor_hash"])
            c.update(is_legal=bool(visible), violation_code=None if visible else "not_visible",
                     observer_model_id=observer, shooting_types=["normal"] if visible else [],
                     targeting_rule_ids=["core-rules:benefit-of-cover"] if visible and index >= 3 else [],
                     target_visible_model_ids=ids[:visible], target_in_range_model_ids=ids[:ranged],
                     line_of_sight_witness=los)

    def resolve(self, rolls):
        proposal = self.pending["payload"]["proposal_request"]
        shots, pools = [], []
        # B received copy 1 before copy 0. A's inventory has the opposite order.
        for i, target in ((1, DEEP), (0, TARGET)):
            key = self.viewer + "-copy-" + str(i)
            c, = (row for row in proposal["target_candidates"]
                  if row["weapon_instance_id"] == key and row["target_unit_instance_id"] == target)
            shot = dict(attacker_model_instance_id=prior.MODELS[UNIT][i], weapon_instance_id=key,
                        weapon_profile_id="core-bolt-rifle:standard", wargear_id="core-bolt-rifle",
                        shooting_type="normal", selected_weapon_ability_ids=[], target_unit_instance_id=target,
                        firing_deck_source_model_instance_id=None, firing_deck_source_unit_instance_id=None)
            shots.append(shot)
            pools.append(dict(shot, attacks=2, weapon_profile=base.snap.PROFILE, hit_roll_modifier=0, targeting_rule_ids=[],
                              weapon_selection_context=c["weapon_ability_selection_context"],
                              target_visible_model_ids=c["target_visible_model_ids"],
                              target_in_range_model_ids=c["target_in_range_model_ids"]))
        body = dict(proposal_kind="shooting_declaration", player_id=B, battle_round=2, unit_instance_id=UNIT,
                    proposal_request_id=proposal["request_id"], visibility_cache_key=proposal["visibility_cache_key"],
                    source_decision_request_id=proposal["source_decision_request_id"],
                    source_decision_result_id=proposal["source_decision_result_id"], firing_deck_selection=None,
                    declarations=shots)
        ids = self.answer(prior.SUBMIT, body)
        history = dict(ids, player_id=B, active_player_id=B, phase="shooting", battle_round=2, unit_instance_id=UNIT)
        self.add("shooting_declaration_accepted", dict(base.UNIT, **ids, proposal_request_id=ids["request_id"],
                 visibility_cache_key=proposal["visibility_cache_key"], phase_body_status="declaration_accepted",
                 attack_pools=pools, ranged_attack_history_record=history, one_shot_weapon_use_records=[],
                 ineligible_unit_instance_ids=[]))
        selection = dict(sequence_id=self.viewer + "-split-sequence", submission_kind=RESOLVE)
        targets = [DEEP, TARGET]
        payload = dict(selection, game_id=prior.GAME, phase="shooting", battle_round=2, attacker_player_id=B,
                       attacking_unit_instance_id=UNIT, target_unit_instance_ids=targets)
        options = {"resolve-target:" + u: dict(selection, target_unit_instance_id=u) for u in targets}
        self.issue(B, RESOLVE, payload, options)
        for option in self.pending["options"]:
            option["label"] = option["payload"]["target_unit_instance_id"]
        self.events[-1]["payload"] = deepcopy(self.pending)
        limits = dict(candidate_option_ids=list(options), entity_kinds=["target_unit"], minimum_selections=1,
                      maximum_selections=1, proposal_schema_ref=None, submission_schema_ref="finite-submission.schema.json")
        variant = dict(variant_id="finite_option", interaction_kind="entity_selection", proposal_schema_ref=None,
                       required_inputs=["selected_entities"])
        ui = dict(interaction_kind="entity_selection", schema_version="interaction-descriptor-v2-variants",
                  selected_entity_ids=[], required_inputs=["selected_entities"], constraints=limits,
                  submission_kind="finite", proposal_kind=None, submission_variants=[variant])
        self.view["active_player_id"] = B
        self.save("verify", ui)
        self.pages["verify"][0]["lifecycle_status"]["actor_id"] = B


class SplitTests(unittest.TestCase):
    split = prior.MatchTests.split

    def setUp(self):
        self.http = self.enterContext(patch.object(check.http.client, "HTTPConnection"))
        self.players = {viewer: prior.prior.fixture(viewer) for viewer in PLAYERS}
        with patch.dict(prior.POINTS, {DEEP: LANDING}):
            self.pages = {p: Journal(p, data).pages for p, data in self.players.items()}
        root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.path = root / ("p4match494-" + "c" * 32 + ".json")
        for reader in (check.setup, check.match, check.late, check.matrix):
            self.enterContext(patch.dict(reader.main.__globals__, LOCAL=root))
        env = {name: "test-" + p for p, name in check.setup.core.TOKENS.items()}
        self.enterContext(patch.dict(os.environ, env, clear=True))

    def observe(self, stage, reader=check.run):
        with patch.object(prior.check, "run", reader):
            return prior.MatchTests.observe(self, stage)

    def prepare(self):
        # Replay the 43-choice setup's real checkpoint readers against both histories.
        def play(session, path, deadline, points, readers):
            self.assertEqual(points, {DEEP: LANDING, prior.VEHICLE: [(7, 57)]})
            self.assertEqual(session, prior.SESSION)
            self.assertEqual(path, self.path)
            def checkpoint(count, reader, stage):
                def observe(args):
                    self.assertEqual(command.call_count, count)
                    self.assertEqual(args, ["--" + stage, str(path)])
                    self.observe(stage, readers.get(stage, reader.main))
                return observe

            route = {stage: checkpoint(count, reader, stage)
                     for count, (reader, stage) in check.setup.CHECKPOINTS.items()}
            check.setup.play(session, path, deadline, points, route)

        def current(*args):
            return command.call_count + 1, dict(pending_proposal=None), "issued-" + str(command.call_count)

        def payload(view, actor, kind, previous, unit, points):
            if kind != check.match.PLACE:
                return {}
            self.assertEqual(actor, A)
            method = "deep_strike" if unit == DEEP else "strategic_reserves"
            context = dict(model_instance_ids=prior.MODELS[unit][::-1], component_unit_instance_ids=[unit])
            proposal = dict(request_id="arrival", unit_instance_id=unit, phase="movement", battle_round=2,
                            context=context, proposal_kind=method + "_placement", placement_kinds=[method])
            return check.setup.arrival(proposal, unit, points)

        with patch.dict(check.setup.main.__globals__, create=lambda: prior.SESSION, play=play,
                        current=current, proposal_body=payload), patch.object(check.setup.ow, "command") as command:
            check.run(["--prepare", str(self.path)])
        self.assertEqual(command.call_count, 43)
        arrival = command.call_args_list[30].args[3]["payload"]["attempted_placement"]
        self.assertEqual([m["model_instance_id"] for m in arrival["model_placements"]], prior.MODELS[DEEP][::-1])
        self.assertEqual([m["pose"] for m in arrival["model_placements"]],
                         [check.setup.layout.pose(x, y, 0) for x, y in LANDING])
        self.assertNotIn(check.match.VARIABLE, os.environ)

    def reject(self, stage, cases):
        for row, key, value in cases:
            with self.subTest(stage=stage, key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                self.observe(stage)

    def test_repeated_review_and_verification_use_only_player_gets(self):
        self.prepare()
        files = {p: p.read_bytes() for p in self.path.parent.glob("*.json")}
        self.assertEqual(len(files), 8)
        self.assertNotIn(b"weapon_instance_id", files[self.path.with_suffix(".matrix-reply.json")])
        for _ in range(2):
            self.assertIn("43 decisions", self.observe("reply"))
            self.assertIn("44 decisions", self.observe("verify"))
        self.assertEqual({p: p.read_bytes() for p in files}, files)
        self.assertEqual(check.match.POINTS[DEEP], [(2, 56), (2, 58), (4, 58)])

    def test_invalid_or_duplicate_mode_and_missing_baseline(self):
        for argv in ([], ["--prep", str(self.path)], ["--reply", str(self.path)] * 2,
                     ["--prepare", str(self.path), "--verify", str(self.path)], ["--verify", self.path.name],
                     ["--prepare", "private.json"], ["--reply", str(self.path)], ["--verify", str(self.path)]):
            with self.assertRaises(SystemExit) as caught, redirect_stdout(io.StringIO()) as output:
                check.run(argv)
            self.assertNotIn("private.json", str(caught.exception) + output.getvalue())
            self.assertNotIn(str(self.path), str(caught.exception) + output.getvalue())
        self.http.assert_not_called()

    def test_wrong_landing_order(self):
        events = self.pages[A]["shoot"][2]["events"]
        records = [e["payload"]["result"] for e in events if e["event_type"] == "decision_recorded"]
        records[5]["payload"]["attempted_placement"]["model_placements"].reverse()
        with self.assertRaisesRegex(SystemExit, "placement answer"):
            self.prepare()

    def test_missing_blocked_witness_before_hold(self):
        _, page, delta = self.pages[B]["declaration"]
        p = page["projection"]["pending_proposal"]
        c = next(c for c in p["target_candidates"] if c["violation_code"] == "not_visible")
        c["line_of_sight_witness"]["unit_visible"] = True
        page["projection"]["pending_decision"]["payload"]["proposal_request"] = p
        delta["events"][-2]["payload"]["payload"]["proposal_request"] = p
        with self.assertRaisesRegex(SystemExit, "line of sight"):
            self.prepare()

    def test_hidden_scout_and_deep_strike_membership(self):
        self.prepare()
        _, page, delta = self.pages[B]["reply"]
        v = page["projection"]
        p = v["pending_proposal"]
        v["pending_decision"]["payload"]["proposal_request"] = p
        delta["events"][-2]["payload"]["payload"]["proposal_request"] = p
        blocked = next(c for c in p["target_candidates"] if c["violation_code"] == "not_visible")
        deep = next(c for c in p["target_candidates"] if c["target_unit_instance_id"] == DEEP)
        self.reject("reply", [(blocked, "violation_code", "out_of_range"), (blocked, "observer_model_id", None),
                              (blocked, "shooting_types", ["normal"]), (blocked, "target_in_range_model_ids", []),
                              (blocked["line_of_sight_witness"], "unit_visible", True),
                              (deep, "target_in_range_model_ids", prior.MODELS[TARGET][:3]),
                              (deep, "target_visible_model_ids", prior.MODELS[DEEP][:2]),
                              (deep, "is_legal", False), (deep, "weapon_instance_id", "player-a-copy-0")])

    def test_mixed_or_changed_reply_checkpoint(self):
        self.prepare()
        path = self.path.with_suffix(".matrix-reply.json")
        with self.assertRaises(SystemExit):
            self.observe("verify", check.matrix.run)
        self.http.assert_not_called()
        saved = json.loads(path.read_bytes())
        for row, key, value in ((saved, "stage", "reply"), (saved["pages"][B], "viewer", A)):
            with patch.dict(row, {key: value}):
                path.write_text(json.dumps(saved))
                for stage in ("reply", "verify"):
                    with self.assertRaises(SystemExit):
                        self.observe(stage)
                    self.http.assert_not_called()

    def test_review_cannot_replace_an_existing_checkpoint(self):
        self.prepare()
        file = self.path.with_suffix(".matrix-reply.json")
        saved = file.read_bytes()
        meta, page, delta = self.pages[B]["reply"]
        for row in (meta, page, page["projection"], delta):
            row["projection_state_hash"] = "f" * 64
        with self.assertRaisesRegex(SystemExit, "changed during review"):
            self.observe("reply")
        self.assertEqual(file.read_bytes(), saved)
        with self.assertRaises(SystemExit):
            self.prepare()

    def test_no_extra_event_after_target_offer(self):
        self.prepare()
        meta, page, delta = self.pages[B]["verify"]
        delta["to_revision"] += 1
        meta["session_revision"] = page["session_revision"] = delta["to_revision"]
        delta["events"].append(dict(event_type="dice_rolled", event_id="extra", sequence_number=delta["to_revision"],
                                    payload=dict(roll_id="extra-die", values=[2], total=2, source="rng", spec={})))
        with self.assertRaises(SystemExit):
            self.observe("verify")

    def test_actor_order_and_cross_viewer_agreement(self):
        self.prepare()
        for viewer in PLAYERS:
            events = self.pages[viewer]["verify"][2]["events"]
            events[0]["payload"]["result"]["payload"]["declarations"].reverse()
            events[1]["payload"]["attack_pools"].reverse()
            reason = "disagree" if viewer == A else "wrong split rifles"
            with self.assertRaisesRegex(SystemExit, reason):
                self.observe("verify")

    def test_two_physical_copies_and_exact_accepted_pools(self):
        self.prepare()
        events = self.pages[B]["verify"][2]["events"]
        record, accepted, _ = [e["payload"] for e in events]
        body = record["result"]["payload"]
        a, b = body["declarations"]
        x, y = accepted["attack_pools"]
        self.reject("verify", [(body, "declarations", [a]), (body, "declarations", [a, a]),
                               (a, "weapon_instance_id", "player-a-copy-1"), (a, "target_unit_instance_id", TARGET),
                               (b, "attacker_model_instance_id", a["attacker_model_instance_id"]),
                               (record["result"], "actor_id", A), (body, "visibility_cache_key", "old"),
                               (accepted, "attack_pools", [y, x]), (x, "target_unit_instance_id", TARGET),
                               (x, "target_visible_model_ids", y["target_visible_model_ids"]),
                               (y, "weapon_selection_context", x["weapon_selection_context"]),
                               (x, "attacks", 1), (accepted["ranged_attack_history_record"], "player_id", A)])

    def test_no_roll_or_automatic_selection_and_unchanged_viewers(self):
        self.prepare()
        meta, page, delta = self.pages[A]["verify"]
        view = page["projection"]
        first, _, last = delta["events"]
        request = view["pending_decision"]
        models = view["battlefield_view"]["authoritative"]["models_by_id"]
        request["payload"] = last["payload"]["payload"]
        options = request["options"] = last["payload"]["options"]
        ui = request["interaction"]
        self.reject("verify", [(last, "event_type", "dice_rolled"), (last, "event_type", "decision_recorded"),
                               (first, "event_id", self.pages[A]["reply"][2]["events"][-1]["event_id"]),
                               (delta, "has_more", True), (meta["visibility"], "player_id", B),
                               (view, "viewer_player_id", B), (request, "actor_id", A),
                               (view, "battle_round", 3), (view, "pending_proposal", {}),
                               (request["payload"], "target_unit_instance_ids", [DEEP, DEEP]),
                               (options[0]["payload"], "sequence_id", "old"),
                               (options[0], "option_id", options[1]["option_id"]),
                               (ui["constraints"], "maximum_selections", True),
                               (ui, "selected_entity_ids", [DEEP]),
                               (view["public_command_point_ledgers"][0], "command_points", 3),
                               (view["public_victory_point_ledgers"][1], "victory_points", 1),
                               (view["model_display_by_id"][prior.MODELS[DEEP][0]], "wounds_remaining", 1),
                               (models[prior.MODELS[DEEP][0]]["pose"]["position"], "x_inches", 2)])


if __name__ == "__main__":
    unittest.main()
