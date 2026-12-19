"""Synthetic sequencing, ledger and history controls. No host, real session or score assumption."""

import json
import runpy
import unittest
from contextlib import contextmanager
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_score_order.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_fight_consolidate.py")))
A, B, GAME, SESSION = prior.A, prior.B, prior.GAME, prior.SESSION
RULE = "fixture:secondary:bring-it-down:scoring-rule:bring-it-down-fixed"
ORDER = ["non_mission_rules", "mission_rules"]


def offered(viewer):
    events, before, request, view = prior.scoring(viewer)
    if viewer == A:
        before["revision"] += 7
        for event in events:
            event["sequence_number"] += 7
    before["summary"] = {"limit": 4}
    body = request["payload"]
    body.update(eligible_tier=5, sequencing_source_rule_id="gw-11e-core-sequencing:rules-sequencing")
    conflict = body["sequencing_conflict"]
    conflict["sequence_exception_source_id"] = "gw-11e-core-sequencing:end-turn-mission-order"
    timing = conflict["timing_window"]
    timing["trigger_event_id"] = None
    timing["descriptor"].update(source_rule_id=conflict["sequence_exception_source_id"],
                                descriptor_id="mission-timing", metadata=None)
    body["participants"][0].update(label=None, source_rule_id="fixture:scoring:player-b:primary-outmaneuver")
    body["participants"][1].update(label=None, source_rule_id=RULE)
    events[-1]["payload"] = deepcopy(prior.fields(request))
    prior_tx = dict(player_id=A, transaction_id="prior-" + viewer, amount=2)
    view["public_victory_point_ledgers"] = [
        dict(player_id=A, victory_points=2, transactions=[prior_tx]),
        dict(player_id=B, victory_points=0, transactions=[]),
    ]
    return events, before, request, view


def resolved(viewer, offer):
    history, _, request, original = offer
    events, _, pending, view = prior.history(viewer)
    events = events[9:]
    boundary = "turn-" + viewer
    if viewer == B:
        commit = events[0]["payload"]
        commit.update(scoring_boundary_kind="ordinary", objective_control_record_id=boundary)
        commit["checkpoint"]["boundary_kind"] = "primary_scoring_commit"
    events[-9]["payload"] = deepcopy(history[-2]["payload"])
    for event in events[-8:-6]:
        event["payload"]["resolution_order"] = ORDER.copy()
    option = request["options"][1]
    result = dict(actor_id=B, request_id=request["request_id"], result_id="selected-" + viewer,
                  decision_type="resolve_sequencing_order", selected_option_id=option["option_id"],
                  payload=deepcopy(option["payload"]))
    record = dict(request=deepcopy(prior.fields(request)), result=result, record_id="record-" + viewer)
    events.insert(0, dict(event_type="decision_recorded", payload=record))
    for index, event in enumerate(events, history[-1]["sequence_number"] + 1):
        event.update(event_id=f"event-{viewer}-{index}", sequence_number=index)
    view["public_victory_point_ledgers"] = deepcopy(original["public_victory_point_ledgers"])
    # Deliberately arbitrary values. The verifier must use the public transaction.
    meta = dict(secondary_mission_id="bring-it-down", scoring_rule_ids=["bring-it-down-fixed"],
                objective_control_record_id=boundary, scoring_turn_active_player_id=B, scoring_rule_source_ids=[RULE])
    tx = dict(battle_round=1, phase="fight", player_id=B, scoring_timing="turn_end", hidden=False, amount=3,
              source_kind="fixed_secondary", source_id="bring-it-down", transaction_id="award-" + viewer, metadata=meta)
    view["public_victory_point_ledgers"][1].update(victory_points=tx["amount"], transactions=[tx])
    return events, pending, view


@contextmanager
def snapshots(rows, histories):
    metadata = [dict(session_state="active", game_id=GAME, session_revision=revision, event_cursor=cursor,
                     projection_state_hash=view["projection_state_hash"]) for revision, view, cursor in rows]
    with patch.object(check.core, "projection", side_effect=[(rev, view) for rev, view, _ in rows]), \
            patch.object(check.core, "request", side_effect=metadata), patch.object(check.core, "check_metadata"), \
            patch.object(check.pile.multi, "viewer_events", side_effect=histories), \
            patch.object(check.core, "command") as sent:
        yield sent


class ScoreOrderTests(unittest.TestCase):
    def setUp(self):
        self.offers = {p: offered(p) for p in (A, B)}
        self.after = {p: resolved(p, self.offers[p]) for p in (A, B)}
        self.events, self.pending, self.view = self.after[B]
        self.ledger = self.view["public_victory_point_ledgers"][1]
        self.tx = self.ledger["transactions"][0]

    def prepare(self, *, stale=False):
        _, _, stay = prior.opening()
        stay["viewer_player_id"] = B
        saved = dict(session_id=SESSION, baseline={p: deepcopy(offer[1]) for p, offer in self.offers.items()})
        rows = [(101 if stale else 100, stay, "here")]
        rows.extend((events[-1]["sequence_number"], view, "order-" + p)
                    for p, (events, _, _, view) in self.offers.items())
        with patch.object(check.consolidate, "prepare", return_value=saved), \
                snapshots(rows, [offer[0] for offer in self.offers.values()]) as sent:
            if stale:
                with self.assertRaisesRegex(SystemExit, "stale Consolidate"):
                    check.prepare()
                sent.assert_not_called()
                return
            answer = dict(proposal_request_id="stay", unit_instance_id=prior.units[B], proposal_kind="consolidate",
                          movement_phase_action="consolidate", movement_mode="consolidate")
            try:
                receipt = check.prepare()
            finally:
                submission = dict(submission_kind="parameterized_payload", payload=answer)
                sent.assert_called_once_with(SESSION, B, 100, submission, "stay")
        return json.loads(json.dumps(receipt))

    def verify(self, receipt=None):
        saved = self.prepare() if receipt is None else receipt
        rows = [(events[-1]["sequence_number"], view, "next-" + p)
                for p, (events, _, view) in self.after.items()]
        with snapshots(rows, [result[0] for result in self.after.values()]) as sent:
            try:
                return check.verify(saved)
            finally:
                sent.assert_not_called()

    def test_preparation_sends_only_stay_and_retains_both_scoped_receipts(self):
        saved = self.prepare()
        self.assertLessEqual(len(json.dumps(saved).encode()), 8192)
        a, b = saved["baseline"].values()
        self.assertNotEqual(a["decision"], b["decision"])
        self.assertNotEqual(a["cursor"], b["cursor"])
        self.assertEqual(b["summary"], {"limit": 4})
        self.assertEqual(self.verify(saved), dict(secondary=3, total=3, primary=[]))

    def test_report_public_points_by_player_and_reject_stale_cp(self):
        for p in (A, B):
            self.offers[p][-1]["public_victory_point_ledgers"].reverse()
        saved = self.prepare()
        result = self.verify(saved)
        old = saved["baseline"][A]
        a, b = old["command"][A], old["command"][B]
        self.assertEqual(check.public_points(saved), f"A {a} CP 2 VP, B {b} CP 0 VP")
        self.assertEqual(check.public_points(saved, result), f"A {a} CP 2 VP, B {b} CP 3 VP")
        for p in (A, B):
            with patch.dict(saved["baseline"][p]["command"], {B: b + 1}), self.assertRaises(SystemExit):
                self.verify(saved)

    def test_stale_stay_sends_nothing(self):
        self.prepare(stale=True)

    def test_missing_order_stops_without_a_second_submission(self):
        self.offers = {p: prior.history(p) for p in (A, B)}
        with self.assertRaisesRegex(SystemExit, "^UNTESTED"):
            self.prepare()

    def test_rejects_unrelated_source_tier_mode_or_misbound_option(self):
        events, _, request, _ = self.offers[B]
        body = request["payload"]
        secondary = body["participants"][1]
        for row, key, bad in ((body, "eligible_tier", 0), (body, "sequencing_source_rule_id", "other"),
                              (secondary, "source_rule_id", "other"), (secondary["payload"], "mode", "tactical"),
                              (secondary["payload"], "objective_control_record_id", "turn-" + A),
                              (request["options"][1]["payload"], "selected_participant_id", "primary")):
            with self.subTest(key=key), patch.dict(row, {key: bad}), self.assertRaises(SystemExit):
                events[-1]["payload"] = deepcopy(prior.fields(request))
                self.prepare()

    def test_rejects_recorded_primary_first_or_altered_result(self):
        record = self.events[0]["payload"]
        primary = record["request"]["options"][0]
        result = record["result"]
        for change in (dict(selected_option_id=primary["option_id"], payload=primary["payload"]),
                       dict(actor_id=A), dict(request_id="sequence-" + A), dict(result_id=""),
                       dict(payload=dict(result["payload"], remaining_participant_ids=["secondary"]))):
            with self.subTest(change=change), patch.dict(result, change), self.assertRaises(SystemExit):
                self.verify()

    def test_rejects_changed_original_offer_and_mixed_viewer_receipt(self):
        record = self.events[0]["payload"]
        with patch.dict(record["request"], request_id="stale"), self.assertRaises(SystemExit):
            self.verify()
        saved = self.prepare()
        saved["baseline"][B]["choice"] = saved["baseline"][A]["choice"]
        with self.assertRaises(SystemExit):
            self.verify(saved)

    def test_rejects_private_checkpoint_leak_or_unexpected_event(self):
        other = self.after[A][0]
        other.insert(1, deepcopy(self.events[1]))
        with self.assertRaises(SystemExit):
            self.verify()
        other.pop(1)
        for kind in ("sequencing_next_participant_selected", "decision_recorded", "decision_requested"):
            with self.subTest(kind=kind), patch.dict(self.events[1], event_type=kind), self.assertRaises(SystemExit):
                self.verify()

    def test_rejects_wrong_checkpoint_and_unmatched_turn_or_round(self):
        commit, turn, opened = [e["payload"] for e in self.events[1:4]]
        for row, key, bad in ((commit, "scoring_player_id", A), (commit, "objective_control_record_id", "phase"),
                              (commit["checkpoint"], "boundary_kind", "objective_control"),
                              (turn["timing_window"], "window_id", "changed"), (opened, "resolution_order", []),
                              (self.events[-5]["payload"], "active_player_id", B)):
            with self.subTest(key=key), patch.dict(row, {key: bad}), self.assertRaises(SystemExit):
                self.verify()

    def test_rejects_reused_events_and_extra_submission(self):
        with patch.dict(self.events[1], event_id=self.events[0]["event_id"]), self.assertRaises(SystemExit):
            self.verify()
        self.events.append(deepcopy(self.events[0]))
        with self.assertRaises(SystemExit):
            self.verify()

    def test_rejects_zero_award_even_when_both_public_views_agree(self):
        for p in (A, B):
            ledger = self.after[p][-1]["public_victory_point_ledgers"][1]
            ledger["victory_points"] = 0
            ledger["transactions"][0]["amount"] = 0
        with self.assertRaisesRegex(SystemExit, "did not increase"):
            self.verify()

    def test_rejects_missing_award_incorrect_totals_and_cross_view_drift(self):
        for change in (dict(victory_points=0, transactions=[]), dict(victory_points=7),
                       dict(victory_points=9, transactions=[dict(self.tx, amount=9)])):
            with self.subTest(change=change), patch.dict(self.ledger, change), self.assertRaises(SystemExit):
                self.verify()
        self.view["public_victory_point_ledgers"][0]["transactions"][0]["transaction_id"] = "replaced"
        with self.assertRaises(SystemExit):
            self.verify()

    def test_rejects_wrong_vp_source_or_boundary(self):
        meta = self.tx["metadata"]
        for row, key, bad in ((self.tx, "hidden", True), (self.tx, "amount", True), (self.tx, "battle_round", True),
                              (self.tx, "source_kind", "primary"), (self.tx, "source_id", "other"),
                              (meta, "objective_control_record_id", "turn-" + A), (meta, "scoring_rule_source_ids", [])):
            with self.subTest(key=key), patch.dict(row, {key: bad}), self.assertRaises(SystemExit):
                self.verify()

    def test_reads_actual_ledger_amounts_and_requires_secondary_before_primary(self):
        rule = "outmaneuver-first-round-objectives"
        for player, (_, _, view) in self.after.items():
            ledger = view["public_victory_point_ledgers"][1]
            tx = ledger["transactions"][0]
            tx["amount"] = 1
            meta = dict(scoring_rule_id=rule, objective_control_record_id="turn-" + player)
            ledger["transactions"].append(dict(tx, source_id="primary-outmaneuver", source_kind="primary",
                                              transaction_id="primary-" + player, amount=7, metadata=meta))
            ledger["victory_points"] = 8
        self.assertEqual(self.verify(), dict(secondary=1, total=8, primary=[(rule, 7)]))
        self.ledger["transactions"].reverse()
        with self.assertRaisesRegex(SystemExit, "wrong first award"):
            self.verify()

    def test_rejects_wrong_pending_blessings_or_changed_board(self):
        model = self.view["model_display_by_id"][prior.models[B]]
        for row, key, bad in ((self.pending, "actor_id", A), (self.pending, "request_id", "sequence-" + B),
                              (self.events[-3]["payload"], "total", True), (self.view, "battle_round", 1),
                              (model, "wounds_remaining", 5), (self.view["public_command_point_ledgers"][0],
                                                               "command_points", 2)):
            with self.subTest(key=key), patch.dict(row, {key: bad}), self.assertRaises(SystemExit):
                self.verify()


if __name__ == "__main__":
    unittest.main()
