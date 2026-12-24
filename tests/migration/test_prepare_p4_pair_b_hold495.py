"""Synthetic 49.5.0 player histories through B's Scout hold after five rifles and Deep Strike."""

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

deep = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_scout_deep495.py"))))
end, first, probe, A, B = deep.end, deep.first, deep.probe, deep.A, deep.B
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-b-hold-scout-first", "--verify-pair-b-hold-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
TARGET, MODELS = end.TARGET, end.MODELS
ACTION, OVERWATCH = "select_movement_action", "submit_stratagem_target_proposal"


@cache
def pages(viewer, deep_first, specs, broken=False):
    history = deep.pages(viewer, deep_first, specs, broken)
    last = history[-1][1]["projection"]["pending_decision"]
    if last["actor_id"] != B or last["decision_type"] != end.UNIT:
        return history

    # Continue the same round fixture as the automatic phase boundaries.
    # B's issued selection contains only living models. The opposing
    # Overwatch windows refer to one catalog entry within this viewer.
    events, _ = end.suffix(viewer, history[5][1]["projection"]["pending_decision"])
    start = next(i for i, event in enumerate(events) if event["event_type"] == "decision_requested")
    selection, hold = events[start + 1:start + 4], events[start + 4:start + 11]
    record = selection[0]["payload"]
    record.update(request=deepcopy(probe.fresh.decision(last)))
    record["result"].update(payload=deepcopy(last["options"][0]["payload"]))
    original, = [e["payload"] for e in history[0][2]["events"]
                 if e["event_type"] == "decision_requested" and e["payload"]["decision_type"] == OVERWATCH]
    catalog = original["payload"]["proposal_request"]["catalog_record"]["record_id"]
    reaction = hold[-1]["payload"]["payload"]
    for handler in (reaction, reaction["handler_payload"]):
        handler["proposal_request"]["catalog_record"].update(record_id=catalog)

    pair = end.loop.declare.pair
    result = list(history)
    for page, template in ((selection, pair.holds.replies(viewer, 7)), (hold, pair.replies(viewer, final=True))):
        meta, data, delta = deepcopy(result[-1])
        view = data["projection"]
        pending = template[1]["projection"]["pending_decision"]
        pending.update(deepcopy(page[-1]["payload"]))
        key = pending["request_id"]
        action = pending["decision_type"] == ACTION
        ids = [o["option_id"] for o in pending["options"]]
        refs = [] if action else [dict(reference_kind="decision_option", reference_id=i) for i in ids]
        pending["interaction"]["constraints"].update(candidate_option_ids=ids)
        pending["interaction"].update(selected_entity_ids=[TARGET] if action else [])
        view.update(pending_decision=pending,
                    pending_proposal=None if action else deepcopy(pending["payload"]["proposal_request"]))
        view["battlefield_view"]["interaction"].update(request_id=key, legal_candidate_refs=refs,
                                                       selected_or_acting_entity_ids=[TARGET] if action else [])
        meta["lifecycle_status"].update(pending_request_id=key, decision_type=pending["decision_type"],
                                        actor_id=pending["actor_id"])
        delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=page)
        result.append(end.finish(meta, data, delta))
    return result


class PairBHold495(unittest.TestCase):
    get = deep.PairScoutDeep495.get
    setUp = deep.PairScoutDeep495.setUp

    def stage(self, deep_first=False, specs=end.last.DEFAULT, broken=False):
        self.pages = {v: deepcopy(pages(v, deep_first, specs, broken)) for v in (A, B)}
        self.index = 0
        self.calls.clear()

    def advance(self):
        self.index += 1
        self.assertLessEqual(self.index, 9)
        self.assertEqual(self.calls, [A, A, A, B, B, B] * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_b_hold(self.saved, mode)
        self.assertEqual((self.index, self.calls), (9, [A, A, A, B, B, B] * 10))
        self.assertEqual(len(shots), 5)
        return stop

    def test_both_orders_stop_before_a_answers_overwatch(self):
        for deep_first, mode in ORDERS:
            for losses, specs in ((0, end.volley(0)), (1, end.last.DEFAULT), (2, end.volley(2))):
                with self.subTest(deep_first=deep_first, losses=losses):
                    self.stage(deep_first, specs)
                    before = deepcopy((self.saved, self.pages))
                    self.assertEqual(self.verify(mode), dict(owner=B, actor=A, kind=OVERWATCH, phase="movement",
                                                            battle_round=1, cp=2, survivors=5 - losses))
                    self.assertEqual((self.saved, self.pages), before)
                    for history in self.pages.values():
                        self.assertEqual([len(p[2]["events"]) for p in history[-2:]], [3, 7])
                        self.assertEqual(history[-1][2]["events"][-1]["event_type"], "decision_requested")

    def test_known_stops_are_incomplete_without_an_eighth_prompt(self):
        for deep_first, mode in ORDERS:
            for losses, broken, reason in ((2, True, "coherency casualty"), (3, False, "Insane Bravery"),
                                           (4, False, "Insane Bravery"), (5, False, "round-two Movement")):
                with self.subTest(deep_first=deep_first, losses=losses):
                    self.stage(deep_first, end.volley(losses), broken)
                    with self.assertRaisesRegex(SystemExit, f"P4-B-HOLD495 incomplete.*{reason}.*unanswered"):
                        self.verify(mode)
                    self.assertEqual((self.index, self.calls), (7, [A, A, A, B, B, B] * 8))
        self.stage(specs=end.volley(2))
        self.pages[B] = pages(B, False, end.volley(2), broken=True)
        with self.assertRaisesRegex(SystemExit, "players disagree after Deep Strike"):
            self.verify()

    def test_only_the_matching_full_route_permits_two_more_enters(self):
        self.stage()
        with self.assertRaisesRegex(SystemExit, "B Scout hold mode"):
            self.verify(deep.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "Deep Strike mode"):
            probe.verify_pair_scout_deep(self.saved, SCOUT_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        self.assertFalse(self.calls)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        for point in (7, 8):
            self.stage()
            with patch("builtins.input", side_effect=lambda: self.advance() if self.index < point else "skip"), \
                    redirect_stdout(io.StringIO()), self.assertRaisesRegex(SystemExit, "empty line"):
                probe.verify_pair_b_hold(self.saved, SCOUT_FIRST)
            self.assertEqual((self.index, self.calls), (point, [A, A, A, B, B, B] * (point + 1)))
        self.pages = {v: end.pages(v, False, end.last.DEFAULT) for v in (A, B)}
        with self.assertRaises(SystemExit):
            self.verify()

    def test_selection_and_hold_bind_each_viewers_exact_offer_and_effect(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            *_, move, select, hold = self.pages[viewer]
            record, selected, action = [e["payload"] for e in select[2]["events"]]
            answer, done, phase, control, window, reaction, asked = [e["payload"] for e in hold[2]["events"]]
            foreign = self.pages[other][-2][2]["events"][0]["payload"]["result"]
            self.assertEqual(record["request"], move[2]["events"][-1]["payload"])
            self.assertEqual(answer["request"], action)
            for row, change in (
                (record["request"], dict(request_id=foreign["request_id"])),
                (record["result"], dict(actor_id=A)), (record["result"], dict(selected_option_id=first.SCOUT)),
                (record["result"]["payload"], dict(model_instance_ids=MODELS)),
                (selected, dict(result_id=foreign["result_id"])), (selected, dict(unit_location="reserves")),
                (selected, dict(unit_instance_id=first.SCOUT)), (selected, dict(source_rule_id="other")),
                (action, dict(actor_id=A)), (answer["request"], dict(request_id=record["request"]["request_id"])),
                (answer["result"], dict(selected_option_id="advance")), (answer["result"], dict(actor_id=A)),
                (answer["result"]["payload"], dict(unit_instance_id=first.SCOUT)),
                (done, dict(witness={})), (done, dict(movement_inches=1)), (done, dict(model_movements=[{}])),
                (done, dict(phase_body_status="movement_complete")), (done, dict(request_id=foreign["request_id"])),
                (phase, dict(unarrived_reserve_count=1)), (control, dict(phase="shooting")),
                (window["timing_window"], dict(active_player_id=A)), (reaction, dict(parent_phase="command")),
                (reaction, dict(request_id=foreign["request_id"])), (asked, dict(actor_id=B)),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()
            # A self-consistent answer for a different issued option must also fail.
            advance = action["options"][0]
            with patch.dict(answer["result"], selected_option_id="advance", payload=advance["payload"]), \
                    self.assertRaisesRegex(SystemExit, "unexpected finite answer"):
                self.verify()

    def test_projected_action_and_reaction_use_the_issued_actor_and_interaction(self):
        self.stage()
        for viewer in (A, B):
            *_, (meta, data, delta), (stop, result, tail) = self.pages[viewer]
            view, final = data["projection"], result["projection"]
            action, reaction = view["pending_decision"], final["pending_decision"]
            for row, change in (
                (meta["lifecycle_status"], dict(actor_id=A)), (view, dict(pending_proposal={})),
                (action, dict(is_parameterized=True)), (action["interaction"], dict(selected_entity_ids=[first.SCOUT])),
                (action["interaction"]["constraints"], dict(candidate_option_ids=["remain_stationary"])),
                (view["battlefield_view"]["interaction"], dict(selected_or_acting_entity_ids=[])),
                (view["battlefield_view"]["interaction"], dict(legal_candidate_refs=[{}])),
                (stop["lifecycle_status"], dict(actor_id=B)), (reaction, dict(is_parameterized=False)),
                (reaction["interaction"]["constraints"], dict(entity_kinds=["unit"])),
                (final["battlefield_view"]["interaction"], dict(selected_or_acting_entity_ids=[TARGET])),
                (final["pending_proposal"]["context"], dict(player_id=B)),
                (reaction["payload"]["handler_payload"], dict(declinable=False)),
                (reaction["payload"]["reaction_window"], dict(eligible_player_ids=[B])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()
            for pending, actor in ((action, A), (reaction, B)):
                with patch.dict(pending, actor_id=actor), self.assertRaisesRegex(SystemExit, "P4-B-HOLD495 incomplete"):
                    self.verify()
            for change in (dict(pending_decision=None), dict(pending_proposal=None)):
                with patch.dict(final, change), self.assertRaisesRegex(SystemExit, "P4-B-HOLD495 incomplete"):
                    self.verify()
            with patch.dict(action["options"][-1]["payload"], movement_inches=1), \
                    patch.dict(delta["events"][-1]["payload"], deepcopy(probe.fresh.decision(action))), \
                    self.assertRaisesRegex(SystemExit, "Movement offer"):
                self.verify()
            # A different catalog alias is wrong even if every final copy agrees.
            changed = deepcopy(final["pending_proposal"])
            changed["catalog_record"].update(record_id="view-record-" + "e" * 64)
            payload = reaction["payload"]
            with patch.dict(final, pending_proposal=changed), patch.dict(payload, proposal_request=changed), \
                    patch.dict(payload["handler_payload"], proposal_request=changed), \
                    patch.dict(tail["events"][-1]["payload"], deepcopy(probe.fresh.decision(reaction))), \
                    self.assertRaisesRegex(SystemExit, "changed Fire Overwatch catalog"):
                self.verify()

    def test_retired_ids_old_cursors_extra_or_missing_events_fail(self):
        self.stage()
        for viewer in (A, B):
            history = self.pages[viewer]
            *_, typed, move, select, hold = history
            prior = typed[2]["events"][0]
            for index in (8, 9):
                meta, data, delta = history[index]
                events = delta["events"]
                old = history[3][0]["event_cursor"]
                with patch.dict(meta, event_cursor=old), patch.dict(data, event_cursor=old), \
                        patch.dict(delta, next_cursor=old), self.assertRaisesRegex(SystemExit, "repeated or changed"):
                    self.verify()
                for row, change in (
                    (events[0], dict(event_id=prior["event_id"])),
                    (events[0]["payload"], dict(record_id=prior["payload"]["record_id"])),
                    (events[0]["payload"]["result"], dict(result_id=prior["payload"]["result"]["result_id"])),
                ):
                    with patch.dict(row, change), self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                        self.verify()
                for extra in (False, True):
                    altered = deepcopy(history[index])
                    records = altered[2]["events"]
                    if extra:
                        records.append(dict(event_type="decision_recorded", event_id="view-event-" + "f" * 64,
                                            payload={}))
                    else:
                        records.pop(1)
                    with patch.dict(self.pages, {viewer: [*history[:index], end.finish(*altered)]}), \
                            self.assertRaisesRegex(SystemExit, "incomplete or stale history"):
                        self.verify()
            # Consistent request reuse across pages must fail before the hold prompt.
            key = move[2]["events"][-1]["payload"]["request_id"]
            view = select[1]["projection"]
            with patch.dict(select[0]["lifecycle_status"], pending_request_id=key), \
                    patch.dict(view["pending_decision"], request_id=key), \
                    patch.dict(view["battlefield_view"]["interaction"], request_id=key), \
                    patch.dict(select[2]["events"][-1]["payload"], request_id=key), \
                    self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                self.verify()
            self.assertEqual(self.index, 8)
            windows = hold[2]["events"]
            prior_window = next(e["payload"]["timing_window"]["window_id"] for e in move[2]["events"]
                                if e["event_type"] == "timing_window_opened")
            with patch.dict(windows[4]["payload"]["timing_window"], window_id=prior_window), \
                    self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                self.verify()

    def test_every_checkpoint_keeps_survivors_casualties_positions_and_public_state(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            for meta, data, delta in self.pages[viewer][-2:]:
                view = data["projection"]
                cards = view["model_display_by_id"]
                models = view["battlefield_view"]["authoritative"]["models_by_id"]
                wounded, = [m for m in MODELS if cards[m]["wounds_remaining"] == 1]
                dead, = [m for m in MODELS if cards[m]["wounds_remaining"] == 0]
                reserve, = [m for m, row in models.items() if row["state"] == "reserves"]
                for row, change in (
                    (meta["visibility"], dict(player_id=other)), (data, dict(revision_retention_limit=99)),
                    (delta, dict(has_more=True)), (delta, dict(resync_required=True)),
                    (delta, dict(supplied_cursor=self.pages[other][-3][0]["event_cursor"])),
                    (view, dict(active_player_id=A)), (view, dict(current_battle_phase="shooting")),
                    (view, dict(public_stratagem_use_records=[{}])),
                    (view["public_secondary_mission_card_states"][1], dict(status="discarded")),
                    (view["public_command_point_ledgers"][0], dict(command_points=1)),
                    (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                    (view["primary_rules_unit_turn_start_snapshots"][1], dict(rules_unit_memberships=[])),
                    (cards[wounded], dict(wounds_remaining=2)), (cards[dead], dict(wounds_remaining=1)),
                    (models[wounded]["pose"]["position"], dict(x_inches=99)),
                    (models[dead], dict(state="placed", pose=models[wounded]["pose"])),
                    (models[reserve], dict(state="placed", pose=models[wounded]["pose"])),
                ):
                    with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                            self.assertRaises(SystemExit):
                        self.verify()

    def test_cli_reports_only_verified_holds_and_never_writes_the_receipt(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        before = receipt.read_bytes()
        output = self.enterContext(redirect_stdout(io.StringIO()))
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep_first, mode in ORDERS:
            self.stage(deep_first)
            probe.run([mode, str(receipt)])
        self.stage(specs=end.volley(3))
        with self.assertRaisesRegex(SystemExit, "incomplete.*Insane Bravery") as interrupted:
            probe.run([SCOUT_FIRST, str(receipt)])
        self.stage()
        del self.pages[B][-1][2]["events"][-1]["payload"]["request_id"]
        with self.assertRaises(SystemExit) as malformed:
            probe.run([SCOUT_FIRST, str(receipt)])
        self.assertEqual(receipt.read_bytes(), before)
        report = output.getvalue()
        for phrase in ("PASS - both histories", "Deep Strike completed Normal Shooting without attacks.",
                       "B selected 4 surviving Scouts and chose Remain Stationary.", "A's Fire Overwatch unanswered.",
                       "2 CP and 0 VP each", "B lost 1 Scout."):
            self.assertEqual(report.count(phrase), 2)
        for phrase in ("As B select the surviving Scouts", "As B choose Remain Stationary"):
            self.assertEqual(report.count(phrase), 3)
        for private in ("synthetic", "view-", first.SESSION, first.SCOUT, TARGET, str(root), "B's first Movement"):
            self.assertNotIn(private, report + str(interrupted.exception) + str(malformed.exception))
