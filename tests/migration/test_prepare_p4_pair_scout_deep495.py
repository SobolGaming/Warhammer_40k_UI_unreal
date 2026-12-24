"""Synthetic Standard 49.5.0 player histories through Deep Strike after all five rifles."""

import io
import json
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from functools import cache
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

end = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_scout_end495.py"))))
first, probe, A, B = end.first, end.probe, end.A, end.B
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-scout-deep-scout-first", "--verify-pair-scout-deep-deep-first"
TYPE, DEEP = "select_shooting_type", first.DEEP


@cache
def pages(viewer, deep, specs, broken=False):
    # Retain the rifle history and automatic boundaries. Replace only the
    # explicit End Shooting events with the two separate player choices.
    *history, final = end.pages(viewer, deep, specs, broken)
    meta, data, delta = deepcopy(history[-1])
    view = data["projection"]
    pending = view["pending_decision"]
    events = []

    def alias(family, n):
        return f"view-{family}-{first.BASE[viewer] + 600000 + n:064x}"

    def add(kind, payload):
        events.append(dict(event_type=kind, event_id=alias("event", len(events)), payload=deepcopy(payload)))

    def choose(request, n):
        option = request["options"][0]
        ids = dict(request_id=request["request_id"], result_id=alias("result", n))
        result = dict(ids, actor_id=A, decision_type=request["decision_type"],
                      selected_option_id=option["option_id"], payload=option["payload"])
        add("decision_recorded", dict(request=request, record_id=alias("record", n), result=result))
        return ids

    phase = dict(first.TURN, phase="shooting")
    unit = dict(phase, unit_instance_id=DEEP)
    selected = choose(probe.fresh.decision(pending), 1)
    add("shooting_unit_selected", dict(unit, **selected, phase_body_status="unit_selected"))
    source = dict(unit, source_decision_request_id=selected["request_id"],
                  source_decision_result_id=selected["result_id"])
    option = dict(option_id="normal", label="Normal Shooting",
                  payload=dict(source, submission_kind=TYPE, shooting_type="normal"))
    payload = dict(source, legal_shooting_types=["normal"])
    key = alias("request", 2)
    request = dict(request_id=key, actor_id=A, decision_type=TYPE, options=[option], payload=payload)
    add("decision_requested", request)
    add("shooting_type_selection_requested", dict(payload, request_id=key))
    pending.update(deepcopy(request))
    ui = pending["interaction"]
    ui.update(interaction_kind="finite_option_list", required_inputs=["selected_option"], selected_entity_ids=[DEEP])
    ui["constraints"].update(candidate_option_ids=["normal"], entity_kinds=[])
    ui["display_hints"].update(confirm_label="Confirm Option")
    ui["submission_variants"][0].update(interaction_kind="finite_option_list", required_inputs=["selected_option"],
                                        display_label="Confirm Option")
    view["battlefield_view"]["interaction"].update(request_id=key, legal_candidate_refs=[],
                                                  selected_or_acting_entity_ids=[DEEP])
    meta["lifecycle_status"].update(pending_request_id=key, decision_type=TYPE)
    delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=events[:])
    sixth = end.finish(meta, data, delta)

    typed = choose(request, 2)
    add("shooting_type_selected", dict(unit, **typed, shooting_type="normal",
                                       phase_body_status="shooting_type_selected"))
    add("shooting_without_attacks_completed", dict(source, player_id=A, shooting_type="normal",
        type_request_id=key, type_result_id=typed["result_id"], out_of_phase=False,
        firing_deck_embarked_unit_instance_ids=[]))
    add("shooting_phase_completed", dict(phase, phase_body_status="shooting_phase_complete", skipped_unit_ids=[]))
    meta, data, tail = deepcopy(final)
    tail.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"],
                events=events[4:] + tail["events"][3:])
    return [*history, sixth, end.finish(meta, data, tail)]


class PairScoutDeep495(unittest.TestCase):
    get = end.PairScoutEnd495.get
    setUp = end.PairScoutEnd495.setUp

    def stage(self, deep=False, specs=end.last.DEFAULT, broken=False):
        self.pages = {v: deepcopy(pages(v, deep, specs, broken)) for v in (A, B)}
        self.index = 0
        self.calls.clear()

    def advance(self):
        self.index += 1
        self.assertLessEqual(self.index, 7)
        self.assertEqual(self.calls, [A, A, A, B, B, B] * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_scout_deep(self.saved, mode)
        self.assertEqual((self.index, self.calls), (7, [A, A, A, B, B, B] * 8))
        self.assertEqual(len(shots), 5)
        return stop

    def test_both_orders_read_the_first_unanswered_offer_after_no_attacks(self):
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            for losses, broken, actor, owner, kind, phase, cp in (
                (0, False, B, B, end.UNIT, "movement", 2), (2, True, B, A, end.CASUALTY, "fight", 1),
                (3, False, B, B, end.BRAVERY, "command", 2), (5, False, A, A, end.UNIT, "movement", 3),
            ):
                with self.subTest(deep=deep, losses=losses):
                    self.stage(deep, end.volley(losses), broken)
                    before = deepcopy((self.saved, self.pages))
                    self.assertEqual(self.verify(mode), dict(actor=actor, owner=owner, kind=kind, phase=phase,
                                     battle_round=2 if cp == 3 else 1, cp=cp, survivors=5 - losses))
                    self.assertEqual((self.saved, self.pages), before)
                    for history in self.pages.values():
                        self.assertEqual(len(history[-2][2]["events"]), 4)
                        self.assertLessEqual(len(history[-1][2]["events"]), 128)
                        self.assertEqual(history[-1][2]["events"][3]["payload"]["skipped_unit_ids"], [])

    def test_original_range_receipt_and_two_separate_prompts_are_mandatory(self):
        self.stage()
        with self.assertRaisesRegex(SystemExit, "Deep Strike mode"):
            self.verify(end.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "End Shooting mode"):
            probe.verify_pair_scout_end(self.saved, SCOUT_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        self.assertFalse(self.calls)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        for point in (5, 6):
            self.stage()
            with patch("builtins.input", side_effect=lambda: self.advance() if self.index < point else "skip"), \
                    redirect_stdout(io.StringIO()), self.assertRaisesRegex(SystemExit, "empty line"):
                probe.verify_pair_scout_deep(self.saved, SCOUT_FIRST)
            self.assertEqual(self.index, point)
        self.pages = {v: end.pages(v, False, end.last.DEFAULT) for v in (A, B)}
        with self.assertRaises(SystemExit):
            self.verify()

    def test_deep_strike_answer_and_normal_offer_belong_to_this_viewer_and_unit(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            *_, fifth, (meta, data, delta), _ = self.pages[viewer]
            view = data["projection"]
            pending = view["pending_decision"]
            record, selected, typed, notice = [e["payload"] for e in delta["events"]]
            foreign = self.pages[other][-2][2]["events"][0]["payload"]["result"]
            self.assertEqual(record["request"], fifth[2]["events"][-1]["payload"])
            for row, change in (
                (record["request"], dict(request_id=foreign["request_id"])),
                (record["result"], dict(selected_option_id="complete_shooting_phase")),
                (record["result"]["payload"], dict(unit_instance_id=first.SCOUT)),
                (selected, dict(result_id=foreign["result_id"])), (selected, dict(unit_instance_id=first.SCOUT)),
                (notice, dict(source_decision_request_id=foreign["request_id"])),
                (pending, dict(actor_id=B)), (pending, dict(is_parameterized=True)),
                (pending["interaction"], dict(selected_entity_ids=[first.SCOUT])),
                (view["battlefield_view"]["interaction"], dict(legal_candidate_refs=[{}])),
                (view["battlefield_view"]["interaction"], dict(selected_or_acting_entity_ids=[first.SCOUT])),
                (view, dict(pending_proposal={})), (meta["lifecycle_status"], dict(actor_id=B)),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()
            # Even a consistent request, notice and projection must use this exact selection.
            for change in (dict(source_decision_result_id=foreign["result_id"]), dict(unit_instance_id=first.SCOUT)):
                with patch.dict(typed["payload"], change), patch.dict(typed["options"][0]["payload"], change), \
                        patch.dict(notice, change), patch.dict(pending, deepcopy(typed)), \
                        self.assertRaisesRegex(SystemExit, "Normal Shooting request"):
                    self.verify()

    def test_reused_aliases_across_rifle_unit_type_and_followup_fail(self):
        self.stage()
        for viewer in (A, B):
            *_, fifth, (meta, data, delta), final = self.pages[viewer]
            view = data["projection"]
            record, selected, typed, notice = [e["payload"] for e in delta["events"]]
            answer, effect, done = [e["payload"] for e in final[2]["events"][:3]]
            key = selected["request_id"]
            with patch.dict(typed, request_id=key), patch.dict(notice, request_id=key), \
                    patch.dict(view["pending_decision"], request_id=key), \
                    patch.dict(view["battlefield_view"]["interaction"], request_id=key), \
                    patch.dict(meta["lifecycle_status"], pending_request_id=key), \
                    self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                self.verify()
            for row, change in ((delta["events"][0], dict(event_id=fifth[2]["events"][-1]["event_id"])),
                                (answer, dict(record_id=record["record_id"]))):
                with patch.dict(row, change), self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                    self.verify()
            key = selected["result_id"]
            with patch.dict(answer["result"], result_id=key), patch.dict(effect, result_id=key), \
                    patch.dict(done, type_result_id=key), self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                self.verify()
            key = typed["request_id"]
            stop = final[1]["projection"]
            with patch.dict(final[0]["lifecycle_status"], pending_request_id=key), \
                    patch.dict(stop["pending_decision"], request_id=key), \
                    patch.dict(stop["battlefield_view"]["interaction"], request_id=key), \
                    patch.dict(final[2]["events"][-1]["payload"], request_id=key), \
                    self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                self.verify()

    def test_only_normal_can_complete_without_attacks_or_a_skip(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            events = self.pages[viewer][-1][2]["events"]
            record, selected, done, phase = [e["payload"] for e in events[:4]]
            foreign = self.pages[other][-1][2]["events"][2]["payload"]
            for row, change in (
                (record["request"], dict(actor_id=B)), (record["result"], dict(selected_option_id="assault")),
                (record["result"]["payload"], dict(unit_instance_id=first.SCOUT)),
                (selected, dict(shooting_type="assault")), (selected, dict(unit_instance_id=first.SCOUT)),
                *((done, {key: foreign[key]}) for key in ("source_decision_request_id", "source_decision_result_id",
                                                         "type_request_id", "type_result_id")),
                (done, dict(out_of_phase=True)), (done, dict(player_id=B)), (done, dict(unit_instance_id=first.SCOUT)),
                (done, dict(firing_deck_embarked_unit_instance_ids=[DEEP])), (done, dict(attack_pools=[])),
                (phase, dict(phase_body_status="complete")), (phase, dict(skipped_unit_ids=[DEEP])),
                (phase, dict(active_player_id=B)), (events[-1]["payload"], dict(actor_id=A)),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_no_grant_declaration_attack_skip_extra_answer_or_missing_terminal(self):
        self.stage()
        for viewer in (A, B):
            *prefix, sixth, seventh = self.pages[viewer]
            for index, kind in ((0, "decision_requested"), (2, "shooting_declaration_accepted"),
                                (2, "attack_sequence_step"), (3, "shooting_phase_completion_declared"),
                                (2, None), (3, None), (len(seventh[2]["events"]), "decision_recorded")):
                altered = deepcopy(seventh)
                events = altered[2]["events"]
                if kind is None:
                    events.pop(index)
                else:
                    events.insert(index, dict(event_type=kind, event_id="view-event-" + "a" * 64, payload={}))
                with self.subTest(viewer=viewer, kind=kind, index=index), \
                        patch.dict(self.pages, {viewer: [*prefix, sixth, end.finish(*altered)]}), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_both_new_checkpoints_preserve_state_and_must_agree_on_the_stop(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            for meta, data, delta in self.pages[viewer][-2:]:
                view = data["projection"]
                wounded, = [m for m in end.MODELS if view["model_display_by_id"][m]["wounds_remaining"] == 1]
                for row, change in (
                    (meta["visibility"], dict(player_id=other)), (delta, dict(has_more=True)),
                    (delta, dict(supplied_cursor=self.pages[other][-3][0]["event_cursor"])),
                    (data, dict(revision_retention_limit=99)), (view, dict(public_stratagem_use_records=[{}])),
                    (view["public_command_point_ledgers"][1], dict(command_points=0)),
                    (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                    (view["public_secondary_mission_card_states"][0], dict(status="discarded")),
                    (view["model_display_by_id"][wounded], dict(wounds_remaining=2)),
                    (view["battlefield_view"]["authoritative"]["models_by_id"][wounded], dict(pose=None)),
                ):
                    with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                            self.assertRaises(SystemExit):
                        self.verify()
                old = self.pages[viewer][-4][0]["event_cursor"]
                with patch.dict(meta, event_cursor=old), patch.dict(data, event_cursor=old), \
                        patch.dict(delta, next_cursor=old), self.assertRaisesRegex(SystemExit, "repeated or changed"):
                    self.verify()
        self.stage(specs=end.volley(2))
        self.pages[B] = pages(B, False, end.volley(2), broken=True)
        with self.assertRaisesRegex(SystemExit, "players disagree after Deep Strike"):
            self.verify()

    def test_cli_reports_the_observed_result_without_viewer_identifiers(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        before = receipt.read_bytes()
        output = self.enterContext(redirect_stdout(io.StringIO()))
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, losses, broken, phrase in (
            (False, 1, False, "B's first Movement choice"), (True, 3, False, "B's Insane Bravery offer in Command"),
            (False, 2, True, "B's coherency casualty choice"), (True, 5, False, "A's first round-two Movement choice"),
        ):
            self.stage(deep, end.volley(losses), broken)
            probe.run([DEEP_FIRST if deep else SCOUT_FIRST, str(receipt)])
            self.assertIn(phrase, output.getvalue())
        self.stage()
        del self.pages[B][-1][2]["events"][2]["payload"]["type_request_id"]
        with self.assertRaises(SystemExit) as error:
            probe.run([SCOUT_FIRST, str(receipt)])
        self.assertEqual(receipt.read_bytes(), before)
        report = output.getvalue()
        for phrase in ("PASS - both histories", "Deep Strike completed Normal Shooting without attacks. No units skipped."):
            self.assertEqual(report.count(phrase), 4)
        for phrase in ("As A select Deep Strike", "As A choose Normal Shooting for Deep Strike"):
            self.assertEqual(report.count(phrase), 5)
        for private in ("synthetic", "view-", first.SESSION, first.SCOUT, DEEP, str(root), "skipping only Deep Strike"):
            self.assertNotIn(private, report + str(error.exception))
