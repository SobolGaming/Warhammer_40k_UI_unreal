"""Synthetic loopback transcripts for the 49.5.0 attached deployment helper.

No Core package, live server, private receipt or workstation credentials required.
"""

import io
import json
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

probe = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_attached495.py"))))
A, B = probe.PLAYERS
ADMIN = probe.ADMIN
HARP, CLAWS, ENEMY = probe.HARP, probe.CLAWS, probe.ENEMY
SESSION = "session-attached495-" + "1234abcd" * 4
SEQUENCE = ((A, "select_secondary_missions", 13), (B, "select_secondary_missions", 6),
            (A, "select_reserve_declaration", 25), (B, "select_reserve_declaration", 10),
            (B, "select_deployment_unit", 13), (B, "submit_deployment_placement", 16),
            (A, "select_deployment_unit", 32))
MEMBERS = {HARP: {"leader"}, CLAWS: {f"guard-{i}" for i in range(10)}, ENEMY: {"defender"}}
MISSION = dict(mission_pack_id="pack", deployment_map_id="map", terrain_layout_id=probe.LAYOUT, source_id="source",
               deployment_zones=[dict(deployment_zone_id="zone-" + p, player_id=p) for p in (A, B)])
FIXTURE = probe.Fixture(SESSION, "1" * 64, dict(version="rules"),
                        dict(catalog_id="catalog", source_package_id="source", source_hash="2" * 64,
                             ruleset_id=dict(version="catalog")),
                        MISSION, [dict(player_id=A, attachment_declarations=["leader"]),
                                  dict(player_id=B, attachment_declarations=[])], MEMBERS)


def models(placed):
    rows = {}
    for component, members in MEMBERS.items():
        owner = B if component == ENEMY else A
        shape = (dict(kind="ellipse", length_inches=60 / 25.4, width_inches=35.5 / 25.4, radius_inches=None)
                 if component == HARP else dict(kind="circle", length_inches=None, width_inches=None,
                                               radius_inches=(50 if owner == B else 12.5) / 25.4))
        pose = (dict(position=dict(x_inches=40.8, y_inches=2.4, z_inches=0), facing_degrees=0)
                if placed and owner == B else None)
        for model in members:
            rows[model] = dict(entity_kind="model", model_instance_id=model, owner_player_id=owner,
                               unit_instance_id=component, rules_unit_instance_id=ENEMY if owner == B else probe.ATTACHED,
                               pose=pose, geometry=dict(support_shape=deepcopy(shape)),
                               state="placed" if pose else "undeployed",
                               state_context=dict(reserve_kind=None, transport_unit_instance_id=None))
    return rows


def request_id(viewer, step):
    return f"view-request-{step + (10 if viewer == A else 20):064x}"


def metadata(viewer, revision, state="active"):
    admin = viewer == ADMIN
    scope = dict(role=ADMIN if admin else "player", player_id=None if admin else viewer,
                 delay_revisions=0, omniscient=admin, may_submit_decision=not admin, may_mutate_lifecycle=admin)
    return dict(FIXTURE.catalog, ruleset_id=FIXTURE.ruleset_id, rules_overlay_ids=[], game_id=FIXTURE.game,
                session_id=SESSION, session_state=state, schema_version="session-metadata-v47-contract",
                engine_build_id=probe.BUILD, server_contract_version="49.5.0", session_revision=revision,
                visibility=scope, ruleset_descriptor_hash=FIXTURE.rules, projection_state_hash="3" * 64,
                terminal_reason=None, last_activity_at=None, event_cursor=f"private-{viewer}-{revision}")


def decision(viewer, step, actor, kind, view):
    placement = kind == probe.PLACE
    key = request_id(viewer, step)
    req = dict(schema_version="decision-request-view-v6-viewer-identities", actor_id=actor, request_id=key,
               decision_type=kind, is_parameterized=placement)
    if step < 2:
        view["current_setup_step"] = kind
        req.update(payload=dict(game_id=FIXTURE.game, setup_step=kind, fixed_choices_required=2, secret=True),
                   options=[dict(option_id="tactical"), dict(option_id="fixed:assassination:bring_it_down",
                                payload=dict(mode="fixed", fixed_mission_ids=["assassination", "bring_it_down"]))])
    elif step < 4:
        view["current_setup_step"] = "declare_battle_formations"
        context = dict(game_id=FIXTURE.game, player_id=actor, setup_step=view["current_setup_step"],
                       ruleset_descriptor_hash=FIXTURE.rules, current_strategic_reserves_points=0)
        done = "complete_reserve_declarations"
        req.update(payload=dict(secret=True, reserve_declaration_request=dict(
                       context, request_id=key, actor_id=actor, decision_type=kind)),
                   options=[dict(option_id=done, payload=dict(context, submission_kind=kind, action_kind=done,
                                reserve_kind=None, unit_instance_id=None, points_after_declaration=0))])
    else:
        rule = probe.ATTACHED if actor == A else ENEMY
        components = [CLAWS, HARP] if actor == A else [ENEMY]
        members = [model for unit in components for model in sorted(MEMBERS[unit])]
        zone = deepcopy(MISSION["deployment_zones"][int(actor == B)])
        context = dict(game_id=FIXTURE.game, player_id=actor, setup_step="deploy_armies",
                       ruleset_descriptor_hash=FIXTURE.rules, deployment_zone_ids=[zone["deployment_zone_id"]],
                       mission_pack_id="pack", deployment_map_id="map", terrain_layout_id=probe.LAYOUT)
        payload = dict(context, unit_instance_id=rule, component_unit_instance_ids=components, model_instance_ids=members)
        option = "submit_parameterized_payload" if placement else "deploy:" + rule
        constraints = dict(candidate_option_ids=[option])
        ui = dict(schema_version="interaction-descriptor-v2-variants", constraints=constraints)
        view.update(current_setup_step="deploy_armies", active_player_id=None, current_battle_phase=None,
                    battle_round=0, nested_interaction_requests=[], public_army_rosters=deepcopy(FIXTURE.rosters),
                    public_secondary_mission_choices=[dict(probe.FIXED, player_id=p, hidden=False, selected=True)
                                                      for p in (A, B)],
                    battlefield_view=dict(authoritative=dict(models_by_id=models(actor == A)),
                                          interaction=dict(request_id=key, selected_or_acting_entity_ids=[rule])))
        if placement:
            count = len(members)
            constraints.update(exact_model_count=count, minimum_selections=count, maximum_selections=count,
                               placement_kinds=["deployment"])
            ui.update(interaction_kind="multi_model_placement", submission_kind="parameterized",
                      proposal_kind="deployment_placement", selected_entity_ids=[rule], required_inputs=["model_poses"])
            payload.update(request_id=key, actor_id=actor, decision_type=kind, source_id="source",
                           proposal_kind="deployment_placement", placement_kind="deployment",
                           mission_setup=deepcopy(MISSION), legal_deployment_zones=[zone],
                           source_decision_request_id=request_id(viewer, step - 1),
                           source_decision_result_id=f"view-result-{step + (10 if viewer == A else 20):064x}",
                           context=dict(source_rule_id="core_rules_deploy_armies", is_attached_rules_unit=actor == A))
            view["pending_proposal"] = payload
            req.update(payload=dict(proposal_request=payload), interaction=ui,
                       options=[dict(option_id=option, payload=dict(submission_kind="parameterized"))])
        else:
            payload.update(submission_kind=kind, is_attached_rules_unit=actor == A)
            req.update(payload=dict(context, deployment_order_policy="defender_first_alternating",
                                    deployment_zones=[zone]), interaction=ui, options=[dict(option_id=option, payload=payload)])
    return req


def frame(viewer, step):
    actor, kind, revision = SEQUENCE[step] if step < 7 else (A, probe.PLACE, 37 if viewer == A else 25)
    meta = metadata(viewer, revision)
    view = dict(projection_schema="game-view-v14-viewer-identities", viewer_role="player",
                viewer_player_id=viewer, game_id=FIXTURE.game, stage="setup", player_ids=[A, B],
                mission_setup=deepcopy(MISSION), pending_proposal=None,
                rules_catalog=dict(FIXTURE.catalog, projection_schema="rules-catalog-view-v2"))
    req = view["pending_decision"] = decision(viewer, step, actor, kind, view)
    meta["lifecycle_status"] = dict(stage="setup", status_kind="waiting_for_decision", actor_id=actor,
                                    decision_type=kind, pending_request_id=req["request_id"], message=None, payload=None)
    data = dict(schema_version="session-projection-v10-viewer-identities", session_id=SESSION, game_id=FIXTURE.game,
                session_revision=revision, event_cursor=meta["event_cursor"], visibility_role="player", projection=view)
    seal(meta, data)
    return meta, data


def seal(meta, data):
    view = data["projection"]
    view.pop("projection_state_hash", None)
    meta["projection_state_hash"] = data["projection_state_hash"] = view["projection_state_hash"] = probe.digest(view)


class Attached495(unittest.TestCase):
    def setUp(self):
        self.local = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.path = self.local / ("attached495-" + "a" * 32 + ".json")
        self.fresh = [probe.FRESH, str(self.path)]
        self.verify = [probe.VERIFY, str(self.path)]
        self.before = [frame(actor, step) for step, (actor, _, _) in enumerate(SEQUENCE)]
        self.after = {viewer: frame(viewer, 7) for viewer in (A, B)}
        self.step = -1
        self.posts = []
        self.reads = []
        self.output = io.StringIO()
        self.enterContext(redirect_stdout(self.output))
        self.enterContext(redirect_stderr(self.output))
        self.enterContext(patch.dict(os.environ, {v: "synthetic-only" for v in probe.http_setup.TOKENS.values()},
                                     clear=True))
        self.enterContext(patch.dict(probe.main.__globals__, LOCAL=self.local, identity=lambda: None, setup=lambda: {},
                                     fixture=self.fixture, creation=self.create, validate_command=lambda _: None))
        self.enterContext(patch.object(probe.secrets, "token_hex", side_effect=self.entropy))
        self.get = self.enterContext(patch.object(probe.reader, "get", side_effect=self.read))
        self.post = self.enterContext(patch.object(probe.http_setup, "request", side_effect=self.write))
        self.created = 0
        self.serial = 0

    def entropy(self, size):
        self.assertEqual(size, 16)
        self.serial += 1
        return "1234abcd" * 4 if self.serial == 1 else f"{self.serial:032x}"

    def fixture(self, inputs, session):
        self.assertEqual(session, SESSION)
        return FIXTURE

    def create(self, inputs, game):
        self.created += 1
        self.assertEqual(game, FIXTURE.game)
        return dict(config=dict(game_id=game, private_rng_seed="synthetic-seed"))

    def read(self, viewer, path):
        self.assertIn(viewer, (A, B))
        self.assertIn(path, (f"/sessions/{SESSION}", f"/sessions/{SESSION}/projection"))
        self.reads.append((viewer, path))
        self.assertTrue(0 <= self.step <= 7)
        meta, data = self.before[self.step] if self.step < 7 else self.after[viewer]
        return deepcopy(data if path.endswith("/projection") else meta)

    def write(self, viewer, path, body, expected=200):
        self.posts.append((viewer, body))
        if path == "/sessions":
            self.assertEqual((len(self.posts), viewer, expected), (1, ADMIN, 201))
            return metadata(ADMIN, 0, "created")
        self.assertEqual(path, f"/sessions/{SESSION}/commands")
        self.assertEqual(body["session_id"], SESSION)
        if self.step == -1:
            self.assertEqual(viewer, ADMIN)
            self.assertIsNone(body["request_id"])
            self.assertIsNone(body["result_id"])
            self.assertEqual(body["expected_session_revision"], 0)
            self.assertEqual(body["submission"], dict(submission_kind="start_session"))
            operation = "start_session"
            meta = metadata(viewer, 1)
        else:
            actor, _, revision = SEQUENCE[self.step]
            self.assertEqual((viewer, body["expected_session_revision"]), (actor, revision))
            self.assertEqual(body["request_id"], request_id(actor, self.step))
            self.assertEqual(body["result_id"], body["command_id"] + "-result")
            if self.step == 5:
                operation = "submit_parameterized_decision"
                self.assertEqual(body["submission"]["submission_kind"], "parameterized_payload")
                payload = body["submission"]["payload"]
                self.assertEqual(payload["proposal_request_id"], body["request_id"])
                self.assertEqual(payload["model_placements"], [dict(
                    army_id="army-beta", player_id=B, unit_instance_id=ENEMY, model_instance_id="defender",
                    pose=dict(position=dict(x=40.8, y=2.4, z=0), facing=dict(degrees=0)))])
            else:
                operation = "submit_finite_decision"
                option = (["fixed:assassination:bring_it_down"] * 2 + ["complete_reserve_declarations"] * 2
                          + ["deploy:" + ENEMY, None, "deploy:" + probe.ATTACHED])[self.step]
                self.assertEqual(body["submission"], dict(submission_kind="finite_option", option_id=option))
            if self.step == 4:
                meta = self.before[5][0]
            elif self.step == 6:
                meta = self.after[A][0]
            else:
                meta = metadata(actor, revision + 2)
        self.step += 1
        checkpoint = dict(session_revision=meta["session_revision"], event_cursor=meta["event_cursor"],
                          viewer_player_id=meta["visibility"]["player_id"], visibility_role=meta["visibility"]["role"],
                          projection_state_hash=meta["projection_state_hash"])
        return dict(schema_version="session-command-outcome-v47-contract", command_id=body["command_id"],
                    operation=operation, outcome_code="command_committed", committed=True, accepted=True,
                    checkpoint=checkpoint, session=deepcopy(meta))

    def test_no_arguments_are_offline(self):
        os.environ.clear()
        probe.run([])
        self.assertEqual(self.created, 1)
        self.get.assert_not_called()
        self.post.assert_not_called()
        self.assertEqual(list(self.local.iterdir()), [])

    def test_prepare_then_verify_both_viewers_without_admin(self):
        probe.run(self.fresh)
        self.assertEqual(self.step, 7)
        self.assertEqual(len(self.posts), 9)
        self.assertEqual(len({body["command_id"] for _, body in self.posts[1:]}), 8)
        saved = self.path.read_text(encoding="utf-8")
        self.assertEqual(json.loads(saved), dict(session_id=SESSION, checkpoints={
            p: probe.digest(self.after[p][0]) for p in (A, B)}))
        self.reads.clear()
        del os.environ[probe.http_setup.TOKENS[ADMIN]]
        self.post.reset_mock()
        self.post.side_effect = AssertionError("verify must never post")
        probe.run(self.verify)
        self.post.assert_not_called()
        self.assertEqual(self.reads, [(p, f"/sessions/{SESSION}" + suffix)
                                     for p in (A, B) for suffix in ("", "/projection")])
        self.assertEqual(self.path.read_text(encoding="utf-8"), saved)
        self.assertEqual((self.created, self.serial), (1, 9))
        for private in (SESSION, FIXTURE.game, "synthetic-only", "synthetic-seed", "private-", "view-request-"):
            self.assertNotIn(private, self.output.getvalue())

    def test_malformed_modes_paths_and_existing_receipts_stop_before_http(self):
        self.path.write_text("keep", encoding="utf-8")
        for args in ([probe.FRESH], ["--fresh", str(self.path)], self.fresh, self.verify,
                     [probe.FRESH, str(self.local / "private.json")], [probe.FRESH, self.path.name],
                     [probe.VERIFY, str(self.local.parent / self.path.name)], [probe.VERIFY, str(self.path), "extra"]):
            with self.subTest(args=args), self.assertRaises(SystemExit):
                probe.run(args)
        self.assertEqual(self.path.read_text(encoding="utf-8"), "keep")
        self.assertNotIn(str(self.path), self.output.getvalue())
        self.post.assert_not_called()
        self.get.assert_not_called()

    def test_untrusted_receipts_are_rejected_before_reads(self):
        valid = dict(session_id=SESSION, checkpoints={A: "a" * 64, B: "b" * 64})
        for bad in (dict(valid, session_id=SESSION + "/commands"), dict(valid, checkpoints={A: "a" * 64}),
                    dict(valid, checkpoints={A: "a" * 64, B: False}), dict(valid, extra="unused"), "x" * 1025):
            self.path.write_text(json.dumps(bad), encoding="utf-8")
            with self.assertRaises(SystemExit):
                probe.run(self.verify)
        self.get.assert_not_called()
        self.post.assert_not_called()

    def test_missing_player_prevents_creation(self):
        del os.environ[probe.http_setup.TOKENS[B]]
        with self.assertRaises(SystemExit):
            probe.run(self.fresh)
        self.assertFalse(self.path.exists())
        self.post.assert_not_called()

    def test_uncertain_command_is_never_retried_or_logged(self):
        def timeout(*args, **kwargs):
            if self.step == 5:
                raise TimeoutError("private-response " + SESSION)
            return self.write(*args, **kwargs)
        self.post.side_effect = timeout
        with self.assertRaises(SystemExit) as failure:
            probe.run(self.fresh)
        self.assertEqual(self.post.call_count, 8)
        self.assertEqual(self.step, 5)
        self.assertEqual(self.path.read_bytes(), b"")
        for private in ("private-response", SESSION):
            self.assertNotIn(private, str(failure.exception) + self.output.getvalue())

    def test_unchanged_player_revision_stops_before_next_choice(self):
        def repeat(*args, **kwargs):
            result = self.write(*args, **kwargs)
            if self.step == 1:
                previous = self.before[0][0]["session_revision"]
                result["session"]["session_revision"] = previous
                result["checkpoint"]["session_revision"] = previous
            return result

        self.post.side_effect = repeat
        with self.assertRaises(SystemExit):
            probe.run(self.fresh)
        self.assertEqual(self.post.call_count, 3)
        self.assertEqual(len(self.reads), 2)
        self.assertEqual(self.path.read_bytes(), b"")

    def test_malformed_command_acknowledgement_does_not_advance(self):
        def malformed(*args, **kwargs):
            result = self.write(*args, **kwargs)
            if self.step == 1:
                result["checkpoint"]["viewer_player_id"] = B
            return result
        self.post.side_effect = malformed
        with self.assertRaises(SystemExit):
            probe.run(self.fresh)
        self.assertEqual(self.post.call_count, 3)
        self.assertEqual(len(self.reads), 2)

    def test_wrong_private_offer_stops_before_that_choice(self):
        meta, data = self.before[2]
        data["projection"]["pending_decision"]["options"][0]["payload"]["player_id"] = B
        seal(meta, data)
        with self.assertRaises(SystemExit):
            probe.run(self.fresh)
        self.assertEqual(self.post.call_count, 4)

    def test_wrong_defender_proposal_never_submitted(self):
        meta, data = self.before[5]
        data["projection"]["pending_proposal"]["source_decision_request_id"] = request_id(A, 4)
        seal(meta, data)
        with self.assertRaises(SystemExit):
            probe.run(self.fresh)
        self.assertEqual(self.post.call_count, 7)

    def test_wrong_build_source_or_checkpoint_fails(self):
        self.step = 7
        for part, key, value in ((0, "engine_build_id", "other"), (0, "server_contract_version", "49.4.0"),
                                 (0, "source_hash", "9" * 64), (0, "catalog_id", "other"),
                                 (0, "ruleset_descriptor_hash", "8" * 64), (0, "session_id", "other"),
                                 (0, "visibility", self.after[A][0]["visibility"]), (1, "session_revision", 24),
                                 (1, "projection_state_hash", "7" * 64), (1, "event_cursor", "stale")):
            with self.subTest(field=key), patch.dict(self.after[B][part], {key: value}), self.assertRaises(SystemExit):
                probe.checkpoints(FIXTURE)
        self.post.assert_not_called()

    def test_b_public_proposal_is_checked_independently(self):
        self.step = 7
        for change in ("actor", "viewer", "wrong public roster", "other mission", "missing proposal", "other zone",
                       "cross-view source", "duplicate member", "missing leader", "source", "count", "copied request",
                       "different order", "foreign bodyguard", "placed leader", "pose", "oval", "circle", "hash"):
            with self.subTest(change=change):
                meta, data = self.after[B] = frame(B, 7)
                view = data["projection"]
                proposal, req = view["pending_proposal"], view["pending_decision"]
                rows = view["battlefield_view"]["authoritative"]["models_by_id"]
                if change == "actor":
                    req["actor_id"] = B
                elif change == "viewer":
                    view["viewer_player_id"] = A
                elif change == "wrong public roster":
                    view["public_army_rosters"][0]["attachment_declarations"] = []
                elif change == "other mission":
                    view["mission_setup"]["terrain_layout_id"] = "other"
                elif change == "missing proposal":
                    view["pending_proposal"] = None
                elif change == "other zone":
                    proposal["legal_deployment_zones"] = MISSION["deployment_zones"][1:]
                elif change == "cross-view source":
                    proposal["source_decision_request_id"] = request_id(A, 6)
                elif change == "duplicate member":
                    proposal["model_instance_ids"][0] = "leader"
                elif change == "missing leader":
                    proposal["component_unit_instance_ids"].remove(HARP)
                elif change == "source":
                    proposal["context"]["is_attached_rules_unit"] = False
                elif change == "count":
                    req["interaction"]["constraints"]["exact_model_count"] = 10
                elif change == "copied request":
                    req["payload"]["proposal_request"] = self.after[A][1]["projection"]["pending_proposal"]
                elif change == "different order":
                    proposal["model_instance_ids"].reverse()
                elif change == "foreign bodyguard":
                    rows["guard-2"]["unit_instance_id"] = HARP
                elif change == "placed leader":
                    rows["leader"]["pose"] = rows["defender"]["pose"]
                elif change == "pose":
                    rows["defender"]["pose"]["position"]["z_inches"] = False
                elif change == "oval":
                    rows["leader"]["geometry"]["support_shape"]["kind"] = "circle"
                elif change == "circle":
                    rows["guard-0"]["geometry"]["support_shape"]["radius_inches"] = 0
                elif change == "hash":
                    view["extra"] = 1
                if change != "hash":
                    seal(meta, data)
                with self.assertRaises(SystemExit):
                    probe.checkpoints(FIXTURE)
        self.post.assert_not_called()

    def test_verify_refuses_even_consistent_later_checkpoints(self):
        probe.run(self.fresh)
        original = self.path.read_bytes()
        for viewer in (A, B):
            with self.subTest(viewer=viewer):
                meta, data = self.after[viewer]
                with patch.dict(meta, session_revision=45), patch.dict(data, session_revision=45):
                    with self.assertRaisesRegex(SystemExit, "player checkpoint changed"):
                        probe.run(self.verify)
        self.assertEqual(self.path.read_bytes(), original)
        self.assertEqual(self.post.call_count, 9)


if __name__ == "__main__":
    unittest.main()
