"""Offline Cleanse start tests with separate synthetic views and a stationary vehicle."""

import hashlib
import http.client
import importlib.util
import json
import os
import sys
import unittest
from copy import deepcopy
from pathlib import Path
from unittest.mock import patch
from urllib.parse import urlencode


def load(path):
    spec = importlib.util.spec_from_file_location(path.stem, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


proof = load(Path(__file__).with_name("prepare_p5_cleanse_start494.py"))
earlier = load(Path(__file__).with_name("test_prepare_p5_cleanse494.py"))
prior = earlier.prior
ow, core = proof.ow, proof.core
A, B = proof.PLAYERS
PREFIX = "p5cleansestart494-"
GAME = earlier.GAME = prior.GAME = PREFIX + "b" * 32
SESSION = earlier.SESSION = prior.SESSION = "session-" + GAME
prior.TURN = dict(game_id=GAME, active_player_id=A, battle_round=1)
earlier.SCOPE = dict(game_id=GAME, player_id=A, battle_round=1, phase="shooting")
UNIT, TARGET, ACTION = earlier.UNIT, earlier.TARGET, earlier.ACTION
DEEP = "army-alpha:deep-strike-unit"
VEHICLE = "army-alpha:strategic-reserve-unit"
MODEL = "reserve-3"
COMPLETE = "complete_shooting_phase"


def park_vehicle(view):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    for i in range(4):
        rows[f"reserve-{i}"]["entity_kind"] = "model"
    pose = dict(position=dict(x_inches=7.0, y_inches=57.0, z_inches=0.0), facing_degrees=0.0)
    rows[MODEL].update(state="placed", rules_unit_instance_id=VEHICLE, pose=pose, state_context={})


def setup_views():
    # Start with the earlier Scout route. Leave the vehicle on the board.
    old = earlier.proof.STEPS
    steps = (*old[:2], (A, "select_reserve_declaration", "declare_deep_strike:" + DEEP),
             (A, "select_reserve_declaration", "complete_reserve_declarations"),
             *old[4:8], (A, "select_deployment_unit", "deploy:" + VEHICLE),
             (A, "submit_deployment_placement", None), *old[8:])
    with patch.object(earlier.proof, "STEPS", steps):
        rows = list(earlier.setup_views())
    for index, (_, view) in enumerate(rows):
        proposal = view["pending_proposal"]
        if proposal and proposal["decision_type"] == "submit_deployment_placement":
            proposal.update(setup_step="deploy_armies")
            if index == 9:
                proposal.update(unit_instance_id=VEHICLE, model_instance_ids=[MODEL])
        if index > 9:
            park_vehicle(view)
    return rows


def fixture(viewer):
    views, (opening, _) = earlier.fixture(viewer)
    for view in views:
        park_vehicle(view)
    _, ready, after = views
    shooter = after["pending_decision"]
    shooter["interaction"] = earlier.interaction([VEHICLE, COMPLETE], unit=True)
    shooter["options"][0] = dict(option_id=VEHICLE, label="CORE Vehicle Monster", payload=dict(unit_instance_id=VEHICLE))
    shooter["options"][1]["payload"]["skipped_unit_ids"] = [VEHICLE]
    offer = deepcopy(ow.decision(ready["pending_decision"]))
    result = dict(actor_id=A, request_id=offer["request_id"], result_id=viewer + "-selected",
                  decision_type="start_mission_action", selected_option_id=ACTION,
                  payload=deepcopy(offer["options"][1]["payload"]))
    record = dict(record_id=viewer + "-recorded", request=offer, result=result)
    state = dict(action_id=viewer + "-action", mission_action_id="cleanse-objective", player_id=A,
                 unit_instance_id=UNIT, target_id=TARGET, condition_target_id=TARGET, mission_id="cleanse",
                 battle_round_started=1, phase_started="shooting", start_timing="shooting_phase_action_start",
                 completion_timing="turn_end", eligible_unit_instance_ids=[UNIT],
                 interruption_conditions=["unit_destroyed", "unit_left_battlefield", "unit_moved"],
                 scoring_source_id="cleanse", victory_points=0, status="started", completed_battle_round=None,
                 completed_phase=None, interrupted_reason=None, score_transaction_id=None)
    start = dict(earlier.SCOPE, mission_action_id="cleanse-objective", target_id=TARGET, condition_target_id=TARGET,
                 target_policy="objective_marker", mission_action_state=state)
    events = [dict(event_type="decision_recorded", event_id=viewer + "-chose", payload=record),
              dict(event_type="mission_action_started", event_id=viewer + "-start", payload=start),
              dict(event_type="decision_requested", event_id=viewer + "-asked", payload=deepcopy(ow.decision(shooter)))]
    return views, [opening, events]


class CreateTests(unittest.TestCase):
    def test_create_uses_canonical_bytes_fresh_identity_seed_and_one_start(self):
        raw = b'{"config":{"private_rng_seed":"example","game_id":"example","unchanged":[7]}}'
        with patch.object(Path, "read_bytes", return_value=raw), \
                patch.object(core, "FIXTURE_SHA256", hashlib.sha256(raw).hexdigest()), \
                patch.object(proof.secrets, "token_hex", side_effect=["b" * 32, "c" * 64]) as fresh, \
                patch.object(core, "request", return_value=prior.metadata(core.ADMIN, 0, "created")) as create, \
                patch.object(ow, "command") as command:
            self.assertEqual(proof.create(), (SESSION, GAME))
            self.assertEqual([c.args for c in fresh.call_args_list], [(16,), (32,)])
            body = dict(config=dict(game_id=GAME, private_rng_seed="c" * 64, unchanged=[7]))
            create.assert_called_once_with(core.ADMIN, "/sessions", body, expected=201)
            command.assert_called_once_with(SESSION, core.ADMIN, 0, dict(submission_kind="start_session"), prefix=PREFIX)

    def test_creation_drift_fails_before_network(self):
        with patch.object(Path, "read_bytes", return_value=b"changed"), patch.object(core, "request") as send, \
                self.assertRaises(SystemExit):
            proof.create()
        send.assert_not_called()


class CleanseStartTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch.object(http.client.HTTPConnection, "connect", side_effect=AssertionError("network")))
        self.enterContext(patch.dict(os.environ, WH_P5CLEANSESTART494_DISPOSABLE_SESSION=SESSION))
        self.views, self.events = {}, {}
        for p in (A, B):
            self.views[p], self.events[p] = fixture(p)
        self.phase = 0
        self.setup = iter(setup_views())
        self.enterContext(patch.object(proof, "create", return_value=(SESSION, GAME)))
        self.projections = self.enterContext(patch.object(core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(core, "request", side_effect=self.read))
        self.commands = self.enterContext(patch.object(ow, "command", side_effect=self.command))

    def command(self, session, actor, revision, answer, key, *, prefix):
        self.assertEqual((session, prefix), (SESSION, PREFIX))
        self.assertEqual(self.phase, 0)
        if answer.get("payload", {}).get("submission_kind") == "decline_stratagem_window":
            self.assertEqual((actor, revision, key), (B, 68, B + "-offer"))
            self.phase = 1

    def revision(self, p, phase):
        return {A: 126, B: 68}[p] + sum(len(group) for group in self.events[p][:phase])

    def projection(self, session, viewer):
        self.assertEqual(session, SESSION)
        if self.phase == 0:
            row = next(self.setup, None)
            if row is not None:
                self.assertEqual(row[1]["viewer_player_id"], viewer)
                return row
        return self.revision(viewer, self.phase), self.views[viewer][self.phase]

    def read(self, viewer, path):
        self.assertIn(viewer, (A, B))
        revision = self.revision(viewer, self.phase)
        view = self.views[viewer][self.phase]
        pending = view["pending_decision"]
        if path == "/sessions/" + SESSION:
            meta = prior.metadata(viewer, revision)
            meta.update(projection_state_hash=view["projection_state_hash"], lifecycle_status=dict(
                status_kind="waiting_for_decision", stage="battle", actor_id=pending["actor_id"],
                decision_type=pending["decision_type"], pending_request_id=pending["request_id"]))
            return meta
        old = self.revision(viewer, self.phase - 1)
        cursor = f"{viewer}-{old}"
        self.assertEqual(path, f"/sessions/{SESSION}/events?" + urlencode(dict(cursor=cursor, limit=500)))
        events = [dict(event, sequence_number=old + i) for i, event in enumerate(self.events[viewer][self.phase - 1], 1)]
        return dict(schema_version="event-delta-v6-viewer-identities", visibility_role="player", session_id=SESSION,
                    game_id=GAME, supplied_cursor=cursor, from_revision=old, to_revision=revision, events=events,
                    projection_state_hash=view["projection_state_hash"], has_more=False, resync_required=False)

    def prepared(self):
        saved = json.loads(json.dumps(proof.prepare()))
        self.assertEqual(self.phase, 1)
        self.phase = 2
        self.projections.reset_mock()
        self.reads.reset_mock()
        self.commands.reset_mock()
        return saved

    def test_prepare_stops_before_cleanse_and_uses_vehicle_placement(self):
        saved = proof.prepare()
        calls = [c.args for c in self.commands.call_args_list]
        self.assertEqual(self.phase, 1)
        self.assertEqual(len(calls), 22)
        self.assertEqual([args[3]["option_id"] for args in calls[:4]], [
            "fixed:assassination:cleanse", "fixed:assassination:bring_it_down",
            "declare_deep_strike:" + DEEP, "complete_reserve_declarations"])
        self.assertEqual(calls[8][3]["option_id"], "deploy:" + VEHICLE)
        vehicle = calls[9][3]["payload"]
        self.assertEqual(vehicle["proposal_request_id"], calls[9][4])
        self.assertEqual(vehicle["model_placements"], [dict(
            army_id="army-alpha", player_id=A, unit_instance_id=VEHICLE, model_instance_id=MODEL,
            pose=dict(position=dict(x=7.0, y=57.0, z=0.0), facing=dict(degrees=0.0)))])
        paths = calls[16][3]["payload"]["witness"]["model_paths"]
        self.assertEqual([path["model_id"] for path in paths], prior.SCOUTS[A])
        for path, (x, y) in zip(paths, reversed(earlier.DEPLOY), strict=True):
            self.assertEqual(path["poses"], [proof.route.pose(x, y, 0), proof.route.pose(x, y - 3, 0)])
        self.assertEqual([c[3]["option_id"] for c in calls[17:21]], [DEEP, "remain_stationary", VEHICLE, "remain_stationary"])
        self.assertEqual(calls[-1][3], dict(submission_kind="parameterized_payload",
                                           payload=dict(submission_kind="decline_stratagem_window")))
        self.assertFalse({ACTION, earlier.CONTINUE}.intersection(c[3].get("option_id") for c in calls))
        self.assertTrue(all(row["option"] == ACTION for row in saved["baseline"].values()))

    def test_prepare_rejects_cross_unit_vehicle_placement(self):
        rows = setup_views()
        rows[9][1]["pending_proposal"]["unit_instance_id"] = UNIT
        self.setup = iter(rows)
        with self.assertRaises(SystemExit):
            proof.prepare()
        self.assertEqual(self.commands.call_count, 9)

    def test_vehicle_placement_must_use_fresh_request_and_game(self):
        for change in ("revision", "request_id", "game_id"):
            rows = setup_views()
            revision, view = rows[9]
            if change == "revision":
                rows[9] = (revision - 1, view)
            elif change == "request_id":
                old = rows[8][1]["pending_decision"]["request_id"]
                view["pending_decision"]["request_id"] = view["pending_proposal"]["request_id"] = old
            else:
                view["game_id"] = view["pending_proposal"]["game_id"] = "another-game"
            self.setup = iter(rows)
            self.commands.reset_mock()
            with self.subTest(change=change), self.assertRaisesRegex(SystemExit, "Stale or mismatched"):
                proof.prepare()
            self.assertEqual(self.commands.call_count, 9)

    def test_malformed_offer_and_overwatch_checkpoint_do_not_trigger_an_answer(self):
        for viewer, field in ((A, "unit_instance_id"), (B, "target_id")):
            self.setup, self.phase = iter(setup_views()), 0
            option = self.views[viewer][1]["pending_decision"]["options"][1]
            with self.subTest(viewer=viewer), patch.dict(option["payload"], {field: VEHICLE}), self.assertRaises(SystemExit):
                proof.prepare()
            self.assertEqual(self.phase, 1)
        self.setup, self.phase = iter(setup_views()), 0
        self.events[B][0].insert(-1, deepcopy(self.events[A][0][-2]))
        with self.assertRaises(SystemExit):
            proof.prepare()

    def test_unexpected_setup_failure_does_not_retry(self):
        self.commands.side_effect = TimeoutError
        with self.assertRaises(TimeoutError):
            proof.prepare()
        self.commands.assert_called_once()

    def test_two_independent_histories_and_no_command(self):
        saved = self.prepared()
        for key in ("private-fixture", "checkpoint", "private_rng_seed", "mission_action_state", "payload"):
            self.assertNotIn(key, json.dumps(saved))
        self.assertNotEqual(saved["baseline"][A]["revision"], saved["baseline"][B]["revision"])
        proof.verify(saved)
        self.assertEqual([call.args for call in self.projections.call_args_list], [(SESSION, A), (SESSION, B)])
        self.assertEqual([call.args[0] for call in self.reads.call_args_list], [A, A, B, B])
        self.commands.assert_not_called()

    def test_receipt_validated_before_any_reads(self):
        saved = self.prepared()
        for change in (dict(session_id="session-" + PREFIX + "f" * 32), dict(session_id=SESSION.upper()),
                       dict(version="49.3.0"), dict(build="foreign"), dict(baseline={A: saved["baseline"][A]}),
                       dict(private_rng_seed="private")):
            with self.subTest(keys=list(change)), self.assertRaises(SystemExit):
                proof.verify(dict(saved, **change))
        for key, value in (("viewer", A), ("option", earlier.CONTINUE), ("cursor", " "),
                           ("revision", True), ("decision", "invalid"), ("checkpoint", "a" * 64)):
            broken = deepcopy(saved)
            broken["baseline"][B][key] = value
            with self.subTest(key=key), self.assertRaises(SystemExit):
                proof.verify(broken)
        self.projections.assert_not_called()
        self.reads.assert_not_called()
        self.commands.assert_not_called()

    def test_rejects_wrong_selection_or_request(self):
        saved = self.prepared()
        record = self.events[B][1][0]["payload"]
        for obj, key, value in (
            (record, "record_id", " "), (record["request"], "request_id", A + "-cleanse"),
            (record["result"], "actor_id", B), (record["result"], "selected_option_id", earlier.CONTINUE),
            (record["result"], "request_id", "foreign"), (record["result"]["payload"], "target_id", "other"),
            (record, "evidence", "private"), (self.events[A][1][-1]["payload"], "request_id", "other"),
        ):
            with self.subTest(key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                proof.verify(saved)

    def test_wrong_start_or_premature_completion(self):
        saved = self.prepared()
        for viewer in (A, B):
            start = self.events[viewer][1][1]["payload"]
            state = start["mission_action_state"]
            for obj, field, value in (
                (start, "player_id", B), (start, "game_id", "foreign"), (start, "target_policy", "terrain"),
                (start, "mission_action_start_evidence", {}), (start, "condition_target_id", "wrong"),
                (state, "action_id", " "), (state, "status", "completed"), (state, "unit_instance_id", VEHICLE),
                (state, "eligible_unit_instance_ids", [UNIT, VEHICLE]), (state, "completed_phase", "fight"),
                (state, "interruption_conditions", []), (state, "score_transaction_id", "award"),
                (state, "victory_points", False), (state, "completion_timing", "immediate"),
            ):
                with self.subTest(viewer=viewer, field=field), patch.dict(obj, {field: value}), self.assertRaises(SystemExit):
                    proof.verify(saved)
        self.commands.assert_not_called()

    def test_only_one_start_and_one_unanswered_request(self):
        saved = self.prepared()
        for viewer in (A, B):
            group = self.events[viewer][1]
            for kind in ("decision_recorded", "mission_action_started", "mission_action_completed",
                         "mission_action_opportunity_declined", "shooting_phase_completed", "decision_requested"):
                with self.subTest(viewer=viewer, kind=kind):
                    group.insert(1, dict(event_type=kind, event_id="extra", payload={}))
                    with self.assertRaises(SystemExit):
                        proof.verify(saved)
                    group.pop(1)
            with patch.dict(group[1], event_id=group[0]["event_id"]), self.assertRaises(SystemExit):
                proof.verify(saved)
            with patch.dict(group[1], event_type="mission_action_opportunity_declined"), self.assertRaises(SystemExit):
                proof.verify(saved)
        self.events[B][1].pop(1)
        with self.assertRaises(SystemExit):
            proof.verify(saved)
        self.commands.assert_not_called()

    def test_mismatched_or_truncated_history(self):
        saved = self.prepared()
        for field, value in (("supplied_cursor", saved["baseline"][A]["cursor"]), ("resync_required", True),
                             ("has_more", True), ("from_revision", 1), ("projection_state_hash", "f" * 64)):
            def wrong_delta(viewer, path):
                data = self.read(viewer, path)
                if viewer == B and "events" in data:
                    data[field] = value
                return data

            self.reads.side_effect = wrong_delta
            with self.subTest(field=field), self.assertRaises(SystemExit):
                proof.verify(saved)
        self.commands.assert_not_called()

    def test_no_shooting_by_the_action_unit(self):
        saved = self.prepared()
        request = self.views[A][2]["pending_decision"]
        for row, field, value in (
            (request, "actor_id", B), (request, "decision_type", "select_shooting_type"),
            (request["options"][0], "option_id", UNIT), (request["options"][0]["payload"], "unit_instance_id", UNIT),
            (request["options"][1]["payload"], "skipped_unit_ids", [UNIT]),
            (request["interaction"]["constraints"], "candidate_option_ids", [COMPLETE, VEHICLE]),
            (request["options"][0], "label", "CORE Intercessor-like Infantry"),
        ):
            with self.subTest(field=field), patch.dict(row, {field: value}), self.assertRaises(SystemExit):
                proof.verify(saved)

    def test_unchanged_positions_scores_and_ledgers(self):
        saved = self.prepared()
        view = self.views[B][2]
        board_state = view["battlefield_view"]["authoritative"]
        scout = board_state["models_by_id"][prior.SCOUTS[B][0]]
        for obj, field, value in (
            (scout["pose"]["position"], "x_inches", 4.25),
            (board_state["models_by_id"][MODEL]["pose"]["position"], "x_inches", 5.0),
            (board_state["models_by_id"][MODEL]["pose"], "facing_degrees", False),
            (board_state["models_by_id"][MODEL], "owner_player_id", B),
            (board_state["models_by_id"]["reserve-0"], "state", "placed"),
            (board_state["objectives_by_id"][TARGET], "objective_role", "home"),
            (view["public_victory_point_ledgers"][0], "victory_points", 1),
            (view["public_victory_point_ledgers"][1], "transactions", ["score"]),
            (view["public_command_point_ledgers"][1], "command_points", 0),
            (view["public_command_point_ledgers"][0], "transactions", ["spend"]),
            (view, "public_stratagem_use_records", ["paid"]),
            (view["public_secondary_mission_card_states"][0], "selection_payload", "leaked"),
            (view["pending_decision"]["options"][1]["payload"], "skipped_unit_ids", []),
            (view["pending_decision"], "decision_type", "select_shooting_type"),
        ):
            with self.subTest(field=field), patch.dict(obj, {field: value}), self.assertRaises(SystemExit):
                proof.verify(saved)

    def test_private_path_guard_precedes_credentials(self):
        for flag in ("--prepare", "--verify"):
            with patch.object(sys, "argv", ["proof", flag, str(proof.ROOT / (GAME + ".json"))]), \
                    patch.object(Path, "open", side_effect=AssertionError("file access")), \
                    self.assertRaisesRegex(SystemExit, "expected a private receipt"):
                proof.main()
        self.commands.assert_not_called()
        self.reads.assert_not_called()


if __name__ == "__main__":
    unittest.main()
