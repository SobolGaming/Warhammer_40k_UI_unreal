"""Synthetic 49.5.0 player GET histories for issued Scout coherency casualties."""

import hashlib
import io
import json
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from functools import cache, lru_cache
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

end = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_scout_end495.py"))))
first, probe, A, B, loop = end.first, end.probe, end.A, end.B, end.loop
SCOUT_FIRST = "--verify-pair-scout-coherency-scout-first"
DEEP_FIRST = "--verify-pair-scout-coherency-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
REPEAT_ORDERS = ((False, "--verify-pair-scout-repeat-scout-first"), (True, "--verify-pair-scout-repeat-deep-first"))
TARGET, MODELS = end.TARGET, end.MODELS
POINTS = [(1, 17), (1, 15.2), (2.8, 12.2), (2.8, 17), (2.8, 15.2)]
READS = [A, A, A, B, B, B]
WOUNDED = loop.PASS, loop.LOSS, loop.INJURY, loop.EMPTY, loop.EMPTY


def allocation_order(alive, chosen, deep):
    # B sees ordinary model order. A sees it reversed. Both histories carry
    # the same answer. Either rifle order uses the same defending priorities.
    order = [MODELS[i] for i in (4, 0, 1, 3, 2) if MODELS[i] in alive]
    return alive, alive.index(order[chosen])


def content_hash(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True, separators=(",", ":")).encode()).hexdigest()


def removal(viewer, request, model, step):
    def alias(kind, i=0):
        return f"view-{kind}-{first.BASE[viewer] + 610000 + 10 * step + i:064x}"

    context = request["payload"]
    key = context["cleanup_id"] + ":choice:" + content_hash(context)
    result = dict(request_id=request["request_id"], result_id=alias("result"), actor_id=B,
                  decision_type=end.CASUALTY, selected_option_id=model, payload=dict(model_instance_id=model))
    record = dict(request=deepcopy(request), result=result, record_id=alias("record"))
    turn = dict(game_id=first.GAME, battle_round=1, active_player_id=A, phase="fight")
    loss = dict(model_instance_id=model, removal_kind="destroyed", source_rule_id="core_rules_unit_coherency_cleanup")
    choice = dict(loss, player_id=B, unit_instance_id=TARGET, destroyed_model_rules_triggered=False)
    transition = dict(loss, source_phase="fight", source_step="end_turn_cleanup", source_event_id=None, destination_id=None)
    cleanup = dict(turn, cleanup_id=key, completes_boundary=False, removals=[choice],
                   coherency_results=[deepcopy(context["rules_units"][0]["coherency"])],
                   transition_batch=dict(placements=[], displacements=[], removals=[transition]))
    observed = dict(cleanup=cleanup, decision_record_id=alias("record"), cleanup_id=key)
    source = key + ":" + TARGET
    edge = dict(turn, source_id=source, occurrence_id=source, rules_unit_instance_id=TARGET,
                affected_component_unit_instance_ids=[TARGET], departed_component_unit_instance_ids=[],
                removed_model_instance_ids=[model], removal_kind="destroyed")
    edge.update(owner_player_id=B, component_unit_instance_ids=[TARGET],
                departure_id="primary-battlefield-departure:" + content_hash(edge))
    departure = dict(turn, primary_battlefield_departure_state=edge)
    return [dict(event_type=kind, event_id=alias("event", i), payload=payload)
            for i, (kind, payload) in enumerate((("decision_recorded", record),
                                                ("coherency_cleanup_model_removed", observed),
                                                (end.last.DEPARTURE, departure)))]


@cache
def pages(viewer, deep, specs, removals, repeat=False):
    history = end.pages(viewer, deep, specs, broken=bool(removals))
    if not removals:
        return history
    # Resume the same automatic turn after each casualty. The initial page
    # already consumed the prefix through the open window.
    skip = len(history[-1][2]["events"]) - 1
    previous = deepcopy(history[-2])
    for step, removed in enumerate(removals):
        again = repeat or step + 1 < len(removals)
        page = cleanup_page(viewer, deep, specs, previous, skip, history[-1][2], step, removed, again)
        history = [*history, page]
    return history


def cleanup_page(viewer, deep, specs, previous, skip, before, step, removed, repeat):
    request = before["events"][-1]["payload"]
    view = previous[1]["projection"]
    model = MODELS[removed]
    view["model_display_by_id"][model]["wounds_remaining"] = 0
    view["battlefield_view"]["authoritative"]["models_by_id"][model].update(state="destroyed", pose=None)
    with patch.object(end.last, "pages", return_value=[previous]):
        meta, data, delta = end.pages.__wrapped__(viewer, deep, specs, broken=repeat)[-1]
    tail = delta["events"][skip:]
    # The base fixture has only a single page. Issue fresh local IDs on this one.
    base = first.BASE[viewer] + 620000 + 10 * step
    key = f"view-request-{base:064x}"
    pending = data["projection"]["pending_decision"]
    meta["lifecycle_status"]["pending_request_id"] = pending["request_id"] = key
    data["projection"]["battlefield_view"]["interaction"]["request_id"] = key
    if pending["decision_type"] == end.BRAVERY:
        data["projection"]["pending_proposal"]["request_id"] = key
        pending["payload"]["proposal_request"]["request_id"] = key
    tail[-1].update(event_id=f"view-event-{base + 1:064x}",
                    payload=deepcopy(probe.fresh.decision(pending)))
    delta.update(events=removal(viewer, request, model, step) + tail, from_revision=before["to_revision"],
                 supplied_cursor=before["next_cursor"])
    return end.finish(meta, data, delta)


class PairScoutCoherency495(unittest.TestCase):
    get = end.PairScoutEnd495.get

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=first.SESSION))
        self.enterContext(patch.dict(loop.declare.START, {TARGET: POINTS}))
        self.enterContext(patch.dict(loop.rifle.__globals__, allocation_order=allocation_order))
        self.responses = {v: loop.declare.board(loop.declare.pair.replies(v)) for v in (A, B)}
        self.saved = probe.prepare(pair=True, in_range=True, coherency=True)

    def stage(self, deep=False, specs=WOUNDED, *, removed=2, repeat=False):
        removals = () if removed is None else (removed,)
        loop.stage_history(self, pages, deep, specs, removals, repeat)

    def advance(self):
        self.index += 1
        self.assertLess(self.index, len(self.pages[A]))
        self.assertEqual(self.calls, READS * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_scout_coherency(self.saved, mode)
        self.assertEqual((self.index, self.calls), (len(self.pages[A]) - 1, READS * len(self.pages[A])))
        self.assertEqual(len(shots), 5)
        return stop

    def test_both_orders_all_issued_survivors_and_three_unanswered_stops(self):
        for deep, mode in ORDERS:
            for specs, removed, repeat, kind, remaining, cp in (
                (WOUNDED, 2, False, end.UNIT, 3, 2),
                (WOUNDED, 0, True, end.CASUALTY, 3, 1),
                (WOUNDED, 1, True, end.CASUALTY, 3, 1),
                (WOUNDED, 3, True, end.CASUALTY, 3, 1),
                (end.volley(2), 2, False, end.BRAVERY, 2, 2),
                (end.volley(3), 3, False, end.BRAVERY, 1, 2),
            ):
                with self.subTest(deep=deep, removed=removed, kind=kind, remaining=remaining):
                    self.stage(deep, specs, removed=removed, repeat=repeat)
                    before = loop.clone_history((self.saved, self.pages))
                    stop = self.verify(mode)
                    self.assertTrue(stop["casualty_chosen"])
                    self.assertEqual(self.index, 7)
                    self.assertEqual((stop["actor"], stop["kind"], stop["survivors"], stop["cp"]),
                                     (B, kind, remaining, cp))
                    self.assertEqual((self.saved, self.pages), before)

    def test_no_offer_never_prompts_for_a_casualty(self):
        for deep, mode in ORDERS:
            for losses, kind, actor, points in ((0, end.UNIT, B, 2), (4, end.BRAVERY, B, 2), (5, end.UNIT, A, 3)):
                self.stage(deep, end.volley(losses), removed=None)
                stop = self.verify(mode)
                self.assertEqual((self.index, stop["casualty_chosen"], stop["kind"], stop["actor"], stop["cp"]),
                                 (6, False, kind, actor, points))

    def reject(self, mutations):
        for row, change in mutations:
            with self.subTest(field=next(iter(change))), patch.dict(row, change), self.assertRaises(SystemExit):
                self.verify()

    def test_dedicated_receipt_positions_routes_and_defender_priority(self):
        with self.assertRaisesRegex(SystemExit, "rifle range position"):
            probe.prepare(pair=True, in_range=True)
        with self.assertRaisesRegex(SystemExit, "invalid receipt"):
            probe.verify_pair_scout_end(self.saved, end.SCOUT_FIRST)
        self.stage()
        with patch.dict(self.saved, profile=probe.PAIR_RANGE), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        for viewer in (A, B):
            models = self.pages[viewer][0][1]["projection"]["battlefield_view"]["authoritative"]["models_by_id"]
            self.reject([(models[MODELS[2]]["pose"]["position"], dict(x_inches=1, y_inches=13.4))])
        events = self.pages[B][1][2]["events"]
        answers = [e["payload"] for e in events if e["event_type"] == "decision_recorded"
                   and e["payload"]["request"]["decision_type"] == probe.ALLOCATE_MODEL]
        self.assertEqual([r["result"]["selected_option_id"] for r in answers], [MODELS[4], MODELS[0]])
        second = answers[1]["request"]
        issued, = [e["payload"] for e in events if e["event_type"] == "decision_requested"
                   and e["payload"]["request_id"] == second["request_id"]]
        options = second["options"][1:] + second["options"][:1]
        with patch.dict(issued, options=options), patch.dict(second, options=options), \
                self.assertRaisesRegex(SystemExit, "unexpected finite answer"):
            self.verify()
        self.assertEqual(self.index, 1)

    def test_both_views_must_issue_exactly_the_survivors_before_a_seventh_prompt(self):
        self.stage()
        for viewer in (A, B):
            meta, data, delta = self.pages[viewer][-2]
            pending = data["projection"]["pending_decision"]
            group, = pending["payload"]["rules_units"]
            options = pending["options"]
            self.assertEqual([o["option_id"] for o in options], MODELS[:4])
            self.reject([(pending, dict(actor_id=A)), (pending, dict(options=options[:1])),
                         (pending, dict(options=[*options, options[-1]])),
                         (options[0]["payload"], dict(model_instance_id=MODELS[4])),
                         (group, dict(components=[probe.SCOUT[A]])), (group["coherency"], dict(status="coherent")),
                         (group["coherency"], dict(violations=group["coherency"]["violations"] * 2)),
                         (group["coherency"]["coherency_policy"], dict(max_horizontal_inches=3)),
                         (group["placements"][0]["model_placements"][2]["pose"]["position"], dict(y=13.4)),
                         (group["models"][0], dict(wounds_remaining=2)),
                         (pending["interaction"]["constraints"], dict(entity_kinds=["unit"])),
                         (meta["lifecycle_status"], dict(actor_id=A)),
                         (delta["events"][-1]["payload"], dict(actor_id=A))])
            self.assertEqual(self.index, 6)

    def test_one_original_record_and_exact_cleanup_and_departure_per_viewer(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            events = self.pages[viewer][-1][2]["events"]
            record, observed, departed = [e["payload"] for e in events[:3]]
            cleanup = observed["cleanup"]
            edge = departed["primary_battlefield_departure_state"]
            prior = self.pages[viewer][-2][2]["events"][0]["payload"]
            foreign = self.pages[other][-1][2]["events"][0]["payload"]
            self.reject([(record, dict(request=foreign["request"])),
                         (record["result"], dict(selected_option_id=MODELS[4])),
                         (record["result"], dict(actor_id=A)), (record["result"], dict(payload={})),
                         (record["result"], dict(result_id=prior["result"]["result_id"])),
                         (observed, dict(decision_record_id=foreign["record_id"])),
                         (observed, dict(cleanup_id=record["request"]["request_id"])),
                         (cleanup, dict(completes_boundary=True)), (cleanup, dict(removals=cleanup["removals"] * 2)),
                         (cleanup["removals"][0], dict(model_instance_id=MODELS[0])),
                         (cleanup["removals"][0], dict(destroyed_model_rules_triggered=True)),
                         (cleanup["transition_batch"]["removals"][0], dict(source_step="damage")),
                         (cleanup["coherency_results"][0], dict(status="coherent")),
                         (edge, dict(removed_model_instance_ids=[MODELS[1]])), (edge, dict(source_id="stale")),
                         (edge, dict(departure_id="primary-battlefield-departure:" + "3" * 64))])
            with patch.dict(record["result"], selected_option_id=MODELS[0], payload=dict(model_instance_id=MODELS[0])), \
                    self.assertRaisesRegex(SystemExit, "wrong Scout removed"):
                self.verify()

    def test_unchanged_other_models_and_original_control_before_command(self):
        self.stage()
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][-1]
            view = data["projection"]
            cards = view["model_display_by_id"]
            models = view["battlefield_view"]["authoritative"]["models_by_id"]
            reserve, = [m for m in models if models[m]["state"] == "reserves"]
            shooter = loop.declare.UNITS[probe.SCOUT[A]][0]
            resolved = next(e["payload"] for e in delta["events"] if e["event_type"] == "timing_window_resolved")
            self.reject([(cards[MODELS[0]], dict(wounds_remaining=2)), (cards[MODELS[2]], dict(wounds_remaining=1)),
                         (cards[MODELS[1]], dict(keywords=[])), (cards[shooter], dict(wounds_remaining=1)),
                         (cards[shooter], dict(wargear_ids=["changed"])),
                         (models[MODELS[2]], dict(pose=models[MODELS[1]]["pose"])),
                         (models[MODELS[4]], dict(state="placed")), (models[reserve], dict(state="placed")),
                         (models[MODELS[1]]["pose"]["position"], dict(y_inches=16)),
                         (resolved["timing_window"], dict(window_id="other")),
                         (view["public_secondary_mission_card_states"][0], dict(status="inactive")),
                         (view["public_command_point_ledgers"][0], dict(command_points=1)),
                         (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                         (view["pending_decision"]["options"][0]["payload"], dict(model_instance_ids=MODELS))])
        checkpoint, = [e["payload"] for e in self.pages[A][-1][2]["events"]
                       if e["event_type"] == "primary_scoring_commit_checkpoint_recorded"
                       and e["payload"]["checkpoint"]["phase"] == "fight"]
        self.reject([(checkpoint, dict(objective_control_record_id="stale"))])

    def test_no_missing_or_extra_events_no_reused_offer_on_repeat(self):
        self.stage(removed=0, repeat=True)
        for viewer in (A, B):
            meta, data, delta = self.pages[viewer][-1]
            view, events = data["projection"], delta["events"]
            pending = view["pending_decision"]
            self.assertEqual(len(events), 4)
            for changed in (events[1:], events[:1] + events[2:], events[:2] + events[3:], events[:-1],
                            events + [dict(events[0], event_id="view-event-" + "9" * 64)]):
                page = end.finish(*deepcopy((meta, data, dict(delta, events=changed))))
                with patch.dict(self.pages, {viewer: [*self.pages[viewer][:-1], page]}), self.assertRaises(SystemExit):
                    self.verify()
            old = events[0]["payload"]["request"]["request_id"]
            with patch.dict(meta["lifecycle_status"], pending_request_id=old), patch.dict(pending, request_id=old), \
                    patch.dict(view["battlefield_view"]["interaction"], request_id=old), \
                    patch.dict(events[-1]["payload"], request_id=old), self.assertRaisesRegex(SystemExit, "repeated"):
                self.verify()
            self.reject([(pending, dict(options=events[0]["payload"]["request"]["options"])),
                         (delta, dict(supplied_cursor=self.pages[viewer][-3][2]["next_cursor"]))])

    def test_compatible_histories_must_agree_on_the_casualty(self):
        self.stage(removed=0, repeat=True)
        self.pages[B] = loop.clone_history(pages(B, False, WOUNDED, (1,), True))
        with self.assertRaisesRegex(SystemExit, "players disagree after the Scout coherency"):
            self.verify()

    def test_cli_reports_the_actual_stop_without_writing_or_disclosing_the_receipt(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root, player_credentials=lambda: None))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        with redirect_stdout(io.StringIO()):
            probe.run(["--prepare-pair-coherency", str(receipt)])
        original = receipt.read_bytes()
        self.assertEqual(json.loads(original), self.saved)
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, removed, repeat, prompt in (
            (False, None, False, "B's first Movement choice"),
            (False, 2, False, "B's first Movement choice"),
            (True, 0, True, "B's coherency casualty choice"),
        ):
            self.stage(deep, end.volley(1) if removed is not None else end.volley(0), removed=removed, repeat=repeat)
            with redirect_stdout(io.StringIO()) as output:
                probe.run([DEEP_FIRST if deep else SCOUT_FIRST, str(receipt)])
            report = output.getvalue()
            self.assertEqual(report.count("PASS - both histories"), 1)
            self.assertIn("skipping only Deep Strike", report)
            self.assertIn(prompt, report)
            self.assertIn("unanswered.", report)
            self.assertIn("Casualty selection untested" if removed is None else "Core removed only that model", report)
            self.assertEqual(self.index, 6 if removed is None else 7)
            self.assertEqual(receipt.read_bytes(), original)
            for private in ("view-", first.SESSION, TARGET, str(root), "weapon-instance:", "los:"):
                self.assertNotIn(private, report)


# The repeated-choice policy has its own templates. Keep only the most
# recent histories for each player and always clone them before editing.
repeat_pages = lru_cache(maxsize=4)(pages.__wrapped__)


class PairScoutRepeat495(unittest.TestCase):
    get = PairScoutCoherency495.get
    advance = PairScoutCoherency495.advance

    def setUp(self):
        PairScoutCoherency495.setUp(self)

        def repeat_order(alive, chosen, deep):
            return allocation_order(alive, 0, deep)

        self.enterContext(patch.dict(loop.rifle.__globals__, allocation_order=repeat_order))
        # The shared fixture caches do not key on the allocation policy.
        for fixture in (loop, end.last.auto, end.last, end):
            self.enterContext(patch.object(fixture, "pages", cache(fixture.pages.__wrapped__)))

    def stage(self, deep=False, specs=WOUNDED, removals=(0, 1, 3)):
        loop.stage_history(self, repeat_pages, deep, specs, removals)

    def verify(self, mode=REPEAT_ORDERS[0][1]):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_scout_repeat(self.saved, mode)
        self.assertEqual((self.index, self.calls), (len(self.pages[A]) - 1, READS * len(self.pages[A])))
        self.assertEqual(len(shots), 5)
        return stop

    def test_both_orders_resume_the_same_window_after_each_issued_casualty(self):
        for deep, mode in REPEAT_ORDERS:
            for specs, removed, kind, survivors in (
                (WOUNDED, (0, 1, 3), end.BRAVERY, 1),
                (end.volley(2), (1, 3), end.BRAVERY, 1),
                (end.volley(3), (3,), end.BRAVERY, 1),
                (end.volley(4), (), end.BRAVERY, 1),
                (end.volley(0), (), end.UNIT, 5),
            ):
                with self.subTest(deep=deep, removed=removed, kind=kind):
                    self.stage(deep, specs, removed)
                    before = loop.clone_history((self.saved, self.pages))
                    stop = self.verify(mode)
                    self.assertEqual(self.index, 6 + len(removed))
                    self.assertEqual(stop, dict(owner=B, actor=B, kind=kind, battle_round=1, cp=2,
                                                phase="command" if kind == end.BRAVERY else "movement",
                                                survivors=survivors, coherency_answers=len(removed)))
                    self.assertEqual((self.saved, self.pages), before)

    def test_each_new_allocation_prefers_the_fifth_scout_even_after_a_save(self):
        for deep, mode in REPEAT_ORDERS:
            with self.subTest(deep=deep):
                self.stage(deep)
                events = self.pages[B][1][2]["events"]
                answers = [e["payload"] for e in events if e["event_type"] == "decision_recorded"
                           and e["payload"]["request"]["decision_type"] == probe.ALLOCATE_MODEL]
                first, second = answers
                self.assertNotEqual(first["request"]["request_id"], second["request"]["request_id"])
                self.assertEqual(first["request"]["options"], second["request"]["options"])
                self.assertEqual([r["result"]["selected_option_id"] for r in answers], [MODELS[4], MODELS[4]])
                self.verify(mode)
                other = second["request"]["options"][0]
                with patch.dict(second["result"], selected_option_id=other["option_id"], payload=other["payload"]), \
                        self.assertRaisesRegex(SystemExit, "unexpected finite answer"):
                    self.verify(mode)
                self.assertEqual(self.index, 1)

    def test_priority_uses_the_original_third_scout_and_current_offer(self):
        for wrong in ((1,), (0, 3), (0, 1, 2)):
            with self.subTest(wrong=wrong):
                self.stage(removals=wrong)
                with self.assertRaisesRegex(SystemExit, "unexpected finite answer"):
                    self.verify()
                self.assertEqual(self.index, 6 + len(wrong))
        self.stage(specs=end.volley(5), removals=())
        with self.assertRaisesRegex(SystemExit, "P5-SCOUT-REPEAT495 incomplete"):
            self.verify()
        self.assertEqual(self.index, 6)

    def test_later_pages_require_fresh_aliases_exact_removals_and_unchanged_survivors(self):
        self.stage()
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][8]
            events = delta["events"]
            record, observed, departure, asked = [e["payload"] for e in events]
            previous = self.pages[viewer][7][2]["events"]
            original = previous[0]["payload"]
            view = data["projection"]
            pending = view["pending_decision"]
            cleanup = observed["cleanup"]
            edge = departure["primary_battlefield_departure_state"]
            for row, change in (
                (events[0], dict(event_id=previous[0]["event_id"])),
                (record, dict(request=original["request"])),
                (record["result"], dict(result_id=original["result"]["result_id"])),
                (observed, dict(cleanup_id=previous[1]["payload"]["cleanup_id"])),
                (cleanup, dict(completes_boundary=True)),
                (cleanup, dict(removals=cleanup["removals"] * 2)),
                (edge, dict(removed_model_instance_ids=[MODELS[0]])),
                (asked, dict(request_id=original["request"]["request_id"])),
                (pending, dict(options=record["request"]["options"])),
                (view["model_display_by_id"][MODELS[3]], dict(wounds_remaining=1)),
                (delta, dict(supplied_cursor=self.pages[viewer][6][2]["next_cursor"])),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()
                self.assertEqual(self.index, 8)
            with patch.dict(record, record_id=original["record_id"]), \
                    patch.dict(observed, decision_record_id=original["record_id"]), \
                    self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                self.verify()

    def test_only_the_final_removal_resumes_scoring_once_for_the_original_window(self):
        self.stage()
        for viewer in (A, B):
            chain = self.pages[viewer]
            before, final = chain[8][2]["events"], chain[9][2]["events"]
            self.assertEqual([e["event_type"] for e in before],
                             ["decision_recorded", "coherency_cleanup_model_removed", end.last.DEPARTURE,
                              "decision_requested"])
            resolved = next(e for e in final if e["event_type"] == "timing_window_resolved")
            with patch.dict(resolved["payload"]["timing_window"], window_id="stale"), \
                    self.assertRaisesRegex(SystemExit, "wrong suspended turn resolution"):
                self.verify()
            for index, events in (
                (8, [*before[:3], resolved, before[3]]),
                (8, [before[0], *before[2:]]),
                (8, [*before[:2], before[3]]),
                (9, [*final[:3], *final[4:]]),
                (9, [*final[:4], dict(final[3], event_id="view-event-" + "e" * 64), *final[4:]]),
            ):
                meta, data, delta = chain[index]
                changed = end.finish(*deepcopy((meta, data, dict(delta, events=events))))
                with patch.dict(self.pages, {viewer: [*chain[:index], changed, *chain[index + 1:]]}), \
                        self.assertRaises(SystemExit):
                    self.verify()
                self.assertEqual(self.index, index)
        checkpoint = self.pages[A][9][2]["events"][3]["payload"]
        with patch.dict(checkpoint, objective_control_record_id="stale"), self.assertRaises(SystemExit):
            self.verify()

    def test_cli_prompts_once_per_removal_and_reports_only_covered_repeats(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root, player_credentials=lambda: None))
        receipt = root / ("p4rd495-" + "b" * 32 + ".json")
        original = json.dumps(self.saved).encode()
        receipt.write_bytes(original)
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, mode in REPEAT_ORDERS:
            for specs, removed in ((WOUNDED, (0, 1, 3)), (end.volley(3), (3,)), (end.volley(0), ())):
                self.stage(deep, specs, removed)
                with redirect_stdout(io.StringIO()) as output:
                    probe.run([mode, str(receipt)])
                report = output.getvalue()
                self.assertEqual(self.index, 6 + len(removed))
                self.assertEqual(report.count("even if chosen for the previous die"), 5)
                self.assertEqual(report.count("first offered Scout other than (2.8, 12.2)"), len(removed))
                self.assertEqual(report.count("PASS - both histories"), 1)
                self.assertIn("During Shooting, B lost ", report)
                self.assertIn(f"B made {len(removed)} coherency choice", report)
                self.assertEqual("Repeated selection untested" in report, len(removed) < 2)
                prompt = "B's Insane Bravery offer in Command" if removed else "B's first Movement choice"
                self.assertIn(prompt + " unanswered.", report)
                self.assertEqual(receipt.read_bytes(), original)
                for private in ("view-", first.SESSION, TARGET, str(root), "weapon-instance:", "los:"):
                    self.assertNotIn(private, report)
