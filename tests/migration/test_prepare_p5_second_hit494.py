"""Synthetic second-hit histories. No host, private sessions, credentials or live commands."""

import importlib.util
import json
import runpy
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("prepare_p5_second_hit494", here / "prepare_p5_second_hit494.py")
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_normal_hit494.py")))
A, B, SESSION = prior.A, prior.B, prior.SESSION
squad = prior.prior.prior
VARIABLE = "WH_P5SECONDHIT494_DISPOSABLE_SESSION"
DECLINE = "decline_stratagem_window"
MISS, HIT, CRITICAL = (False, False), (True, False), (True, True)


def bind_window(view, events, start, suffix):
    # Keep the event and both nested submissions in this viewer's namespace.
    request = view["pending_decision"]
    window = request["payload"]["opportunity_window"]
    window["sequence_number"] = start + len(events) - 1
    window["timing_window"]["descriptor"]["descriptor_id"] += suffix
    for option in request["options"]:
        option["payload"]["opportunity_submission"]["sequence_number"] = window["sequence_number"]
    events[-1]["payload"] = deepcopy(check.ow.decision(request))


def kept_both(viewer, events, outcome):
    issued = events[-1]["payload"]
    decline, = (o for o in issued["options"] if o["option_id"] == DECLINE)
    ids = dict(request_id=issued["request_id"], decision_type="use_stratagem", result_id=viewer + "-second-result")
    result = dict(ids, actor_id=A, selected_option_id=DECLINE, payload=deepcopy(decline["payload"]))
    record = dict(record_id=viewer + "-record-second", request=deepcopy(issued), result=result)
    context = issued["payload"]["stratagem_context"]
    declined = dict(squad.TURN, **ids, player_id=A, timing_window_id=context["timing_window_id"],
                    trigger_kind="after_dice_roll")
    state = context["trigger_payload"]["dice_roll_state"]
    detail = dict(weapon_profile_id="core-bolt-rifle:standard", selected_weapon_ability_ids=[], is_psychic_attack=False,
                  successful=outcome[0], critical=outcome[1], skipped=False, generated_hits=1,
                  roll_state=deepcopy(state), unmodified_roll=state["current_total"])
    step = dict(sequence_id=viewer + "-sequence", attack_context_id=viewer + "-sequence:pool-002:attack-002",
                attack_index=1, pool_index=1, step="hit", payload=detail)
    rows = [("decision_recorded", record), ("stratagem_window_declined", declined), ("attack_sequence_step", step)]
    if outcome[1]:
        rows.append(("attack_sequence_step", dict(deepcopy(step), step="critical_hit")))
    return rows


def last_rifle(viewer, groups):
    issued = check.ow.decision(groups["pending_decision"])
    remaining = deepcopy(issued["options"][1 if viewer == A else 0])
    option_id = remaining["option_id"]
    choice = dict(issued, request_id=viewer + "-automatic-group", options=[remaining],
                  payload=dict(issued["payload"], group_ids=[option_id]))
    ids = dict(request_id=choice["request_id"], decision_type="select_attack_weapon_group",
               selected_option_id=option_id, result_id=viewer + "-automatic-result")
    result = dict(ids, actor_id=A, payload=remaining["payload"])
    auto = dict(record_id=viewer + "-record-last", request=choice, result=result)
    completed = dict(squad.TURN, attack_phase="shooting", attacking_unit_instance_id=squad.UNIT,
                     model_instance_ids=[squad.SCOUTS[A][0]], sequence_id=viewer + "-sequence")
    return [("attack_sequence_models_attacked", completed), ("decision_requested", choice),
            ("decision_recorded", auto), ("attack_sequence_auto_selection_recorded", ids)]


def new_rolls(viewer, kind, indices, faces):
    for index, face in zip(indices, faces, strict=True):
        pool = 1 if kind == "hit" else 2
        attack = f"{viewer}-sequence:pool-{pool:03d}:attack-{index:03d}"
        spec = dict(actor_id=A, expression=dict(quantity=1, sides=6, modifier=0), reroll_forbidden_rule_ids=[],
                    roll_type="attack_sequence." + kind,
                    reason=f"{kind.capitalize()} roll for core-bolt-rifle:standard attack {attack}")
        yield "dice_rolled", dict(roll_id=f"{viewer}-new-roll-{index}", source="rng", spec=spec, values=[face], total=face)


def next_offer(viewer, view, events, kind, number, start):
    die = events[-number]
    end = deepcopy(view)
    request = end["pending_decision"]
    request["request_id"] = viewer + "-follow-up"
    armour = prior.prior.armour
    asked = dict(event_id=viewer + "-final", event_type="decision_requested")
    armour.offer(viewer, end, [deepcopy(die), asked, None], die["payload"]["total"])
    encoded = json.dumps(request).replace('"movement"', '"shooting"').replace(armour.ROLL, "attack_sequence." + kind)
    encoded = encoded.replace(viewer + "-save-window", viewer + "-new-window")
    end["pending_decision"] = json.loads(encoded.replace("synthetic save", die["payload"]["spec"]["reason"]))
    events.append(asked)
    bind_window(end, events, start, "-next")
    return end


class SecondHitTests(squad.prior.SnapCase):
    def setUp(self):
        self.base, self.stage, self.delta = {A: 90, B: 57}, 0, {}
        self.views, self.events, self.start = {}, {}, {}
        self.enterContext(patch.object(check.os, "environ", {VARIABLE: SESSION}))
        self.enterContext(patch.object(check.first.use, "prepare", side_effect=self.opening))
        self.projections = self.enterContext(patch.object(check.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(check.core, "request", side_effect=self.read))
        self.sent = self.enterContext(patch.object(check.ow, "command", side_effect=self.advance))

    def opening(self):
        baseline = {p: check.first.use.before_use(SESSION, p)[0] for p in (A, B)}
        return dict(session_id=SESSION, version="49.4.0", build=check.ow.BUILD, baseline=baseline)

    def advance(self, *args, **kwargs):
        self.assertLess(self.stage, 6, "unexpected answer after the first hit decline")
        self.stage += 1
        if self.stage in (5, 6):
            for viewer in (A, B):
                self.events[viewer][self.stage - 1] = []

    def scenario(self, faces=(1, 3), first=MISS):
        self.faces, self.initial = faces, first
        for p in (A, B):
            views, decline = squad.setup_views(p)
            groups, declaration = squad.history(p, views[-1])
            initial, suffix = prior.prior.resolved(p, groups, faces)
            prefix = [*deepcopy(declaration), *suffix]
            self.start[p] = self.base[p] + len(decline) + 2
            bind_window(initial, prefix, self.start[p], "-one")
            second, steps = prior.kept(p, groups, prefix[-1]["payload"], faces, successful=first[0], critical=first[1])
            for step in steps:
                if step["event_type"] == "attack_sequence_step":
                    step["payload"]["payload"]["generated_hits"] = 1
            history = [*deepcopy(prefix), *steps]
            bind_window(second, history, self.start[p], "-two")
            self.views[p] = [*views, groups, initial, second]
            self.events[p] = [[], decline, [{}], [{}], declaration, prefix, history]

    def prepare(self):
        saved, faces = check.prepare()
        self.assertEqual(faces, self.faces)
        self.assertEqual(self.sent.call_count, 6)
        self.assertEqual(self.sent.call_args, call(
            SESSION, A, self.start[A] + 10, dict(submission_kind="finite_option", option_id=DECLINE),
            A + "-hit-offer", prefix="p5secondhit494-"))
        self.assertNotIn("roll_id", json.dumps(saved))
        self.assertNotIn("weapon_instance_id", json.dumps(saved))
        self.projections.reset_mock()
        self.reads.reset_mock()
        return json.loads(json.dumps(saved))

    def answer(self, second=HIT, faces=(4,), *, offered=0, viewers=(A, B)):
        indices = tuple(i for i, outcome in enumerate((self.initial, second), 1) if outcome[0])
        kind = "wound" if indices else "hit"
        for p in viewers:
            events = self.events[p][6]
            rows = kept_both(p, events, second)
            if not indices:
                rows.extend(last_rifle(p, self.views[p][4]))
            rows.extend(new_rolls(p, kind, indices or (1, 2), faces))
            events.extend(dict(event_id=f"{p}-second-{i}", event_type=k, payload=deepcopy(v))
                          for i, (k, v) in enumerate(rows))
            self.views[p][6] = next_offer(p, self.views[p][6], events, kind, len(faces) - offered, self.start[p])

    def reject_changes(self, saved, pairs):
        for obj, change in pairs:
            with self.subTest(change=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                check.verify(saved)

    def test_only_second_hit_keeps_its_original_attack_number(self):
        self.scenario()
        saved = self.prepare()
        with self.assertRaises(SystemExit):
            check.verify(saved)
        self.answer()
        self.assertEqual(check.verify(saved), ((1, 3), (MISS, HIT), "wound", (2,), (4,)))
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, A, A, B, B])
        self.assertEqual(self.sent.call_count, 6)

    def test_first_hit_second_miss(self):
        self.scenario((3, 1), HIT)
        saved = self.prepare()
        self.answer(MISS, (1,))
        self.assertEqual(check.verify(saved), ((3, 1), (HIT, MISS), "wound", (1,), (1,)))

    def test_both_critical_hits_roll_together_and_offer_the_first_wound(self):
        self.scenario((6, 6), CRITICAL)
        saved = self.prepare()
        self.answer(CRITICAL, (5, 2))
        self.assertEqual(check.verify(saved), ((6, 6), (CRITICAL, CRITICAL), "wound", (1, 2), (5, 2)))
        events = self.events[B][6]
        self.reject_changes(saved, [(events[-4]["payload"], dict(attack_index=0)),
                                    (events[-2]["payload"], dict(roll_id=events[-3]["payload"]["roll_id"]))])
        del events[-4]
        with self.assertRaises(SystemExit):
            check.verify(saved)

    def test_equal_wounds_must_offer_the_first_die(self):
        self.scenario((5, 5), HIT)
        saved = self.prepare()
        self.answer(HIT, (4, 4), offered=1)
        with self.assertRaises(SystemExit):
            check.verify(saved)

    def test_two_misses_auto_select_original_other_pool_then_stop(self):
        self.scenario((2, 1))
        saved = self.prepare()
        self.answer(MISS, (3, 4))
        self.assertEqual(check.verify(saved), ((2, 1), (MISS, MISS), "hit", (1, 2), (3, 4)))
        events = self.events[B][6]
        completed, choice, record, evidence, die, last, _ = (e["payload"] for e in events[-7:])
        self.reject_changes(saved, [
            (completed, dict(model_instance_ids=[squad.SCOUTS[A][1]])), (completed, dict(phase="movement")),
            (choice, dict(actor_id=B)), (choice["payload"], dict(group_ids=[B + "-weapon-group-1"])),
            (record, dict(record_id=events[0]["payload"]["record_id"])), (record["result"], dict(actor_id=B)),
            (evidence, dict(selected_option_id=A + "-weapon-group-0")), (evidence, dict(result_id="other")),
            (die["spec"], dict(reason=die["spec"]["reason"].replace("pool-001", "pool-002"))),
            (last["spec"], dict(reason=die["spec"]["reason"])), (last, dict(roll_id=events[8]["payload"]["roll_id"]))])
        self.assertEqual(self.sent.call_count, 6)

    def test_equal_remaining_hits_cannot_offer_the_second(self):
        self.scenario((1, 1))
        saved = self.prepare()
        self.answer(MISS, (3, 3), offered=1)
        with self.assertRaises(SystemExit):
            check.verify(saved)

    def test_automatic_selection_cannot_repeat_the_chosen_group(self):
        self.scenario((2, 2))
        saved = self.prepare()
        self.answer(MISS, (1, 1))
        events = self.events[B][6]
        chosen = events[6]["payload"]["request"]["options"][1]
        choice, record, evidence = (e["payload"] for e in events[-6:-3])
        choice["options"] = [deepcopy(chosen)]
        choice["payload"]["group_ids"] = [chosen["option_id"]]
        record["request"] = deepcopy(choice)
        record["result"].update(selected_option_id=chosen["option_id"], payload=deepcopy(chosen["payload"]))
        evidence.update(selected_option_id=chosen["option_id"])
        with self.assertRaises(SystemExit):
            check.verify(saved)

    def test_changed_first_request_or_history_stops_before_decline(self):
        self.scenario()
        original = check.first.prepare

        def stale():
            saved = original()
            self.views[A][5]["pending_decision"]["request_id"] = "stale"
            return saved

        with patch.object(check.first, "prepare", side_effect=stale), self.assertRaises(SystemExit):
            check.prepare()
        self.assertEqual(self.sent.call_count, 5)

    def test_second_offer_must_retain_original_die_and_viewer_boundary(self):
        self.scenario((4, 4), HIT)
        request = self.views[B][6]["pending_decision"]
        request["payload"]["opportunity_window"]["sequence_number"] += 1
        for o in request["options"]:
            o["payload"]["opportunity_submission"]["sequence_number"] += 1
        self.events[B][6][-1]["payload"] = deepcopy(check.ow.decision(request))
        with self.assertRaises(SystemExit):
            check.prepare()
        self.assertEqual(self.sent.call_count, 6)

    def test_changed_decline_step_die_or_wound_identity(self):
        self.scenario()
        saved = self.prepare()
        self.answer()
        events = self.events[A][6]
        issued, record, declined, hit, wound, asked = (e["payload"] for e in events[-6:])
        detail = hit["payload"]
        spec = wound["spec"]
        self.reject_changes(saved, [
            (issued, dict(request_id="other")), (record["request"], dict(request_id="stale")),
            (record["result"], dict(selected_option_id="other")), (record["result"], dict(actor_id=B)),
            (record["result"], dict(payload={})), (declined, dict(result_id="wrong")),
            (declined, dict(timing_window_id="stale")), (hit, dict(pool_index=0)), (hit, dict(attack_index=True)),
            (hit, dict(attack_context_id=hit["attack_context_id"].replace("002", "001"))),
            (detail["roll_state"], dict(rerolls=[{}])), (detail, dict(generated_hits=True)),
            (detail, dict(successful=1)), (detail, dict(critical=True)), (detail, dict(weapon_profile_id="wrong")),
            (spec, dict(reason=spec["reason"].replace("attack-002", "attack-001"))),
            (spec, dict(actor_id=B)), (spec, dict(roll_type="attack_sequence.hit")),
            (spec, dict(reroll_forbidden_rule_ids=["core:snap-shooting"])), (spec["expression"], dict(quantity=True)),
            (wound, dict(source="injected")), (wound, dict(total=True, values=[True])),
            (events[-1], dict(event_id=events[-2]["event_id"])), (asked, dict(request_id="other"))])

    def test_wrong_public_offer_even_if_event_matches_projection(self):
        self.scenario()
        saved = self.prepare()
        self.answer()
        events = self.events[A][6]
        request = self.views[A][6]["pending_decision"]
        payload = request["payload"]
        window = payload["opportunity_window"]
        trigger = payload["stratagem_context"]["trigger_payload"]
        paid = request["options"][0]["payload"]
        previous = events[9]["payload"]["payload"]["opportunity_window"]
        for obj, change in (
            (request, dict(actor_id=B)), (request["interaction"], dict(submission_kind="parameterized")),
            (window, dict(anchor_event_ids=[events[8]["event_id"]])), (window["metadata"], dict(phase="movement")),
            (window["timing_window"]["descriptor"], dict(descriptor_id=previous["timing_window"]["descriptor"]["descriptor_id"])),
            (trigger, dict(affected_unit_instance_id=squad.TARGET)), (trigger, dict(source_phase="movement")),
            (paid["opportunity_submission"], dict(revision=2)), (paid["target_binding"], dict(target_player_id=B)),
            (paid["catalog_record"]["definition"], dict(eligible_roll_types=["hit_roll", "save_roll"]))):
            with self.subTest(change=list(change)), patch.dict(obj, change):
                with patch.dict(events[-1], payload=check.ow.decision(request)), self.assertRaises(SystemExit):
                    check.verify(saved)

    def test_self_consistent_new_offer_cannot_reuse_either_original_window(self):
        self.scenario()
        saved = self.prepare()
        self.answer()
        events = self.events[B][6]
        request = self.views[B][6]["pending_decision"]
        issued = request["payload"]["opportunity_window_id"]
        for i in (9, 13):
            reused = events[i]["payload"]["payload"]["opportunity_window_id"]
            changed = json.loads(json.dumps(request).replace(issued, reused))
            with patch.dict(self.views[B][6], pending_decision=changed):
                with patch.dict(events[-1], payload=check.ow.decision(changed)), self.assertRaises(SystemExit):
                    check.verify(saved)

    def test_disagreement_on_unoffered_wound_is_not_ignored(self):
        self.scenario((5, 4), HIT)
        saved = self.prepare()
        self.answer(HIT, (5, 1), viewers=(A,))
        self.answer(HIT, (5, 2), viewers=(B,))
        with self.assertRaises(SystemExit):
            check.verify(saved)

    def test_changed_points_models_or_extra_input(self):
        self.scenario()
        saved = self.prepare()
        self.answer()
        view, events = self.views[B][6], self.events[B][6]
        models = view["battlefield_view"]["authoritative"]["models_by_id"]
        self.reject_changes(saved, [(events[0], dict(event_id="changed")), (self.delta, dict(has_more=True)),
                                    (view["public_command_point_ledgers"][0], dict(command_points=0)),
                                    (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                                    (models[squad.SCOUTS[B][0]], dict(state="destroyed"))])
        for kind in ("dice_rolled", "decision_recorded", "command_points_spent"):
            self.events[B][6] = [*events, dict(event_type=kind, event_id="extra")]
            with self.subTest(kind=kind), self.assertRaises(SystemExit):
                check.verify(saved)
        self.assertEqual(self.sent.call_count, 6)

    def test_wrong_session_profile_or_viewer_fails_before_reads(self):
        self.scenario()
        saved = self.prepare()
        for change in (dict(version="49.3.0"), dict(build="other"), dict(session_id="session-p5owuse494-" + "b" * 32),
                       dict(baseline={A: saved["baseline"][B], B: saved["baseline"][A]})):
            with self.subTest(change=list(change)), self.assertRaises(SystemExit):
                check.verify(dict(saved, **change))
        self.reads.assert_not_called()
        self.projections.assert_not_called()
