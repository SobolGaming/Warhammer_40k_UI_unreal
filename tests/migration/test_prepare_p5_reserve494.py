"""Synthetic round-two reserve shooting. No service, credentials or real game."""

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
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_reserve494.py")))
split = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_split494.py")))
prior, hold, armour = split.prior, split.base.hold, split.base.volley.order.armour
A, B = PLAYERS = split.PLAYERS
DEEP, VEHICLE, TARGET = prior.DEEP, prior.VEHICLE, prior.SCOUT[B]


class Journal(hold.Journal):
    unit = DEEP
    faces = (3, 4, 6)
    index = 0
    offered = 0
    empty = False

    def __init__(self, viewer, data):
        super().__init__(viewer, data)
        self.pages["hold"] = self.pages.pop("verify")
        self.select_reserve()
        if not self.empty:
            self.fire()

    def save(self, stage, ui, proposal=None):
        if stage == "declaration":
            proposal = self.pending["payload"]["proposal_request"]
            split.Journal.targets(self, proposal, False)
            self.events[-2]["payload"] = deepcopy(self.pending)
        super().save(stage, ui, deepcopy(proposal))

    def select_reserve(self):
        unit = dict(hold.PHASE, unit_instance_id=self.unit)
        chosen = self.answer(self.unit)
        self.add("shooting_unit_selected", dict(unit, **chosen, phase_body_status="unit_selected"))
        source = dict(unit, source_decision_request_id=chosen["request_id"], source_decision_result_id=chosen["result_id"])
        context = dict(source, legal_shooting_types=["normal"])
        choice = dict(source, shooting_type="normal", submission_kind="select_shooting_type")
        self.issue(A, "select_shooting_type", context, {"normal": choice})
        self.add("shooting_type_selection_requested", dict(context, request_id=self.pending["request_id"]))
        self.save("type", dict(schema_version="interaction-descriptor-v2-variants", constraints=dict(candidate_option_ids=["normal"])))
        ids = self.answer("normal")
        self.add("shooting_type_selected", dict(unit, **ids, shooting_type="normal", phase_body_status="shooting_type_selected"))
        if self.empty:
            self.add("shooting_without_attacks_completed", dict(source, player_id=A, shooting_type="normal",
                     type_request_id=ids["request_id"], type_result_id=ids["result_id"], out_of_phase=False,
                     firing_deck_embarked_unit_instance_ids=[]))
            self.offer("offer", [DEEP if self.unit == VEHICLE else VEHICLE])
        else:
            self.declare(source)
        current, previous = self.pages["offer"][2], self.pages["type"][2]
        current.update(supplied_cursor=previous["supplied_cursor"], from_revision=previous["from_revision"],
                       events=deepcopy(previous["events"]) + current["events"])

    def declare(self, source):
        template = self.pages["declaration"][1]["projection"]["pending_decision"]
        ui = deepcopy(template["interaction"])
        ui.update(selected_entity_ids=[self.unit])
        proposal = dict(source, actor_id=A, proposal_kind="shooting_declaration", decision_type="submit_shooting_declaration",
                        shooting_weapon_selection_limits=[], firing_deck_value=None, selected_shooting_type="normal",
                        request_id="request-" + self.key(), visibility_cache_key=self.viewer + "-visible",
                        ruleset_descriptor_hash="rules", available_weapons=[], target_candidates=[])
        profile = check.profile_for(self.unit)
        targets = prior.MODELS[TARGET]
        for i, model in enumerate(prior.MODELS[self.unit]):
            row = self.view["battlefield_view"]["authoritative"]["models_by_id"][model]
            count = {32: 5, 34: 4, 36: 2, 57: 5}[row["pose"]["position"]["y_inches"]]
            key = f"{self.viewer}-reserve-{i}"
            weapon = dict(weapon_instance_id=key, model_instance_id=model, wargear_id=check.GEAR[self.unit],
                          weapon_profile=profile, weapon_profile_id=profile["profile_id"])
            context = dict(weapon_instance_id=key, source_request_id=proposal["request_id"],
                           target_profiles=[dict(target_unit_instance_id=TARGET, weapon_profile=profile)])
            records = [dict(target_model_id=m, model_visible=True, model_fully_visible=True) for m in targets]
            sight = dict(observer_model_id=model, unit_visible=True, unit_fully_visible=True, target_model_ids=targets,
                         visible_model_ids=targets, fully_visible_model_ids=targets, model_records=records,
                         ruleset_descriptor_hash="rules", los_cache_key=proposal["visibility_cache_key"])
            candidate = dict(weapon_instance_id=key, weapon_profile_id=profile["profile_id"], observer_model_id=model,
                             target_unit_instance_id=TARGET, attacker_unit_instance_id=self.unit, hit_roll_modifier=0,
                             shooting_types=["normal"], required_weapon_ability_selections=[], is_legal=True,
                             violation_code=None, weapon_ability_selection_context=context, targeting_rule_ids=[],
                             visibility_cache_key=proposal["visibility_cache_key"], line_of_sight_witness=sight,
                             target_visible_model_ids=targets, target_in_range_model_ids=targets[:count])
            proposal["available_weapons"].append(weapon)
            proposal["target_candidates"].append(candidate)
        if self.viewer == B:
            proposal["available_weapons"].reverse()
        else:
            proposal["target_candidates"].reverse()
        payload = dict(proposal_request=proposal, request_context=None, nested_interaction_requests=[])
        self.issue(A, "submit_shooting_declaration", payload, {prior.SUBMIT: dict(submission_kind="parameterized")})
        n = len(prior.MODELS[self.unit])
        self.add("shooting_declaration_requested", dict(source, request_id=self.pending["request_id"],
                 selected_shooting_type="normal", available_weapon_count=n, target_candidate_count=n,
                 visibility_cache_key=proposal["visibility_cache_key"]))
        self.save("offer", ui, proposal)

    def fire(self):
        p = self.pending["payload"]["proposal_request"]
        rows = self.view["battlefield_view"]["authoritative"]["models_by_id"]
        model = sorted(prior.MODELS[self.unit], key=lambda m: rows[m]["pose"]["position"]["y_inches"])[self.index]
        weapon, = (w for w in p["available_weapons"] if w["model_instance_id"] == model)
        c, = (c for c in p["target_candidates"] if c["observer_model_id"] == model)
        profile = weapon["weapon_profile"]
        attacks = 3 if self.unit == DEEP else 2
        shot = dict(weapon_instance_id=weapon["weapon_instance_id"], attacker_model_instance_id=model,
                    weapon_profile_id=profile["profile_id"], wargear_id=weapon["wargear_id"], target_unit_instance_id=TARGET,
                    shooting_type="normal", selected_weapon_ability_ids=[], firing_deck_source_unit_instance_id=None,
                    firing_deck_source_model_instance_id=None)
        body = dict(proposal_kind="shooting_declaration", player_id=A, battle_round=2, unit_instance_id=self.unit,
                    proposal_request_id=p["request_id"], visibility_cache_key=p["visibility_cache_key"],
                    source_decision_request_id=p["source_decision_request_id"],
                    source_decision_result_id=p["source_decision_result_id"], firing_deck_selection=None, declarations=[shot])
        ids = self.answer(prior.SUBMIT, body)
        pool = dict(shot, attacks=attacks, targeting_rule_ids=[], weapon_selection_context=c["weapon_ability_selection_context"],
                    target_visible_model_ids=c["target_visible_model_ids"], target_in_range_model_ids=c["target_in_range_model_ids"],
                    weapon_profile=profile, hit_roll_modifier=0)
        history = dict(ids, player_id=A, active_player_id=A, phase="shooting", battle_round=2, unit_instance_id=self.unit)
        self.add("shooting_declaration_accepted", dict(hold.PHASE, **ids, unit_instance_id=self.unit,
                 proposal_request_id=ids["request_id"], visibility_cache_key=p["visibility_cache_key"],
                 phase_body_status="declaration_accepted", attack_pools=[pool], ranged_attack_history_record=history,
                 one_shot_weapon_use_records=[], ineligible_unit_instance_ids=[]))
        sequence = self.viewer + "-sequence"
        for kind in ("select_resolve_target_unit", "select_attack_weapon_group"):
            key = self.viewer + "-" + kind
            context = dict(game_id=prior.GAME, phase="shooting", battle_round=2, attacker_player_id=A,
                           attacking_unit_instance_id=self.unit, sequence_id=sequence, submission_kind=kind)
            selected = dict(submission_kind=kind, sequence_id=sequence, target_unit_instance_id=TARGET)
            if kind == "select_resolve_target_unit":
                context.update(target_unit_instance_ids=[TARGET])
            else:
                context.update(group_ids=[key], target_unit_instance_id=TARGET)
                signature = check.late.squad.signature(pool, expected_skill=3 if self.unit == DEEP else 4)
                contribution = dict(shot, pool_index=0, attacks=attacks)
                del contribution["shooting_type"], contribution["selected_weapon_ability_ids"]
                selected["gathered_group"] = dict(group_id=key, target_unit_instance_id=TARGET, target_has_character=False,
                                                   contributions=[contribution], signature=signature,
                                                   total_attacks=attacks, pool_indices=[0])
            self.issue(A, kind, context, {key: selected})
            result = self.answer(key)
            self.add("attack_sequence_auto_selection_recorded", dict(result, decision_type=kind, selected_option_id=key))
        for i, face in enumerate(self.faces[:attacks], 1):
            reason = f"Hit roll for {profile['profile_id']} attack {sequence}:pool-001:attack-{i:03d}"
            spec = dict(actor_id=A, roll_type="attack_sequence.hit", expression=dict(quantity=1, sides=6, modifier=0),
                        reason=reason, reroll_forbidden_rule_ids=[])
            self.add("dice_rolled", dict(roll_id=self.viewer + f"-die-{i}", spec=spec, source="rng", total=face, values=[face]))
        trigger = self.events[-attacks + self.offered]
        request = self.view["pending_decision"]
        request.update(request_id=self.viewer + "-hit", decision_type="use_stratagem")
        with patch.dict(armour.offer.__globals__, TARGET=self.unit, GAME=prior.GAME):
            armour.offer(self.viewer, self.view, [deepcopy(trigger), {}, None], self.faces[self.offered])
        encoded = json.dumps(request).replace('"movement"', '"shooting"').replace(armour.ROLL, "attack_sequence.hit")
        encoded = encoded.replace('"battle_round": 1', '"battle_round": 2')
        self.view["pending_decision"] = json.loads(encoded.replace("synthetic save", trigger["payload"]["spec"]["reason"]))
        self.pending = prior.check.fresh.decision(self.view["pending_decision"])
        self.add("decision_requested", self.pending)
        self.save("verify", self.view["pending_decision"]["interaction"])


class ReserveTests(unittest.TestCase):
    split = split.SplitTests.split

    def setUp(self):
        with patch.dict(split.SplitTests.setUp.__globals__, Journal=Journal, check=check.split):
            split.SplitTests.setUp(self)
        self.flags = []
        self.sent = self.enterContext(patch.object(check.setup.ow, "command"))
        self.enterContext(patch.dict(check.setup.main.__globals__, create=lambda: prior.SESSION, play=self.play))

    def fixtures(self, **changes):
        with patch.dict(prior.POINTS, {DEEP: split.LANDING}), patch.multiple(Journal, **changes):
            self.pages = {p: Journal(p, prior.prior.fixture(p)).pages for p in PLAYERS}

    def play(self, session, path, deadline, points, readers, *, through_hold):
        self.assertTrue(through_hold)
        self.assertEqual(points[DEEP], split.LANDING)
        # Exercise the real through-Hold loop with synthetic setup decisions and the checked readers.
        def checkpoint(count, module, stage):
            def read(args):
                self.assertEqual(self.sent.call_count, count)
                split.SplitTests.observe(self, stage, readers.get(stage, module.main))
            return read

        def current(*args):
            return self.sent.call_count + 1, dict(pending_proposal=None), "issued-" + str(self.sent.call_count)

        route = {stage: checkpoint(n, module, stage) for n, (module, stage) in check.setup.CHECKPOINTS.items()}
        with patch.dict(check.setup.main.__globals__, current=current, proposal_body=lambda *args: {}):
            check.setup.play(session, path, deadline, points, route, through_hold=True)
        self.assertEqual(self.sent.call_count, 37)
        responses = [*self.pages[A]["hold"][:2], *self.pages[A]["type"],
                     *self.pages[A]["offer"], *self.pages[B]["offer"]]
        self.http.return_value.getresponse.return_value.read.side_effect = [json.dumps(r).encode() for r in responses]

    def prepare(self):
        with redirect_stdout(io.StringIO()) as output:
            check.run([*self.flags, "--prepare", str(self.path)])
        self.assertIn("39 player decisions", output.getvalue())
        self.assertEqual(self.sent.call_count, 39)
        for call, stage, option in zip(self.sent.call_args_list[37:], ("hold", "type"),
                                       (VEHICLE if self.flags else DEEP, "normal"), strict=True):
            meta = self.pages[A][stage][0]
            self.assertEqual(call.args, (prior.SESSION, A, meta["session_revision"],
                             dict(submission_kind="finite_option", option_id=option),
                             meta["lifecycle_status"]["pending_request_id"]))
            self.assertEqual(call.kwargs, dict(prefix="p5reserve494-"))
        del os.environ[check.setup.core.TOKENS[check.setup.core.ADMIN]]

    def observe(self, stage, *extra):
        return split.SplitTests.observe(self, stage, lambda args: check.run([*self.flags, *extra, *args]))

    def test_three_carbines_read_only_review_and_one_shot(self):
        self.prepare()
        files = {p: p.read_bytes() for p in self.path.parent.glob("*.json")}
        self.assertEqual(len(files), 8)
        for token in (b"weapon_instance_id", b"target_unit_instance_id", b"test-player"):
            self.assertNotIn(token, files[self.path.with_suffix(".matrix-reply.json")])
        for _ in range(2):
            self.assertIn("39 player decisions", self.observe("offer"))
            self.assertIn("Hit dice 3, 4, 6", self.observe("verify"))
        self.assertEqual({p: p.read_bytes() for p in files}, files)
        self.assertEqual(self.sent.call_count, 39)

    def test_other_bearer_requires_intended_point(self):
        self.fixtures(index=2)
        self.prepare()
        with self.assertRaises(SystemExit):
            self.observe("verify")
        self.assertIn("(1, 36)", self.observe("verify", "--bearer-y", "36"))

    def test_vehicle_receipt_never_substitutes_for_a_carbine(self):
        self.flags = ["--vehicle"]
        self.fixtures(unit=VEHICLE)
        self.prepare()
        self.assertIn("1 legal", self.observe("offer"))
        self.assertIn("Hit dice 3, 4.", self.observe("verify"))
        self.flags = []
        with self.assertRaises(SystemExit):
            self.observe("verify")

    def test_automatic_completion_is_not_a_declaration(self):
        self.flags = ["--vehicle"]
        self.fixtures(unit=VEHICLE, empty=True)
        with self.assertRaisesRegex(SystemExit, "automatic completion"):
            self.prepare()
        self.assertEqual(self.sent.call_count, 39)
        self.assertFalse(self.path.with_suffix(".matrix-reply.json").exists())

    def test_stop_before_normal_on_drift(self):
        self.pages[A]["type"][1]["projection"]["pending_decision"]["options"][0]["payload"]["unit_instance_id"] = VEHICLE
        with self.assertRaises(SystemExit):
            self.prepare()
        self.assertEqual(self.sent.call_count, 38)

    def test_normal_prefix_cannot_change_after_submit(self):
        self.pages[A]["offer"][2]["events"][2]["event_id"] = "different"
        with self.assertRaisesRegex(SystemExit, "changed history before Normal"):
            self.prepare()
        self.assertEqual(self.sent.call_count, 39)

    def test_both_views_are_checked_even_if_they_agree_on_wrong_ranges(self):
        for viewer in PLAYERS:
            _, page, delta = self.pages[viewer]["offer"]
            view = page["projection"]
            p = view["pending_proposal"]
            p["target_candidates"][0]["target_in_range_model_ids"] = prior.MODELS[TARGET][:1]
            view["pending_decision"]["payload"]["proposal_request"] = p
            delta["events"][-2]["payload"]["payload"]["proposal_request"] = p
        with self.assertRaisesRegex(SystemExit, "visible or in-range"):
            self.prepare()

    def test_wrong_membership_candidates_or_profile(self):
        _, envelope, delta = self.pages[B]["offer"]
        view = envelope["projection"]
        p = view["pending_proposal"]
        view["pending_decision"]["payload"]["proposal_request"] = p
        delta["events"][-2]["payload"]["payload"]["proposal_request"] = p
        weapon, other = p["available_weapons"][:2]
        c = p["target_candidates"][0]
        self.prepare()
        for row, field, value in [(weapon, "weapon_instance_id", other["weapon_instance_id"]),
                                  (weapon, "model_instance_id", prior.MODELS[VEHICLE][0]),
                                  (weapon, "wargear_id", "core-bolt-rifle"), (weapon["weapon_profile"], "keywords", ["Heavy"]),
                                  (c, "is_legal", False), (c, "target_unit_instance_id", DEEP),
                                  (c, "observer_model_id", other["model_instance_id"]), (c, "target_visible_model_ids", []),
                                  (c, "shooting_types", ["assault"]), (c, "visibility_cache_key", "changed"),
                                  (c["weapon_ability_selection_context"], "source_request_id", "different")]:
            with self.subTest(field=field), patch.dict(row, {field: value}), self.assertRaises(SystemExit):
                self.observe("offer")

    def test_unlinked_answer_wrong_pool_or_automatic_evidence(self):
        self.prepare()
        events = self.pages[B]["verify"][2]["events"]
        recorded, accepted, _, target, evidence, group, _, auto, first, second = (e["payload"] for e in events[:10])
        shot = recorded["result"]["payload"]["declarations"][0]
        for row, key, value in [(recorded["request"], "request_id", "changed"), (shot, "weapon_instance_id", "other"),
                                (shot, "target_unit_instance_id", DEEP), (shot, "attacker_model_instance_id", "other"),
                                (accepted["attack_pools"][0], "attacks", 2), (target["result"], "actor_id", B),
                                (evidence, "result_id", "unrelated"), (group["payload"], "sequence_id", "other"),
                                (auto, "selected_option_id", "unissued"), (second, "roll_id", first["roll_id"]),
                                (second["spec"], "reason", "other attack"), (first, "values", [True])]:
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                self.observe("verify")

    def test_same_faces_wrong_first_die(self):
        self.fixtures(faces=(2, 2, 2), offered=1)
        self.prepare()
        with self.assertRaises(SystemExit):
            self.observe("verify")

    def test_wrong_player_cursor_points_or_extra_events(self):
        self.prepare()
        meta, envelope, delta = self.pages[A]["verify"]
        view = envelope["projection"]
        for row, field, value in [(meta, "server_contract_version", "49.3.0"), (meta, "engine_build_id", "other"),
                                  (view, "active_player_id", B), (view["pending_decision"], "actor_id", B),
                                  (view["public_command_point_ledgers"][0], "command_points", 2),
                                  (delta, "supplied_cursor", self.pages[B]["verify"][2]["supplied_cursor"]),
                                  (delta, "events", delta["events"] + delta["events"][-1:])]:
            with self.subTest(field=field), patch.dict(row, {field: value}), self.assertRaises(SystemExit):
                self.observe("verify")

    def test_invalid_arguments_redacted_without_contacting_host(self):
        for args in ([], ["--offer", "private.json"], ["--prepare", "private"] * 2, ["--vehicle"] * 2 + ["--prepare", "private"],
                     ["--prepare", "private", "--bearer-y", "32"], ["--verify", "private", "--bearer-y", "33"],
                     ["--verify", "private", "--vehicle", "--bearer-y", "32"]):
            with self.assertRaises(SystemExit) as caught:
                check.run(args)
            self.assertNotIn("private.json", str(caught.exception))
        self.http.assert_not_called()


if __name__ == "__main__":
    unittest.main()
