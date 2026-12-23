"""Synthetic 49.5.0 histories through B's free armour declines and unanswered allocation."""

import io
import json
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

wounds = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_wounds495.py"))))
prior, first, probe, A, B = wounds.prior, wounds.first, wounds.probe, wounds.A, wounds.B
MISS, FAIL, WOUND, CRITICAL = wounds.MISS, wounds.FAIL, wounds.WOUND, wounds.CRITICAL
SCOUT_FIRST = "--verify-pair-scout-saves-scout-first"
DEEP_FIRST = "--verify-pair-scout-saves-deep-first"
ALLOCATE = "select_damage_allocation_model"


def allocation(events, state, index, ids):
    group, = wounds.steps(events, "allocate")
    shot, = next(e["payload"]["result"]["payload"]["gathered_group"]["contributions"] for e in events
                 if e["event_type"] == "decision_recorded"
                 and e["payload"]["result"]["decision_type"] == "select_attack_weapon_group")

    def roll(kind):
        step, = (s for s in wounds.steps(events, kind) if s["attack_index"] == index)
        detail = deepcopy(step["payload"])
        for field in ("is_psychic_attack", "weapon_profile_id", "selected_weapon_ability_ids"):
            del detail[field]
        return step["attack_context_id"], detail

    _, hit = roll("hit")
    context, wound = roll("wound")
    attack = dict(sequence_id=group["sequence_id"], pool_index=group["pool_index"], attack_index=index,
                  generated_hit_index=0, source_phase="shooting", attack_context_id=context,
                  attacker_player_id=A, defender_player_id=B, attacking_unit_instance_id=prior.SCOUT,
                  target_unit_instance_id=prior.TARGET, weapon_instance_id=shot["weapon_instance_id"],
                  attacker_model_instance_id=shot["attacker_model_instance_id"], weapon_profile_id="core-bolt-rifle:standard",
                  hit_roll=hit, wound_roll=wound, save_options=[], allocation=None, is_psychic_attack=False,
                  damage_profile=dict(fixed_damage=1, dice_expression=None), selected_weapon_ability_ids=[])
    return dict(selection_kind="damage_allocation_model", attack_context=attack, legal_model_ids=ids,
                allocation_context=deepcopy(group["payload"]["allocation_context"]),
                allocation_group=deepcopy(group["payload"]["allocation_group"]),
                save_die=dict(attack_context=deepcopy(attack), value=state["current_total"], roll_state=deepcopy(state)))


def replies(viewer, deep=False, *, attacks=(WOUND, WOUND), saves=(5, 2), anchor=1, boundary=0, selected=None):
    meta, data, delta = wounds.replies(viewer, deep, attacks=attacks, saves=saves)
    view, events = data["projection"], delta["events"]
    ids = prior.UNITS[prior.TARGET][:]
    view["model_display_by_id"] = {m: dict(model_instance_id=m, unit_instance_id=prior.TARGET, visible_status="visible",
                                          wounds_remaining=2, starting_wounds=2) for m in ids}
    dice = [e for e in events if e["event_type"] == "dice_rolled"
            and e["payload"]["spec"]["roll_type"] == "attack_sequence.save.armour"]
    if not dice:
        return meta, data, delta
    original = view["pending_decision"]

    def alias(family, i):
        return f"view-{family}-{first.BASE[viewer] + 1400 + i:064x}"

    def add(kind, payload):
        events.append(dict(event_type=kind, event_id=alias("event", len(events)), payload=deepcopy(payload)))

    states = []
    for i in range(len(dice)):
        if i:
            offer = wounds.hits.offer(original, dice[anchor], alias, 6, delta["from_revision"] + len(events) + boundary)
            add("decision_requested", probe.fresh.decision(offer))
        request = events[-1]["payload"]
        skip, = (o for o in request["options"] if o["option_id"] == wounds.DECLINE)
        answer = dict(request_id=request["request_id"], result_id=alias("result", i), decision_type="use_stratagem")
        result = dict(answer, actor_id=B, selected_option_id=wounds.DECLINE, payload=skip["payload"])
        add("decision_recorded", dict(request=request, result=result, record_id=alias("record", i)))
        context = request["payload"]["stratagem_context"]
        states.append(context["trigger_payload"]["dice_roll_state"])
        add("stratagem_window_declined", dict(answer, player_id=B, game_id=first.GAME, active_player_id=A,
            battle_round=1, phase="shooting", trigger_kind="after_dice_roll", timing_window_id=context["timing_window_id"]))

    # The order for walking the saves can differ from the two offer windows.
    if selected is None:
        selected = int(len(dice) == 2 and saves[1] < saves[0])
    index = [i for i, item in enumerate(attacks) if item and item[1]][selected]
    body = allocation(events, states[selected], index, ids)
    options = [dict(option_id=m, label=m, payload=dict(submission_kind=ALLOCATE, selected_model_id=m)) for m in ids]
    key = alias("request", 7)
    pending = view["pending_decision"] = dict(original, request_id=key, decision_type=ALLOCATE, options=options, payload=body)
    interaction = pending["interaction"]
    interaction.update(required_inputs=["selected_entities"], interaction_kind="entity_selection",
                       display_hints=dict(confirm_label="Confirm Selection", decline_label=None))
    interaction["constraints"].update(candidate_option_ids=ids[:], entity_kinds=["model"])
    interaction["submission_variants"][0].update(interaction_kind="entity_selection", required_inputs=["selected_entities"],
                                                  display_label="Confirm Selection")
    add("decision_requested", probe.fresh.decision(pending))
    meta["lifecycle_status"].update(pending_request_id=key, decision_type=ALLOCATE)
    refs = [dict(reference_kind="decision_option", reference_id=m) for m in ids]
    view["battlefield_view"]["interaction"].update(request_id=key, legal_candidate_refs=refs)
    return prior.pair.skip.finish(meta, data, delta)


class PairSaves495(unittest.TestCase):
    get = wounds.PairWounds495.get
    setUp = wounds.PairWounds495.setUp

    def stage(self, deep=False, **kwargs):
        self.responses = {p: replies(p, deep, **kwargs) for p in (A, B)}

    def verify(self, mode=SCOUT_FIRST):
        shot = probe.verify_pair_saves(self.saved, mode)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])
        return shot

    def test_zero_one_or_two_saves_and_first_allocation_in_both_orders(self):
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            for attacks, saves, allocation_index in (
                ((MISS, MISS), (), None), ((FAIL, FAIL), (), None),
                ((WOUND, MISS), (6,), 1), ((MISS, WOUND), (1,), 2), ((FAIL, CRITICAL), (4,), 2),
                ((CRITICAL, WOUND), (2, 5), 1), ((WOUND, WOUND), (5, 2), 2), ((CRITICAL, CRITICAL), (3, 3), 1),
            ):
                with self.subTest(deep=deep, attacks=attacks, saves=saves):
                    self.stage(deep, attacks=attacks, saves=saves)
                    before = deepcopy((self.saved, self.responses))
                    shot = self.verify(mode)
                    self.assertEqual(before, (self.saved, self.responses))
                    indices = [i for i, item in enumerate(attacks, 1) if item and item[1]]
                    self.assertEqual(shot["saves"], list(zip(indices, saves, strict=True)))
                    self.assertEqual(shot["allocation_attack"], allocation_index)
                    for viewer in (A, B):
                        events = self.responses[viewer][2]["events"]
                        self.assertLessEqual(len(events), 128)
                        answers = sum(e["event_type"] == "decision_recorded" for e in events)
                        self.assertEqual(answers, 19 + sum(item is not None for item in attacks) + len(saves))
                        self.assertEqual(events[-1]["payload"]["decision_type"], ALLOCATE if saves else probe.GROUP)

    def test_separate_modes_receipt_and_previous_stop(self):
        self.calls.clear()
        with self.assertRaises(SystemExit):
            self.verify(wounds.SCOUT_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaises(SystemExit):
            self.verify()
        self.assertEqual(self.calls, [])
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        with self.assertRaises(SystemExit):
            probe.verify_pair_wounds(self.saved, wounds.SCOUT_FIRST)
        self.responses = {p: wounds.replies(p) for p in (A, B)}
        probe.verify_pair_wounds(self.saved, wounds.SCOUT_FIRST)
        with self.assertRaises(SystemExit):
            self.verify()

    def test_both_declines_use_their_own_request_and_free_option(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            for start in (-7, -4):
                asked, answer, decline = [e["payload"] for e in events[start:start + 3]]
                result = answer["result"]
                paid, = (o for o in asked["options"] if o["option_id"] != wounds.DECLINE)
                for row, change in (
                    (asked, dict(actor_id=A)), (asked["payload"]["opportunity_window"], dict(acting_player_id=B)),
                    (paid["payload"]["target_binding"], dict(target_unit_instance_id=prior.SCOUT)),
                    (answer["request"], dict(request_id="other")), (result, dict(actor_id=A)),
                    (result, dict(selected_option_id=paid["option_id"], payload=paid["payload"])),
                    (result, dict(payload={})), (decline, dict(active_player_id=B)), (decline, dict(player_id=A)),
                    (decline, dict(result_id="other")), (decline, dict(timing_window_id="other")),
                ):
                    with self.subTest(viewer=viewer, start=start, field=next(iter(change))), patch.dict(row, change), \
                            self.assertRaises(SystemExit):
                        self.verify()

    def test_second_anchor_predates_the_first_answer_but_the_boundary_does_not(self):
        for viewer in (A, B):
            for change in (dict(anchor=0), dict(boundary=-3), dict(boundary=1), dict(selected=1)):
                self.stage(saves=(3, 3))
                self.responses[viewer] = replies(viewer, saves=(3, 3), **change)
                with self.subTest(viewer=viewer, change=change), self.assertRaises(SystemExit):
                    self.verify()
            self.stage()
            self.responses[viewer] = replies(viewer, selected=0)
            with self.assertRaisesRegex(SystemExit, "model choice"):
                self.verify()

    def test_consistent_reuse_of_a_prior_save_authority_is_rejected(self):
        def authorities(entry):
            request = entry["payload"]
            payload = request["payload"]
            window = payload["opportunity_window"]
            return (request["request_id"], window["window_id"], window["state_hash"],
                    window["timing_window"]["descriptor"]["descriptor_id"], payload["legal_action_fingerprint"])

        for viewer in (A, B):
            delta = self.responses[viewer][2]
            events = delta["events"]
            for old, current in zip(authorities(events[-7]), authorities(events[-4]), strict=True):
                changed = json.loads(json.dumps(events).replace(json.dumps(current), json.dumps(old)))
                with patch.dict(delta, events=changed), self.assertRaisesRegex(
                        SystemExit, "repeated viewer alias|stale Scout window authority"):
                    self.verify()

    def test_allocation_binds_the_same_viewers_group_rifle_roll_and_five_options(self):
        for viewer in (A, B):
            _, data, delta = self.responses[viewer]
            pending = data["projection"]["pending_decision"]
            options, body = pending["options"], pending["payload"]
            die, attack = body["save_die"], body["attack_context"]
            other = self.responses[B if viewer == A else A][1]["projection"]["pending_decision"]["payload"]
            for row, change in (
                (body, dict(selection_kind="other")), (body, dict(legal_model_ids=body["legal_model_ids"][1:])),
                (body, dict(allocation_group=other["allocation_group"])), (body["allocation_group"], dict(wounded=True)),
                (body["allocation_context"], dict(alive_model_ids=[])), (body["allocation_context"], dict(attacker_constraint={})),
                (body, dict(save_die=other["save_die"])), (die, dict(value=1)), (die["roll_state"], dict(rerolls=[{}])),
                (die["roll_state"]["original_result"], dict(roll_id=other["save_die"]["roll_state"]["original_result"]["roll_id"])),
                (die["attack_context"], dict(defender_player_id=A)), (attack, dict(attack_index=0)),
                (attack, dict(attacker_model_instance_id="other")), (attack, dict(weapon_instance_id="other")),
                (attack, dict(save_options=[{}])), (attack, dict(allocation={})), (attack["hit_roll"], dict(successful=False)),
                (attack["wound_roll"], dict(critical=True)), (attack["damage_profile"], dict(fixed_damage=2)),
                (pending, dict(options=options[:4])), (options[0], dict(label="other")),
                (options[4], dict(option_id=options[0]["option_id"])), (options[3]["payload"], dict(submission_kind="other")),
                (options[1]["payload"], dict(selected_model_id=options[0]["option_id"])),
            ):
                # Keep the last public event and projection consistent with each other.
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        patch.dict(delta["events"][-1], payload=probe.fresh.decision(pending)), self.assertRaises(SystemExit):
                    self.verify()

    def test_defenders_interaction_and_unspent_points_in_each_view(self):
        for viewer in (A, B):
            meta, data, _ = self.responses[viewer]
            view = data["projection"]
            pending = view["pending_decision"]
            ui = pending["interaction"]
            limits = ui["constraints"]
            cards = view["model_display_by_id"]
            for row, change in (
                (meta["lifecycle_status"], dict(actor_id=A)), (view, dict(active_player_id=B)),
                (pending, dict(actor_id=A)), (pending, dict(is_parameterized=True)), (view, dict(pending_proposal={})),
                (ui, dict(selected_entity_ids=[prior.TARGET])), (ui, dict(required_inputs=[])), (ui, dict(submission_variants=[])),
                (limits, dict(candidate_option_ids=limits["candidate_option_ids"][::-1])), (limits, dict(entity_kinds=["unit"])),
                (limits, dict(minimum_selections=True)), (limits, dict(maximum_selections=2)),
                (view["battlefield_view"]["interaction"], dict(legal_candidate_refs=[])),
                (view["public_command_point_ledgers"][1], dict(command_points=0)), (view, dict(public_stratagem_use_records=[{}])),
                (view, dict(model_display_by_id={})), (cards[prior.UNITS[prior.TARGET][4]], dict(starting_wounds=1)),
                (cards[prior.UNITS[prior.TARGET][0]], dict(wounds_remaining=1)),
                (cards[prior.UNITS[prior.TARGET][2]], dict(visible_status="hidden")),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_no_wound_still_requires_all_four_remaining_groups_and_five_intact_scouts(self):
        self.stage(attacks=(FAIL, MISS))
        for viewer in (A, B):
            _, data, delta = self.responses[viewer]
            view = data["projection"]
            pending = view["pending_decision"]
            card = view["model_display_by_id"][prior.UNITS[prior.TARGET][1]]
            for row, change in ((card, dict(wounds_remaining=0)), (pending["payload"], dict(group_ids=[])),
                                (pending["options"][2], dict(label="other"))):
                with patch.dict(row, change), patch.dict(delta["events"][-1], payload=probe.fresh.decision(pending)), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_disagreement_missing_decline_extra_roll_and_early_resolution_fail_closed(self):
        for change in (dict(saves=(4, 2)), dict(attacks=(MISS, WOUND)), dict(attacks=(MISS, FAIL))):
            self.responses[B] = replies(B, **change)
            with self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify()
        for viewer in (A, B):
            self.stage()
            for where, kind in ((-2, None), (-4, "dice_rolled"), (-1, wounds.STEP), (None, "decision_recorded"),
                                (None, "stratagem_used"), (None, "command_points_spent"), (None, wounds.STEP)):
                reply = self.responses[viewer] = replies(viewer)
                events = reply[2]["events"]
                if kind is None:
                    del events[where]
                else:
                    events.insert(where or len(events), dict(event_id="view-event-" + "f" * 64, event_type=kind, payload={}))
                prior.pair.skip.finish(*reply)
                with self.subTest(viewer=viewer, kind=kind), self.assertRaises(SystemExit):
                    self.verify()

    def test_cli_keeps_the_range_receipt_and_reports_only_the_public_stop(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        before = receipt.read_bytes()
        for deep, mode, attacks in ((False, SCOUT_FIRST, (MISS, WOUND)), (True, DEEP_FIRST, (FAIL, FAIL)),
                                    (True, DEEP_FIRST, (WOUND, WOUND))):
            self.stage(deep, attacks=attacks)
            probe.run([mode, str(receipt)])
            self.assertEqual(receipt.read_bytes(), before)
        del self.responses[B][2]["events"][-1]["payload"]["request_id"]
        with self.assertRaises(SystemExit) as error:
            probe.run([mode, str(receipt)])
        report = output.getvalue()
        self.assertEqual(report.count("PASS - both histories"), 3)
        for text in ("first displayed group", "last displayed group", "B declined 1 armour re-roll for free",
                     "B declined 2 armour re-rolls for free", "B's damage allocation for attack 2 (one of five intact Scouts) unanswered",
                     "No armour dice rolled", "A's four remaining groups unanswered", "1 CP and 0 VP each"):
            self.assertIn(text, report)
        for private in ("synthetic", "view-", "copy-", prior.SCOUT, prior.TARGET, first.SESSION, str(root)):
            self.assertNotIn(private, report + str(error.exception))
