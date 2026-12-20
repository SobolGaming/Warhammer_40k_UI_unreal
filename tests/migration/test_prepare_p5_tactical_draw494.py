"""Synthetic two-viewer Tactical histories. No private files, host or credentials required."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).resolve().parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_tactical_draw494.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_ow494.py")))
A, B, SESSION = prior.A, prior.B, prior.SESSION
TURN = dict(game_id=prior.GAME, battle_round=1, phase="command")


def card(key, source=None):
    return dict(player_id=A if source else B, mode="tactical" if source else "fixed", secondary_mission_id=key,
                status="active", battle_round=1, source_result_id=source, selection_payload=None,
                discarded_result_id=None, scored_transaction_id=None)


def fixture(viewer, *, private=False, shuffle=False):
    start = prior.fixture(viewer)[0]
    bounds = dict(candidate_option_ids=["draw"], submission_schema_ref="finite-submission.schema.json",
                  proposal_schema_ref=None, entity_kinds=[], minimum_selections=1, maximum_selections=1)
    fields = dict(interaction_kind="confirmation", required_inputs=["selected_option"])
    variant = dict(fields, variant_id="finite_option", proposal_schema_ref=None)
    ui = dict(fields, schema_version="interaction-descriptor-v2-variants", submission_kind="finite",
              selected_entity_ids=[], proposal_kind=None, constraints=bounds, submission_variants=[variant])
    option = dict(option_id="draw", payload=dict(battle_round=1, draw_count=2), label="Draw tactical secondary missions")
    ids = dict(request_id=viewer + "-draw", actor_id=A, decision_type=check.DRAW)
    offer = dict(ids, schema_version=check.SCHEMA, payload=dict(TURN, draw_count=2), is_parameterized=False,
                 options=[option], interaction=ui)
    choices = [dict(player_id=A, mode="tactical", selected=True, hidden=False, fixed_mission_ids=[]),
               dict(player_id=B, mode="fixed", selected=True, hidden=False,
                    fixed_mission_ids=["assassination", "bring_it_down"])]
    fixed = [dict(card(key), hidden=False) for key in ("assassination", "bring-it-down")]
    start.update(current_battle_phase="command", pending_decision=offer, pending_proposal=None,
                 public_victory_point_ledgers=[dict(player_id=p, victory_points=0) for p in (A, B)],
                 public_secondary_mission_choices=choices, public_secondary_mission_card_states=fixed)
    source = viewer + "-result"
    result = dict(ids, result_id=source, selected_option_id="draw", payload=deepcopy(option["payload"]))
    record = dict(record_id=viewer + "-record", request=deepcopy(check.ow.decision(offer)), result=result)
    cards = [card("beacon" if private else "a-tempting-target", source),
             card("defend-stronghold" if shuffle else "outflank", source)]
    drawn = dict(TURN, player_id=A, draw_count=2, secondary_mission_card_states=deepcopy(cards))
    rows = [("decision_recorded", record), ("tactical_secondary_missions_drawn", drawn)]
    if shuffle:
        replacement = card("secure-no-mans-land", viewer + "-replacement")
        if viewer == A:
            change = dict(TURN, player_id=A, active_player_id=A, mandatory=True, hidden=True, action="shuffle",
                          result_id=replacement["source_result_id"], secondary_mission_id="defend-stronghold",
                          secondary_mission_card_state=cards[1], drawn_secondary_mission_card_states=[replacement])
            rows.append((check.SHUFFLE, change))
        cards[1] = replacement
    if private and viewer == B:
        pending = deepcopy(check.HIDDEN)
    else:
        pending = dict(schema_version=check.SCHEMA, request_id=viewer + "-next", actor_id=A if private else B,
                       decision_type="select_beacon_unit" if private else "select_tempting_target_objective",
                       payload=dict(TURN, secret=private), options=[dict(option_id=viewer + "-choice")])
        rows.append(("decision_requested", deepcopy(check.ow.decision(pending))))
    end = dict(deepcopy(start), pending_decision=pending, projection_state_hash="c" * 64)
    end["public_secondary_mission_card_states"].extend(dict(c, hidden=False) for c in cards)
    events = [dict(event_id=f"{viewer}-{i}", event_type=kind, payload=body) for i, (kind, body) in enumerate(rows)]
    return start, end, events


class TacticalDrawTests(unittest.TestCase):
    projection = prior.OverwatchTests.projection

    def read(self, actor, path):
        data = prior.OverwatchTests.read(self, actor, path)
        status = data.get("lifecycle_status")
        if status and status["decision_type"] == "hidden_decision":
            status.update(pending_request_id=None, payload=None, message=None)
        return data

    def setUp(self):
        self.revisions = {A: 93, B: 62}
        self.index = 0
        self.views = {p: fixture(p) for p in (A, B)}
        self.enterContext(patch.object(check.os, "environ", {check.VARIABLE: SESSION}))
        self.enterContext(patch.object(check.ow, "start", return_value=(SESSION, prior.SCOUTS)))
        self.projections = self.enterContext(patch.object(check.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(check.core, "request", side_effect=self.read))
        self.saved = json.loads(json.dumps(check.prepare()))
        self.projections.reset_mock()
        self.reads.reset_mock()
        self.index = 1

    def test_one_draw_then_public_opponent_request(self):
        self.assertEqual(check.ow.p4.STEPS, ((A, check.SELECT, "tactical"), *check.ow.p4.normal.STEPS[1:]))
        self.assertNotIn("selection_payload", json.dumps(self.saved))
        self.assertEqual(check.verify(self.saved), ("A Tempting Target", "Outflank"))
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])

    def test_private_next_request_and_no_private_data_in_other_view(self):
        self.views = {p: fixture(p, private=True) for p in (A, B)}
        self.assertEqual(check.verify(self.saved), ("Beacon", "Outflank"))
        _, end, events = self.views[B]
        with patch.dict(end["pending_decision"], options=[{}]), self.assertRaises(SystemExit):
            check.verify(self.saved)
        with patch.dict(end["public_secondary_mission_card_states"][-1], selection_payload={}), self.assertRaises(SystemExit):
            check.verify(self.saved)
        events.append(self.views[A][2][-1])
        with self.assertRaises(SystemExit):
            check.verify(self.saved)

    def test_automatic_shuffle_requires_matching_owner_event_and_both_public_cards(self):
        self.views = {p: fixture(p, private=True, shuffle=True) for p in (A, B)}
        self.assertEqual(check.verify(self.saved), ("Beacon", "Secure No Man's Land"))
        _, end, events = self.views[A]
        with patch.dict(events[2]["payload"], mandatory=False), self.assertRaises(SystemExit):
            check.verify(self.saved)
        fresh = end["public_secondary_mission_card_states"][-1]
        with patch.dict(fresh, source_result_id="other"), self.assertRaises(SystemExit):
            check.verify(self.saved)
        del events[2]
        with self.assertRaises(SystemExit):
            check.verify(self.saved)

    def test_preparation_requires_a_single_finite_draw_for_two(self):
        view = self.views[A][0]
        issued = view["pending_decision"]
        for obj, change in ((issued, dict(actor_id=B)), (issued, dict(is_parameterized=True)),
                            (issued, dict(options=issued["options"] * 2)), (issued["payload"], dict(draw_count=1)),
                            (issued["options"][0]["payload"], dict(battle_round=True)),
                            (issued["interaction"]["constraints"], dict(maximum_selections=True)),
                            (issued["interaction"]["constraints"], dict(candidate_option_ids=["other"]))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                check.offer(view)

    def test_wrong_result_card_or_followup_rejected(self):
        _, end, events = self.views[B]
        record, draw, asked = (e["payload"] for e in events)
        result = record["result"]
        cards = end["public_secondary_mission_card_states"]
        for obj, change in ((record["request"], dict(request_id="other")), (result, dict(selected_option_id="next")),
                            (result, dict(actor_id=B)), (result, dict(payload={})), (draw, dict(draw_count=1)),
                            (draw["secondary_mission_card_states"][0], dict(source_result_id="stale")),
                            (cards[-1], dict(secondary_mission_id="a-tempting-target")), (cards[-1], dict(status="scored")),
                            (cards[-1], dict(hidden=True)), (cards[-1], dict(source_result_id="foreign")),
                            (asked, dict(request_id="wrong")), (events[-1], dict(event_id=events[0]["event_id"]))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                check.verify(self.saved)

    def test_locally_consistent_but_different_public_draws(self):
        _, end, events = self.views[B]
        events[1]["payload"]["secondary_mission_card_states"][-1]["secondary_mission_id"] = "plunder"
        end["public_secondary_mission_card_states"][-1]["secondary_mission_id"] = "plunder"
        with self.assertRaises(SystemExit):
            check.verify(self.saved)

    def test_reject_extra_answer_points_fixed_cards_or_pose_changes(self):
        _, end, events = self.views[A]
        pose = end["battlefield_view"]["authoritative"]["models_by_id"][prior.SCOUTS[A][0]]["pose"]
        for obj, change in ((end["public_command_point_ledgers"][0], dict(command_points=0)),
                            (end["public_victory_point_ledgers"][1], dict(victory_points=1)),
                            (end["public_secondary_mission_card_states"][0], dict(secondary_mission_id="cleanse")),
                            (pose, dict(facing_degrees=90))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                check.verify(self.saved)
        events.append(dict(events[0], event_id="extra"))
        with self.assertRaises(SystemExit):
            check.verify(self.saved)

    def test_foreign_session_build_or_swapped_receipts_rejected_before_reads(self):
        baseline = self.saved["baseline"]
        for change in (dict(session_id="session-p5ow494-" + "f" * 32), dict(build="other"), dict(version="49.3.0"),
                       dict(baseline={A: baseline[B], B: baseline[A]})):
            with self.subTest(keys=list(change)), self.assertRaises(SystemExit):
                check.verify(dict(self.saved, **change))
        self.projections.assert_not_called()
        self.reads.assert_not_called()
