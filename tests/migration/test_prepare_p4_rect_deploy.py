"""Synthetic deployment controls. No host, real game or receipt files."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_rect_deploy.py"))))
fixtures = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p3_rect.py"))))
A, B = PLAYERS = check.PLAYERS
SESSION, GAME = fixtures.SESSION, fixtures.GAME
SELECT, PLACE = check.SELECT, check.PLACE


def snapshot(viewer, index):
    actor, kind = [(B, SELECT), (B, PLACE), (A, SELECT)][index]
    revision = (31 if viewer == A else 57) + (0, 3, 7)[index]
    request_id = f"{viewer}-{index}"
    unit, model = fixtures.UNITS[actor], fixtures.MODELS[actor]
    mission = dict(terrain_layout_id=check.rect.LAYOUT)
    context = dict(game_id=GAME, setup_step="deploy_armies", player_id=actor, ruleset_descriptor_hash="rules", **mission)
    source = dict(context, unit_instance_id=unit, component_unit_instance_ids=[unit], model_instance_ids=[model])
    proposal = None
    if kind == PLACE:
        proposal = dict(source, actor_id=B, decision_type=PLACE, request_id=request_id, mission_setup=mission,
                        source_decision_request_id=viewer + "-0", source_decision_result_id=viewer + "-result-0",
                        placement_kind="deployment", proposal_kind="deployment_placement",
                        context=dict(is_attached_rules_unit=False, source_rule_id="core_rules_deploy_armies"))
        payload = dict(proposal_request=deepcopy(proposal))
        option = dict(option_id="submit_parameterized_payload", payload=dict(submission_kind="parameterized"))
    else:
        payload = dict(context, deployment_order_policy="defender_first_alternating")
        option = dict(option_id="deploy:" + unit, payload=dict(source, submission_kind=SELECT, is_attached_rules_unit=False))
    request = dict(schema_version=fixtures.SCHEMA, request_id=request_id, actor_id=actor, decision_type=kind,
                   is_parameterized=kind == PLACE, options=[option], payload=payload)
    rows = {fixtures.MODELS[p]: fixtures.vehicle(p) for p in PLAYERS}
    for p in PLAYERS:
        if p != B or index != 2:
            rows[fixtures.MODELS[p]].update(state="undeployed", pose=None)
    board = dict(battlefield_id="board", authoritative=dict(models_by_id=rows))
    state = dict(battlefield_id="board", removed_model_ids=[], placed_armies=[])
    if index == 2:
        owner = dict(army_id="vehicles-b", player_id=B)
        deployed = dict(owner, unit_instance_id=fixtures.UNITS[B], model_placements=[deepcopy(check.PLACEMENT)])
        state["placed_armies"] = [dict(owner, unit_placements=[deployed])]
    view = dict(game_id=GAME, viewer_player_id=viewer, player_ids=list(PLAYERS), stage="setup", battle_round=0,
                current_setup_step="deploy_armies", current_battle_phase=None, active_player_id=None, mission_setup=mission,
                pending_decision=request, pending_proposal=proposal, nested_interaction_requests=[], battlefield_view=board,
                battlefield_state=state, projection_state_hash=str(index) * 64)
    status = dict(status_kind="waiting_for_decision", stage="setup", actor_id=actor, decision_type=kind,
                  pending_request_id=request_id)
    scope = dict(role="player", player_id=viewer, delay_revisions=0, may_mutate_lifecycle=False,
                 may_submit_decision=True, omniscient=False)
    meta = dict(schema_version="session-metadata-v47-contract", server_contract_version="49.3.0",
                engine_build_id=check.core.BUILD, session_id=SESSION, game_id=GAME, visibility=scope,
                last_activity_at=None, session_revision=revision, session_state="active", terminal_reason=None,
                lifecycle_status=status, projection_state_hash=view["projection_state_hash"], event_cursor="cursor-" + request_id)
    return SimpleNamespace(view=view, meta=meta, request=request, rev=revision, rows=rows)


def history(viewer, index, start, end):
    issued, asked = [deepcopy(check.move.roll.decision_fields(row.request)) for row in (start, end)]
    request_id, option = issued["request_id"], issued["options"][0]
    result = dict(actor_id=B, decision_type=issued["decision_type"], request_id=request_id,
                  result_id=f"{viewer}-result-{index}", selected_option_id=option["option_id"], payload=option["payload"])
    record = dict(request=issued, result=result, record_id=f"{viewer}-record-{index}")
    effect = dict(game_id=GAME, setup_step="deploy_armies", player_id=B, unit_instance_id=fixtures.UNITS[B],
                  deployment_order_policy="defender_first_alternating", source_decision_record_id=record["record_id"])
    entries = [("decision_recorded", record)]
    if index == 0:
        effect.update(selected_option_id=option["option_id"], placement_request_id=asked["request_id"],
                      source_decision_request_id=request_id, source_decision_result_id=result["result_id"])
        entries.append(("deployment_unit_selected", effect))
    else:
        payload = check.rect.deployment(B, start.view, start.request)["payload"]
        result["payload"] = payload
        model = payload["model_placements"][0]
        entry = dict(model_instance_id=model["model_instance_id"], placement_kind="deployment", pose=deepcopy(model["pose"]),
                     source_phase=None, source_step="deploy_armies", source_rule_id="core_rules_deploy_armies",
                     source_event_id=viewer + "-source")
        batch = dict(placements=[entry], displacements=[], removals=[])
        resolution = dict(is_valid=True, violations=[], transition_batch=deepcopy(batch),
                          proposal=deepcopy(payload), coherency_result=dict(status="coherent"))
        effect.update(placement_kind="deployment", battlefield_id="board", placed_model_count=1, resolution=resolution)
        placed = dict(game_id=GAME, setup_step="deploy_armies", placement_kind="deployment", battlefield_id="board",
                      placed_model_count=1, transition_batch=batch)
        entries.extend([("deployment_unit_placed", effect), ("battlefield_models_placed", placed)])
    entries.append(("decision_requested", asked))
    events = [dict(event_type=kind, payload=data, sequence_number=n, event_id=f"{viewer}-event-{n}")
              for n, (kind, data) in enumerate(entries, start.rev + 1)]
    return dict(schema_version="event-delta-v6-viewer-identities", session_id=SESSION, game_id=GAME,
                visibility_role="player", supplied_cursor=start.meta["event_cursor"], from_revision=start.rev,
                to_revision=end.rev, projection_state_hash=end.view["projection_state_hash"],
                has_more=False, resync_required=False, events=events)


class RectangularDeploymentTests(unittest.TestCase):
    def setUp(self):
        self.rows = {p: [snapshot(p, i) for i in range(3)] for p in PLAYERS}
        self.deltas = {p: [history(p, i, rows[i], rows[i + 1]) for i in range(2)] for p, rows in self.rows.items()}
        self.setup = []
        for player in PLAYERS:
            offer = dict(decision_type="select_secondary_missions", request_id="mission-" + player,
                         is_parameterized=False, options=[dict(option_id=check.core.FIXED)])
            self.setup.append((player, 8, dict(stage="setup", game_id=GAME, pending_proposal=None), offer))
        first = self.rows[B][0]
        self.setup.append((B, first.rev, first.view, first.request))
        self.sent = self.enterContext(patch.object(check.core, "command"))
        self.created = self.enterContext(patch.object(check.rect, "create", return_value=SESSION))
        self.enterContext(patch.object(check.core, "request", side_effect=self.read))
        self.enterContext(patch.object(check.core, "projection", side_effect=self.project))

    def project(self, session, viewer):
        self.assertEqual(session, SESSION)
        row = self.rows[viewer][self.stage]
        return row.rev, row.view

    def read(self, viewer, path):
        if path == f"/sessions/{SESSION}":
            return self.rows[viewer][self.stage].meta
        self.assertEqual(path, f"/sessions/{SESSION}/events?cursor=cursor-{viewer}-{self.stage - 1}&limit=500")
        return self.deltas[viewer][self.stage - 1]

    def prepare(self):
        self.stage = 0
        self.sent.reset_mock()
        def submit(session, actor, revision, submission, request_id):
            self.assertEqual(submission["submission_kind"], "finite_option")
            if request_id == B + "-0":
                self.stage = 1

        self.sent.side_effect = submit
        with patch.object(check.rect.flow, "current", side_effect=self.setup):
            return json.loads(json.dumps(check.prepare()))

    def test_only_finite_setup_then_read_both_scoped_histories(self):
        saved = self.prepare()
        self.assertEqual(self.sent.call_count, 3)
        self.assertEqual(self.sent.call_args, call(SESSION, B, 57, dict(submission_kind="finite_option",
                                                                     option_id="deploy:" + fixtures.UNITS[B]), B + "-0"))
        for p in PLAYERS:
            self.assertEqual(saved["baseline"][p]["request"], p + "-1")
            self.assertEqual(saved["baseline"][p]["revision"], self.rows[p][1].rev)
        self.stage = 2
        self.sent.reset_mock()
        self.created.reset_mock()
        check.verify(saved)
        self.assertEqual(check.core.projection.call_args_list[-2:], [call(SESSION, p) for p in PLAYERS])
        self.sent.assert_not_called()
        self.created.assert_not_called()

    def test_wrong_setup_or_repeat_cannot_advance(self):
        for change in (dict(decision_type=PLACE), dict(decision_type="select_movement_unit"), dict(is_parameterized=True)):
            with patch.dict(self.setup[0][-1], change), self.assertRaises(SystemExit):
                self.prepare()
            self.sent.assert_not_called()
        self.setup[1] = self.setup[0]
        with self.assertRaises(SystemExit):
            self.prepare()
        self.assertEqual(self.sent.call_count, 1)

    def test_reserves_are_finite_and_cannot_reuse_a_mission_request(self):
        offer = dict(decision_type="select_reserve_declaration", request_id="reserve", is_parameterized=False,
                     options=[dict(option_id="complete_reserve_declarations")])
        self.setup.insert(2, (A, 13, self.setup[0][2], offer))
        self.prepare()
        self.assertEqual(self.sent.call_count, 4)
        offer["request_id"] = "mission-" + A
        with self.assertRaisesRegex(SystemExit, "stale"):
            self.prepare()
        self.assertEqual(self.sent.call_count, 2)

    def test_wrong_selection_source_or_pending_placement(self):
        first, pending, _ = self.rows[A]
        selection = self.deltas[B][0]["events"][1]["payload"]
        proposal = pending.view["pending_proposal"]
        for row, key, value in (
            (first.request, "options", []), (selection, "source_decision_result_id", "other"),
            (selection, "placement_request_id", A + "-1"), (pending.meta["visibility"], "player_id", B),
            (pending.request, "is_parameterized", False), (proposal, "unit_instance_id", fixtures.UNITS[A]),
            (proposal, "model_instance_ids", []), (proposal["context"], "is_attached_rules_unit", True),
            (pending.rows[check.MODEL], "state", "placed"), (pending.rows[check.MODEL], "pose", {}),
        ):
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                self.prepare()

    def test_wrong_owner_support_pose_or_next_choice(self):
        saved = self.prepare()
        self.stage = 2
        final = self.rows[B][2]
        vehicle = final.rows[check.MODEL]
        shape = vehicle["geometry"]["support_shape"]
        for row, key, value in (
            (final.meta["visibility"], "omniscient", True), (final.meta, "session_revision", True),
            (final.meta["lifecycle_status"], "pending_request_id", A + "-2"), (final.view, "viewer_player_id", A),
            (final.request, "actor_id", B), (final.request["options"][0], "option_id", "deploy:" + fixtures.UNITS[B]),
            (final.view, "pending_proposal", {}), (final.rows, "extra", vehicle),
            (final.rows[fixtures.MODELS[A]], "changed", True), (vehicle, "owner_player_id", A),
            (shape, "length_inches", 5), (shape["center"], "x_inches", False), (shape, "rotation_degrees", 90),
            (vehicle["pose"]["position"], "z_inches", False), (vehicle["pose"], "facing_degrees", 0),
            (final.view["battlefield_state"], "placed_armies", []),
        ):
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                check.verify(saved)

    def test_wrong_delta_proposal_or_extra_transition(self):
        saved = self.prepare()
        self.stage = 2
        delta = self.deltas[A][1]
        events = delta["events"]
        record, effect, placed, asked = [e["payload"] for e in events]
        submitted = record["result"]["payload"]
        for row, key, value in (
            (delta, "has_more", True), (delta, "supplied_cursor", "cursor-" + B + "-1"),
            (delta, "events", events + [events[0]]), (events[1], "sequence_number", 0),
            (events[2], "event_id", events[1]["event_id"]), (record["request"], "request_id", B + "-1"),
            (record["result"], "selected_option_id", "other"), (submitted, "proposal_request_id", B + "-1"),
            (submitted["context"], "is_attached_rules_unit", 0),
            (submitted["model_placements"][0]["pose"]["position"], "x", 39),
            (effect["resolution"], "is_valid", False), (effect, "placed_model_count", True),
            (placed["transition_batch"], "placements", []), (placed["transition_batch"], "removals", [{}]),
            (asked, "request_id", B + "-2"),
        ):
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                check.verify(saved)

    def test_invalid_receipt_rejected_before_player_reads(self):
        saved = self.prepare()
        check.core.projection.reset_mock()
        for row, key, value in ((saved, "session_id", "../bad"), (saved["baseline"][A], "decision", "bad"),
                                (saved["baseline"][B], "revision", True)):
            with patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                check.verify(saved)
        check.core.projection.assert_not_called()
