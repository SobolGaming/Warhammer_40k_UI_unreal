"""Synthetic Normal and Assault Scout declarations on 49.4. No host or real credentials."""

import importlib.util
import json
import runpy
from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import call, patch

spec = importlib.util.spec_from_file_location("prepare_p5_normal_squad494", Path(__file__).with_name("prepare_p5_normal_squad494.py"))
squad = importlib.util.module_from_spec(spec)
spec.loader.exec_module(squad)
prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p5_snap494.py"))))
A, B, GAME, SESSION = prior.A, prior.B, prior.GAME, prior.SESSION
UNIT, TARGET = prior.TARGET, prior.SHOOTER
SCOUTS = prior.SCOUTS
TURN = dict(game_id=GAME, active_player_id=A, battle_round=1, phase="shooting")


def setup_views(viewer, shooting_type="normal"):
    # Use the decline history with the closer deployment in the activation fixture.
    decline = prior.prior.prior
    start, unit, events = json.loads(json.dumps(decline.fixture(viewer)).replace(decline.GAME, GAME))
    for view in (start, unit):
        view.update(battlefield_view=prior.prior.board(),
                    public_victory_point_ledgers=[dict(player_id=p, victory_points=0) for p in (A, B)])
    source = dict(source_decision_request_id=viewer + "-next", source_decision_result_id=viewer + "-unit-result")
    ctx = dict(TURN, **source, unit_instance_id=UNIT)
    kind = "select_shooting_type"
    option = dict(option_id=shooting_type, payload=dict(ctx, submission_kind=kind, shooting_type=shooting_type))
    request = dict(unit["pending_decision"], decision_type=kind, request_id=viewer + "-type",
                   options=[option], payload=dict(ctx, legal_shooting_types=[shooting_type]))
    types = dict(deepcopy(unit), pending_decision=request)
    _, template, _ = prior.matrix(viewer)
    request, p = template["pending_decision"], template["pending_proposal"]
    request.update(actor_id=A)
    request["interaction"].update(selected_entity_ids=[UNIT])
    p.update(ctx, actor_id=A, selected_shooting_type=shooting_type)
    for i, (visible, ranged) in enumerate(((5, 4), (5, 2), (0, 0), (3, 4), (3, 2))):
        weapon, c = p["available_weapons"][i], p["target_candidates"][i]
        model = SCOUTS[A][i]
        weapon.update(model_instance_id=model)
        c["weapon_ability_selection_context"]["target_profiles"][0].update(target_unit_instance_id=TARGET)
        c.update(attacker_unit_instance_id=UNIT, target_unit_instance_id=TARGET,
                 targeting_rule_ids=["core-rules:benefit-of-cover"] if i >= 3 else [])
        if visible:
            c.update(observer_model_id=model, shooting_types=[shooting_type], target_visible_model_ids=SCOUTS[B][:visible],
                     target_in_range_model_ids=SCOUTS[B][:ranged])
            records = [dict(target_model_id=m, model_visible=j < visible, model_fully_visible=False)
                       for j, m in enumerate(SCOUTS[B])]
            c["line_of_sight_witness"].update(observer_model_id=model, target_model_ids=SCOUTS[B][:],
                                              visible_model_ids=SCOUTS[B][:visible], model_records=records)
    order = (4, 1, 2, 0, 3) if viewer == A else (0, 2, 4, 3, 1)
    p["available_weapons"] = [p["available_weapons"][i] for i in order]
    p["target_candidates"] = [p["target_candidates"][i] for i in (3, 2, 0, 4, 1)]
    request["payload"].update(proposal_request=deepcopy(p), request_context=None)
    declaration = dict(deepcopy(unit), pending_decision=request, pending_proposal=p)
    return [start, unit, types, declaration], events


def history(viewer, view, shooting_type="normal"):
    # A's issued order is 1 then 0. B's two aliases appear in reverse order.
    p = view["pending_proposal"]
    candidates = {c["weapon_instance_id"]: c for c in p["target_candidates"]}
    shots, pools = [], []
    rules = ["weapon-ability:assault"] if shooting_type == "assault" else []
    for i in (1, 0):
        key = f"{viewer}-copy-{i}"
        candidate = candidates[key]
        shot = dict(weapon_instance_id=key, attacker_model_instance_id=SCOUTS[A][i], wargear_id="core-bolt-rifle",
                    weapon_profile_id="core-bolt-rifle:standard", target_unit_instance_id=TARGET, shooting_type=shooting_type,
                    selected_weapon_ability_ids=[], firing_deck_source_unit_instance_id=None, firing_deck_source_model_instance_id=None)
        shots.append(shot)
        pools.append(dict(shot, attacks=2, weapon_profile=prior.PROFILE, hit_roll_modifier=0, targeting_rule_ids=rules,
                          weapon_selection_context=candidate["weapon_ability_selection_context"],
                          target_visible_model_ids=candidate["target_visible_model_ids"],
                          target_in_range_model_ids=candidate["target_in_range_model_ids"]))
    body = dict(proposal_kind="shooting_declaration", player_id=A, battle_round=1, unit_instance_id=UNIT,
                proposal_request_id=viewer + "-declare", source_decision_request_id=viewer + "-next",
                source_decision_result_id=viewer + "-unit-result", visibility_cache_key="visible",
                firing_deck_selection=None, declarations=shots)
    ids = dict(request_id=viewer + "-declare", result_id=viewer + "-answer")
    result = dict(ids, actor_id=A, decision_type="submit_shooting_declaration",
                  selected_option_id="submit_parameterized_payload", payload=body)
    record = dict(record_id=viewer + "-record-declaration", request=squad.ow.decision(view["pending_decision"]), result=result)
    ranged = dict(ids, player_id=A, active_player_id=A, phase="shooting", battle_round=1, unit_instance_id=UNIT)
    accepted = dict(TURN, **ids, phase_body_status="declaration_accepted", ineligible_unit_instance_ids=[],
                    unit_instance_id=UNIT, proposal_request_id=ids["request_id"], visibility_cache_key="visible",
                    attack_pools=pools, one_shot_weapon_use_records=[], ranged_attack_history_record=ranged)
    sequence = viewer + "-sequence"
    ctx = dict(sequence_id=sequence, attacker_player_id=A, attacking_unit_instance_id=UNIT,
               game_id=GAME, phase="shooting", battle_round=1)
    kind = "select_resolve_target_unit"
    identity = dict(request_id=viewer + "-target", actor_id=A, decision_type=kind)
    selected = dict(sequence_id=sequence, target_unit_instance_id=TARGET, submission_kind=kind)
    option = dict(option_id=viewer + "-resolve", payload=selected)
    choice = dict(identity, options=[option], payload=dict(ctx, submission_kind=kind, target_unit_instance_ids=[TARGET]))
    result = dict(identity, result_id=viewer + "-automatic", selected_option_id=option["option_id"], payload=selected)
    auto = dict(record_id=viewer + "-record-target", request=choice, result=result)
    evidence = {k: result[k] for k in ("request_id", "result_id", "decision_type", "selected_option_id")}
    kind = "select_attack_weapon_group"
    identity = dict(request_id=viewer + "-groups", actor_id=A, decision_type=kind)
    request = prior.group_request(viewer, identity, dict(ctx, submission_kind=kind),
                                  dict(selected, submission_kind=kind), shots, pools)
    request["interaction"].update(selected_entity_ids=[TARGET])
    request["payload"].update(target_unit_instance_id=TARGET)
    for option in request["options"]:
        group = option["payload"]["gathered_group"]
        group.update(target_unit_instance_id=TARGET)
        group["signature"].update(shooting_type=shooting_type, targeting_rule_ids=rules)
    kinds = ["decision_recorded", "shooting_declaration_accepted", "decision_requested", "decision_recorded",
             "attack_sequence_auto_selection_recorded", "decision_requested"]
    bodies = [record, accepted, choice, auto, evidence, squad.ow.decision(request)]
    events = [dict(event_type=kind, event_id=f"{viewer}-after-{i}", payload=deepcopy(body))
              for i, (kind, body) in enumerate(zip(kinds, bodies, strict=True))]
    return dict(deepcopy(view), pending_decision=request, pending_proposal=None), events


class NormalSquadTests(prior.SnapCase):
    assault = False
    shooting_type = "normal"
    prefix = "p5squad494-"
    variable = "WH_P5SQUAD494_DISPOSABLE_SESSION"

    def setUp(self):
        # Reuse the synthetic per-player HTTP responses and independent cursors.
        self.base, self.delta = {A: 90, B: 57}, {}
        self.stage = 0
        self.views, self.events = {}, {}
        for viewer in (A, B):
            views, decline = setup_views(viewer, self.shooting_type)
            end, events = history(viewer, views[-1], self.shooting_type)
            self.views[viewer] = [*views, end]
            self.events[viewer] = [[], decline, [{}], [{}], events]
        self.enterContext(patch.dict(squad.os.environ, {self.variable: SESSION}))
        self.enterContext(patch.object(squad.use, "prepare", side_effect=self.opening))
        self.projections = self.enterContext(patch.object(squad.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(squad.core, "request", side_effect=self.read))
        self.sent = self.enterContext(patch.object(squad.ow, "command", side_effect=self.advance))
        self.saved = json.loads(json.dumps(squad.prepare(assault=self.assault)))
        self.assertEqual(self.stage, 3)
        self.stage = 4
        self.reads.reset_mock()
        self.projections.reset_mock()

    def opening(self, *, advance=False):
        self.assertIs(advance, self.assault)
        baseline = {viewer: squad.use.before_use(SESSION, viewer)[0] for viewer in (A, B)}
        return dict(session_id=SESSION, version="49.4.0", build=squad.ow.BUILD, baseline=baseline)

    def advance(self, *args, **kwargs):
        self.stage += 1

    def verify(self):
        squad.verify(self.saved, assault=self.assault)

    def test_only_decline_select_unit_and_select_type_then_verify_reads_both_histories(self):
        self.verify()
        decline = dict(submission_kind="parameterized_payload", payload=dict(submission_kind="decline_stratagem_window"))
        self.assertEqual(self.sent.call_args_list, [
            call(SESSION, B, 57, decline, B + "-offer", prefix=self.prefix),
            call(SESSION, A, 99, dict(submission_kind="finite_option", option_id=UNIT), A + "-next", prefix=self.prefix),
            call(SESSION, A, 100, dict(submission_kind="finite_option", option_id=self.shooting_type), A + "-type", prefix=self.prefix),
        ])
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.assertNotIn("weapon_instance_id", json.dumps(self.saved))

    def test_wrong_profile_session_or_viewer_rejected_before_read(self):
        for change in (dict(version="49.3.0"), dict(build="wrong"), dict(session_id="session-p5owuse494-" + "b" * 32),
                       dict(baseline={A: self.saved["baseline"][B], B: self.saved["baseline"][A]})):
            with self.subTest(keys=list(change)), self.assertRaises(SystemExit):
                squad.verify(dict(self.saved, **change), assault=self.assault)
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_wrong_path_or_mode_never_echoed(self):
        for mode, path in (("--prepare", "private"), ("--verify", squad.core.LOCAL / "private.json"), ("--submit", "private")):
            with self.subTest(mode=mode), self.assertRaises(SystemExit) as caught:
                squad.main((["--assault"] if self.assault else []) + [mode, path])
            self.assertNotIn("private.json", str(caught.exception))
        self.projections.assert_not_called()

    def test_reject_incomplete_second_history(self):
        self.delta["has_more"] = True
        with self.assertRaises(SystemExit):
            self.verify()

    def test_reject_changed_cp_or_model_before_group_choice(self):
        end = self.views[B][-1]
        models = end["battlefield_view"]["authoritative"]["models_by_id"]
        for obj, change in ((end["public_command_point_ledgers"][1], dict(command_points=0)),
                            (models[SCOUTS[A][1]], dict(state="destroyed")),
                            (end["public_victory_point_ledgers"][0], dict(victory_points=1))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                self.verify()

    def test_reject_snap_context_or_stale_unit_selection(self):
        view = self.views[A][3]
        source = dict(source_decision_request_id=A + "-next", source_decision_result_id=A + "-unit-result")
        with patch.dict(view["pending_decision"]["payload"], request_context={"request_kind": "out_of_phase_shooting"}):
            with self.assertRaises(SystemExit):
                squad.declaration(view, source, shooting_type=self.shooting_type)
        with self.assertRaises(SystemExit):
            squad.declaration(view, dict(source, source_decision_result_id="stale"), shooting_type=self.shooting_type)

    def test_check_all_five_rifles_including_unchosen_and_unavailable(self):
        view = self.views[A][3]
        p = view["pending_proposal"]
        weapons, candidates = p["available_weapons"], p["target_candidates"]
        for obj, change in ((weapons[0], dict(weapon_instance_id=weapons[1]["weapon_instance_id"])),
                            (candidates[0], dict(target_visible_model_ids=SCOUTS[B][:2])),
                            (candidates[1], dict(violation_code="different")),
                            (candidates[2], dict(shooting_types=["snap"])),
                            (candidates[3], dict(observer_model_id=SCOUTS[A][3])),
                            (candidates[4], dict(target_in_range_model_ids=SCOUTS[B][:4]))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                squad.inventory(view, shooting_type=self.shooting_type)

    def test_reject_swapped_selection_order_or_foreign_copy(self):
        body = self.events[B][-1][0]["payload"]["result"]["payload"]
        shots = body["declarations"]
        foreign = dict(shots[0], weapon_instance_id=A + "-copy-1")
        for pair in (shots[::-1], [foreign, shots[1]], shots[:1], [shots[0], shots[0]]):
            with patch.dict(body, declarations=pair), self.assertRaises(SystemExit):
                self.verify()

    def test_reject_extra_answer_or_dice_and_duplicate_event(self):
        events = self.events[A][-1]
        for kind in ("decision_recorded", "dice_rolled"):
            with self.subTest(kind=kind), self.assertRaises(SystemExit):
                squad.check_history(events + [dict(event_type=kind)], self.saved["baseline"][A], self.views[A][-1],
                                    shooting_type=self.shooting_type)
        with patch.dict(events[1], event_id=events[0]["event_id"]), self.assertRaises(SystemExit):
            self.verify()

    def test_reject_wrong_attack_history_or_pool(self):
        accepted = self.events[B][-1][1]["payload"]
        pools = accepted["attack_pools"]
        for obj, change in ((accepted, dict(attack_pools=pools[::-1])),
                            (accepted["ranged_attack_history_record"], dict(phase="movement")),
                            (pools[0], dict(attacks=True)), (pools[1], dict(targeting_rule_ids=["core:snap-shooting"])),
                            (pools[1], dict(target_in_range_model_ids=pools[0]["target_in_range_model_ids"]))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                self.verify()

    def test_reject_wrong_automatic_target_or_attestation(self):
        events = self.events[A][-1]
        for i, change in ((2, dict(actor_id=B)), (3, dict(record_id=events[0]["payload"]["record_id"])),
                          (4, dict(selected_option_id="unrelated"))):
            with self.subTest(event=i), patch.dict(events[i]["payload"], change), self.assertRaises(SystemExit):
                self.verify()

    def test_reject_drift_even_when_projected_groups_match_event(self):
        request = self.views[B][-1]["pending_decision"]
        group = request["options"][0]["payload"]["gathered_group"]
        for obj, change in ((request["payload"], dict(sequence_id="unrelated")),
                            (group, dict(pool_indices=[True])), (group, dict(total_attacks=1)),
                            (group["contributions"][0], dict(weapon_instance_id="unrelated")),
                            (group["signature"], dict(shooting_type="snap")), (group["signature"], dict(hit_basis="hit_target:6"))):
            with self.subTest(keys=list(change)), patch.dict(obj, change):
                with patch.dict(self.events[B][-1][-1], payload=squad.ow.decision(request)), self.assertRaises(SystemExit):
                    self.verify()

    def test_reject_stale_or_wrong_group_descriptor(self):
        ui = self.views[A][-1]["pending_decision"]["interaction"]
        with patch.dict(ui, selected_entity_ids=[UNIT]), self.assertRaises(SystemExit):
            self.verify()


class AssaultSquadTests(NormalSquadTests):
    assault = True
    shooting_type = "assault"
    prefix = "p5assault494-"
    variable = "WH_P5ASSAULT494_DISPOSABLE_SESSION"

    def test_assault_mode_uses_its_own_receipt_and_session(self):
        env = {name: "synthetic" for name in squad.core.TOKENS.values()}
        with TemporaryDirectory() as folder, patch.dict(squad.os.environ, env), patch("builtins.print"):
            root = Path(folder).resolve()
            path = root / ("p5assault494-" + "1" * 32 + ".json")
            normal = root / ("p5squad494-" + "1" * 32 + ".json")
            with patch.object(squad.core, "LOCAL", root), patch.object(squad, "prepare", return_value=self.saved) as create:
                for args in (["--prepare", path], ["--assault", "--prepare", normal],
                             ["--assault", "--verify", normal], ["--assault", "--submit", path]):
                    with self.assertRaises(SystemExit):
                        squad.main(args)
                create.assert_not_called()
                squad.main(["--assault", "--prepare", path])
                with self.assertRaises(FileExistsError):
                    squad.main(["--assault", "--prepare", path])
                create.assert_called_once_with(assault=True)
                squad.main(["--assault", "--verify", path])
                self.assertEqual(self.sent.call_count, 3)

    def test_wrong_shooting_type_offer_stops_before_selecting(self):
        request = self.views[B][2]["pending_decision"]
        for obj, change in ((request, dict(actor_id=B)), (request, dict(options=request["options"] * 2)),
                            (request["payload"], dict(legal_shooting_types=["normal"])),
                            (request["options"][0], dict(option_id="normal")),
                            (request["options"][0]["payload"], dict(shooting_type="normal"))):
            with self.subTest(keys=list(change)), patch.dict(obj, change):
                self.stage = 0
                self.sent.reset_mock()
                with self.assertRaises(SystemExit):
                    squad.prepare(assault=True)
                self.assertEqual(self.sent.call_count, 2)

    def test_assault_on_issued_eligible_rifles_and_profiles(self):
        view = self.views[A][3]
        p = view["pending_proposal"]
        c = p["target_candidates"][4]
        weapon = p["available_weapons"][1]
        profile = weapon["weapon_profile"]
        for types in ([], ["normal"], ["assault", "normal"]):
            with patch.dict(c, shooting_types=types), self.assertRaises(SystemExit):
                squad.inventory(view, shooting_type="assault")
        with patch.dict(c, targeting_rule_ids=["weapon-ability:assault"]), self.assertRaises(SystemExit):
            squad.inventory(view, shooting_type="assault")
        bound = c["weapon_ability_selection_context"]["target_profiles"][0]["weapon_profile"]
        with patch.dict(profile, keywords=["Rapid Fire"]), patch.dict(bound, keywords=["Rapid Fire"]):
            with self.assertRaises(SystemExit):
                squad.inventory(view, shooting_type="assault")

    def test_assault_rule_required_on_both_accepted_pools_and_groups(self):
        with self.assertRaises(SystemExit):
            squad.verify(self.saved)
        for viewer in (A, B):
            events = self.events[viewer][-1]
            for pool in events[1]["payload"]["attack_pools"]:
                for change in (dict(shooting_type="normal"), dict(targeting_rule_ids=[]),
                               dict(targeting_rule_ids=["weapon-ability:assault"] * 2)):
                    with self.subTest(viewer=viewer, keys=list(change)), patch.dict(pool, change), self.assertRaises(SystemExit):
                        self.verify()
            request = self.views[viewer][-1]["pending_decision"]
            for option in request["options"]:
                signature = option["payload"]["gathered_group"]["signature"]
                with patch.dict(signature, targeting_rule_ids=[]), patch.dict(events[-1], payload=squad.ow.decision(request)):
                    with self.assertRaises(SystemExit):
                        self.verify()
