"""Offline controls for Forgefiend deployment. No real sessions or receipt files."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import Mock, call, patch

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_oval_deploy.py"))))
base = SimpleNamespace(**runpy.run_path(str(check.helpers / "test_prepare_p3_rect.py")))
A, B = PLAYERS = check.PLAYERS
SELECT, PLACE = check.SELECT, check.PLACE
GAME = "p4ovaldep-" + "a" * 32
SESSION = "session-" + GAME
UNIT = "vehicles-b:forgefiend-1"
MODEL = UNIT + ":000002638:forgefiend:001"


def snapshot(viewer, index):
    actor, kind = [(B, SELECT), (B, PLACE), (A, SELECT)][index]
    revision = (31 if viewer == A else 57) + (0, 3, 7)[index]
    request_id = f"{viewer}-{index}"
    unit, model = (UNIT, MODEL) if actor == B else (base.UNITS[A], base.MODELS[A])
    vertices = {A: [(0, 0), (8, 0), (8, 30), (14, 30), (14, 60), (0, 60)],
                B: [(44, 60), (36, 60), (36, 30), (30, 30), (30, 0), (44, 0)]}
    zones, board_zones = {}, {}
    for player, corners in vertices.items():
        key = "zone-" + player
        points = [dict(x=x, y=y) for x, y in corners]
        polygon = [dict(x_inches=x, y_inches=y) for x, y in corners]
        zones[player] = dict(deployment_zone_id=key, player_id=player, shape=dict(polygons=[dict(vertices=points)], cutouts=[]))
        board_zones[key] = dict(entity_kind="deployment_zone", owner_player_id=player, deployment_zone_id=key,
                                shape=dict(polygons=[polygon], circle_cutouts=[], polygon_cutouts=[]))
    board_size = dict(battlefield_width_inches=44, battlefield_depth_inches=60)
    ids = dict(terrain_layout_id=check.rect.LAYOUT, mission_pack_id="pack", deployment_map_id="map")
    mission = dict(ids, source_id="source", attacker_player_id=A, defender_player_id=B,
                   deployment_zones=list(zones.values()), **board_size)
    context = dict(ids, game_id=GAME, setup_step="deploy_armies", player_id=actor, ruleset_descriptor_hash="rules",
                   deployment_zone_ids=["zone-" + actor])
    source = dict(context, unit_instance_id=unit, component_unit_instance_ids=[unit], model_instance_ids=[model])
    proposal = None
    if kind == PLACE:
        proposal = dict(source, actor_id=B, decision_type=PLACE, request_id=request_id, mission_setup=deepcopy(mission),
                        source_id="source", legal_deployment_zones=[deepcopy(zones[B])],
                        source_decision_request_id=viewer + "-0", source_decision_result_id=viewer + "-result-0",
                        placement_kind="deployment", proposal_kind="deployment_placement",
                        context=dict(is_attached_rules_unit=False, source_rule_id="core_rules_deploy_armies"))
        payload = dict(proposal_request=deepcopy(proposal))
        option = dict(option_id="submit_parameterized_payload", label="Submit Parameterized Payload",
                      payload=dict(submission_kind="parameterized"))
        ui = dict(interaction_kind="multi_model_placement", submission_kind="parameterized", selected_entity_ids=[UNIT],
                  required_inputs=["model_poses"], constraints=dict(placement_kinds=["deployment"], exact_model_count=1,
                                                                  minimum_selections=1, maximum_selections=1))
    else:
        payload = dict(context, deployment_order_policy="defender_first_alternating", deployment_zones=[deepcopy(zones[actor])])
        option = dict(option_id="deploy:" + unit, label="Deploy " + unit,
                      payload=dict(source, submission_kind=SELECT, is_attached_rules_unit=False))
        ui = dict(interaction_kind="entity_selection", submission_kind="finite", constraints=dict(entity_kinds=["unit"]))
    ui["schema_version"] = "interaction-descriptor-v2-variants"
    ui["constraints"]["candidate_option_ids"] = [option["option_id"]]
    request = dict(schema_version=base.SCHEMA, request_id=request_id, actor_id=actor, decision_type=kind, interaction=ui,
                   is_parameterized=kind == PLACE, options=[option], payload=payload)
    other, forge = base.vehicle(A), base.vehicle(B)
    other.update(state="undeployed", pose=None)
    forge.update(model_instance_id=MODEL, unit_instance_id=UNIT, rules_unit_instance_id=UNIT)
    for shape in (forge["geometry"]["support_shape"], forge["geometry"]["measurement_shapes"][0]):
        shape.update(kind="ellipse", length_inches=4.724409448818898, width_inches=3.6220472440944884)
    rows = {MODEL: forge, base.MODELS[A]: other}
    bounds = dict(min_x_inches=0, min_y_inches=0, min_z_inches=0, max_x_inches=44, max_y_inches=60)
    board = dict(battlefield_id="board", bounds=bounds,
                 authoritative=dict(models_by_id=rows, deployment_zones_by_id=board_zones))
    state = dict(board_size, battlefield_id="board", removed_model_ids=[], placed_armies=[])
    if index == 2:
        owner = dict(army_id="vehicles-b", player_id=B)
        pose = dict(position=dict(x=40, y=57.4, z=0), facing=dict(degrees=180))
        placement = dict(owner, unit_instance_id=UNIT, model_instance_id=MODEL, pose=pose)
        deployed = dict(owner, unit_instance_id=UNIT, model_placements=[placement])
        state["placed_armies"] = [dict(owner, unit_placements=[deployed])]
    else:
        forge.update(state="undeployed", pose=None)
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
                  result_id=f"{viewer}-result-{index}", selected_option_id=option["option_id"], payload=deepcopy(option["payload"]))
    record = dict(request=issued, result=result, record_id=f"{viewer}-record-{index}")
    effect = dict(game_id=GAME, setup_step="deploy_armies", player_id=B, unit_instance_id=UNIT,
                  deployment_order_policy="defender_first_alternating", source_decision_record_id=record["record_id"])
    entries = [("decision_recorded", record)]
    if index == 0:
        effect.update(selected_option_id=option["option_id"], placement_request_id=asked["request_id"],
                      source_decision_request_id=request_id, source_decision_result_id=result["result_id"])
        entries.append(("deployment_unit_selected", effect))
    else:
        model = end.view["battlefield_state"]["placed_armies"][0]["unit_placements"][0]["model_placements"][0]
        payload = dict(proposal_request_id=request_id, proposal_kind="deployment_placement", game_id=GAME,
                       setup_step="deploy_armies", player_id=B, unit_instance_id=UNIT, ruleset_descriptor_hash="rules",
                       placement_kind="deployment", model_placements=[deepcopy(model)],
                       context=dict(is_attached_rules_unit=False, source_rule_id="core_rules_deploy_armies"))
        result["payload"] = payload
        entry = dict(model_instance_id=MODEL, placement_kind="deployment", pose=deepcopy(model["pose"]),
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


class OvalDeploymentTests(unittest.TestCase):
    def setUp(self):
        self.rows = {p: [snapshot(p, i) for i in range(3)] for p in PLAYERS}
        self.deltas = {p: [history(p, i, rows[i], rows[i + 1]) for i in range(2)] for p, rows in self.rows.items()}
        self.setup = []
        for player in PLAYERS:
            offer = dict(decision_type="select_secondary_missions", request_id="mission-" + player, actor_id=player,
                         is_parameterized=False, options=[dict(option_id=check.core.FIXED)])
            view = dict(stage="setup", game_id=GAME, viewer_player_id=player, pending_proposal=None)
            self.setup.append((player, 8, view, offer))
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

    def test_catalog_replaces_only_the_defender(self):
        attacker = dict(army_id="vehicles-a", player_id=A, unit_selections=["lord"])
        defender = dict(army_id="vehicles-b", player_id=B, unit_selections=["lord"])
        config = dict(army_muster_requests=[deepcopy(attacker), defender], model_geometries=["published"])
        selected = SimpleNamespace(unit_selection_id="forgefiend-1", datasheet_id="000002638", to_payload=lambda: "forge")
        cost = SimpleNamespace(unit_selection_id="forgefiend-1", to_payload=lambda: "points")
        other = SimpleNamespace(unit_selection_id="other")
        source = SimpleNamespace(unit_selections=[other, selected], unit_points=[cost, other])
        muster = Mock(return_value=SimpleNamespace(request=source))
        module = SimpleNamespace(current_tournament_muster=muster)
        with patch.dict("sys.modules", {"warhammer40k_core.engine.tournament": module}):
            check.configure(dict(config=config))
            muster.assert_called_once_with("vehicle-zerkers", army_id="vehicles-b", player_id=B)
            self.assertRegex(config["game_id"], r"^p4ovaldep-[a-f0-9]{32}$")
            self.assertEqual(config["army_muster_requests"][0], attacker)
            self.assertEqual(config["model_geometries"], ["published"])
            self.assertEqual(defender, dict(army_id="vehicles-b", player_id=B, unit_selections=["forge"], unit_points=["points"]))
            selected.datasheet_id = "different"
            with self.assertRaisesRegex(SystemExit, "catalog"):
                check.configure(dict(config=config))

    def test_prepare_only_submits_finite_choices_and_verify_is_player_read_only(self):
        saved = self.prepare()
        self.created.assert_called_once_with(equipment=check.configure)
        self.assertEqual(self.sent.call_count, 3)
        self.assertEqual(self.sent.call_args, call(SESSION, B, 57, dict(submission_kind="finite_option",
                                                                     option_id="deploy:" + UNIT), B + "-0"))
        for player in PLAYERS:
            self.assertEqual(saved["baseline"][player]["request"], player + "-1")
            self.assertEqual(saved["baseline"][player]["revision"], self.rows[player][1].rev)
        self.stage = 2
        self.sent.reset_mock()
        self.created.reset_mock()
        check.core.projection.reset_mock()
        check.verify(saved)
        self.assertEqual(check.core.projection.call_args_list, [call(SESSION, p) for p in PLAYERS])
        self.sent.assert_not_called()
        self.created.assert_not_called()

    def test_wrong_setup_or_repeat_cannot_advance(self):
        for change in (dict(decision_type=PLACE), dict(decision_type="select_movement_unit"), dict(is_parameterized=True),
                       dict(actor_id=B)):
            with patch.dict(self.setup[0][-1], change), self.assertRaises(SystemExit):
                self.prepare()
            self.sent.assert_not_called()
        self.setup[1] = self.setup[0]
        with self.assertRaises(SystemExit):
            self.prepare()
        self.assertEqual(self.sent.call_count, 1)

    def test_reserve_decisions_are_finite_and_cannot_reuse_a_mission_request(self):
        for index, player in enumerate(PLAYERS):
            offer = dict(decision_type="select_reserve_declaration", request_id="reserve-" + player, actor_id=player,
                         is_parameterized=False, options=[dict(option_id="complete_reserve_declarations")])
            self.setup.insert(2 + index, (player, 13, self.setup[index][2], offer))
        self.prepare()
        self.assertEqual(self.sent.call_count, 5)
        self.setup[2][-1]["request_id"] = "mission-" + A
        with self.assertRaisesRegex(SystemExit, "stale"):
            self.prepare()
        self.assertEqual(self.sent.call_count, 2)

    def test_rejects_wrong_support_before_sending_unit_selection(self):
        first = self.rows[B][0]
        geometry = first.rows[MODEL]["geometry"]
        shape, measure = geometry["support_shape"], geometry["measurement_shapes"][0]
        for row, key, value in (
            (shape, "kind", "rectangle"), (shape, "radius_inches", 1), (shape, "width_inches", 92),
            (shape, "length_inches", 120 / 50.8), (shape["center"], "x_inches", False),
            (shape, "rotation_degrees", 90), (shape, "vertices", [{}]),
            (geometry, "measurement_shapes", []), (measure, "kind", "circle"),
            (first.request["options"][0]["payload"], "unit_instance_id", base.UNITS[B]),
            (first.request["payload"], "deployment_zone_ids", ["zone-" + A]),
            (first.view["battlefield_view"]["bounds"], "max_y_inches", 44),
        ):
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                self.prepare()
            self.assertEqual(self.sent.call_count, 2)

    def test_wrong_selection_source_or_pending_placement(self):
        first, pending, _ = self.rows[A]
        selection = self.deltas[B][0]["events"][1]["payload"]
        proposal = pending.view["pending_proposal"]
        ui = pending.request["interaction"]
        for row, key, value in (
            (first.request, "options", []), (selection, "source_decision_result_id", "other"),
            (selection, "placement_request_id", A + "-1"), (pending.meta["visibility"], "player_id", B),
            (pending.request, "is_parameterized", False), (proposal, "unit_instance_id", base.UNITS[A]),
            (proposal, "model_instance_ids", []), (proposal["context"], "is_attached_rules_unit", True),
            (pending.rows[MODEL], "state", "placed"), (pending.rows[MODEL], "pose", {}),
            (ui, "selected_entity_ids", [base.UNITS[A]]), (ui["constraints"], "exact_model_count", True),
            (pending.view["mission_setup"], "defender_player_id", A),
        ):
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                self.prepare()

    def test_mission_and_player_board_must_agree_before_selection(self):
        view = self.rows[A][0].view
        board = view["battlefield_view"]["authoritative"]
        zone = board["deployment_zones_by_id"]["zone-" + B]
        corners = zone["shape"]["polygons"][0]
        for row, key, value in ((zone, "owner_player_id", A), (zone, "deployment_zone_id", "zone-" + A),
                                (corners[0], "x_inches", 43), (zone["shape"], "circle_cutouts", [{}])):
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                self.prepare()
            self.assertEqual(self.sent.call_count, 2)
        with patch.dict(zone["shape"], {"polygons": [corners[::-1]]}), self.assertRaises(SystemExit):
            check.check_board(view)
        polygon = view["mission_setup"]["deployment_zones"][1]["shape"]["polygons"][0]
        with patch.dict(polygon, {"vertices": polygon["vertices"][::-1]}):
            check.check_board(view)

    def test_wrong_owner_pose_or_next_choice(self):
        saved = self.prepare()
        self.stage = 2
        final = self.rows[B][2]
        vehicle = final.rows[MODEL]
        for row, key, value in (
            (final.meta["visibility"], "omniscient", True), (final.meta, "session_revision", True),
            (final.meta["lifecycle_status"], "pending_request_id", A + "-2"), (final.view, "viewer_player_id", A),
            (final.request, "actor_id", B), (final.request["options"][0], "option_id", "deploy:" + UNIT),
            (final.view, "pending_proposal", {}), (final.rows, "extra", vehicle),
            (final.rows[base.MODELS[A]], "changed", True), (vehicle, "owner_player_id", A),
            (vehicle["geometry"]["support_shape"], "kind", "rectangle"),
            (vehicle["pose"]["position"], "z_inches", False), (vehicle["pose"], "facing_degrees", 0),
            (final.view["battlefield_state"], "placed_armies", []),
            (final.view["battlefield_view"]["authoritative"], "deployment_zones_by_id", {}),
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
            (submitted["context"], "is_attached_rules_unit", 0), (submitted["model_placements"][0], "model_instance_id", base.MODELS[B]),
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
        for row, key, value in ((saved, "session_id", "../bad"), (saved, "session_id", base.SESSION),
                                (saved["baseline"][A], "decision", "bad"), (saved["baseline"][B], "revision", True)):
            with patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                check.verify(saved)
        for path in (Path(".local") / (GAME + ".json"), check.core.ROOT / (GAME + ".json"),
                     check.core.LOCAL / ("p4ovaldep-" + "A" * 32 + ".json")):
            with patch("sys.argv", ["helper", "--verify", str(path)]), self.assertRaisesRegex(SystemExit, "expected private"):
                check.main()
        check.core.projection.assert_not_called()

    def test_verify_cli_needs_only_players_and_does_not_disclose_session(self):
        data = json.dumps(self.prepare()).encode()
        self.stage = 2
        self.sent.reset_mock()
        env = {check.core.TOKENS[p]: "synthetic" for p in PLAYERS}
        path = check.core.LOCAL / (GAME + ".json")
        with patch.dict(check.main.__globals__, os=SimpleNamespace(environ=env)), patch("builtins.print") as printed, \
                patch("sys.argv", ["helper", "--verify", str(path)]), patch.object(Path, "is_file", return_value=True), \
                patch.object(Path, "stat", return_value=SimpleNamespace(st_size=len(data))), \
                patch.object(Path, "read_bytes", return_value=data):
            check.main()
        self.assertTrue(printed.call_args.args[0].startswith("PASS"))
        self.assertNotIn(SESSION, str(printed.call_args_list))
        self.sent.assert_not_called()


if __name__ == "__main__":
    unittest.main()
