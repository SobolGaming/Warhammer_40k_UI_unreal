"""Synthetic controls for read-only oval inspection. No Core process or session."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p3_oval.py"))))
base = SimpleNamespace(**runpy.run_path(str(check.helpers / "test_prepare_p3_rect.py")))
A, B = base.A, base.B
GAME = "p3oval-" + "a" * 32
SESSION = "session-" + GAME
UNIT = "vehicles-a:forgefiend-1"
MODEL = UNIT + ":000002638:forgefiend:001"
REVISIONS = {A: 74, B: 51}


def movement(player):
    view = base.shooting(player)
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    rows[MODEL] = row = rows.pop(base.MODELS[A])
    row.update(model_instance_id=MODEL, unit_instance_id=UNIT, rules_unit_instance_id=UNIT)
    row["pose"]["position"].update(x_inches=11.5, y_inches=58)
    for shape in (row["geometry"]["support_shape"], row["geometry"]["measurement_shapes"][0]):
        shape.update(kind="ellipse", length_inches=4.724409448818898, width_inches=3.6220472440944884)
    view.update(game_id=GAME, player_ids=[A, B], current_battle_phase="movement", nested_interaction_requests=[])
    detail = dict(unit_instance_id=UNIT, component_unit_instance_ids=[UNIT], model_instance_ids=[MODEL],
                  unit_location="battlefield")
    interaction = dict(schema_version="interaction-descriptor-v2-variants", submission_kind="finite",
                       interaction_kind="entity_selection", constraints=dict(entity_kinds=["unit"], candidate_option_ids=[UNIT]))
    request = view["pending_decision"]
    request.update(decision_type="select_movement_unit", request_id="move-" + player, interaction=interaction,
                   options=[dict(option_id=UNIT, label="Forgefiend", payload=detail)])
    request["payload"].update(game_id=GAME, phase="movement", source_rule_id="gw-11e-core-rules:movement-phase:move-units-step")
    return view


def placement(actor):
    view = base.placement(actor)
    view["game_id"] = GAME
    proposal = view["pending_proposal"]
    if actor == A:
        proposal.update(unit_instance_id=UNIT, model_instance_ids=[MODEL])
    proposal.update(game_id=GAME, terrain_layout_id="purge-the-foe-vs-purge-the-foe-layout-3",
                    component_unit_instance_ids=[proposal["unit_instance_id"]])
    view["pending_decision"]["payload"]["proposal_request"] = deepcopy(proposal)
    return view


class OvalInspection(unittest.TestCase):
    def setUp(self):
        self.views = {p: movement(p) for p in (A, B)}
        self.meta = {}
        for p, view in self.views.items():
            scope = dict(role="player", player_id=p, delay_revisions=0, may_mutate_lifecycle=False,
                         may_submit_decision=True, omniscient=False)
            status = dict(stage="battle", status_kind="waiting_for_decision", actor_id=A,
                          pending_request_id="move-" + p, decision_type="select_movement_unit")
            self.meta[p] = dict(schema_version="session-metadata-v47-contract", server_contract_version="49.3.0",
                                engine_build_id=check.core.BUILD, session_id=SESSION, game_id=GAME, visibility=scope,
                                session_state="active", lifecycle_status=status, terminal_reason=None, last_activity_at=None,
                                session_revision=REVISIONS[p], event_cursor="cursor-" + p,
                                projection_state_hash=view["projection_state_hash"])
        self.get = self.enterContext(patch.object(check.core, "request", side_effect=lambda p, path: self.meta[p]))
        self.read = self.enterContext(patch.object(check.core, "projection",
                                                  side_effect=lambda s, p: (REVISIONS[p], self.views[p])))
        self.command = self.enterContext(patch.object(check.core, "command"))

    def test_prepare_deploys_both_exact_models_and_stops_before_movement_selection(self):
        steps = [(B, 12, placement(B)), (A, 21, placement(A)), (A, REVISIONS[A], self.views[A])]
        offers = [(p, rev, view, view["pending_decision"]) for p, rev, view in steps]
        with patch.object(check.rect, "create", return_value=SESSION), patch.object(check.rect.flow, "current", side_effect=offers):
            saved = check.prepare()
        self.assertEqual(saved["session_id"], SESSION)
        self.assertEqual(self.command.call_count, 2)
        for submitted, (actor, revision, view) in zip(self.command.call_args_list, steps[:2], strict=True):
            session, player, rev, submission, key = submitted.args
            self.assertEqual((session, player, rev, key), (SESSION, actor, revision, "deployment-" + actor))
            self.assertEqual(submission["submission_kind"], "parameterized_payload")
            placed, = submission["payload"]["model_placements"]
            self.assertEqual(placed["model_instance_id"], MODEL if actor == A else base.MODELS[B])
            x, y, angle = (11.5, 58, 0) if actor == A else (40, 57.4, 180)
            self.assertEqual(placed["pose"], dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=angle)))

    def test_verify_only_reads_each_player_with_their_own_request_and_revision(self):
        baseline = check.snapshot(SESSION)
        for p in (A, B):
            self.assertEqual((baseline[p]["request"], baseline[p]["revision"]), ("move-" + p, REVISIONS[p]))
        self.get.reset_mock()
        self.read.reset_mock()
        check.verify(dict(session_id=SESSION, baseline=baseline))
        self.assertEqual(self.get.call_args_list, [call(p, f"/sessions/{SESSION}") for p in (A, B)])
        self.assertEqual(self.read.call_args_list, [call(SESSION, p) for p in (A, B)])
        self.command.assert_not_called()

    def test_wrong_shapes_membership_and_pose_fail_before_a_baseline_is_accepted(self):
        rows = self.views[B]["battlefield_view"]["authoritative"]["models_by_id"]
        oval, other = rows[MODEL], rows[base.MODELS[B]]
        for target, drift in (
            (oval["geometry"]["support_shape"], dict(kind="rectangle")),
            (oval["geometry"]["support_shape"], dict(width_inches=92)),
            (oval["geometry"]["measurement_shapes"][0], dict(length_inches=120 / 50.8)),
            (oval["geometry"]["support_shape"]["center"], dict(x_inches=False)),
            (other["geometry"]["support_shape"], dict(kind="ellipse")),
            (other["pose"], dict(facing_degrees=0)), (oval["pose"]["position"], dict(y_inches=57.4)),
            (oval, dict(rules_unit_instance_id=base.UNITS[A])),
        ):
            with self.subTest(drift=drift), patch.dict(target, drift), self.assertRaises(SystemExit):
                check.snapshot(SESSION)

    def test_wrong_offer_wrong_scope_and_silent_changes_in_either_view_fail(self):
        saved = dict(session_id=SESSION, baseline=check.snapshot(SESSION))
        for p in (A, B):
            request = self.views[p]["pending_decision"]
            option = request["options"][0]
            for target, drift in (
                (request, dict(actor_id=B)), (request, dict(decision_type="select_movement_action")),
                (option["payload"], dict(model_instance_ids=[base.MODELS[B]])),
                (self.meta[p]["visibility"], dict(omniscient=True)), (self.meta[p], dict(session_revision=13)),
                (self.meta[p]["lifecycle_status"], dict(pending_request_id="different")),
                (option, dict(label="changed without a new reported hash")),
            ):
                with self.subTest(player=p, drift=drift), patch.dict(target, drift), self.assertRaises(SystemExit):
                    check.verify(saved)
        self.command.assert_not_called()

    def test_invalid_receipt_and_unscoped_paths_fail_before_reads(self):
        with self.assertRaises(SystemExit):
            check.snapshot(base.SESSION)
        with self.assertRaises(SystemExit):
            check.verify(dict(session_id=SESSION, baseline={A: {}}))
        for path in (Path(".local") / (GAME + ".json"), check.core.ROOT / (GAME + ".json"),
                     check.core.LOCAL / ("p3oval-" + "A" * 32 + ".json")):
            with patch("sys.argv", ["helper", "--verify", str(path)]), self.assertRaisesRegex(SystemExit, "expected private"):
                check.main()
        self.read.assert_not_called()
        self.get.assert_not_called()

    def test_absolute_verification_path_needs_only_players(self):
        data = json.dumps(dict(session_id=SESSION, baseline=check.snapshot(SESSION))).encode()
        env = {check.core.TOKENS[p]: "synthetic" for p in (A, B)}
        path = check.core.LOCAL / (GAME + ".json")
        with patch.dict(check.main.__globals__, os=SimpleNamespace(environ=env)), patch("builtins.print") as printed, \
                patch("sys.argv", ["helper", "--verify", str(path)]), patch.object(Path, "is_file", return_value=True), \
                patch.object(Path, "stat", return_value=SimpleNamespace(st_size=len(data))), \
                patch.object(Path, "read_bytes", return_value=data):
            check.main()
        self.assertTrue(printed.call_args.args[0].startswith("PASS"))
        self.command.assert_not_called()


if __name__ == "__main__":
    unittest.main()
