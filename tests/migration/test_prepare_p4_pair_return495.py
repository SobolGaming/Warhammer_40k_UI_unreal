"""Synthetic two-view histories of B's first Shooting activation on Core 49.5.0."""

import io
import json
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from functools import cache
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_b_end495.py"))))
end, first, probe, A, B = prior.end, prior.first, prior.probe, prior.A, prior.B
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-return-scout-first", "--verify-pair-return-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
SHOOTER, MODELS, UNIT = end.TARGET, end.MODELS, end.UNIT
SCOUTS, DEEP = first.SCOUT, first.DEEP
TYPE, DECLARE = "select_shooting_type", "submit_shooting_declaration"
SUBMIT = "submit_parameterized_payload"
PHASE = dict(game_id=first.GAME, phase="shooting", battle_round=1, active_player_id=B)


def declaration(viewer, survivors, source, key, matrix):
    # Two placed targets, one physical copy per survivor. Both copies and
    # rows have viewer-dependent order. Range and visibility need not overlap.
    candidates, weapons = [], []
    profile = dict(profile_id="core-bolt-rifle:standard", attack_profile=dict(fixed_attacks=2, dice_expression=None),
                   range_profile=dict(kind="distance", distance_inches=24))
    for index, model in enumerate(survivors):
        copy = f"{viewer}-return-{index}"
        weapons.append(dict(weapon_instance_id=copy, model_instance_id=model, wargear_id="core-bolt-rifle",
                            weapon_profile_id=profile["profile_id"], weapon_profile=deepcopy(profile)))
        for target in (DEEP, SCOUTS):
            legal = target == SCOUTS and index != 1
            models = end.loop.declare.UNITS[target]
            visible = models[:2] if legal else []
            ranged = models[-1:] if legal else []
            records = [dict(target_model_id=m, model_visible=m in visible, model_fully_visible=False,
                            evidence=dict(model_visible=m in visible, model_fully_visible=False)) for m in models]
            sight = dict(context_fingerprint=f"{2 * index + int(target == SCOUTS):064x}",
                         observer_model_id=model, unit_visible=True, unit_fully_visible=False, los_cache_key="visibility",
                         ruleset_descriptor_hash=first.prior.RULES, target_model_ids=models[:], model_records=records,
                         visible_model_ids=visible[:], fully_visible_model_ids=[])
            profiles = [dict(target_unit_instance_id=t, weapon_profile=deepcopy(profile)) for t in (DEEP, SCOUTS)]
            context = dict(source_request_id=key, weapon_instance_id=copy, target_profiles=profiles)
            candidates.append(dict(attacker_unit_instance_id=SHOOTER, target_unit_instance_id=target,
                weapon_profile_id=profile["profile_id"], weapon_instance_id=copy, weapon_ability_selection_context=context,
                visibility_cache_key="visibility", required_weapon_ability_selections=[], targeting_rule_ids=[],
                hit_roll_modifier=0, is_legal=legal, shooting_types=["normal"] if legal else [],
                violation_code=None if legal else "out_of_range", message=None if legal else "Out of range.",
                observer_model_id=model if legal else None, target_visible_model_ids=visible,
                target_in_range_model_ids=ranged, line_of_sight_witness=sight if legal else None))
    if viewer == A:
        weapons.reverse()
    else:
        candidates.reverse()
    identity = dict(request_id=key, actor_id=B, decision_type=DECLARE)
    kind = "shooting_declaration"
    context = dict(source, request_id=key, visibility_cache_key="visibility", selected_shooting_type="normal")
    proposal = dict(context, **identity, proposal_kind=kind, ruleset_descriptor_hash=first.prior.RULES,
                    firing_deck_value=None, shooting_weapon_selection_limits=[],
                    available_weapons=weapons, target_candidates=candidates)
    notice = dict(context, available_weapon_count=len(weapons), target_candidate_count=len(candidates))
    payload = dict(request_context=None, proposal_request=proposal, nested_interaction_requests=[])
    option = dict(option_id=SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    ref = "proposal-payload.schema.json#/$defs/shooting_declaration"
    matrix.update(proposal_kind=kind, submission_kind="parameterized", selected_entity_ids=[SHOOTER])
    matrix["constraints"].update(candidate_option_ids=[SUBMIT], proposal_schema_ref=ref,
            entity_kinds=["attacking_model", "weapon_instance", "target_unit"],
            submission_schema_ref="parameterized-submission.schema.json")
    matrix["submission_variants"][0].update(variant_id=kind, proposal_schema_ref=ref)
    return dict(identity, payload=payload, options=[option]), notice


@cache
def pages(viewer, deep, specs, empty=False, broken=False):
    history = prior.decline.pages(viewer, deep, specs, broken)
    if len(history) != 11:
        return history
    events = []

    def alias(family, n):
        return f"view-{family}-{first.BASE[viewer] + 850000 + n:064x}"

    def add(kind, payload):
        events.append(dict(event_id=alias("event", len(events)), event_type=kind, payload=deepcopy(payload)))

    def choose(request, n):
        option = request["options"][0]
        ids = dict(request_id=request["request_id"], result_id=alias("result", n))
        result = dict(ids, actor_id=B, decision_type=request["decision_type"],
                      selected_option_id=option["option_id"], payload=option["payload"])
        add("decision_recorded", dict(request=request, record_id=alias("record", n), result=result))
        return ids

    def checkpoint(previous, request, interaction):
        meta, data, delta = deepcopy(previous)
        view = data["projection"]
        kind, key = request["decision_type"], request["request_id"]
        meta["lifecycle_status"].update(decision_type=kind, pending_request_id=key)
        view["pending_decision"].update(deepcopy(request), interaction=interaction, is_parameterized=kind == DECLARE)
        view["pending_proposal"] = deepcopy(request["payload"].get("proposal_request"))
        view["battlefield_view"]["interaction"].update(request_id=key, selected_or_acting_entity_ids=[SHOOTER],
                                                       legal_candidate_refs=[])
        delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=events[-4:])
        return end.finish(meta, data, delta)

    selected = choose(history[-1][2]["events"][-1]["payload"], 1)
    unit = dict(PHASE, unit_instance_id=SHOOTER)
    add("shooting_unit_selected", dict(unit, **selected, phase_body_status="unit_selected"))
    source = dict(unit, source_decision_request_id=selected["request_id"], source_decision_result_id=selected["result_id"])
    payload = dict(source, legal_shooting_types=["normal"])
    option = dict(option_id="normal", label="Normal Shooting", payload=dict(source, shooting_type="normal",
                                                                          submission_kind=TYPE))
    request = dict(request_id=alias("request", 2), actor_id=B, decision_type=TYPE, payload=payload, options=[option])
    add("decision_requested", request)
    add("shooting_type_selection_requested", dict(payload, request_id=request["request_id"]))
    ui = deepcopy(history[6][1]["projection"]["pending_decision"]["interaction"])
    ui.update(selected_entity_ids=[SHOOTER])
    eleventh = checkpoint(history[-1], request, ui)
    typed = choose(request, 2)
    add("shooting_type_selected", dict(unit, **typed, shooting_type="normal", phase_body_status="shooting_type_selected"))
    if empty:
        # Retain both authentic shapes of the round boundary, without either skip event.
        add("shooting_without_attacks_completed", dict(source, player_id=B, shooting_type="normal",
            type_request_id=typed["request_id"], type_result_id=typed["result_id"], out_of_phase=False,
            firing_deck_embarked_unit_instance_ids=[]))
        add("shooting_phase_completed", dict(PHASE, phase_body_status="shooting_phase_complete", skipped_unit_ids=[]))
        meta, data, delta = deepcopy(prior.pages(viewer, deep, specs)[-1])
        delta.update(from_revision=eleventh[2]["to_revision"], supplied_cursor=eleventh[2]["next_cursor"],
                     events=events[4:] + delta["events"][3:])
        final = end.finish(meta, data, delta)
    else:
        cards = eleventh[1]["projection"]["model_display_by_id"]
        survivors = [m for m in MODELS if cards[m]["wounds_remaining"]]
        matrix = deepcopy(history[0][1]["projection"]["pending_decision"]["interaction"])
        issued, notice = declaration(viewer, survivors, source, alias("request", 3), matrix)
        add("decision_requested", issued)
        add("shooting_declaration_requested", notice)
        final = checkpoint(eleventh, issued, matrix)
    return [*history, eleventh, final]


class PairReturn495(unittest.TestCase):
    get = prior.PairBEnd495.get
    setUp = prior.PairBEnd495.setUp

    def stage(self, deep=False, specs=end.last.DEFAULT, empty=False, broken=False):
        self.pages = {v: deepcopy(pages(v, deep, specs, empty, broken)) for v in (A, B)}
        self.index = 0
        self.calls.clear()

    def advance(self):
        self.index += 1
        self.assertLessEqual(self.index, 12)
        self.assertEqual(self.calls, [A, A, A, B, B, B] * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_return(self.saved, mode)
        self.assertEqual((self.index, self.calls), (12, [A, A, A, B, B, B] * 13))
        self.assertEqual(len(shots), 5)
        return stop

    def test_both_orders_keep_survivors_and_stop_before_an_answer(self):
        cases = [(5, end.volley(0)), (5, (end.last.INJURY,) + (end.last.EMPTY,) * 4),
                 (4, end.last.DEFAULT), (3, end.volley(2))]
        for deep, mode in ORDERS:
            for count, specs in cases:
                for empty in (False, True):
                    with self.subTest(deep=deep, count=count, empty=empty):
                        self.stage(deep, specs, empty)
                        before = deepcopy((self.saved, self.pages))
                        expected = (dict(owner=A, actor=A, kind=UNIT, phase="movement", battle_round=2, cp=3) if empty
                                    else dict(owner=B, actor=B, kind=DECLARE, phase="shooting", battle_round=1, cp=2,
                                              scout_assignments=count - 1, deep_assignments=0))
                        self.assertEqual(self.verify(mode), dict(expected, survivors=count))
                        self.assertEqual((self.saved, self.pages), before)

    def test_new_prompts_require_the_verified_decline_and_both_viewers(self):
        for losses, broken in ((2, True), (3, False), (5, False)):
            self.stage(specs=end.volley(losses), broken=broken)
            with self.assertRaisesRegex(SystemExit, "P5-RETURN495 incomplete.*unanswered"):
                self.verify()
            self.assertEqual(self.index, 7)
        self.stage()
        with self.assertRaisesRegex(SystemExit, "return Shooting mode"):
            self.verify(prior.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "A Fire Overwatch mode"):
            probe.verify_pair_a_overwatch(self.saved, SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        for viewer in (A, B):
            decline = self.pages[viewer][10][2]["events"][0]["payload"]["result"]
            with patch.dict(decline, actor_id=B), self.assertRaises(SystemExit):
                self.verify()
            self.assertEqual(self.index, 10)
        for index in (10, 11):
            self.stage()
            with patch("builtins.input", side_effect=lambda: self.advance() if self.index < index else "skip"), \
                    redirect_stdout(io.StringIO()), self.assertRaisesRegex(SystemExit, "empty line"):
                probe.verify_pair_return(self.saved, SCOUT_FIRST)
            self.assertEqual(self.index, index)

    def test_only_b_can_select_the_survivors_and_the_only_type_is_normal(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            meta, data, delta = self.pages[viewer][11]
            view = data["projection"]
            pending = view["pending_decision"]
            record, selected, typed, notice = [e["payload"] for e in delta["events"]]
            foreign = self.pages[other][11][2]["events"][0]["payload"]["result"]
            for row, change in (
                (record["request"], dict(request_id=foreign["request_id"])),
                (record["result"], dict(selected_option_id="complete_shooting_phase")),
                (record["result"], dict(actor_id=A)), (selected, dict(unit_instance_id=SCOUTS)),
                (meta["lifecycle_status"], dict(actor_id=A)), (pending, dict(actor_id=A)),
                (pending, dict(decision_type="select_shooting_unit_grant")), (pending, dict(is_parameterized=True)),
                (view, dict(pending_proposal={})), (pending["interaction"], dict(selected_entity_ids=[SCOUTS])),
                (view["battlefield_view"]["interaction"], dict(selected_or_acting_entity_ids=[SCOUTS])),
            ):
                with patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()
                self.assertEqual(self.index, 11)
            for change in (dict(source_decision_request_id=foreign["request_id"]),
                           dict(source_decision_result_id=foreign["result_id"]), dict(unit_instance_id=SCOUTS)):
                with patch.dict(typed["payload"], change), patch.dict(typed["options"][0]["payload"], change), \
                        patch.dict(notice, change), patch.dict(pending, deepcopy(typed)), \
                        self.assertRaisesRegex(SystemExit, "Normal Shooting request"):
                    self.verify()
            extra = dict(option_id="snap", label="Snap Shooting",
                         payload=dict(typed["options"][0]["payload"], shooting_type="snap"))
            ids = ["normal", "snap"]
            with patch.dict(typed, options=[*typed["options"], extra]), \
                    patch.dict(typed["payload"], legal_shooting_types=ids), patch.dict(notice, legal_shooting_types=ids), \
                    patch.dict(pending, deepcopy(typed)), \
                    patch.dict(pending["interaction"]["constraints"], candidate_option_ids=ids), \
                    self.assertRaisesRegex(SystemExit, "Normal Shooting request"):
                self.verify()

    def test_declaration_uses_the_unit_selection_aliases_and_stays_unanswered(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            meta, data, delta = self.pages[viewer][12]
            view = data["projection"]
            pending = view["pending_decision"]
            record, typed, issued, notice = [e["payload"] for e in delta["events"]]
            proposal = issued["payload"]["proposal_request"]
            foreign = self.pages[other][11][2]["events"][0]["payload"]["result"]
            for row, change in (
                (record["result"], dict(actor_id=A)), (record["result"], dict(selected_option_id="snap")),
                (typed, dict(shooting_type="snap")), (typed, dict(active_player_id=A)),
                (notice, dict(available_weapon_count=5)), (notice, dict(target_candidate_count=4)),
                (meta["lifecycle_status"], dict(actor_id=A)), (pending, dict(is_parameterized=False)),
                (pending, dict(actor_id=A)), (pending, dict(decision_type="select_target_replacement")),
                (pending["interaction"], dict(selected_entity_ids=[SCOUTS])),
                (pending["interaction"]["constraints"], dict(candidate_option_ids=[])),
                (view, dict(pending_proposal=None)), (view, dict(nested_interaction_requests=[{}])),
                (view["pending_proposal"], dict(request_id=typed["request_id"])),
                (view["battlefield_view"]["interaction"], dict(legal_candidate_refs=[{}])),
            ):
                with patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()
            for change in (dict(source_decision_request_id=typed["request_id"]),
                           dict(source_decision_result_id=typed["result_id"]),
                           dict(source_decision_result_id=foreign["result_id"]),
                           dict(unit_instance_id=SCOUTS), dict(selected_shooting_type="snap")):
                with patch.dict(proposal, change), patch.dict(notice, change), \
                        patch.dict(pending, deepcopy(issued)), patch.dict(view, pending_proposal=deepcopy(proposal)), \
                        self.assertRaisesRegex(SystemExit, "Scout declaration request"):
                    self.verify()
            for index in (11, 12):
                history = self.pages[viewer]
                altered = deepcopy(history[index])
                extra = dict(event_id="view-event-" + "f" * 64, event_type="decision_recorded", payload={})
                altered[2]["events"].append(extra)
                with patch.dict(self.pages, {viewer: [*history[:index], end.finish(*altered)]}), \
                        self.assertRaisesRegex(SystemExit, "incomplete or stale history"):
                    self.verify()
                self.assertEqual(self.index, index)

    def test_each_survivor_needs_one_rifle_and_two_distinct_bound_targets(self):
        self.stage()
        view = self.pages[B][-1][1]["projection"]
        proposal = view["pending_proposal"]
        groups = end.loop.declare.UNITS
        cards = view["model_display_by_id"]
        survivors = [m for m in MODELS if cards[m]["wounds_remaining"]]
        dead, = set(MODELS) - set(survivors)
        weapons, candidates = proposal["available_weapons"], proposal["target_candidates"]
        legal = next(c for c in candidates if c["is_legal"])
        excluded = next(c for c in candidates if not c["is_legal"])
        binding = legal["weapon_ability_selection_context"]
        for row, change in (
            (weapons[0], dict(model_instance_id=dead)), (weapons[0], dict(model_instance_id=survivors[1])),
            (weapons[0], dict(weapon_instance_id=weapons[1]["weapon_instance_id"])),
            (weapons[0], dict(wargear_id="foreign")), (weapons[0]["weapon_profile"], dict(profile_id="other")),
            (proposal, dict(target_candidates=candidates[:-1])), (proposal, dict(available_weapons=weapons[:-1])),
            (proposal, dict(target_candidates=candidates[1:] + candidates[1:2])),
            (legal, dict(target_unit_instance_id=probe.VEHICLE)), (legal, dict(weapon_instance_id="other")),
            (legal, dict(shooting_types=["snap"])), (legal, dict(is_legal=1)), (legal, dict(violation_code="other")),
            (legal, dict(target_visible_model_ids=[])), (legal, dict(target_in_range_model_ids=groups[DEEP])),
            (legal, dict(line_of_sight_witness=None)), (legal, dict(required_weapon_ability_selections=[{}])),
            (legal, dict(observer_model_id=dead)), (legal, dict(visibility_cache_key="stale")),
            (legal["line_of_sight_witness"], dict(observer_model_id=dead)),
            (binding, dict(source_request_id=proposal["source_decision_request_id"])),
            (binding, dict(weapon_instance_id="other")), (binding, dict(target_profiles=binding["target_profiles"][:1])),
            (excluded, dict(shooting_types=["normal"])), (excluded, dict(violation_code=None)),
            (excluded, dict(violation_code="not_visible", target_in_range_model_ids=groups[excluded["target_unit_instance_id"]])),
            (excluded, dict(violation_code="outside_detection_range",
                            target_in_range_model_ids=groups[excluded["target_unit_instance_id"]])),
            (excluded, dict(observer_model_id=survivors[0])), (excluded, dict(target_in_range_model_ids=groups[DEEP])),
        ):
            with self.subTest(field=next(iter(change))), patch.dict(row, change), self.assertRaises(SystemExit):
                probe.return_targets(proposal, groups, survivors)
        # A filtered candidate can have no visible models, but a blocked
        # witness cannot simultaneously report that it saw a model.
        witness = deepcopy(legal["line_of_sight_witness"])
        witness["unit_visible"] = False
        with patch.dict(legal, is_legal=False, shooting_types=[], violation_code="not_visible",
                        message="Blocked.", target_visible_model_ids=[], line_of_sight_witness=witness):
            with self.assertRaisesRegex(SystemExit, "inconsistent return sight evidence"):
                probe.return_targets(proposal, groups, survivors)
            witness["visible_model_ids"] = []
            for record in witness["model_records"]:
                record["model_visible"] = False
                record["evidence"]["model_visible"] = False
            counts, _ = probe.return_targets(proposal, groups, survivors)
            self.assertEqual(counts[SCOUTS], 2)
            with patch.dict(witness["model_records"][0]["evidence"], model_visible=True),                     self.assertRaisesRegex(SystemExit, "inconsistent return sight evidence"):
                probe.return_targets(proposal, groups, survivors)
        for candidate in candidates:
            candidate.update(is_legal=False, shooting_types=[], violation_code="out_of_range", message="Unavailable",
                             observer_model_id=None, target_in_range_model_ids=[], target_visible_model_ids=[],
                             line_of_sight_witness=None)
        with self.assertRaisesRegex(SystemExit, "without a legal Normal"):
            probe.return_targets(proposal, groups, survivors)

    def test_matching_totals_cannot_hide_different_public_rifle_evidence_or_stops(self):
        self.stage()
        _, data, delta = self.pages[B][-1]
        view = data["projection"]
        issued = delta["events"][2]["payload"]
        proposal = issued["payload"]["proposal_request"]
        legal = next(c for c in proposal["target_candidates"] if c["is_legal"])
        legal.update(target_in_range_model_ids=end.loop.declare.UNITS[SCOUTS][2:3])
        view["pending_decision"].update(deepcopy(issued))
        view.update(pending_proposal=deepcopy(proposal))
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            self.verify()
        self.pages[B] = pages(B, False, end.last.DEFAULT, empty=True)
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            self.verify()

    def test_no_attack_route_requires_both_alias_pairs_and_no_skips_before_round_two(self):
        self.stage(empty=True)
        for viewer, other in ((A, B), (B, A)):
            _, data, delta = self.pages[viewer][-1]
            view = data["projection"]
            events = delta["events"]
            record, typed, completed, done = [e["payload"] for e in events[:4]]
            foreign = self.pages[other][-1][2]["events"][2]["payload"]
            for row, change in (
                (events[2], dict(event_type="shooting_declaration_requested")),
                (record["result"], dict(selected_option_id="assault")), (typed, dict(unit_instance_id=DEEP)),
                (completed, dict(out_of_phase=True)), (completed, dict(player_id=A)),
                (completed, dict(type_request_id=None)), (completed, dict(type_result_id=foreign["type_result_id"])),
                (completed, dict(source_decision_request_id=typed["request_id"])),
                (completed, dict(source_decision_result_id=typed["result_id"])),
                (done, dict(skipped_unit_ids=[SHOOTER])), (done, dict(phase_body_status="complete")),
                (view["public_command_point_ledgers"][1], dict(command_points=2)),
                (view["pending_decision"], dict(actor_id=B)), (events[-1]["payload"], dict(actor_id=B)),
                (view, dict(battle_round=1)), (view["pending_decision"], dict(options=[])),
            ):
                with patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_wounds_poses_identity_missions_and_ledgers_are_stable_at_both_prompts(self):
        self.stage()
        for viewer in (A, B):
            for index in (11, 12):
                meta, data, delta = self.pages[viewer][index]
                view = data["projection"]
                cards = view["model_display_by_id"]
                models = view["battlefield_view"]["authoritative"]["models_by_id"]
                wounded, = [m for m in MODELS if cards[m]["wounds_remaining"] == 1]
                dead, = [m for m in MODELS if cards[m]["wounds_remaining"] == 0]
                reserve, = [m for m in models if models[m]["state"] == "reserves"]
                prior = self.pages[viewer][index - 1][2]["events"][0]
                for row, change in (
                    (meta["visibility"], dict(player_id="other")), (delta, dict(has_more=True)),
                    (delta["events"][0], dict(event_id=prior["event_id"])),
                    (delta["events"][0]["payload"], dict(record_id=prior["payload"]["record_id"])),
                    (view["public_command_point_ledgers"][0], dict(command_points=3)),
                    (view["public_command_point_ledgers"][1]["transactions"][0], dict(amount=2)),
                    (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                    (view["public_secondary_mission_card_states"][0], dict(status="discarded")),
                    (view["unit_display_by_id"][SHOOTER], dict(keywords=[])),
                    (cards[dead], dict(wounds_remaining=1)), (cards[wounded], dict(wounds_remaining=2)),
                    (cards[wounded], dict(model_instance_id=dead)), (models[dead], dict(state="placed")),
                    (models[wounded]["pose"]["position"], dict(x_inches=99)), (models[reserve], dict(state="placed")),
                ):
                    with patch.dict(row, change), self.assertRaises(SystemExit):
                        self.verify()
                    self.assertEqual(self.index, index)

    def test_cli_reports_counts_or_completion_without_identifiers_or_writes(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root, player_credentials=lambda: None))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        original = receipt.read_bytes()
        output = self.enterContext(redirect_stdout(io.StringIO()))
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, mode in ORDERS:
            self.stage(deep, empty=deep)
            probe.run([mode, str(receipt)])
        self.assertEqual(receipt.read_bytes(), original)
        report = output.getvalue()
        self.assertEqual(report.count("PASS - both histories"), 2)
        self.assertEqual(report.count("As B select the surviving Scouts to shoot."), 2)
        self.assertEqual(report.count("As B choose Normal Shooting."), 2)
        self.assertNotIn("As B choose End Shooting", report)
        self.assertIn("2 CP and 0 VP each.", report)
        self.assertIn("3 CP and 0 VP each.", report)
        self.assertNotIn("B sees", report)
        self.assertIn("Both histories confirm 3 legal rifle assignments against A's Scouts and 0 against Deep Strike. "
                      "B's declaration unanswered.", report)
        self.assertIn("B completed Shooting without attacks. A's first round-two Movement choice unanswered.", report)
        for private in ("view-", first.SESSION, SCOUTS, SHOOTER, str(root), "player-b-return"):
            self.assertNotIn(private, report)
