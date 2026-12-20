"""Synthetic Snap Shooting histories. All setup, transport and commands stay offline."""

import importlib.util
import json
import runpy
import unittest
from contextlib import ExitStack
from copy import deepcopy
from itertools import permutations
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch
from urllib.parse import urlencode

spec = importlib.util.spec_from_file_location("prepare_p5_snap494", Path(__file__).with_name("prepare_p5_snap494.py"))
snap = importlib.util.module_from_spec(spec)
spec.loader.exec_module(snap)
prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p5_ow_use494.py"))))
A, B, GAME, SESSION = prior.A, prior.B, prior.GAME, prior.SESSION
SHOOTER, TARGET = prior.UNITS[B], prior.UNITS[A]
SCOUTS = prior.SCOUTS
SUBMIT = "submit_parameterized_payload"


def numeric(characteristic, value):
    return dict(characteristic=characteristic, value_kind="numeric", base=value, raw=value, final=value,
                applied_modifier_ids=[])


PROFILE = dict(profile_id="core-bolt-rifle:standard", name="Core bolt rifle", source_ids=[],
               attack_profile=dict(fixed_attacks=2, dice_expression=None), range_profile=dict(kind="distance", distance_inches=24),
               skill=numeric("ballistic_skill", 3), strength=numeric("strength", 4),
               armor_penetration=numeric("armor_penetration", -1), damage_profile=dict(fixed_damage=1, dice_expression=None),
               keywords=["Assault", "Rapid Fire"], abilities=[
                   dict(ability_id="rapid-fire:1", ability_kind="rapid_fire", name="Rapid Fire 1", condition=None,
                        parameters=[dict(name="value", value=1)], target_keywords=[], timing="attack_sequence")])


def matrix(viewer, *, grouped=False):
    before, view, activation = prior.fixture(viewer)
    request, p = view["pending_decision"], view["pending_proposal"]
    schema = "proposal-payload.schema.json#/$defs/shooting_declaration"
    limits = dict(candidate_option_ids=[SUBMIT], entity_kinds=["attacking_model", "weapon_instance", "target_unit"],
                  maximum_selections=None, minimum_selections=None, proposal_schema_ref=schema,
                  submission_schema_ref="parameterized-submission.schema.json")
    variant = dict(variant_id="shooting_declaration", interaction_kind="weapon_allocation_matrix", proposal_schema_ref=schema,
                   required_inputs=["weapon_allocations", "target_allocations"])
    request["interaction"].update(constraints=limits, submission_variants=[variant])
    p.update(firing_deck_value=None, shooting_weapon_selection_limits=[])
    for i, (v, r) in enumerate(((5, 4), (5, 2), (0, 0), (2, 4), (3, 2))):
        w, c = p["available_weapons"][i], p["target_candidates"][i]
        key, model = f"{viewer}-copy-{i}", w["model_instance_id"]
        w.update(weapon_instance_id=key, wargear_id="core-bolt-rifle", weapon_profile=deepcopy(PROFILE))
        target = dict(target_unit_instance_id=TARGET, weapon_profile=deepcopy(PROFILE))
        context = dict(weapon_instance_id=key, source_request_id=p["request_id"], target_profiles=[target])
        records = [dict(target_model_id=m, model_visible=j < v, model_fully_visible=False) for j, m in enumerate(SCOUTS[A])]
        los = dict(observer_model_id=model, unit_visible=True, unit_fully_visible=False, target_model_ids=SCOUTS[A][:],
                   visible_model_ids=SCOUTS[A][:v], fully_visible_model_ids=[], model_records=records,
                   ruleset_descriptor_hash=p["ruleset_descriptor_hash"], los_cache_key=p["visibility_cache_key"])
        c.update(weapon_instance_id=key, is_legal=bool(v), violation_code=None if v else "out_of_range",
                 observer_model_id=model if v else None, shooting_types=["snap"] if v else [], hit_roll_modifier=0,
                 targeting_rule_ids=[],
                 weapon_ability_selection_context=context, line_of_sight_witness=los if v else None,
                 target_visible_model_ids=SCOUTS[A][:v], target_in_range_model_ids=SCOUTS[A][:r])
    if grouped:
        # Neither the candidate order nor A's weapon order is B's projection order.
        order = (0, 3, 1, 2, 4) if viewer == A else (4, 2, 1, 3, 0)
        p["available_weapons"] = [p["available_weapons"][i] for i in order]
        p["target_candidates"] = [p["target_candidates"][i] for i in (3, 4, 0, 1, 2)]
    request["payload"]["proposal_request"] = deepcopy(p)
    activation[5]["payload"] = deepcopy(snap.ow.decision(request))
    return before, view, activation


def group_request(viewer, identity, context, selected, shots, pools):
    # Literal wire strings keep this synthetic offer independent of the verifier.
    strength = ('{"applied_modifier_ids":[],"base":4,"characteristic":"strength",'
                '"final":4,"raw":4,"value_kind":"numeric"}')
    penetration = ('{"applied_modifier_ids":[],"base":-1,"characteristic":"armor_penetration",'
                   '"final":-1,"raw":-1,"value_kind":"numeric"}')
    rapid_fire = ('ability:{"ability_id":"rapid-fire:1","ability_kind":"rapid_fire","condition":null,"name":"Rapid Fire 1",'
                  '"parameters":[{"name":"value","value":1}],"target_keywords":[],"timing":"attack_sequence"}')
    options = []
    for index in ((1, 3, 2, 0) if viewer == A else (2, 0, 3, 1)):
        if index >= len(pools):
            continue
        pool = pools[index]
        key = f"{viewer}-weapon-group-{index}"
        contribution = dict(shots[index], pool_index=index, attacks=2)
        del contribution["shooting_type"], contribution["selected_weapon_ability_ids"]
        signature = dict(attacker_model_instance_id=pool["attacker_model_instance_id"],
                         target_visible_model_ids=pool["target_visible_model_ids"],
                         target_in_range_model_ids=pool["target_in_range_model_ids"],
                         hit_basis="hit_target:3", hit_roll_modifier=0, wound_roll_modifiers=[],
                         strength=strength, armor_penetration=penetration, damage='{"dice_expression":null,"fixed_damage":1}',
                         weapon_rule_tokens=[rapid_fire, "keyword:Assault", "keyword:Rapid Fire"],
                         shooting_type="snap", targeting_rule_ids=["core:fire-overwatch", "core:snap-shooting"],
                         firing_deck_source_unit_instance_id=None, firing_deck_source_model_instance_id=None)
        group = dict(group_id=key, target_unit_instance_id=TARGET, target_has_character=False, signature=signature,
                     contributions=[contribution], total_attacks=2, pool_indices=[index])
        options.append(dict(option_id=key, label=key, payload=dict(selected, gathered_group=group)))
    ids = [option["option_id"] for option in options]
    limits = dict(candidate_option_ids=ids, entity_kinds=["weapon_group"], minimum_selections=None, maximum_selections=None,
                  exact_model_count=None, maximum_distance_in=None, minimum_enemy_distance_in=None, placement_kinds=[],
                  may_enter_engagement_range=None, must_preserve_coherency=None,
                  proposal_schema_ref=None, submission_schema_ref="finite-submission.schema.json")
    variant = dict(variant_id="finite_option", interaction_kind="weapon_allocation_matrix", proposal_schema_ref=None,
                   required_inputs=["weapon_allocations", "target_allocations"], display_label="Submit Allocations")
    ui = dict(schema_version="interaction-descriptor-v2-variants", submission_kind="finite", proposal_kind=None,
              interaction_kind="weapon_allocation_matrix", required_inputs=["weapon_allocations", "target_allocations"],
              display_hints=dict(confirm_label="Submit Allocations", decline_label=None),
              constraints=limits, selected_entity_ids=[TARGET], submission_variants=[variant])
    return dict(identity, payload=dict(context, target_unit_instance_id=TARGET, group_ids=ids),
                options=deepcopy(options), is_parameterized=False, interaction=deepcopy(ui),
                schema_version="decision-request-view-v6-viewer-identities")


def history(viewer, view, activation, *, interrupted=False, grouped=False, copies=(4, 1, 3, 0)):
    # Build the submitted body independently from the verifier.
    proposal = view["pending_proposal"]
    issued = snap.ow.decision(view["pending_decision"])
    candidates = {c["weapon_instance_id"]: c for c in proposal["target_candidates"]}
    shots, pools = [], []
    # The default follows B's projected order. Short volleys supply their own
    # explicit order. Every case uses each viewer's own IDs.
    for i in (copies if grouped else (0,)):
        key = f"{viewer}-copy-{i}"
        c = candidates[key]
        shot = dict(weapon_instance_id=key, attacker_model_instance_id=SCOUTS[B][i],
                    weapon_profile_id="core-bolt-rifle:standard", wargear_id="core-bolt-rifle", target_unit_instance_id=TARGET,
                    shooting_type="snap", selected_weapon_ability_ids=[], firing_deck_source_unit_instance_id=None,
                    firing_deck_source_model_instance_id=None)
        shots.append(shot)
        pools.append(dict(shot, attacks=2, targeting_rule_ids=["core:fire-overwatch", "core:snap-shooting"],
                          weapon_selection_context=c["weapon_ability_selection_context"],
                          target_visible_model_ids=c["target_visible_model_ids"], target_in_range_model_ids=c["target_in_range_model_ids"],
                          weapon_profile=PROFILE, hit_roll_modifier=0))
    body = dict(proposal_kind="shooting_declaration", player_id=B, battle_round=1, unit_instance_id=SHOOTER,
                proposal_request_id=viewer + "-declare", source_decision_request_id=viewer + "-offer",
                source_decision_result_id=viewer + "-result", visibility_cache_key="visible",
                firing_deck_selection=None, declarations=shots)
    ids = dict(request_id=viewer + "-declare", result_id=viewer + "-shot")
    result = dict(ids, actor_id=B, decision_type="submit_shooting_declaration", selected_option_id=SUBMIT, payload=body)
    record = dict(record_id=viewer + "-declaration", request=issued, result=result)
    sequence = viewer + "-sequence"
    ranged = dict(ids, player_id=B, active_player_id=A, phase="movement", battle_round=1, unit_instance_id=SHOOTER)
    source = dict(game_id=GAME, player_id=B, parent_phase="movement", source_rule_id="core:fire-overwatch", battle_round=1)
    accepted = dict(source, **ids, unit_instance_id=SHOOTER, proposal_request_id=ids["request_id"], visibility_cache_key="visible",
                    attack_sequence_id=sequence, attack_pools=pools, one_shot_weapon_use_records=[], ranged_attack_history_record=ranged)
    events = []

    def emit(kind, payload):
        events.append(dict(event_type=kind, payload=deepcopy(payload), event_id=f"{viewer}-after-{len(events)}"))

    emit("decision_recorded", record)
    emit("out_of_phase_shooting_declaration_accepted", accepted)
    attack = dict(sequence_id=sequence, attacker_player_id=B, attacking_unit_instance_id=SHOOTER)
    for kind, key in (("select_resolve_target_unit", "target"), ("select_attack_weapon_group", "group")):
        identity = dict(request_id=viewer + "-" + key, actor_id=B, decision_type=kind)
        ctx = dict(attack, game_id=GAME, phase="shooting", battle_round=1, submission_kind=kind)
        selected = dict(submission_kind=kind, sequence_id=sequence, target_unit_instance_id=TARGET)
        if key == "target":
            ctx.update(target_unit_instance_ids=[TARGET])
        elif grouped:
            request = group_request(viewer, identity, ctx, selected, shots, pools)
            emit("decision_requested", snap.ow.decision(request))
            emit("reaction_window_continued", dict(activation[-1]["payload"], decision_record=record,
                                                   next_request_id=request["request_id"]))
            end = dict(deepcopy(view), pending_decision=request, pending_proposal=None, projection_state_hash="d" * 64)
            return end, events
        else:
            ctx.update(group_ids=[key], target_unit_instance_id=TARGET)
            contribution = dict(shots[0], pool_index=0, attacks=2)
            del contribution["shooting_type"], contribution["selected_weapon_ability_ids"]
            selected.update(gathered_group=dict(target_unit_instance_id=TARGET, group_id=key, pool_indices=[0],
                                                total_attacks=2, contributions=[contribution]))
        choice = dict(identity, options=[dict(option_id=key, payload=selected)], payload=ctx)
        selected_result = dict(identity, result_id=viewer + "-" + key + "-auto", selected_option_id=key, payload=selected)
        emit("decision_requested", choice)
        emit("decision_recorded", dict(record_id=viewer + "-record-" + key, request=choice, result=selected_result))
        emit("attack_sequence_auto_selection_recorded", {k: selected_result[k] for k in (
            "request_id", "result_id", "decision_type", "selected_option_id")})
    hits = []
    for i, face in enumerate((6 if interrupted else 1, 2)):
        die = dict(roll_id=f"{viewer}-hit-{i}", total=face, values=[face], source="rng",
                   spec=dict(actor_id=B, roll_type="attack_sequence.hit"))
        emit("dice_rolled", die)
        hit = dict(weapon_profile_id="core-bolt-rifle:standard", successful=interrupted and i == 0,
                   roll_state=dict(original_result=die))
        hits.append(dict(step="hit", pool_index=0, attack_index=i, sequence_id=sequence,
                         attack_context_id=f"{viewer}-attack-{i}", payload=hit))
    for step in hits:
        emit("attack_sequence_step", step)
    resume = dict(activation[-1]["payload"], decision_record=record)
    del resume["next_request_id"]
    if interrupted:
        emit("dice_rolled", dict(roll_id=viewer + "-wound", spec=dict(actor_id=B, roll_type="attack_sequence.wound"),
                                 total=5, values=[5], source="rng"))
        emit("attack_sequence_step", dict(hits[0], step="wound", payload=dict(successful=True)))
        request = dict(actor_id=A, decision_type="select_damage_allocation_model", request_id=viewer + "-allocate",
                       is_parameterized=False, schema_version="decision-request-view-v6-viewer-identities",
                       options=[dict(option_id=m) for m in SCOUTS[A]], payload=dict(legal_model_ids=SCOUTS[A][:]))
        emit("decision_requested", snap.ow.decision(request))
        emit("reaction_window_continued", dict(resume, next_request_id=request["request_id"]))
    else:
        emit("attack_sequence_models_attacked", dict(game_id=GAME, active_player_id=A, phase="movement", battle_round=1,
                                                     sequence_id=sequence, attack_phase="shooting",
                                                     attacking_unit_instance_id=SHOOTER, model_instance_ids=[SCOUTS[B][0]]))
        request = shooting(viewer, emit, attack, resume)
    end = dict(deepcopy(view), current_battle_phase="movement" if interrupted else "shooting",
               pending_decision=request, pending_proposal=None, projection_state_hash="d" * 64)
    return end, events


def shooting(viewer, emit, attack, resume):
    _, end, events = prior.prior.fixture(viewer)
    request = end["pending_decision"]
    request["payload"]["game_id"] = GAME
    emit("attack_sequence_completed", attack)
    emit("out_of_phase_shooting_completed", dict(game_id=GAME, player_id=B, parent_phase="movement",
                                                 source_rule_id="core:fire-overwatch", battle_round=1,
                                                 selected_unit_instance_id=SHOOTER, removed_grant_effects=[]))
    emit("reaction_window_resolved", resume)
    emit("reaction_parent_resumed", resume)
    for e in events[4:-1]:
        emit(e["event_type"], dict(e["payload"], game_id=GAME))
    emit("decision_requested", snap.ow.decision(request))
    return request


class SnapCase(unittest.TestCase):
    grouped = False

    def setUp(self):
        self.base = {A: 88, B: 61}
        self.stage = 0
        self.views, self.events = {}, {}
        for viewer in (A, B):
            before, view, activation = matrix(viewer, grouped=self.grouped)
            end, events = history(viewer, view, activation, grouped=self.grouped)
            self.views[viewer] = [before, view, end]
            self.events[viewer] = [[], activation, events]
        self.delta = {}
        variable = "WH_P5VOLLEY494_DISPOSABLE_SESSION" if self.grouped else "WH_P5SNAP494_DISPOSABLE_SESSION"
        self.enterContext(patch.dict(snap.os.environ, {variable: SESSION}))
        self.enterContext(patch.object(snap.use, "start", return_value=SESSION))
        self.projections = self.enterContext(patch.object(snap.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(snap.core, "request", side_effect=self.read))
        self.sent = self.enterContext(patch.object(snap.ow, "command", side_effect=self.activate))
        self.saved = json.loads(json.dumps(snap.prepare(grouped=self.grouped)))
        self.stage = 2
        self.reads.reset_mock()
        self.projections.reset_mock()

    def activate(self, *args, **kwargs):
        self.assertEqual(self.stage, 0)
        self.stage = 1

    def projection(self, session, viewer):
        self.assertEqual(session, SESSION)
        revision = self.base[viewer] + sum(len(events) for events in self.events[viewer][:self.stage + 1])
        return revision, self.views[viewer][self.stage]

    def read(self, viewer, path):
        revision, view = self.projection(SESSION, viewer)
        if path == "/sessions/" + SESSION:
            request = view["pending_decision"]
            status = dict(status_kind="waiting_for_decision", stage="battle", actor_id=request["actor_id"],
                          pending_request_id=request["request_id"], decision_type=request["decision_type"])
            return dict(prior.metadata(viewer, revision), lifecycle_status=status, terminal_reason=None,
                        projection_state_hash=view["projection_state_hash"])
        current = self.events[viewer][self.stage]
        old = revision - len(current)
        cursor = f"{viewer}-{old}"
        self.assertEqual(path, f"/sessions/{SESSION}/events?" + urlencode(dict(cursor=cursor, limit=500)))
        events = [dict(e, sequence_number=i) for i, e in enumerate(current, old + 1)]
        delta = dict(schema_version="event-delta-v6-viewer-identities", session_id=SESSION, game_id=GAME,
                     visibility_role="player", supplied_cursor=cursor, from_revision=old, to_revision=revision,
                     projection_state_hash=view["projection_state_hash"], has_more=False, resync_required=False, events=events)
        return dict(delta, **self.delta) if viewer == B else delta


class SnapTests(SnapCase):
    def interrupt(self, viewer):
        end, events = history(viewer, self.views[viewer][1], self.events[viewer][1], interrupted=True)
        self.views[viewer][2], self.events[viewer][2] = end, events

    def test_prepare_only_activates_and_verify_only_reads(self):
        snap.verify(self.saved)
        self.sent.assert_called_once()
        sent = self.sent.call_args.args
        self.assertEqual(sent[:3], (SESSION, B, 61))
        self.assertEqual(sent[4], B + "-offer")
        self.assertEqual(sent[3]["payload"]["proposal"]["target_binding"]["target_unit_instance_id"], SHOOTER)
        self.assertEqual([call.args[0] for call in self.reads.call_args_list], [A, A, B, B])
        for viewer, row in self.saved["baseline"].items():
            self.assertEqual(row["request"], viewer + "-declare")
            self.assertEqual(row["revision"], self.base[viewer] + 9)
        self.assertNotIn("weapon_instance_id", json.dumps(self.saved))

    def test_pending_allocation_after_hit_is_not_answered(self):
        for viewer in (A, B):
            self.interrupt(viewer)
        snap.verify(self.saved)
        self.sent.assert_called_once()

    def test_reject_foreign_receipts_before_reads(self):
        for change in (dict(session_id=prior.prior.SESSION), dict(session_id="session-p5owuse494-" + "b" * 32),
                       dict(version="49.3.0"), dict(build="other"), dict(baseline={A: self.saved["baseline"][B],
                                                                                 B: self.saved["baseline"][A]})):
            with self.subTest(keys=list(change)), self.assertRaises(SystemExit):
                snap.verify(dict(self.saved, **change))
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_reject_wrong_paths_and_modes_without_echoing_arguments(self):
        name = "p5snap494-" + "a" * 32 + ".json"
        for mode, path in (("--prepare", name), ("--verify", snap.core.ROOT / name),
                           ("--verify", snap.core.LOCAL / "other.json"), ("--unknown", "private-argument")):
            with self.subTest(mode=mode), self.assertRaises(SystemExit) as stopped:
                snap.main([mode, str(path)])
            self.assertNotIn(str(path), str(stopped.exception))
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_reject_inconsistent_view_or_follow_up(self):
        view = self.views[B][2]
        for obj, change in ((view, dict(viewer_player_id=A)), (view, dict(game_id="other")),
                            (view, dict(public_stratagem_use_records=[])), (view, dict(public_command_point_ledgers=[])),
                            (view["pending_decision"], dict(request_id=A + "-next"))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                snap.verify(self.saved)
        self.interrupt(B)
        with self.assertRaises(SystemExit):
            snap.verify(self.saved)

    def test_same_rifle_after_reordering_copies_and_candidates(self):
        for viewer in (A, B):
            view = deepcopy(self.views[viewer][1])
            expected = snap.expected_declaration(view)
            proposal = view["pending_proposal"]
            proposal["available_weapons"].reverse()
            choices = proposal["target_candidates"]
            choices.append(choices.pop(0))
            self.assertEqual(snap.expected_declaration(view), expected)

    def test_reject_bad_rifle_inventory_or_sight(self):
        view = self.views[B][1]
        p = view["pending_proposal"]
        c = p["target_candidates"]
        for obj, change in ((p, dict(firing_deck_value=1)), (p["available_weapons"][0], dict(model_instance_id=SCOUTS[B][1])),
                            (c[0], dict(target_in_range_model_ids=SCOUTS[A][:2])), (c[1], dict(shooting_types=["normal"])),
                            (c[2], dict(violation_code="not_visible")), (c[3], dict(target_visible_model_ids=[SCOUTS[A][0]] * 2)),
                            (c[4]["line_of_sight_witness"], dict(los_cache_key="stale"))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                snap.expected_declaration(view)

    def test_reject_wrong_shot_or_pool(self):
        record, accepted = [e["payload"] for e in self.events[B][2][:2]]
        result = record["result"]
        body, pool = result["payload"], accepted["attack_pools"][0]
        shot = body["declarations"][0]
        for obj, change in ((record["request"], dict(request_id=A + "-declare")), (result, dict(actor_id=A)),
                            (body, dict(source_decision_result_id=A + "-result")), (body, dict(declarations=[])),
                            (shot, dict(attacker_model_instance_id=SCOUTS[B][1])), (shot, dict(weapon_instance_id=B + "-copy-1")),
                            (shot, dict(shooting_type="normal")), (shot, dict(target_unit_instance_id=SHOOTER)),
                            (accepted, dict(result_id=A + "-shot")), (accepted, dict(source_rule_id="other")),
                            (accepted, dict(attack_pools=[pool, pool])), (accepted["ranged_attack_history_record"], dict(player_id=A)),
                            (pool, dict(attacks=True)), (pool, dict(weapon_instance_id=B + "-copy-1")),
                            (pool, dict(targeting_rule_ids=["core:snap-shooting"])), (pool, dict(weapon_selection_context={})),
                            (pool, dict(target_visible_model_ids=SCOUTS[A][:3])), (pool, dict(target_in_range_model_ids=SCOUTS[A]))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                snap.verify(self.saved)

    def test_reject_wrong_automatic_or_completed_history(self):
        events = self.events[A][2]
        for obj, change in ((events[2]["payload"]["payload"], dict(sequence_id="another")),
                            (events[4]["payload"], dict(selected_option_id="other")),
                            (events[6]["payload"]["result"], dict(actor_id=A)),
                            (events[7], dict(event_id=events[5]["event_id"])),
                            (events[10]["payload"], dict(pool_index=1)),
                            (events[12]["payload"], dict(model_instance_ids=[SCOUTS[B][1]])),
                            (events[15]["payload"], dict(reaction_window={})),
                            (events[18]["payload"], dict(next_phase="charge")),
                            (events[-1]["payload"], dict(actor_id=B))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                snap.verify(self.saved)

    def test_reject_duplicate_or_missing_events_and_extra_answer(self):
        events = self.events[B][2]
        extra_answer = dict(event_id="extra", event_type="decision_recorded", payload=dict(request=events[-1]["payload"]))
        for changed in (events[:-1], events[:1] + events[2:], events[:6] + events[7:], events[:9] + events[10:],
                        events[:13] + events[14:], events + [dict(events[1], event_id="extra")], events + [extra_answer]):
            self.events[B][2] = changed
            with self.subTest(size=len(changed)), self.assertRaises(SystemExit):
                snap.verify(self.saved)

    def test_reject_incomplete_event_deltas(self):
        for change in (dict(has_more=True), dict(resync_required=True), dict(visibility_role="administrator"),
                       dict(supplied_cursor=A + "-97"), dict(from_revision=0), dict(to_revision=1),
                       dict(events=[]), dict(projection_state_hash="e" * 64)):
            with self.subTest(keys=list(change)), patch.dict(self.delta, change), self.assertRaises(SystemExit):
                snap.verify(self.saved)


class VolleyTests(SnapCase):
    grouped = True

    def test_four_rifles_follow_b_inventory_with_independent_viewer_aliases(self):
        snap.verify(self.saved, grouped=True)
        self.sent.assert_called_once()
        self.assertEqual(self.sent.call_args.kwargs["prefix"], "p5volley494-")
        self.assertEqual([call.args[0] for call in self.reads.call_args_list], [A, A, B, B])
        self.assertNotIn("weapon_instance_id", json.dumps(self.saved))
        for viewer in (A, B):
            row = self.saved["baseline"][viewer]
            self.assertEqual(row["revision"], self.base[viewer] + 9)
            body = self.events[viewer][2][0]["payload"]["result"]["payload"]
            self.assertEqual([s["weapon_instance_id"] for s in body["declarations"]],
                             [f"{viewer}-copy-{i}" for i in (4, 1, 3, 0)])
            self.assertEqual(snap.digest(body), row["expected"])

    def test_cli_verification_reads_private_receipt_and_reports_only_success(self):
        receipt = json.dumps(self.saved).encode()
        local = SimpleNamespace()
        local.resolve = lambda: local
        path = SimpleNamespace(name="p5volley494-" + "a" * 32 + ".json", parent=local,
                               is_absolute=lambda: True, is_file=lambda: True, read_bytes=lambda: receipt,
                               stat=lambda: SimpleNamespace(st_size=len(receipt)))
        path.resolve = lambda: path
        self.enterContext(patch.object(snap, "Path", return_value=path))
        self.enterContext(patch.object(snap.core, "LOCAL", local))
        self.enterContext(patch.object(snap.core, "TOKENS", {A: "FAKE_A", B: "FAKE_B"}))
        self.enterContext(patch.object(snap.os, "environ", {"FAKE_A": "a", "FAKE_B": "b"}))
        output = self.enterContext(patch("builtins.print"))
        snap.main(["--verify-group", "private-argument"])
        output.assert_called_once()
        message = output.call_args.args[0]
        self.assertTrue(message.startswith("PASS"))
        self.assertNotIn(SESSION, message)
        self.assertNotIn(path.name, message)
        self.sent.assert_called_once()

    def test_every_inventory_permutation_uses_the_same_bearers_in_b_order(self):
        acting = deepcopy(self.views[B][1])
        proposal = acting["pending_proposal"]
        for weapons in permutations(proposal["available_weapons"]):
            proposal["available_weapons"] = list(weapons)
            expected = [w["model_instance_id"] for w in weapons if w["model_instance_id"] != SCOUTS[B][2]]
            order = snap.volley_order(acting)
            for view in (acting, self.views[A][1]):
                declarations = snap.expected_declaration(view, order)["declarations"]
                self.assertEqual([shot["attacker_model_instance_id"] for shot in declarations], expected)

    def test_wrong_mode_session_and_prefix_stop_before_reads(self):
        with self.assertRaises(SystemExit):
            snap.verify(self.saved)
        with patch.dict(snap.os.environ, WH_P5VOLLEY494_DISPOSABLE_SESSION="other"), self.assertRaises(SystemExit):
            snap.verify(self.saved, grouped=True)
        for mode, prefix in (("--verify", "p5volley494-"), ("--prepare-group", "p5snap494-")):
            path = snap.core.LOCAL / (prefix + "a" * 32 + ".json")
            with self.subTest(mode=mode), self.assertRaises(SystemExit) as stopped:
                snap.main([mode, str(path)])
            self.assertNotIn(str(path), str(stopped.exception))
        self.projections.assert_not_called()
        self.reads.assert_not_called()
        self.sent.assert_called_once()

    def test_no_missing_reordered_duplicate_or_later_events(self):
        events = self.events[B][2]
        changed = [events[:i] + events[i + 1:] for i in range(len(events))]
        changed.append(events[:2] + [events[3], events[2]] + events[4:])
        for kind in ("decision_recorded", "out_of_phase_shooting_declaration_accepted", "dice_rolled",
                     "attack_sequence_step", "attack_sequence_auto_selection_recorded"):
            changed.append(events + [dict(event_id="extra", event_type=kind, payload={})])
        for replacement in changed:
            self.events[B][2] = replacement
            with self.subTest(kinds=[e["event_type"] for e in replacement]), self.assertRaises(SystemExit):
                snap.verify(self.saved, grouped=True)
        self.sent.assert_called_once()

    def test_no_missing_reordered_or_ineligible_shots_or_pools(self):
        for viewer in (A, B):
            record, accepted = (e["payload"] for e in self.events[viewer][2][:2])
            body = record["result"]["payload"]
            shots, pools = body["declarations"], accepted["attack_pools"]
            for obj, change in ((body, dict(declarations=shots[:3])), (body, dict(declarations=shots[::-1])),
                                (body, dict(declarations=shots[:3] + shots[:1])),
                                (shots[3], dict(weapon_instance_id=viewer + "-copy-2")),
                                (shots[2], dict(shooting_type="normal")), (accepted, dict(attack_pools=pools[::-1])),
                                (accepted, dict(attack_pools=pools[:3])), (accepted, dict(attack_pools=pools[:3] + pools[:1])),
                                (pools[1], dict(weapon_selection_context=pools[2]["weapon_selection_context"])),
                                (pools[2], dict(target_visible_model_ids=SCOUTS[A][:3])),
                                (pools[3], dict(hit_roll_modifier=False)), (pools[1], dict(attacks=1)),
                                (pools[2], dict(targeting_rule_ids=pools[2]["targeting_rule_ids"] + ["other"]))):
                with self.subTest(viewer=viewer, change=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                    snap.verify(self.saved, grouped=True)

    def test_wrong_view_automatic_selection_or_continuation(self):
        events = self.events[A][2]
        record, accepted, target, auto, evidence, offered, resumed = (e["payload"] for e in events)
        view = self.views[A][2]
        for obj, change in ((view, dict(current_battle_phase="shooting")), (view, dict(active_player_id=B)),
                            (view, dict(pending_proposal={})), (view, dict(public_command_point_ledgers=[])),
                            (view["battlefield_view"]["authoritative"], dict(models_by_id={})),
                            (accepted, dict(attack_sequence_id=B + "-sequence")), (target["payload"], dict(phase="movement")),
                            (auto, dict(record_id=record["record_id"])), (auto["result"], dict(actor_id=A)),
                            (evidence, dict(selected_option_id="other")), (offered, dict(request_id=B + "-group")),
                            (resumed, dict(decision_record=auto)), (resumed, dict(reaction_window={})),
                            (resumed, dict(next_request_id=B + "-group")), (events[-1], dict(event_id=events[0]["event_id"]))):
            with self.subTest(change=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                snap.verify(self.saved, grouped=True)

    def test_self_consistent_but_wrong_group_evidence(self):
        request = self.views[B][2]["pending_decision"]
        ctx, ui = request["payload"], request["interaction"]
        options = request["options"]
        selection = options[0]["payload"]
        group = selection["gathered_group"]
        contribution = group["contributions"][0]
        signature = group["signature"]
        for obj, change in ((request, dict(actor_id=A)), (request, dict(is_parameterized=True)),
                            (request, dict(decision_type="select_resolve_target_unit")),
                            (ctx, dict(phase="movement")), (ctx, dict(attacker_player_id=A)), (ctx, dict(battle_round=True)),
                            (ctx, dict(attacking_unit_instance_id=TARGET)), (ctx, dict(target_unit_instance_id=SHOOTER)),
                            (ctx, dict(sequence_id=A + "-sequence")), (ctx, dict(group_ids=ctx["group_ids"][::-1])),
                            (ui, dict(submission_kind="parameterized")), (ui, dict(selected_entity_ids=[SHOOTER])),
                            (ui["constraints"], dict(candidate_option_ids=ctx["group_ids"][:3])),
                            (ui["submission_variants"][0], dict(variant_id="shooting_declaration")),
                            (options[0], dict(option_id=options[1]["option_id"])), (options[0], dict(label="other")),
                            (selection, dict(sequence_id="other")), (selection, dict(target_unit_instance_id=SHOOTER)),
                            (group, dict(group_id=options[1]["option_id"])), (group, dict(pool_indices=[True])),
                            (group, dict(pool_indices=[2, 3])), (group, dict(pool_indices=[4])), (group, dict(total_attacks=8)),
                            (group, dict(native_snapshots=[])), (group, dict(contributions=[contribution, contribution])),
                            (contribution, dict(pool_index=1)), (contribution, dict(attacks=True)),
                            (contribution, dict(weapon_instance_id=A + "-copy-3")),
                            (signature, dict(shooting_type="normal")), (signature, dict(attacker_model_instance_id=SCOUTS[B][0])),
                            (signature, dict(target_in_range_model_ids=[])), (signature, dict(targeting_rule_ids=[]))):
            # Give the event and projection the same forgery so equality alone cannot pass.
            with self.subTest(change=list(change)), patch.dict(obj, change):
                with patch.dict(self.events[B][2][5], payload=deepcopy(snap.ow.decision(request))), self.assertRaises(SystemExit):
                    snap.verify(self.saved, grouped=True)

    def reject_matching_corruption(self, fields, changes, reason):
        # Forge the same field in both projections and both recorded offers.
        # Each viewer keeps their own ordering and aliases for all other fields.
        for viewer in (A, B):
            self.assertEqual(set(fields[viewer]), set(changes))
        for key, value in dict(changes, unexpected=True).items():
            for omit in ((False, True) if key in changes else (False,)):
                with self.subTest(key=key, omit=omit), ExitStack() as edits:
                    for viewer in (A, B):
                        target = fields[viewer]
                        edits.enter_context(patch.dict(target))
                        if omit:
                            del target[key]
                        else:
                            target[key] = value
                        request = self.views[viewer][2]["pending_decision"]
                        edits.enter_context(patch.dict(self.events[viewer][2][5], payload=deepcopy(snap.ow.decision(request))))
                    with self.assertRaisesRegex(SystemExit, reason):
                        snap.verify(self.saved, grouped=True)

    def test_cover_is_per_pool_and_only_the_issued_rules_apply(self):
        pool = self.events[B][2][1]["payload"]["attack_pools"][2]
        fire = [snap.RULE, snap.SNAP]
        with patch.dict(pool, targeting_rule_ids=fire + ["core-rules:benefit-of-cover"]):
            self.assertEqual(snap.group_signature(pool)["targeting_rule_ids"], ["core-rules:benefit-of-cover"] + fire)
        for extra in ("other", snap.RULE, snap.SNAP):
            with patch.dict(pool, targeting_rule_ids=fire + [extra]), self.assertRaises(SystemExit):
                snap.group_signature(pool)

    def test_complete_signature_matches_the_selected_pool_even_when_both_views_agree(self):
        signatures = {}
        for viewer in (A, B):
            groups = [o["payload"]["gathered_group"] for o in self.views[viewer][2]["pending_decision"]["options"]]
            group, = (g for g in groups if g["pool_indices"] == [0])
            signatures[viewer] = group["signature"]
        changes = dict(attacker_model_instance_id=SCOUTS[B][0], target_visible_model_ids=[], target_in_range_model_ids=[],
                       hit_basis="hit_target:4", hit_roll_modifier=False, wound_roll_modifiers=["unexpected"],
                       strength='{"final":4}', armor_penetration='{"final":-1}', damage='{"dice_expression":null,"fixed_damage":2}',
                       weapon_rule_tokens=["ability:other", "keyword:Assault", "keyword:Rapid Fire"],
                       shooting_type="normal", targeting_rule_ids=["core:fire-overwatch"],
                       firing_deck_source_unit_instance_id=SHOOTER, firing_deck_source_model_instance_id=SCOUTS[B][4])
        self.reject_matching_corruption(signatures, changes, "group signature")

    def test_complete_finite_descriptor_required_even_when_both_views_agree(self):
        ui = {viewer: self.views[viewer][2]["pending_decision"]["interaction"] for viewer in (A, B)}
        reason = "finite group descriptor"
        self.reject_matching_corruption(ui, dict(schema_version="old", interaction_kind="confirmation",
                                               submission_kind="parameterized", proposal_kind="shooting_declaration",
                                               required_inputs=[], selected_entity_ids=[SHOOTER], constraints={},
                                               submission_variants=[], display_hints={}), reason)
        constraints = dict(candidate_option_ids=[], entity_kinds=["unit"], minimum_selections=0, maximum_selections=1,
                           exact_model_count=1, maximum_distance_in=0, minimum_enemy_distance_in=0, placement_kinds=["ground"],
                           may_enter_engagement_range=False, must_preserve_coherency=True,
                           proposal_schema_ref="other.schema.json", submission_schema_ref="parameterized-submission.schema.json")
        self.reject_matching_corruption({v: d["constraints"] for v, d in ui.items()}, constraints, reason)
        variant = dict(variant_id="other", interaction_kind="confirmation", required_inputs=[],
                       proposal_schema_ref="other.schema.json", display_label="Other")
        self.reject_matching_corruption({v: d["submission_variants"][0] for v, d in ui.items()}, variant, reason)
        self.reject_matching_corruption({v: d["display_hints"] for v, d in ui.items()},
                                        dict(confirm_label="Other", decline_label="Decline"), reason)

    def test_duplicate_pool_with_its_matching_contribution_and_signature(self):
        request = self.views[B][2]["pending_decision"]
        first, second = request["options"][:2]
        group = deepcopy(second["payload"]["gathered_group"])
        group["group_id"] = first["option_id"]
        first["payload"]["gathered_group"] = group
        self.events[B][2][5]["payload"] = deepcopy(snap.ow.decision(request))
        with self.assertRaises(SystemExit):
            snap.verify(self.saved, grouped=True)

    def test_both_histories_must_agree_on_target_models_even_when_counts_match(self):
        record, accepted, _, _, _, _, continued = (e["payload"] for e in self.events[A][2])
        proposal = record["request"]["payload"]["proposal_request"]
        candidate, = (c for c in proposal["target_candidates"] if c["weapon_instance_id"] == A + "-copy-4")
        different = SCOUTS[A][1:3]
        candidate["target_in_range_model_ids"] = different
        self.saved["baseline"][A]["issued"] = snap.digest(record["request"])
        continued["decision_record"] = deepcopy(record)
        accepted["attack_pools"][0]["target_in_range_model_ids"] = different
        request = self.views[A][2]["pending_decision"]
        group, = (o["payload"]["gathered_group"] for o in request["options"]
                  if o["payload"]["gathered_group"]["pool_indices"] == [0])
        group["signature"]["target_in_range_model_ids"] = different
        self.events[A][2][5]["payload"] = deepcopy(snap.ow.decision(request))
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            snap.verify(self.saved, grouped=True)


if __name__ == "__main__":
    unittest.main()
