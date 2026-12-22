"""Synthetic P5-ACT1 histories and setup. No live host, credentials, files or Core package."""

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


proof = load(Path(__file__).with_name("prepare_p5_cleanse494.py"))
prior = load(proof.HELPERS / "test_prepare_p5_ow494.py")
ow, core = proof.ow, proof.core
A, B = proof.PLAYERS
GAME = prior.GAME = "p5cleanse494-" + "a" * 32
SESSION = prior.SESSION = "session-" + GAME
prior.TURN = dict(game_id=GAME, active_player_id=A, battle_round=1)
SCOPE = dict(game_id=GAME, player_id=A, battle_round=1, phase="shooting")
UNIT = "army-alpha:scout-redeploy-unit"
TARGET = "take-and-hold-vs-purge-the-foe-layout-3-expansion-01"
ACTION = f"start:cleanse-objective:{UNIT}:{TARGET}"
CONTINUE = "continue_to_shooting"
DECLINE = "mission_action_opportunity_declined"
EVIDENCE = "mission_action_opportunity_decline_evidence"
COMPLETE = "complete_shooting_phase"
DEPLOY = [(37.6, 43), (37.6, 44.8), (37.6, 46.6), (35.8, 43), (35.8, 44.8)]


def board(view, moved):
    position = dict(x_inches=36.56, y_inches=37.92, z_inches=0.0)
    marker = dict(position, objective_marker_id=TARGET, name="Expansion Objective 1",
                  objective_role="expansion", source_id="fixture")
    objective = dict(objective_id=TARGET, entity_kind="objective", objective_role="expansion",
                     position=deepcopy(position), source_id="fixture")
    state = view["battlefield_view"]["authoritative"]
    state["objectives_by_id"] = {TARGET: objective}
    # Deliberately bind the board rows to poses in a different iteration order.
    for key, (x, y) in zip(reversed(prior.SCOUTS[A]), DEPLOY, strict=True):
        state["models_by_id"][key]["pose"]["position"].update(x_inches=x, y_inches=y - 3 if moved else y)
    view["mission_setup"] = dict(attacker_player_id=A, objective_markers=[marker])
    view["public_victory_point_ledgers"] = [dict(player_id=p, victory_points=0, transactions=[]) for p in (A, B)]
    view["public_secondary_mission_card_states"] = [
        dict(player_id=p, secondary_mission_id=mission, status="active", hidden=False, mode="fixed",
             selection_payload="private-fixture" if p == view["viewer_player_id"] else None)
        for p, cards in ((A, ["assassination", "cleanse"]), (B, ["assassination", "bring_it_down"]))
        for mission in cards
    ]


def setup_views():
    source = None
    for i, (actor, kind, choice) in enumerate(proof.STEPS):
        key = f"{actor}-request-{i}"
        p = None
        if choice == "normal_move":
            source = key
        if choice is None:
            p = dict(game_id=GAME, actor_id=actor, player_id=actor, decision_type=kind, request_id=key,
                     unit_instance_id=proof.setup.UNITS[actor])
            if kind == proof.route.MOVE:
                ctx = dict(movement_mode="normal", source_selected_option_id="normal_move",
                           selected_movement_action_grant_hook_ids=[], selected_movement_action_grants=[])
                p.update(proposal_kind="normal_move", movement_phase_action="normal_move", phase="movement",
                         context=ctx, source_decision_result_id="issued", source_decision_request_id=source,
                         spatial_context_hash="a" * 64)
            else:
                p.update(proposal_kind="deployment_placement", context={}, setup_step="", placement_kind="",
                         ruleset_descriptor_hash="b" * 64, model_instance_ids=list(reversed(prior.SCOUTS[actor])))
        payload = dict(mode="fixed", fixed_mission_ids=["assassination", "cleanse"]) if choice == proof.FIXED else {}
        request = dict(request_id=key, actor_id=actor, decision_type=kind, is_parameterized=choice is None,
                       schema_version="decision-request-view-v6-viewer-identities", payload=dict(proposal_request=p),
                       options=[dict(option_id=choice or ow.SUBMIT, payload=payload)])
        view = dict(game_id=GAME, active_player_id=A, current_battle_phase="movement", viewer_player_id=actor,
                    pending_decision=request, pending_proposal=p, battlefield_view=prior.board())
        board(view, False)
        yield i + 1, view


def interaction(ids, unit=False):
    kind = "entity_selection" if unit else "opportunity_window"
    label = "Confirm Selection" if unit else "Resolve Opportunity"
    fields = dict(interaction_kind=kind, required_inputs=["selected_entities" if unit else "selected_option"])
    variant = dict(fields, variant_id="finite_option", display_label=label, proposal_schema_ref=None)
    limits = dict(candidate_option_ids=list(ids), entity_kinds=["unit"] if unit else [], exact_model_count=None,
                  placement_kinds=[], maximum_distance_in=None, minimum_enemy_distance_in=None,
                  may_enter_engagement_range=None, must_preserve_coherency=None, minimum_selections=1,
                  maximum_selections=1, proposal_schema_ref=None, submission_schema_ref="finite-submission.schema.json")
    return dict(fields, schema_version="interaction-descriptor-v2-variants", submission_kind="finite",
                constraints=limits, proposal_kind=None, selected_entity_ids=[], submission_variants=[variant],
                display_hints=dict(confirm_label=label, decline_label=None if unit else "Decline"))


def opportunity(viewer):
    common = dict(SCOPE, mission_action_opportunity=True, objective_control_modifier_scope_id=None,
                  legal_action_option_ids=[ACTION])
    start = dict(common, mission_action_id="cleanse-objective", mission_id="cleanse", mission_kind="secondary",
                 unit_instance_id=UNIT, target_id=TARGET, condition_target_id=TARGET, target_kind="objective_marker",
                 target_policy="objective_marker", eligible_unit_instance_ids=[UNIT], completion_timing="turn_end",
                 interruption_conditions=["unit_destroyed", "unit_left_battlefield", "unit_moved"],
                 scoring_source_id="cleanse", start_timing="shooting_phase_action_start", victory_points=0)
    label = f"Cleanse — CORE Intercessor-like Infantry ({UNIT}) — Expansion Objective 1 ({TARGET})"
    options = [dict(option_id=CONTINUE, payload=common, label="Continue to shooting"),
               dict(option_id=ACTION, payload=start, label=label)]
    ids = [CONTINUE, ACTION]
    return dict(schema_version="decision-request-view-v6-viewer-identities", actor_id=A,
                request_id=viewer + "-cleanse", decision_type="start_mission_action", is_parameterized=False,
                options=options, payload=dict(common, legal_option_ids=ids, legal_mission_action_ids=["cleanse-objective"]),
                interaction=interaction(ids))


def fixture(viewer):
    old, after, opening = prior.fixture(viewer)
    for view in (old, after):
        board(view, True)
    offer = opportunity(viewer)
    ready = dict(deepcopy(after), pending_decision=offer, projection_state_hash="d" * 64)
    asked = ow.decision(offer)
    opening[-1]["payload"] = deepcopy(asked)
    shooter = after["pending_decision"]
    shooter["interaction"] = interaction([UNIT, COMPLETE], unit=True)
    shooter["options"][0]["label"] = "CORE Intercessor-like Infantry"
    shooter["options"][1].update(label="Complete Shooting Phase", payload=dict(
        prior.TURN, phase="shooting", submission_kind=COMPLETE, skipped_unit_ids=[UNIT],
        phase_body_status="shooting_phase_complete"))
    result = dict(actor_id=A, request_id=asked["request_id"], result_id=viewer + "-continue",
                  decision_type="start_mission_action", selected_option_id=CONTINUE,
                  payload=deepcopy(asked["options"][0]["payload"]))
    record = dict(record_id=viewer + "-recorded", request=deepcopy(asked), result=result)
    events = [dict(event_type="decision_recorded", event_id=viewer + "-chose", payload=record)]
    if viewer == A:
        check = dict(SCOPE, schema_version="primary-mission-boundary-checkpoint-v1", boundary_kind="action_request",
                     active_player_id=A, active_secondary_mission_ids=["assassination", "cleanse"],
                     mission_action_prior_use_jsons=[])
        opening.insert(-1, dict(event_type="primary_mission_boundary_checkpoint_recorded",
                                event_id=viewer + "-checkpoint", payload=check))
        options = [dict(option_id=o["option_id"], label=o["label"], payload_json=json.dumps(o["payload"]))
                   for o in asked["options"]]
        authority = dict(request_kind="opportunity", request_payload_json=json.dumps(asked["payload"]),
                         active_secondary_mission_ids=["assassination", "cleanse"], options=options)
        evidence = dict(SCOPE, schema_version="mission-action-opportunity-decline-evidence-v1", active_player_id=A,
                        checkpoint_reference=dict(checkpoint_event_id=viewer + "-checkpoint"), prior_uses=[],
                        request_authority=authority)
        decline = dict(SCOPE, request_id=result["request_id"], result_id=result["result_id"],
                       selected_option_id=CONTINUE, **{EVIDENCE: evidence})
        events.append(dict(event_type=DECLINE, event_id=viewer + "-declined", payload=decline))
    events.append(dict(event_type="decision_requested", event_id=viewer + "-asked", payload=deepcopy(ow.decision(shooter))))
    return [old, ready, after], [opening, events]


class CleanseTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch.object(http.client.HTTPConnection, "connect", side_effect=AssertionError("network")))
        self.enterContext(patch.dict(os.environ, WH_P5CLEANSE494_DISPOSABLE_SESSION=SESSION))
        self.views, self.events = {}, {}
        for p in (A, B):
            self.views[p], self.events[p] = fixture(p)
        self.phase = 0
        self.setup = iter(setup_views())
        self.enterContext(patch.object(proof, "create", return_value=(SESSION, GAME)))
        self.enterContext(patch.object(core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(core, "request", side_effect=self.read))
        self.commands = self.enterContext(patch.object(ow, "command", side_effect=self.command))

    def command(self, session, actor, revision, answer, key, *, prefix):
        self.assertEqual((session, prefix), (SESSION, "p5cleanse494-"))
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
        self.reads.reset_mock()
        self.commands.reset_mock()
        return saved

    def test_both_histories_and_no_extra_command(self):
        saved = self.prepared()
        self.assertNotIn("private-fixture", json.dumps(saved))
        self.assertNotIn(EVIDENCE, json.dumps(saved))
        self.assertNotIn("checkpoint", saved["baseline"][B])
        proof.verify(saved)
        self.assertEqual([call.args[0] for call in self.reads.call_args_list], [A, A, B, B])
        self.commands.assert_not_called()

    def test_setup_stops_at_cleanse(self):
        proof.prepare()
        calls = [c.args for c in self.commands.call_args_list]
        self.assertEqual(len(calls), 20)
        self.assertEqual(calls[0][3]["option_id"], "fixed:assassination:cleanse")
        self.assertEqual(calls[1][3]["option_id"], "fixed:assassination:bring_it_down")
        paths = calls[14][3]["payload"]["witness"]["model_paths"]
        self.assertEqual([path["model_id"] for path in paths], prior.SCOUTS[A])
        for path, (x, y) in zip(paths, reversed(DEPLOY), strict=True):
            self.assertEqual(path["poses"], [proof.route.pose(x, y, 0), proof.route.pose(x, y - 3, 0)])
        self.assertEqual(calls[-1][3], dict(submission_kind="parameterized_payload",
                                           payload=dict(submission_kind="decline_stratagem_window")))
        self.assertNotIn(CONTINUE, [args[3].get("option_id") for args in calls])

    def test_bad_fixed_payload_blocks_first_submission(self):
        rows = list(setup_views())
        rows[0][1]["pending_decision"]["options"][0]["payload"]["fixed_mission_ids"].reverse()
        self.setup = iter(rows)
        with self.assertRaises(SystemExit):
            proof.prepare()
        self.commands.assert_not_called()

    def test_bad_overwatch_state_blocks_decline(self):
        self.views[B][0]["pending_decision"]["payload"]["declinable"] = False
        with self.assertRaises(SystemExit):
            proof.prepare()
        self.assertEqual(self.phase, 0)

    def test_b_cannot_see_a_checkpoint(self):
        self.events[B][0].insert(-1, deepcopy(self.events[A][0][-2]))
        with self.assertRaises(SystemExit):
            proof.prepare()

    def test_opponent_moved_during_overwatch(self):
        models = self.views[B][1]["battlefield_view"]["authoritative"]["models_by_id"]
        models[prior.SCOUTS[B][0]]["pose"]["position"]["x_inches"] = 5.0
        with self.assertRaisesRegex(SystemExit, "changed board"):
            proof.prepare()

    def test_no_cleanse_does_not_answer_the_shooter(self):
        self.views[A][1]["pending_decision"] = deepcopy(self.views[A][2]["pending_decision"])
        with self.assertRaisesRegex(SystemExit, "wrong Shooting decision"):
            proof.prepare()
        self.assertEqual(self.commands.call_count, 20)

    def test_wrong_checkpoint_owner(self):
        self.events[A][0][-2]["payload"]["player_id"] = B
        with self.assertRaises(SystemExit):
            proof.prepare()

    def test_tampered_overwatch_result(self):
        self.events[B][0][0]["payload"]["result"]["actor_id"] = A
        with self.assertRaises(SystemExit):
            proof.prepare()

    def test_objective_and_offer_are_exact(self):
        for field, value in (("unit_instance_id", "other"), ("target_id", "other"), ("victory_points", False),
                             ("condition_target_id", "other"), ("completion_timing", "immediate"), ("extra", 1)):
            with self.subTest(field=field):
                req = opportunity(A)
                req["options"][1]["payload"][field] = value
                with self.assertRaises(SystemExit):
                    proof.check_offer(ow.decision(req), GAME)
        self.views[A][1]["pending_decision"]["interaction"]["constraints"]["candidate_option_ids"].reverse()
        with self.assertRaises(SystemExit):
            proof.prepare()

    def test_receipt_bound_before_player_reads(self):
        saved = self.prepared()
        for key, value in (("session_id", "session-p5cleanse494-" + "c" * 32), ("version", "49.3.0"), ("build", "x")):
            with self.subTest(key=key), self.assertRaises(SystemExit):
                proof.verify(dict(saved, **{key: value}))
        for key, value in (("viewer", A), ("option", ACTION), ("cursor", " "), ("revision", True),
                           ("decision", "fake"), ("checkpoint", "a" * 64)):
            broken = deepcopy(saved)
            broken["baseline"][B][key] = value
            with self.subTest(key=key), self.assertRaises(SystemExit):
                proof.verify(broken)
        self.reads.assert_not_called()
        self.commands.assert_not_called()

    def test_rejects_extra_events_or_private_disclosure(self):
        saved = self.prepared()
        for viewer in (A, B):
            group = self.events[viewer][1]
            for kind in ("mission_action_started", "decision_recorded", DECLINE, "shooting_phase_completed"):
                with self.subTest(viewer=viewer, kind=kind):
                    group.insert(1, dict(event_type=kind, event_id="extra", payload={}))
                    with self.assertRaises(SystemExit):
                        proof.verify(saved)
                    group.pop(1)
        self.events[A][1].pop(1)
        with self.assertRaises(SystemExit):
            proof.verify(saved)
        self.commands.assert_not_called()

    def test_rejects_misplaced_owner_evidence(self):
        saved = self.prepared()
        evidence = self.events[A][1][1]["payload"][EVIDENCE]
        for container in (self.events[B][1][0], self.events[B][1][0]["payload"],
                          self.views[B][2]["pending_decision"]):
            with patch.dict(container, {EVIDENCE: evidence}), self.assertRaises(SystemExit):
                proof.verify(saved)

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

    def test_bad_decision_links_or_private_authority(self):
        saved = self.prepared()
        record = self.events[B][1][0]["payload"]
        decline = self.events[A][1][1]["payload"]
        authority = decline[EVIDENCE]["request_authority"]
        for obj, field, value in (
            (record["request"], "request_id", A + "-cleanse"), (record["result"], "selected_option_id", ACTION),
            (record["result"], "payload", {}), (record["result"], "actor_id", B),
            (decline, "result_id", "different"), (decline, "request_id", "other"),
            (decline, "selected_option_id", ACTION), (decline[EVIDENCE], "prior_uses", ["used"]),
            (decline[EVIDENCE]["checkpoint_reference"], "checkpoint_event_id", "other"),
            (authority, "request_payload_json", "{}"), (authority["options"][0], "payload_json", "{}"),
            (authority, "active_secondary_mission_ids", ["cleanse"]),
            (self.events[A][1][-1]["payload"], "request_id", "unexpected"),
        ):
            with self.subTest(field=field), patch.dict(obj, {field: value}), self.assertRaises(SystemExit):
                proof.verify(saved)

    def test_unchanged_positions_scores_and_ledgers(self):
        saved = self.prepared()
        view = self.views[B][2]
        board_state = view["battlefield_view"]["authoritative"]
        scout = board_state["models_by_id"][prior.SCOUTS[B][0]]
        for obj, field, value in (
            (scout["pose"]["position"], "x_inches", 4.25),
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
