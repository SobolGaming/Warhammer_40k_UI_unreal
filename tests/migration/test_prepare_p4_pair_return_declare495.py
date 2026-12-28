"""Synthetic Core 49.5.0 histories through B's first unanswered weapon group choice."""

import io
import json
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_return495.py"))))
first, end, probe, A, B = prior.first, prior.end, prior.probe, prior.A, prior.B
SHOOTER, SCOUTS, DEEP = prior.SHOOTER, prior.SCOUTS, prior.DEEP
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-return-declare-scout-first", "--verify-pair-return-declare-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
GROUP, RESOLVE = "select_attack_weapon_group", "select_resolve_target_unit"
READS = [A, A, A, B, B, B]


def update_offer(page):
    _, data, delta = page
    view = data["projection"]
    issued = delta["events"][2]["payload"]
    view["pending_decision"].update(deepcopy(issued))
    view["pending_proposal"] = deepcopy(issued["payload"]["proposal_request"])


def offer(history, viewer, eligible, alternatives):
    # A sees reversed weapons. B sees reversed candidates. The first copy can
    # fire on either unit, the second only on Deep Strike when excluded.
    issued = history[-1][2]["events"][2]["payload"]
    proposal = issued["payload"]["proposal_request"]
    proposal["visibility_cache_key"] = f"los:{first.BASE[viewer]:016x}"
    history[-1][2]["events"][3]["payload"].update(visibility_cache_key=proposal["visibility_cache_key"])
    profile = history[0][2]["events"][-5]["payload"]["attack_pools"][0]["weapon_profile"]
    ordered = sorted(proposal["available_weapons"], key=lambda w: w["model_instance_id"])
    for i, weapon in enumerate(ordered):
        weapon["weapon_profile"] = deepcopy(profile)
        old = weapon["weapon_instance_id"]
        weapon["weapon_instance_id"] = f"weapon-instance:{first.BASE[viewer] + i:064x}"
        for row in proposal["target_candidates"]:
            if row["weapon_instance_id"] != old:
                continue
            row.update(weapon_instance_id=weapon["weapon_instance_id"],
                       visibility_cache_key=proposal["visibility_cache_key"])
            row["weapon_ability_selection_context"].update(weapon_instance_id=weapon["weapon_instance_id"])
            for binding in row["weapon_ability_selection_context"]["target_profiles"]:
                binding["weapon_profile"] = deepcopy(profile)
            target = row["target_unit_instance_id"]
            legal = i in eligible if target == SCOUTS else alternatives and i < 2
            blocked = target == SCOUTS and not legal and i == 1
            if not (legal or blocked):
                row.update(is_legal=False, shooting_types=[], violation_code="out_of_range", message="Out of range.",
                           observer_model_id=None, line_of_sight_witness=None, target_visible_model_ids=[],
                           target_in_range_model_ids=[])
                continue
            models = end.loop.declare.UNITS[target]
            visible = models[:2] if legal else []
            records = []
            for model in models:
                flags = dict(model_visible=model in visible, model_fully_visible=False)
                records.append(dict(flags, target_model_id=model, evidence=flags))
            sight = dict(context_fingerprint=f"{2 * i + int(target == SCOUTS):064x}",
                         observer_model_id=weapon["model_instance_id"], los_cache_key=proposal["visibility_cache_key"],
                         ruleset_descriptor_hash=first.prior.RULES, target_model_ids=models[:], model_records=records,
                         unit_visible=legal, unit_fully_visible=False, visible_model_ids=visible,
                         fully_visible_model_ids=[])
            if i == 0:
                pairs = [dict(target_model_id=m, input_fingerprint=f"{n:064x}") for n, m in enumerate(models)]
                sight["rng_compatibility_projection"] = dict(context_fingerprint="a" * 64,
                                                             version="unchanged-scalar-los-rng:1", pairs=pairs)
            row.update(is_legal=legal, shooting_types=["normal"] if legal else [],
                       observer_model_id=weapon["model_instance_id"], line_of_sight_witness=sight,
                       target_visible_model_ids=visible, target_in_range_model_ids=models[-1:],
                       targeting_rule_ids=["core-rules:benefit-of-cover"] if i == 0 and target == SCOUTS else [],
                       violation_code=None if legal else "not_visible", message=None if legal else "Blocked.")
    update_offer(history[-1])
    return issued, ordered


def pages(viewer, deep, specs, eligible, alternatives=True, *, selected=None):
    history = end.loop.clone_history(prior.pages(viewer, deep, specs))
    request, weapons = offer(history, viewer, eligible, alternatives)
    if len(eligible) < 2:
        return history
    proposal = request["payload"]["proposal_request"]
    source = history[0][2]["events"]
    template = source[-1]["payload"]["options"][0]["payload"]["gathered_group"]
    events = []

    def alias(family, n):
        return f"view-{family}-{first.BASE[viewer] + 870000 + n:064x}"

    def add(kind, payload):
        events.append(dict(event_id=alias("event", len(events)), event_type=kind, payload=deepcopy(payload)))

    # Use the earlier fixed-profile signature and public literal contribution,
    # replacing each physical identity with the new viewer-specific binding.
    context = dict(game_id=first.GAME, phase="shooting", battle_round=1, attacker_player_id=B,
                   attacking_unit_instance_id=SHOOTER, sequence_id=viewer + "-return-sequence")
    shots, pools, options = [], [], []
    for index, i in enumerate(eligible if selected is None else selected):
        weapon = weapons[i]
        key, model = weapon["weapon_instance_id"], weapon["model_instance_id"]
        candidate, = [row for row in proposal["target_candidates"]
                      if row["weapon_instance_id"] == key and row["target_unit_instance_id"] == SCOUTS]
        physical = dict(weapon_instance_id=key, attacker_model_instance_id=model, wargear_id="core-bolt-rifle",
                        weapon_profile_id="core-bolt-rifle:standard", target_unit_instance_id=SCOUTS,
                        firing_deck_source_model_instance_id=None, firing_deck_source_unit_instance_id=None)
        shot = dict(physical, selected_weapon_ability_ids=[], shooting_type="normal")
        shots.append(shot)
        fields = ("targeting_rule_ids", "target_in_range_model_ids", "target_visible_model_ids")
        facts = {k: candidate[k] for k in fields}
        pools.append(dict(shot, **facts, hit_roll_modifier=0, attacks=2, weapon_profile=weapon["weapon_profile"],
                          weapon_selection_context=candidate["weapon_ability_selection_context"]))
        option_id = f"{viewer}-return-group-{i}"
        signature = dict(template["signature"], **facts, attacker_model_instance_id=model)
        group = dict(group_id=option_id, pool_indices=[index], total_attacks=2, target_has_character=False,
                     target_unit_instance_id=SCOUTS, signature=signature, contributions=[dict(physical, attacks=2,
                                                                                         pool_index=index)])
        selection = dict(submission_kind=GROUP, sequence_id=context["sequence_id"], target_unit_instance_id=SCOUTS,
                         gathered_group=group)
        options.append(dict(option_id=option_id, label=option_id, payload=selection))

    ids = dict(request_id=request["request_id"], result_id=alias("result", 1))
    body = dict(proposal_kind="shooting_declaration", proposal_request_id=request["request_id"], battle_round=1,
                unit_instance_id=SHOOTER, player_id=B, declarations=shots, firing_deck_selection=None,
                source_decision_request_id=proposal["source_decision_request_id"],
                source_decision_result_id=proposal["source_decision_result_id"],
                visibility_cache_key=proposal["visibility_cache_key"])
    answer = dict(ids, decision_type=prior.DECLARE, actor_id=B, payload=body, selected_option_id=prior.SUBMIT)
    add("decision_recorded", dict(record_id=alias("record", 1), request=request, result=answer))
    attack = dict(ids, active_player_id=B, phase="shooting", battle_round=1, unit_instance_id=SHOOTER, player_id=B)
    add("shooting_declaration_accepted", dict(prior.PHASE, **ids, unit_instance_id=SHOOTER,
        proposal_request_id=request["request_id"], phase_body_status="declaration_accepted", attack_pools=pools,
        visibility_cache_key=proposal["visibility_cache_key"], ranged_attack_history_record=attack,
        ineligible_unit_instance_ids=[],
        one_shot_weapon_use_records=[]))
    target = dict(submission_kind=RESOLVE, target_unit_instance_id=SCOUTS, sequence_id=context["sequence_id"])
    option = dict(option_id=viewer + "-return-target", label=SCOUTS, payload=target)
    choice = dict(actor_id=B, request_id=alias("request", 2), decision_type=RESOLVE, options=[option],
                  payload=dict(context, submission_kind=RESOLVE, target_unit_instance_ids=[SCOUTS]))
    add("decision_requested", choice)
    evidence = dict(request_id=choice["request_id"], result_id=alias("result", 2), decision_type=RESOLVE,
                    selected_option_id=option["option_id"])
    add("decision_recorded", dict(record_id=alias("record", 2), request=choice,
                                  result=dict(evidence, actor_id=B, payload=target)))
    add("attack_sequence_auto_selection_recorded", evidence)
    payload = dict(context, submission_kind=GROUP, target_unit_instance_id=SCOUTS,
                   group_ids=[o["option_id"] for o in reversed(options)])
    if viewer == A:
        options.reverse()
    issued = dict(request_id=alias("request", 3), actor_id=B, decision_type=GROUP, options=options, payload=payload)
    add("decision_requested", issued)

    meta, data, delta = deepcopy(history[-1])
    meta["lifecycle_status"].update(pending_request_id=issued["request_id"], decision_type=GROUP)
    view = data["projection"]
    matrix = deepcopy(history[0][1]["projection"]["pending_decision"]["interaction"])
    matrix.update(selected_entity_ids=[SCOUTS])
    matrix["constraints"]["candidate_option_ids"] = [o["option_id"] for o in options]
    view["pending_decision"].update(deepcopy(issued), is_parameterized=False, interaction=matrix)
    view["pending_proposal"] = None
    view["battlefield_view"]["interaction"].update(request_id=issued["request_id"],
                                                  selected_or_acting_entity_ids=[SCOUTS])
    delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=events)
    return [*history, end.finish(meta, data, delta)]


class PairReturnDeclare495(unittest.TestCase):
    get = prior.PairReturn495.get
    setUp = prior.PairReturn495.setUp

    def stage(self, deep=False, specs=end.last.DEFAULT, eligible=(0, 2, 3), alternatives=True):
        self.pages = {v: pages(v, deep, specs, eligible, alternatives) for v in (A, B)}
        self.index = 0
        self.calls.clear()

    def advance(self):
        self.index += 1
        self.assertLessEqual(self.index, 13)
        self.assertEqual(self.calls, READS * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.calls.clear()
        self.index = 0
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_return_declare(self.saved, mode)
        self.assertEqual((self.index, self.calls), (13, READS * 14))
        self.assertEqual(len(shots), 5)
        return stop

    def test_both_orders_all_survivor_counts_and_compact_eligible_pool_indices(self):
        for deep, mode in ORDERS:
            for specs, survivors, eligible in ((end.volley(2), 3, (0, 2)), (end.last.DEFAULT, 4, (0, 2, 3)),
                    ((end.last.INJURY,) + (end.last.EMPTY,) * 4, 5, (0, 2, 3, 4)), (end.volley(0), 5, tuple(range(5)))):
                with self.subTest(deep=deep, survivors=survivors, eligible=eligible):
                    self.stage(deep, specs, eligible, alternatives=deep)
                    before = end.loop.clone_history((self.saved, self.pages))
                    self.assertEqual(self.verify(mode), dict(owner=B, actor=B, kind=GROUP, phase="shooting",
                        battle_round=1, cp=2, survivors=survivors, scout_assignments=len(eligible),
                        deep_assignments=2 if deep else 0))
                    self.assertEqual((self.saved, self.pages), before)

    def test_no_confirmation_prompt_without_two_supported_scout_assignments(self):
        for eligible in ((), (0,)):
            self.stage(eligible=eligible)
            with self.assertRaisesRegex(SystemExit, "P5-RETURN-DECLARE495 incomplete"):
                self.verify()
            self.assertEqual(self.index, 12)
        self.pages = {v: prior.pages(v, False, end.last.DEFAULT, empty=True) for v in (A, B)}
        with self.assertRaisesRegex(SystemExit, "P5-RETURN-DECLARE495 incomplete"):
            self.verify()
        self.assertEqual(self.index, 12)
        self.stage()
        with self.assertRaisesRegex(SystemExit, "return declaration mode"):
            self.verify(prior.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        self.calls.clear()
        with patch("builtins.input", side_effect=lambda: self.advance() if self.index < 12 else "skip"), \
                redirect_stdout(io.StringIO()), self.assertRaisesRegex(SystemExit, "empty line"):
            probe.verify_pair_return_declare(self.saved, SCOUT_FIRST)
        self.assertEqual(self.index, 12)

    def test_exclusions_and_public_sight_checked_before_confirmation(self):
        self.stage()
        for viewer in (A, B):
            page = self.pages[viewer][12]
            proposal = page[2]["events"][2]["payload"]["payload"]["proposal_request"]
            rows = proposal["target_candidates"]
            legal = next(c for c in rows if c["target_unit_instance_id"] == SCOUTS and c["is_legal"])
            blocked, = [c for c in rows if c["violation_code"] == "not_visible"]
            distant = next(c for c in rows if c["violation_code"] == "out_of_range")
            deep = next(c for c in rows if c["target_unit_instance_id"] == DEEP and c["is_legal"])
            sight = legal["line_of_sight_witness"]
            compatibility = next(c["line_of_sight_witness"]["rng_compatibility_projection"] for c in rows
                                 if c["is_legal"] and "rng_compatibility_projection" in c["line_of_sight_witness"])
            for row, change in (
                (blocked, dict(line_of_sight_witness=None, observer_model_id=None)),
                (blocked, dict(violation_code="outside_detection_range", observer_model_id=None,
                               line_of_sight_witness=None)),
                (blocked["line_of_sight_witness"], dict(unit_visible=True)),
                (distant, dict(violation_code="not_visible", target_in_range_model_ids=end.loop.declare.UNITS[DEEP])),
                (sight, dict(context_fingerprint=blocked["line_of_sight_witness"]["context_fingerprint"])),
                (sight, dict(context_fingerprint="f" * 64)), (compatibility, dict(pairs=[])),
                (sight["model_records"][0]["evidence"], dict(model_visible=False)),
                (deep, dict(targeting_rule_ids=["core-rules:benefit-of-cover"])),
                (deep, dict(target_in_range_model_ids=end.loop.declare.UNITS[DEEP][:1])),
                (deep["weapon_ability_selection_context"], dict(target_profiles=[])),
            ):
                with self.subTest(viewer=viewer, field=list(change)), patch.dict(row, change):
                    update_offer(page)
                    with self.assertRaises(SystemExit):
                        self.verify()
                    self.assertEqual(self.index, 12)
            update_offer(page)

    def test_every_eligible_rifle_in_b_order_with_exact_source_and_accepted_pools(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            record, accepted = [e["payload"] for e in self.pages[viewer][13][2]["events"][:2]]
            request, result = record["request"], record["result"]
            foreign = self.pages[other][13][2]["events"][0]["payload"]
            body = result["payload"]
            shots, pools = body["declarations"], accepted["attack_pools"]
            history = accepted["ranged_attack_history_record"]
            type_result = self.pages[viewer][12][2]["events"][0]["payload"]["result"]
            excluded = f"weapon-instance:{first.BASE[viewer] + 1:064x}"
            for row, change in (
                (record, dict(request=foreign["request"])), (request, dict(actor_id=A)),
                (result, dict(selected_option_id="hold")), (result, dict(actor_id=A)),
                (body, dict(proposal_request_id=foreign["request"]["request_id"])),
                (body, dict(visibility_cache_key="old")),
                (body, dict(source_decision_result_id=type_result["result_id"])),
                (body, dict(player_id=A)), (body, dict(declarations=[])), (body, dict(declarations=shots[:-1])),
                (body, dict(declarations=shots[::-1])), (body, dict(declarations=[shots[0], *shots[:-1]])),
                (shots[0], dict(target_unit_instance_id=DEEP)), (shots[1], dict(target_unit_instance_id=None)),
                (shots[2], dict(weapon_instance_id=excluded)), (shots[0], dict(shooting_type="snap")),
                (shots[0], dict(attacker_model_instance_id=shots[1]["attacker_model_instance_id"])),
                (accepted, dict(attack_pools=pools[::-1])), (accepted, dict(attack_pools=pools[1:])),
                (accepted, dict(weapons_without_attacks=[])), (accepted, dict(one_shot_weapon_use_records=[{}])),
                (history, dict(player_id=A)), (history, dict(request_id=foreign["request"]["request_id"])),
                (history, dict(result_id=body["source_decision_result_id"])), (pools[0], dict(targeting_rule_ids=[])),
                (pools[1], dict(attacks=True)), (pools[2], dict(attacks=1)),
                (pools[1], dict(target_visible_model_ids=[])),
                (pools[0], dict(target_in_range_model_ids=[])), (pools[0]["weapon_profile"], dict(profile_id="other")),
                (pools[1], dict(weapon_selection_context=pools[0]["weapon_selection_context"])),
                (pools[0], dict(target_unit_instance_id=DEEP)),
                (pools[0], dict(weapon_instance_id=shots[1]["weapon_instance_id"])),
            ):
                with self.subTest(viewer=viewer, field=list(change)), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()
                self.assertEqual(self.index, 13)

    def test_automatic_target_binds_issued_sequence_and_exactly_one_unanswered_group_request(self):
        self.stage()
        for viewer in (A, B):
            meta, data, delta = self.pages[viewer][13]
            events = delta["events"]
            record, _, choice, auto, evidence, issued = [e["payload"] for e in events]
            result = auto["result"]
            view = data["projection"]
            pending = view["pending_decision"]
            for row, change in (
                (choice, dict(actor_id=A)), (choice, dict(options=choice["options"] * 2)),
                (choice["payload"], dict(target_unit_instance_ids=[DEEP])), (choice["options"][0], dict(label=DEEP)),
                (auto, dict(record_id=record["record_id"])),
                (auto["request"], dict(request_id=record["request"]["request_id"])),
                (result, dict(actor_id=A)), (result, dict(selected_option_id="other")),
                (result, dict(result_id=record["result"]["result_id"])), (result["payload"], dict(sequence_id="other")),
                (evidence, dict(request_id=issued["request_id"])), (evidence, dict(selected_option_id="other")),
                (evidence, dict(decision_type=GROUP)), (issued, dict(request_id=choice["request_id"])),
                (events[4], dict(event_type="dice_rolled")), (events[5], dict(event_type="decision_recorded")),
                (meta["lifecycle_status"], dict(actor_id=A)), (pending, dict(actor_id=A)),
                (pending, dict(decision_type="select_dice_reroll")),
                (pending, dict(decision_type="select_target_replacement")),
                (pending, dict(is_parameterized=True)), (view, dict(pending_proposal={})),
                (pending["interaction"], dict(selected_entity_ids=[SHOOTER])),
                (view["battlefield_view"]["interaction"], dict(selected_or_acting_entity_ids=[SHOOTER])),
            ):
                with self.subTest(viewer=viewer, field=list(change)), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()
                self.assertEqual(self.index, 13)
            for changed in (events[:-1], events + [dict(event_type="decision_recorded", payload={},
                                                        event_id="view-event-" + "f" * 64)]):
                page = end.finish(*deepcopy((meta, data, dict(delta, events=changed))))
                with patch.dict(self.pages, {viewer: [*self.pages[viewer][:13], page]}), \
                        self.assertRaisesRegex(SystemExit, "incomplete or stale history"):
                    self.verify()

    def test_group_signatures_and_contributions_must_bind_one_distinct_pool_each(self):
        self.stage()
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][13]
            pending = data["projection"]["pending_decision"]
            issued = delta["events"][-1]
            options = pending["options"]
            selection = options[0]["payload"]
            group = selection["gathered_group"]
            signature, contribution = group["signature"], group["contributions"][0]
            duplicate = dict(options[1]["payload"]["gathered_group"], group_id=group["group_id"])
            for row, change in (
                (pending["payload"], dict(sequence_id="other")), (pending["payload"], dict(attacker_player_id=A)),
                (pending["payload"], dict(group_ids=[options[0]["option_id"]])),
                (selection, dict(gathered_group=duplicate)),
                (selection, dict(target_unit_instance_id=DEEP)), (group, dict(target_unit_instance_id=SHOOTER)),
                (group, dict(pool_indices=[True])), (group, dict(pool_indices=[3])), (group, dict(total_attacks=3)),
                (contribution, dict(pool_index=1)), (contribution, dict(attacks=1)),
                (contribution, dict(weapon_instance_id="other")), (contribution, dict(weapon_profile_id="other")),
                (signature, dict(target_visible_model_ids=[])), (signature, dict(targeting_rule_ids=["other"])),
                (signature, dict(target_in_range_model_ids=[])), (signature, dict(attacker_model_instance_id="other")),
            ):
                with self.subTest(viewer=viewer, field=list(change)), patch.dict(row, change), \
                        patch.dict(issued, payload=probe.fresh.decision(pending)), self.assertRaises(SystemExit):
                    self.verify()

    def test_final_state_preserves_missions_points_wounds_reserve_and_viewer_checkpoint(self):
        self.stage()
        for viewer in (A, B):
            meta, data, delta = self.pages[viewer][13]
            view = data["projection"]
            models = view["battlefield_view"]["authoritative"]["models_by_id"]
            cards = view["model_display_by_id"]
            wounded, = [m for m in prior.MODELS if cards[m]["wounds_remaining"] == 1]
            reserve, = [m for m in models if models[m]["state"] == "reserves"]
            previous = self.pages[viewer][12][2]["events"][0]
            for row, change in (
                (meta["visibility"], dict(player_id="other")), (delta, dict(has_more=True)),
                (delta, dict(from_revision=0)), (delta["events"][0], dict(event_id=previous["event_id"])),
                (delta["events"][0]["payload"], dict(record_id=previous["payload"]["record_id"])),
                (view["public_command_point_ledgers"][0], dict(command_points=3)),
                (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                (view["public_secondary_mission_card_states"][0], dict(status="discarded")),
                (cards[wounded], dict(wounds_remaining=2)),
                (cards[end.loop.declare.UNITS[SCOUTS][0]], dict(wounds_remaining=1)),
                (models[reserve], dict(state="placed")), (models[wounded]["pose"]["position"], dict(x_inches=99)),
            ):
                with self.subTest(viewer=viewer, field=list(change)), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_cli_reports_counts_without_identifiers_or_receipt_changes(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root, player_credentials=lambda: None))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        original = receipt.read_bytes()
        output = self.enterContext(redirect_stdout(io.StringIO()))
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, mode in ORDERS:
            self.stage(deep)
            probe.run([mode, str(receipt)])
        self.assertEqual(receipt.read_bytes(), original)
        report = output.getvalue()
        self.assertEqual(report.count("PASS - both histories"), 2)
        prompt = "As B select all 3 eligible rifles against A's Scouts only. Review and confirm once."
        self.assertEqual(report.count(prompt), 2)
        self.assertEqual(report.count("B's weapon group choice unanswered."), 4)
        self.assertEqual(report.count("2 CP and 0 VP each."), 2)
        for private in ("view-", first.SESSION, SCOUTS, SHOOTER, str(root), "player-b-return",
                        "weapon-instance:", "los:"):
            self.assertNotIn(private, report)
