"""Synthetic Standard 49.5.0 player histories through two free Scout hit declines."""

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

group = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_group495.py"))))
prior, first, probe, A, B = group.prior, group.first, group.probe, group.A, group.B
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-hits-scout-first", "--verify-pair-hits-deep-first"
MISS, HIT, CRITICAL = (2, False, False), (5, True, False), (6, True, True)
DECLINE, STEP = "decline_stratagem_window", "attack_sequence_step"


def offer(original, event, alias, ordinal, boundary):
    # Repeat both option IDs and the catalog record. The authority, roll
    # and anchor belong only to this viewer's new opportunity.
    die = event["payload"]
    payload = original["payload"]
    window = payload["opportunity_window"]
    timing = window["timing_window"]
    first_die = payload["stratagem_context"]["trigger_payload"]["dice_roll_state"]["original_result"]
    names = {original["request_id"]: alias("request", ordinal), window["window_id"]: alias("window", ordinal),
             timing["descriptor"]["descriptor_id"]: alias("derived", ordinal),
             timing["trigger_event_id"]: event["event_id"], first_die["roll_id"]: die["roll_id"],
             first_die["spec"]["reason"]: die["spec"]["reason"], "attack_sequence.hit": die["spec"]["roll_type"],
             window["state_hash"]: f"{ordinal:064x}", payload["legal_action_fingerprint"]: f"{ordinal + 10:064x}"}

    def bind(value, field=None):
        if field == "sequence_number":
            return boundary
        if field in ("values", "current_values"):
            return die["values"].copy()
        if field in ("total", "current_total"):
            return die["total"]
        if isinstance(value, list):
            return [bind(item) for item in value]
        if isinstance(value, dict):
            return {key: bind(item, key) for key, item in value.items()}
        return names.get(value, value)

    return bind(original)


def replies(viewer, deep=False, *, outcomes=(HIT, HIT), pool=None, wound_faces=(3, 3), anchor=1, boundary=0):
    meta, data, delta = group.replies(viewer, deep, pool=pool, faces=tuple(item[0] for item in outcomes))
    view, events = data["projection"], delta["events"]
    original = view["pending_decision"]
    result = events[-4]["payload"]["result"]
    shot, = result["payload"]["gathered_group"]["contributions"]
    sequence = result["payload"]["sequence_id"]
    dice = events[-3:-1]
    turn = dict(game_id=first.GAME, battle_round=1, active_player_id=A, phase="shooting")

    def alias(family, i):
        return f"view-{family}-{first.BASE[viewer] + 800 + i:064x}"

    def add(kind, payload):
        events.append(dict(event_id=alias("event", len(events)), event_type=kind, payload=deepcopy(payload)))

    def ask(pending):
        add("decision_requested", probe.fresh.decision(pending))

    wounds = []
    for index, (face, successful, critical) in enumerate(outcomes, 1):
        if index == 2:
            ask(offer(original, dice[anchor], alias, index, delta["from_revision"] + len(events) + boundary))
        request = events[-1]["payload"]
        skip, = (o for o in request["options"] if o["option_id"] == DECLINE)
        ids = dict(request_id=request["request_id"], result_id=alias("result", index), decision_type="use_stratagem")
        answer = dict(ids, actor_id=A, selected_option_id=DECLINE, payload=skip["payload"])
        add("decision_recorded", dict(request=request, result=answer, record_id=alias("record", index)))
        context = request["payload"]["stratagem_context"]
        add("stratagem_window_declined", dict(turn, **ids, player_id=A, trigger_kind="after_dice_roll",
                                              timing_window_id=context["timing_window_id"]))
        attack = f"{sequence}:pool-{shot['pool_index'] + 1:03d}:attack-{index:03d}"
        detail = dict(weapon_profile_id=shot["weapon_profile_id"], is_psychic_attack=False, selected_weapon_ability_ids=[],
                      successful=successful, critical=critical, target_number=3, skipped=False, generated_hits=1,
                      unmodified_roll=face, final_roll=face, modifier=0, capped_modifier=0, minimum_unmodified_success=2,
                      critical_is_threshold=False, critical_threshold=6, success_requires_exact=False,
                      threshold_source_ids=["gw-11e-core-critical-hits:critical-hit-success-faq"],
                      unmodified_success_threshold_active=False, roll_state=context["trigger_payload"]["dice_roll_state"])
        step = dict(attack_index=index - 1, sequence_id=sequence, attack_context_id=attack, payload=detail,
                    pool_index=shot["pool_index"], step="hit")
        add(STEP, step)
        if critical:
            add(STEP, dict(step, step="critical_hit"))
        if successful:
            wound = wound_faces[index - 1]
            spec = dict(actor_id=A, expression=dict(quantity=1, sides=6, modifier=0), reroll_forbidden_rule_ids=[],
                        roll_type="attack_sequence.wound", reason="Wound roll for core-bolt-rifle:standard attack " + attack)
            wounds.append(dict(roll_id=alias("roll", index), source="rng", spec=spec, total=wound, values=[wound]))

    if wounds:
        for die in wounds:
            add("dice_rolled", die)
        pending = offer(original, events[-len(wounds)], alias, 3, delta["from_revision"] + len(events))
    else:
        add("attack_sequence_models_attacked", dict(turn, sequence_id=sequence, attack_phase="shooting",
            attacking_unit_instance_id=prior.SCOUT, model_instance_ids=[shot["attacker_model_instance_id"]]))
        pending = prior.replies(viewer, deep)[1]["projection"]["pending_decision"]
        pending["request_id"] = alias("request", 3)
        used = result["selected_option_id"]
        pending["options"] = [o for o in reversed(pending["options"]) if o["option_id"] != used]
        pending["payload"]["group_ids"].remove(used)
        pending["interaction"]["constraints"]["candidate_option_ids"] = [o["option_id"] for o in pending["options"]]
    ask(pending)
    view["pending_decision"] = pending
    view["battlefield_view"]["interaction"].update(request_id=pending["request_id"],
        selected_or_acting_entity_ids=[] if wounds else [prior.TARGET])
    meta["lifecycle_status"].update(pending_request_id=pending["request_id"], decision_type=pending["decision_type"])
    return prior.pair.skip.finish(meta, data, delta)


class PairHits495(unittest.TestCase):
    get = group.PairGroup495.get
    setUp = group.PairGroup495.setUp

    def stage(self, deep=False, **kwargs):
        self.responses = {p: replies(p, deep, **kwargs) for p in (A, B)}

    def verify(self, mode=SCOUT_FIRST):
        shot = probe.verify_pair_hits(self.saved, mode)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])
        return shot

    def test_both_routes_critical_steps_repeated_faces_and_all_wound_subsets(self):
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            for pair in product((MISS, HIT, CRITICAL), repeat=2):
                with self.subTest(deep=deep, pair=pair):
                    self.stage(deep, outcomes=pair)
                    before = deepcopy((self.saved, self.responses))
                    shot = self.verify(mode)
                    self.assertEqual(before, (self.saved, self.responses))
                    self.assertEqual(shot["pool"], 1 if deep else 3)
                    wounds = [(i, 3) for i, outcome in enumerate(pair, 1) if outcome[1]]
                    self.assertEqual(shot["wounds"], wounds)
                    extra = 8 + pair.count(CRITICAL) + max(1, len(wounds))
                    for viewer in (A, B):
                        events = self.responses[viewer][2]["events"]
                        self.assertEqual(len(events), 94 + (viewer == A) + extra)
                        self.assertEqual(sum(e["event_type"] == "decision_recorded" for e in events), 19)

    def test_original_stops_receipts_and_group_order_remain_distinct(self):
        self.calls.clear()
        with self.assertRaises(SystemExit):
            self.verify(group.SCOUT_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaises(SystemExit):
            self.verify()
        self.assertFalse(self.calls)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        with self.assertRaises(SystemExit):
            probe.verify_pair_group(self.saved, group.SCOUT_FIRST)
        self.stage(pool=1)
        with self.assertRaisesRegex(SystemExit, "finite answer"):
            self.verify()
        self.responses = {p: group.replies(p) for p in (A, B)}
        probe.verify_pair_group(self.saved, group.SCOUT_FIRST)
        with self.assertRaises(SystemExit):
            self.verify()

    def test_same_face_still_requires_the_original_second_anchor_and_new_boundary(self):
        for viewer in (A, B):
            for change in (dict(anchor=0), dict(boundary=1), dict(boundary=-1)):
                self.responses[viewer] = replies(viewer, **change)
                with self.subTest(viewer=viewer, change=change), self.assertRaises(SystemExit):
                    self.verify()
            self.stage()

    def test_consistent_replay_of_first_request_window_or_authority_is_rejected(self):
        def identities(request):
            payload = request["payload"]
            window = payload["opportunity_window"]
            return (request["request_id"], window["window_id"], window["timing_window"]["descriptor"]["descriptor_id"],
                    window["state_hash"], payload["legal_action_fingerprint"])

        for viewer in (A, B):
            delta = self.responses[viewer][2]
            events = delta["events"]
            earlier, later = (identities(events[i]["payload"]) for i in (-11, -7))
            for index, (old, current) in enumerate(zip(earlier, later, strict=True)):
                # Replace every copy, including both action submissions,
                # the matching command result and the decline event.
                replay = json.loads(json.dumps(events).replace(json.dumps(current), json.dumps(old)))
                with self.subTest(viewer=viewer, field=index), patch.dict(delta, events=replay), \
                        self.assertRaisesRegex(SystemExit, "repeated viewer alias|stale Scout window authority"):
                    self.verify()

    def test_intermediate_windows_bind_the_catalog_roll_cost_and_both_options(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            # Change both the event and its matching record, including the
            # free option's result when editing the nested submission.
            for offset in (-11, -7):
                issued = events[offset]["payload"]
                record = events[offset + 1]["payload"]
                window = issued["payload"]["opportunity_window"]
                decline, use = sorted(issued["options"], key=lambda o: o["option_id"])
                catalog = use["payload"]["catalog_record"]
                previous = next(e["payload"]["record_id"] for e in events if e["event_type"] == "decision_recorded")
                trigger = issued["payload"]["stratagem_context"]["trigger_payload"]
                for row, change in (
                    (issued, dict(actor_id=B)), (issued, dict(decision_type="select_dice_reroll")),
                    (issued, dict(options=[decline, decline])), (catalog, dict(record_id=previous)),
                    (catalog["definition"], dict(command_point_cost=0)), (catalog, dict(disabled=True)),
                    (use["payload"]["opportunity_submission"], dict(legal_action_fingerprint="d" * 64)),
                    (window["legal_actions"][1]["cost"][0], dict(amount=0)),
                    (trigger, dict(affected_unit_instance_id=prior.TARGET)),
                    (trigger["dice_roll_state"], dict(rerolls=[{}])),
                    (decline["payload"]["opportunity_submission"], dict(revision=2)),
                    (window["timing_window"]["descriptor"], dict(source_step="attack_sequence.wound")),
                ):
                    with self.subTest(offset=offset, change=change), patch.dict(row, change), \
                            patch.dict(record, request=deepcopy(issued)), \
                            patch.dict(record["result"], payload=deepcopy(decline["payload"])), self.assertRaises(SystemExit):
                        self.verify()

    def test_exact_decision_decline_and_hit_effect_are_required_for_each_attack(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            for offset in (-10, -6):
                record, declined, step = [event["payload"] for event in events[offset:offset + 3]]
                result, detail = record["result"], step["payload"]
                other = events[-6 if offset == -10 else -10]["payload"]
                for row, change in (
                    (record, dict(record_id=other["record_id"])), (record, dict(request=other["request"])),
                    (result, dict(actor_id=B)), (result, dict(selected_option_id="command-reroll")),
                    (result, dict(payload=other["result"]["payload"])), (result, dict(result_id=other["result"]["result_id"])),
                    (declined, dict(timing_window_id=other["request"]["payload"]["opportunity_window_id"])),
                    (declined, dict(request_id=other["request"]["request_id"])), (declined, dict(player_id=B)),
                    (declined, dict(result_id="wrong")), (declined, dict(phase="movement")),
                    (step, dict(pool_index=0)), (step, dict(attack_index=True)), (step, dict(step="wound")),
                    (step, dict(sequence_id="other")), (step, dict(attack_context_id="other")),
                    (detail, dict(roll_state=other["request"]["payload"]["stratagem_context"]["trigger_payload"]["dice_roll_state"])),
                    (detail, dict(skipped=True)), (detail, dict(successful=1)), (detail, dict(critical=True)),
                    (detail, dict(unmodified_roll=2)), (detail, dict(final_roll=True)), (detail, dict(generated_hits=2)),
                    (detail, dict(weapon_profile_id="other")), (detail, dict(is_psychic_attack=True)),
                    (detail, dict(threshold_source_ids=[])), (detail, dict(target_number=True)),
                ):
                    with self.subTest(offset=offset, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                        self.verify()

    def test_critical_steps_are_exactly_once_and_their_hits_must_succeed(self):
        self.stage(outcomes=(CRITICAL, CRITICAL))
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            critical = [e["payload"] for e in events if e["event_type"] == STEP and e["payload"]["step"] == "critical_hit"]
            self.assertEqual(len(critical), 2)
            for step in critical:
                with patch.dict(step["payload"], final_roll=5), self.assertRaises(SystemExit):
                    self.verify()
            self.responses[viewer] = replies(viewer, outcomes=((6, False, True), CRITICAL))
            with self.assertRaises(SystemExit):
                self.verify()
            self.stage(outcomes=(CRITICAL, CRITICAL))

    def test_wounds_use_only_successful_attack_ordinals_and_the_first_wound_anchor(self):
        for viewer in (A, B):
            for pair in ((MISS, HIT), (HIT, HIT)):
                self.stage(outcomes=pair)
                _, data, delta = self.responses[viewer]
                pending = data["projection"]["pending_decision"]
                events = delta["events"]
                other_die = next(e for e in events if e["event_type"] == "dice_rolled"
                                 and e["payload"]["spec"]["roll_type"] == "attack_sequence.hit")
                for event in events[-1 - pair.count(HIT):-1]:
                    die = event["payload"]
                    for row, change in (
                        (event, dict(event_id=other_die["event_id"])), (die, dict(roll_id=other_die["payload"]["roll_id"])),
                        (die, dict(values=[True], total=True)), (die, dict(source="manual")),
                        (die["spec"], dict(reason=die["spec"]["reason"][:-1] + "3")),
                        (die["spec"], dict(roll_type="attack_sequence.hit")), (die["spec"], dict(actor_id=B)),
                        (die["spec"]["expression"], dict(sides=3)),
                    ):
                        with self.subTest(change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                            self.verify()
                window = pending["payload"]["opportunity_window"]
                use, = (o for o in pending["options"] if o["option_id"] != DECLINE)
                for row, change in (
                    (window, dict(anchor_event_ids=[other_die["event_id"]])),
                    (window, dict(sequence_number=window["sequence_number"] - 1)),
                    (window["timing_window"], dict(trigger_event_id=other_die["event_id"])),
                    (pending["interaction"]["constraints"], dict(candidate_option_ids=[])),
                    (use["payload"]["catalog_record"], dict(record_id="view-record-" + "c" * 64)),
                ):
                    with patch.dict(row, change), patch.dict(events[-1], payload=probe.fresh.decision(pending)), \
                            self.assertRaises(SystemExit):
                        self.verify()

    def test_two_misses_require_the_bearer_and_exact_four_original_groups(self):
        self.stage(outcomes=(MISS, MISS))
        for viewer in (A, B):
            _, data, delta = self.responses[viewer]
            events = delta["events"]
            completed = events[-2]["payload"]
            pending = data["projection"]["pending_decision"]
            option = pending["options"][0]
            rifle = option["payload"]["gathered_group"]
            for row, change in (
                (completed, dict(sequence_id="wrong")), (completed, dict(model_instance_ids=[])),
                (completed, dict(model_instance_ids=[rifle["signature"]["attacker_model_instance_id"]])),
                (completed, dict(attacking_unit_instance_id=prior.TARGET)), (completed, dict(attack_phase="fight")),
                (pending["payload"], dict(group_ids=pending["payload"]["group_ids"][:-1])),
                (pending["payload"], dict(sequence_id="other")), (rifle, dict(total_attacks=3)),
                (rifle["contributions"][0], dict(pool_index=3)), (rifle["contributions"][0], dict(weapon_instance_id="other")),
                (rifle["signature"], dict(target_visible_model_ids=[])), (option, dict(label="other")),
            ):
                with self.subTest(change=change), patch.dict(row, change), \
                        patch.dict(events[-1], payload=probe.fresh.decision(pending)), self.assertRaises(SystemExit):
                    self.verify()
            # A self-consistent group list must still exclude the used rifle.
            selection = events[-13]["payload"]
            used, = [o for o in selection["request"]["options"] if o["option_id"] == selection["result"]["selected_option_id"]]
            options = [used, *pending["options"][1:]]
            ids = [o["option_id"] for o in options]
            with patch.dict(pending, options=options), patch.dict(pending["payload"], group_ids=ids), \
                    patch.dict(pending["interaction"]["constraints"], candidate_option_ids=ids), \
                    patch.dict(events[-1], payload=probe.fresh.decision(pending)), self.assertRaises(SystemExit):
                self.verify()

    def test_player_histories_must_agree_even_when_individually_valid(self):
        for change in (dict(wound_faces=(3, 5)), dict(outcomes=(HIT, CRITICAL)), dict(outcomes=(MISS, MISS)),
                       dict(pool=1)):
            self.responses[B] = replies(B, **change)
            with self.subTest(change=change), self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify()

    def test_stale_history_wrong_points_and_changed_board_fail_for_either_viewer(self):
        for viewer, other in ((A, B), (B, A)):
            meta, data, delta = self.responses[viewer]
            view = data["projection"]
            rows = view["battlefield_view"]["authoritative"]["models_by_id"]
            for row, change in (
                (meta["visibility"], dict(player_id=other)), (view, dict(viewer_player_id=other)),
                (view, dict(active_player_id=B)), (view, dict(battle_round=2)), (view, dict(pending_proposal={})),
                (view, dict(public_stratagem_use_records=[{}])), (view["public_command_point_ledgers"][0], dict(command_points=0)),
                (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                (rows[prior.UNITS[prior.SCOUT][0]]["pose"]["position"], dict(y_inches=40)),
                (rows[prior.UNITS[prior.TARGET][1]], dict(state="destroyed")),
                (view["battlefield_view"]["interaction"], dict(selected_or_acting_entity_ids=[prior.SCOUT])),
                (delta, dict(has_more=True)), (delta, dict(supplied_cursor=self.saved["baseline"][other]["cursor"])),
                (delta, dict(to_revision=delta["to_revision"] - 1)), (delta, dict(projection_state_hash="d" * 64)),
                (delta["events"][-1]["payload"], dict(request_id=delta["events"][-7]["payload"]["request_id"])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_missing_repeated_or_additional_events_never_pass(self):
        for viewer in (A, B):
            for kind in (None, "decision_recorded", "dice_rolled", "command_points_spent", "stratagem_used",
                         "command_reroll_resolved", "attack_sequence_auto_selection_recorded", STEP):
                reply = self.responses[viewer] = replies(viewer)
                events = reply[2]["events"]
                if kind is None:
                    del events[-5]
                else:
                    events.append(dict(event_id="view-event-" + "f" * 64, event_type=kind, payload={}))
                prior.pair.skip.finish(*reply)
                with self.subTest(viewer=viewer, kind=kind), self.assertRaises(SystemExit):
                    self.verify()
            self.stage()

    def test_cli_reuses_receipt_and_reports_only_public_outcomes(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        self.responses = {p: prior.board(prior.pair.replies(p)) for p in (A, B)}
        probe.run(["--prepare-pair-range", str(receipt)])
        saved = receipt.read_bytes()
        for deep, mode, pair in ((False, SCOUT_FIRST, (MISS, CRITICAL)), (True, DEEP_FIRST, (MISS, MISS))):
            self.stage(deep, outcomes=pair)
            probe.run([mode, str(receipt)])
            del self.responses[B][2]["events"][-1]["payload"]["request_id"]
            with self.assertRaises(SystemExit) as error:
                probe.run([mode, str(receipt)])
            self.assertEqual(receipt.read_bytes(), saved)
        report = output.getvalue()
        self.assertEqual(report.count("two free declines"), 2)
        for text in ("first displayed group", "last displayed group", "vehicle then Deep Strike", "Deep Strike then vehicle",
                     "miss, critical hit", "wound roll for attack 2 unanswered", "four remaining groups unanswered"):
            self.assertIn(text, report)
        for private in ("synthetic", "view-", "group-", "copy-", prior.SCOUT, prior.TARGET, first.SESSION, str(root)):
            self.assertNotIn(private, report + str(error.exception))


if __name__ == "__main__":
    unittest.main()
