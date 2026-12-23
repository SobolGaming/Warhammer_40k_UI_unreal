"""Synthetic Standard 49.5.0 histories through A's Scout wounds and the next unanswered choice."""

import io
import json
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from itertools import product
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

hits = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_hits495.py"))))
prior, first, probe, A, B = hits.prior, hits.first, hits.probe, hits.A, hits.B
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-wounds-scout-first", "--verify-pair-wounds-deep-first"
DECLINE, STEP = hits.DECLINE, hits.STEP
MISS, FAIL, WOUND, CRITICAL = None, (2, False, False), (5, True, False), (6, True, True)


def defender(value, field=None):
    # The armour window is B's. A remains the active player throughout.
    if isinstance(value, list):
        return [defender(item) for item in value]
    if isinstance(value, dict):
        return {key: defender(item, key) for key, item in value.items()}
    if value == A and field not in ("active_player_id", "acting_player_id"):
        return B
    if value == "attack_sequence.wound":
        return "attack_sequence.save.armour"
    if isinstance(value, str):
        return value.replace(prior.SCOUT, prior.TARGET)
    return value


def replies(viewer, deep=False, *, attacks=(WOUND, WOUND), saves=(5, 2), anchor=0, boundary=0):
    # None means no hit. Otherwise use the supplied wound face and recorded
    # result for the original attack ordinal, even when only attack two hit.
    outcomes = tuple(hits.HIT if item else hits.MISS for item in attacks)
    faces = tuple(item[0] if item else None for item in attacks)
    meta, data, delta = hits.replies(viewer, deep, outcomes=outcomes, wound_faces=faces)
    view, events = data["projection"], delta["events"]
    wounds = [e for e in events if e["event_type"] == "dice_rolled"
              and e["payload"]["spec"]["roll_type"] == "attack_sequence.wound"]
    if not wounds:
        return meta, data, delta
    result = next(e["payload"]["result"] for e in events if e["event_type"] == "decision_recorded"
                  and e["payload"]["result"]["decision_type"] == "select_attack_weapon_group")
    shot, = result["payload"]["gathered_group"]["contributions"]
    sequence, pool = result["payload"]["sequence_id"], shot["pool_index"]
    source = f"{sequence}:pool-{pool + 1:03d}"
    turn = dict(game_id=first.GAME, battle_round=1, active_player_id=A, phase="shooting")
    original = view["pending_decision"]

    def alias(family, i):
        return f"view-{family}-{first.BASE[viewer] + 1100 + i:064x}"

    def add(kind, payload):
        events.append(dict(event_type=kind, event_id=alias("event", len(events)), payload=deepcopy(payload)))

    def offer(die, ordinal):
        request = hits.offer(original, die, alias, ordinal, delta["from_revision"] + len(events) + boundary)
        if ordinal == 5:
            request = defender(request)
        return request

    contexts = []
    indices = [i for i, attack in enumerate(attacks, 1) if attack]
    for index, event in zip(indices, wounds, strict=True):
        if event is not wounds[0]:
            add("decision_requested", probe.fresh.decision(offer(event, 4)))
        request = events[-1]["payload"]
        skip, = (o for o in request["options"] if o["option_id"] == DECLINE)
        ids = dict(request_id=request["request_id"], result_id=alias("result", index), decision_type="use_stratagem")
        answer = dict(ids, actor_id=A, selected_option_id=DECLINE, payload=skip["payload"])
        add("decision_recorded", dict(request=request, result=answer, record_id=alias("record", index)))
        context = request["payload"]["stratagem_context"]
        add("stratagem_window_declined", dict(turn, **ids, player_id=A, trigger_kind="after_dice_roll",
                                              timing_window_id=context["timing_window_id"]))
        attack = f"{source}:attack-{index:03d}"
        face, success, critical = attacks[index - 1]
        detail = dict(weapon_profile_id=shot["weapon_profile_id"], selected_weapon_ability_ids=[], is_psychic_attack=False,
                      roll_state=context["trigger_payload"]["dice_roll_state"], unmodified_roll=face, final_roll=face,
                      strength=4, toughness=4, target_number=4, critical_threshold=6, critical_is_threshold=False,
                      successful=success, critical=critical, skipped=False, modifier=0, capped_modifier=0)
        step = dict(step="wound", attack_index=index - 1, attack_context_id=attack, sequence_id=sequence,
                    pool_index=pool, payload=detail)
        add(STEP, step)
        if critical:
            add(STEP, dict(step, step="critical_wound"))
        if success:
            contexts.append(attack)
    if contexts:
        models = prior.UNITS[prior.TARGET]
        common = dict(target_unit_instance_id=prior.TARGET, wounded_model_ids=[], already_allocated_model_ids=[])
        group = dict(common, model_ids=models, group_id=viewer + "-allocation", role="non_character", wounds=2,
                     save=3, invulnerable_save=None, wounded=False, character_model_ids=[], bodyguard_model_ids=[],
                     role_evidence=["allocation-role:non_character"], legality_reasons=["legal_allocation_group"])
        scope = dict(common, alive_model_ids=models, attached_unit_bodyguard_model_ids=[],
                     attached_unit_character_model_ids=[], attacker_constraint=None)
        detail = dict(allocation_group=group, allocation_groups=[group], allocation_order_group_ids=[group["group_id"]],
                      allocation_context=scope, grouped_save_before_allocation=True, forced=True, attack_context_ids=contexts)
        add(STEP, dict(step="allocate", sequence_id=sequence, pool_index=pool, attack_index=0,
                       attack_context_id=source + ":grouped", payload=detail))
        for i, attack in enumerate(contexts):
            spec = dict(actor_id=B, expression=dict(quantity=1, sides=6, modifier=0), reroll_forbidden_rule_ids=[],
                        roll_type="attack_sequence.save.armour", reason=f"armour save for {models[0]} from {attack}")
            add("dice_rolled", dict(roll_id=alias("roll", i + 3), spec=spec, source="rng", values=[saves[i]], total=saves[i]))
        pending = offer(events[-len(contexts) + anchor], 5)
    else:
        add("attack_sequence_models_attacked", dict(turn, sequence_id=sequence, attack_phase="shooting",
            attacking_unit_instance_id=prior.SCOUT, model_instance_ids=[shot["attacker_model_instance_id"]]))
        pending = hits.replies(viewer, deep, outcomes=(hits.MISS, hits.MISS))[1]["projection"]["pending_decision"]
        pending["request_id"] = alias("request", 5)
    add("decision_requested", probe.fresh.decision(pending))
    view["pending_decision"] = pending
    view["battlefield_view"]["interaction"].update(request_id=pending["request_id"],
        selected_or_acting_entity_ids=[] if contexts else [prior.TARGET])
    meta["lifecycle_status"].update(pending_request_id=pending["request_id"], decision_type=pending["decision_type"],
                                    actor_id=pending["actor_id"])
    return prior.pair.skip.finish(meta, data, delta)


def steps(events, name):
    return [e["payload"] for e in events if e["event_type"] == STEP and e["payload"]["step"] == name]


class PairWounds495(unittest.TestCase):
    get = hits.PairHits495.get
    setUp = hits.PairHits495.setUp

    def stage(self, deep=False, **kwargs):
        self.responses = {p: replies(p, deep, **kwargs) for p in (A, B)}

    def verify(self, mode=SCOUT_FIRST):
        shot = probe.verify_pair_wounds(self.saved, mode)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])
        return shot

    def test_both_orders_all_original_attack_subsets_and_critical_results(self):
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            for pair in product((MISS, FAIL, WOUND, CRITICAL), repeat=2):
                with self.subTest(deep=deep, pair=pair):
                    self.stage(deep, attacks=pair)
                    before = deepcopy((self.saved, self.responses))
                    shot = self.verify(mode)
                    self.assertEqual(before, (self.saved, self.responses))
                    expected = [(i, item[0]) for i, item in enumerate(pair, 1) if item]
                    saved = [i for i, item in enumerate(pair, 1) if item and item[1]]
                    self.assertEqual(shot["wounds"], expected)
                    self.assertEqual(shot["wound_effects"], [(item[1], item[2], 4) for item in pair if item])
                    self.assertEqual(shot["saves"], list(zip(saved, (5, 2))))
                    for viewer in (A, B):
                        events = self.responses[viewer][2]["events"]
                        self.assertLessEqual(len(events), 128)
                        self.assertEqual(sum(e["event_type"] == "decision_recorded" for e in events), 19 + len(expected))

    def test_only_the_new_modes_accept_an_answered_wound(self):
        self.calls.clear()
        with self.assertRaises(SystemExit):
            self.verify(hits.SCOUT_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaises(SystemExit):
            self.verify()
        self.assertFalse(self.calls)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        for attacks in ((WOUND, MISS), (FAIL, FAIL)):
            self.stage(attacks=attacks)
            with self.assertRaises(SystemExit):
                probe.verify_pair_hits(self.saved, hits.SCOUT_FIRST)
        self.responses = {p: hits.replies(p) for p in (A, B)}
        probe.verify_pair_hits(self.saved, hits.SCOUT_FIRST)
        with self.assertRaises(SystemExit):
            self.verify()

    def test_matching_faces_still_require_the_correct_anchor_and_boundary(self):
        self.stage(saves=(3, 3))
        self.assertEqual(self.verify()["saves"], [(1, 3), (2, 3)])
        for viewer in (A, B):
            for change in (dict(anchor=1), dict(boundary=1), dict(attacks=(MISS, WOUND), boundary=-1)):
                with self.subTest(viewer=viewer, change=change), self.assertRaises(SystemExit):
                    self.responses[viewer] = replies(viewer, saves=(3, 3), **change)
                    self.verify()
            self.stage(saves=(3, 3))

    def test_wound_requests_cannot_reuse_an_earlier_window_even_with_consistent_copies(self):
        def identities(request):
            payload = request["payload"]
            window = payload["opportunity_window"]
            return (request["request_id"], window["window_id"], window["timing_window"]["descriptor"]["descriptor_id"],
                    window["state_hash"], payload["legal_action_fingerprint"])

        for viewer in (A, B):
            delta = self.responses[viewer][2]
            events = delta["events"]
            offers = [identities(e["payload"]) for e in events if e["event_type"] == "decision_requested"
                      and e["payload"]["decision_type"] == "use_stratagem"]
            for i in (2, 3):
                for old, current in zip(offers[i - 1], offers[i], strict=True):
                    changed = json.loads(json.dumps(events).replace(json.dumps(current), json.dumps(old)))
                    with patch.dict(delta, events=changed), self.assertRaisesRegex(
                            SystemExit, "repeated viewer alias|stale Scout window authority"):
                        self.verify()

    def test_both_free_wound_declines_must_keep_the_issued_die_and_attack(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            for index, entry in enumerate(steps(events, "wound")):
                detail = entry["payload"]
                position = next(i for i, e in enumerate(events) if e["payload"] is entry)
                asked, recorded, decline = (e["payload"] for e in events[position - 3:position])
                use, = (o for o in asked["options"] if o["option_id"] != DECLINE)
                for row, change in (
                    (asked, dict(actor_id=B)), (recorded["result"], dict(selected_option_id=use["option_id"])),
                    (recorded["result"], dict(payload={})), (decline, dict(player_id=B)),
                    (decline, dict(timing_window_id="other")), (decline, dict(result_id="other")),
                    (entry, dict(attack_index=1 - index)), (entry, dict(pool_index=1)), (entry, dict(sequence_id="other")),
                    (entry, dict(attack_context_id=steps(events, "wound")[1 - index]["attack_context_id"])),
                    (detail, dict(roll_state=steps(events, "wound")[1 - index]["payload"]["roll_state"])),
                    (detail, dict(successful=1)), (detail, dict(critical=True)), (detail, dict(toughness=True)),
                    (detail, dict(skipped=True)), (detail, dict(modifier=1)), (detail, dict(final_roll=1)),
                    (detail, dict(weapon_profile_id="other")), (detail, dict(selected_weapon_ability_ids=["other"])),
                ):
                    with self.subTest(viewer=viewer, index=index, change=next(iter(change))), \
                            patch.dict(row, change), self.assertRaises(SystemExit):
                        self.verify()

    def test_critical_wound_evidence_and_the_issued_result_flags_are_authoritative(self):
        self.stage(attacks=(CRITICAL, CRITICAL))
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            for step in steps(events, "critical_wound"):
                with patch.dict(step["payload"], final_roll=5), self.assertRaises(SystemExit):
                    self.verify()
            self.responses[viewer] = replies(viewer, attacks=((6, False, True), CRITICAL))
            with self.assertRaisesRegex(SystemExit, "critical wound"):
                self.verify()
            self.stage(attacks=(CRITICAL, CRITICAL))
        # Equal faces, different recorded outcomes. The observer follows the flags.
        self.stage(attacks=((5, False, False), WOUND))
        self.assertEqual(self.verify()["saves"], [(2, 5)])

    def test_forced_group_matches_both_the_original_contexts_and_the_intact_defenders(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            step, = steps(events, "allocate")
            detail = step["payload"]
            contexts, scope = detail["attack_context_ids"], detail["allocation_context"]
            group = detail["allocation_group"]
            for row, change in (
                (step, dict(attack_index=1)), (step, dict(attack_context_id=contexts[0])),
                (detail, dict(attack_context_ids=contexts[::-1])), (detail, dict(attack_context_ids=contexts[:1])),
                (detail, dict(forced=False)), (detail, dict(grouped_save_before_allocation=False)),
                (detail, dict(allocation_groups=[])), (detail, dict(allocation_order_group_ids=["other"])),
                (scope, dict(target_unit_instance_id=prior.SCOUT)), (scope, dict(alive_model_ids=[])),
                (group, dict(model_ids=group["model_ids"][:-1])), (group, dict(save=2)),
                (group, dict(wounded=True)), (group, dict(role_evidence=[])), (group, dict(group_id="")),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_both_original_saves_belong_to_b_and_the_correct_successful_attacks(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            dice = [e for e in events if e["event_type"] == "dice_rolled"]
            for index in (-2, -1):
                event = dice[index]
                die = event["payload"]
                for row, change in (
                    (event, dict(event_id=dice[0]["event_id"])), (die, dict(roll_id=dice[0]["payload"]["roll_id"])),
                    (die, dict(source="manual")), (die, dict(values=[True], total=True)),
                    (die["spec"], dict(actor_id=A)), (die["spec"], dict(roll_type="attack_sequence.save.invulnerable")),
                    (die["spec"], dict(reason=dice[-3 - index]["payload"]["spec"]["reason"])),
                    (die["spec"]["expression"], dict(quantity=2)),
                ):
                    with self.subTest(viewer=viewer, index=index, change=change), patch.dict(row, change), \
                            self.assertRaises(SystemExit):
                        self.verify()

    def test_b_is_the_defender_while_a_remains_active_in_both_public_views(self):
        for viewer in (A, B):
            meta, data, delta = self.responses[viewer]
            view = data["projection"]
            pending = view["pending_decision"]
            use, = (o for o in pending["options"] if o["option_id"] != DECLINE)
            window = pending["payload"]["opportunity_window"]
            paid, = (o for o in window["legal_actions"] if o["action_kind"] == "reroll")
            for row, change in (
                (view, dict(active_player_id=B)), (meta["lifecycle_status"], dict(actor_id=A)),
                (pending, dict(actor_id=A)), (window, dict(acting_player_id=B)),
                (window, dict(eligible_player_ids=[A])), (window, dict(priority_order=[A])),
                (window["timing_window"], dict(active_player_id=B)), (paid, dict(controller_id=A)),
                (paid, dict(target_ids=[prior.SCOUT])), (paid, dict(cost=[])),
                (use["payload"]["target_binding"], dict(target_player_id=A)),
                (use["payload"]["catalog_record"], dict(record_id="view-record-" + "a" * 64)),
                (pending["interaction"]["constraints"], dict(candidate_option_ids=[])),
                (view["public_command_point_ledgers"][1], dict(command_points=0)),
                (view, dict(public_stratagem_use_records=[{}])),
                (delta, dict(has_more=True)),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), \
                        patch.dict(delta["events"][-1], payload=probe.fresh.decision(pending)), self.assertRaises(SystemExit):
                    self.verify()

    def test_failed_wounds_require_completion_by_the_used_rifle_and_exact_remaining_groups(self):
        self.stage(attacks=(FAIL, FAIL))
        for viewer in (A, B):
            _, data, delta = self.responses[viewer]
            complete = delta["events"][-2]["payload"]
            pending = data["projection"]["pending_decision"]
            for row, change in (
                (complete, dict(sequence_id="other")), (complete, dict(model_instance_ids=[])),
                (pending["payload"], dict(group_ids=[])), (pending["options"][1], dict(label="other")),
            ):
                with patch.dict(row, change), patch.dict(delta["events"][-1], payload=probe.fresh.decision(pending)), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_histories_must_agree_and_stop_before_the_next_answer(self):
        for change in (dict(attacks=(WOUND, CRITICAL)), dict(saves=(5, 3)), dict(attacks=(MISS, MISS))):
            self.responses[B] = replies(B, **change)
            with self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify()
        self.stage()
        for viewer in (A, B):
            for kind in (None, "decision_recorded", "command_points_spent", "stratagem_used", "dice_rolled", STEP):
                reply = self.responses[viewer] = replies(viewer)
                events = reply[2]["events"]
                if kind is None:
                    del events[-5]
                else:
                    events.append(dict(event_id="view-event-" + "f" * 64, event_type=kind, payload={}))
                prior.pair.skip.finish(*reply)
                with self.subTest(kind=kind, viewer=viewer), self.assertRaises(SystemExit):
                    self.verify()
            self.stage()

    def test_cli_reads_the_same_range_receipt_and_only_reports_public_results(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        self.responses = {p: prior.board(prior.pair.replies(p)) for p in (A, B)}
        probe.run(["--prepare-pair-range", str(receipt)])
        saved = receipt.read_bytes()
        for deep, mode, attacks in ((False, SCOUT_FIRST, (MISS, CRITICAL)), (True, DEEP_FIRST, (FAIL, FAIL)),
                                    (True, DEEP_FIRST, (MISS, MISS))):
            self.stage(deep, attacks=attacks)
            probe.run([mode, str(receipt)])
            self.assertEqual(receipt.read_bytes(), saved)
        del self.responses[B][2]["events"][-1]["payload"]["request_id"]
        with self.assertRaises(SystemExit) as error:
            probe.run([mode, str(receipt)])
        report = output.getvalue()
        self.assertEqual(report.count("PASS - both histories"), 3)
        for text in ("first displayed group", "last displayed group", "vehicle then Deep Strike", "Deep Strike then vehicle",
                     "declined 1 wound re-roll for free", "attack 2 critical wound", "declined 2 wound re-rolls for free",
                     "No wound dice rolled", "B's first armour save unanswered", "A's four remaining groups unanswered"):
            self.assertIn(text, report)
        for private in ("synthetic", "view-", "group-", "copy-", prior.SCOUT, prior.TARGET, first.SESSION, str(root)):
            self.assertNotIn(private, report + str(error.exception))
