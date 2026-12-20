"""Synthetic five-rifle offers and two-rifle histories. No host or real credentials."""

import importlib.util
import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("prepare_p5_full_squad494", here / "prepare_p5_full_squad494.py")
full = importlib.util.module_from_spec(spec)
spec.loader.exec_module(full)
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_normal_squad494.py")))
opening = prior.prior.prior
squad, use = full.squad, full.squad.use
A, B, SESSION, SCOUTS = prior.A, prior.B, prior.SESSION, prior.SCOUTS
POSITIONS = [(1, 37.2), (1, 39), (1, 40.8), (2.8, 39), (2.8, 40.8)]


def full_views(viewer):
    views, decline = prior.setup_views(viewer)
    # Keep the two original aliases at their public poses. The new front
    # bearer is listed third in this synthetic view, independent of start order.
    for view in views:
        rows = view["battlefield_view"]["authoritative"]["models_by_id"]
        rows[SCOUTS[A][2]]["pose"]["position"]["y_inches"] = 37.2
    current = views[-1]
    proposal = current["pending_proposal"]
    by_id = {c["weapon_instance_id"]: c for c in proposal["target_candidates"]}
    model = SCOUTS[A][2]
    sight = deepcopy(by_id[viewer + "-copy-0"]["line_of_sight_witness"])
    sight.update(observer_model_id=model)
    by_id[viewer + "-copy-2"].update(is_legal=True, violation_code=None, shooting_types=["normal"],
                                     observer_model_id=model, line_of_sight_witness=sight,
                                     target_visible_model_ids=SCOUTS[B][:], target_in_range_model_ids=SCOUTS[B][:])
    current["pending_decision"]["payload"]["proposal_request"] = deepcopy(proposal)
    end, events = prior.history(viewer, current)
    return [*views, end], [[], decline, [{}], [{}], events]


class FullMoveTests(unittest.TestCase):
    def test_all_five_straight_paths_bind_to_public_start_poses(self):
        replies = opening.SetupTests().replies()
        for _, view in replies:
            board = view["battlefield_view"]["authoritative"]
            board["models_by_id"] = dict(reversed(board["models_by_id"].items()))
        with (
            patch.object(use.secrets, "token_hex", side_effect=["a" * 32, "d" * 64]),
            patch.object(use.core, "request", return_value=opening.metadata(use.core.ADMIN, 0, "created")),
            patch.object(use.core, "projection", side_effect=replies),
            patch.object(use.ow, "command") as commands,
        ):
            self.assertEqual(use.start(layout="full"), SESSION)
        self.assertEqual(commands.call_count, 20)
        move, = (c.args[3]["payload"] for c in commands.call_args_list
                 if c.args[3].get("payload", {}).get("proposal_kind") == "normal_move")
        paths = move["witness"]["model_paths"]
        starts = [(1, 43), (1, 44.8), (1, 46.6), (2.8, 43), (2.8, 44.8)]
        self.assertEqual(len(paths), 5)
        self.assertEqual({path["model_id"]: path["poses"] for path in paths},
                         {model: [use.pose(*start, 0), use.pose(*end, 0)]
                          for model, start, end in zip(SCOUTS[A], starts, POSITIONS, strict=True)})
        self.assertEqual(use.positions(B, True, layout="full"), use.positions(B, False))

    def test_unknown_or_mixed_layout_stops_before_creation(self):
        with patch.object(use.core, "request") as create:
            for options in (dict(layout="other"), dict(layout="full", advance=True),
                            dict(layout="full", short=True), dict(layout="full", solo=True)):
                with self.subTest(options=options), self.assertRaises(SystemExit):
                    use.prepare(**options)
            create.assert_not_called()


class FullSquadTests(prior.prior.SnapCase):
    def setUp(self):
        self.base, self.delta, self.stage = {A: 90, B: 57}, {}, 0
        self.views, self.events = {}, {}
        for player in (A, B):
            self.views[player], self.events[player] = full_views(player)
        self.enterContext(patch.object(squad.os, "environ", {full.VARIABLE: SESSION}))
        self.start = self.enterContext(patch.object(use, "prepare", side_effect=self.opening))
        self.projections = self.enterContext(patch.object(squad.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(squad.core, "request", side_effect=self.read))
        self.sent = self.enterContext(patch.object(squad.ow, "command", side_effect=self.advance))
        self.saved = json.loads(json.dumps(full.prepare()))
        self.assertEqual(self.stage, 3)
        self.stage = 4
        self.reads.reset_mock()
        self.projections.reset_mock()

    def opening(self, *, layout):
        rows = {viewer: use.before_use(SESSION, viewer, layout=layout)[0] for viewer in (A, B)}
        return dict(session_id=SESSION, version="49.4.0", build=squad.ow.BUILD, baseline=rows)

    def advance(self, *args, **kwargs):
        self.stage += 1

    def test_prepare_stops_before_declaration_and_verify_only_reads(self):
        full.verify(self.saved)
        self.start.assert_called_once_with(layout="full")
        decline = dict(submission_kind="parameterized_payload", payload=dict(submission_kind="decline_stratagem_window"))
        self.assertEqual(self.sent.call_args_list, [
            call(SESSION, B, 57, decline, B + "-offer", prefix=full.PREFIX),
            call(SESSION, A, 99, dict(submission_kind="finite_option", option_id=prior.UNIT), A + "-next", prefix=full.PREFIX),
            call(SESSION, A, 100, dict(submission_kind="finite_option", option_id="normal"), A + "-type", prefix=full.PREFIX),
        ])
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        for field in ("weapon_instance_id", "private_rng_seed", "target_candidates"):
            self.assertNotIn(field, json.dumps(self.saved))

    def test_wrong_layout_or_shooting_type_stops_before_decline(self):
        self.sent.reset_mock()
        self.stage = 0
        for viewer in (A, B):
            rows = self.views[viewer][0]["battlefield_view"]["authoritative"]["models_by_id"]
            with patch.dict(rows[SCOUTS[A][2]]["pose"]["position"], y_inches=42.6), self.assertRaises(SystemExit):
                full.prepare()
        with self.assertRaises(SystemExit):
            squad.begin_shooting(self.saved, full.PREFIX, "assault", layout="full")
        self.sent.assert_not_called()

    def test_all_copies_need_current_normal_evidence_on_both_views(self):
        for viewer in (A, B):
            view = self.views[viewer][3]
            eligible = squad.inventory(view, layout="full")
            self.assertEqual(set(eligible), set(POSITIONS))
            self.assertEqual(eligible[(1, 37.2)]["weapon_instance_id"], viewer + "-copy-2")
            for other in ({}, dict(short=True), dict(solo=True), dict(layout="full", shooting_type="assault")):
                with self.assertRaises(SystemExit):
                    squad.inventory(view, **other)
            for row in view["pending_proposal"]["target_candidates"]:
                for change in (dict(is_legal=False, violation_code="out_of_range"), dict(shooting_types=["snap"]),
                               dict(target_visible_model_ids=row["target_visible_model_ids"][:-1]),
                               dict(target_in_range_model_ids=row["target_in_range_model_ids"][:-1]),
                               dict(observer_model_id="foreign"), dict(visibility_cache_key="stale"),
                               dict(targeting_rule_ids=["unknown"])):
                    with self.subTest(viewer=viewer, field=list(change)), patch.dict(row, change), self.assertRaises(SystemExit):
                        squad.inventory(view, layout="full")

    def test_wrong_receipt_stops_before_reads(self):
        for data in (dict(version="49.3.0"), dict(build="wrong"), dict(session_id="session-p5owuse494-" + "b" * 32),
                     dict(baseline={A: self.saved["baseline"][B], B: self.saved["baseline"][A]})):
            with self.subTest(field=list(data)), self.assertRaises(SystemExit):
                full.verify(dict(self.saved, **data))
        self.reads.assert_not_called()
        self.projections.assert_not_called()

    def test_only_the_reviewed_pair_in_player_a_order_without_another_answer(self):
        for viewer in (A, B):
            events = self.events[viewer][-1]
            body = events[0]["payload"]["result"]["payload"]
            first, second = body["declarations"]
            extra = squad.inventory(self.views[viewer][3], layout="full")[(1, 37.2)]
            for shots in ([], [first], [second, first], [first, first], [first, extra], [first, second, extra]):
                with patch.dict(body, declarations=shots), self.assertRaises(SystemExit):
                    full.verify(self.saved)
            with patch.dict(events[1]["payload"]["attack_pools"][0], attacks=3), self.assertRaises(SystemExit):
                full.verify(self.saved)
            for kind in ("decision_recorded", "dice_rolled"):
                with patch.dict(events[-1], event_type=kind), self.assertRaises(SystemExit):
                    full.verify(self.saved)
        self.assertEqual(self.sent.call_count, 3)

    def test_matching_histories_still_require_the_reviewed_bearer_positions(self):
        for viewer in (A, B):
            rows = self.views[viewer][-1]["battlefield_view"]["authoritative"]["models_by_id"]
            first, front = (rows[SCOUTS[A][i]] for i in (0, 2))
            first["pose"], front["pose"] = front["pose"], first["pose"]
            self.saved["baseline"][viewer]["models"] = squad.digest(rows)
        with self.assertRaisesRegex(SystemExit, "wrong pair"):
            full.verify(self.saved)

    def test_unchanged_board_points_complete_histories_and_both_groups_required(self):
        view = self.views[B][-1]
        request = view["pending_decision"]
        group = request["options"][0]["payload"]["gathered_group"]
        with patch.dict(group, total_attacks=1), patch.dict(self.events[B][-1][-1], payload=squad.ow.decision(request)):
            with self.assertRaises(SystemExit):
                full.verify(self.saved)
        rows = view["battlefield_view"]["authoritative"]["models_by_id"]
        for obj, change in ((rows[SCOUTS[A][2]]["pose"]["position"], dict(y_inches=42.6)),
                            (view["public_command_point_ledgers"][0], dict(command_points=0)),
                            (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                            (self.delta, dict(has_more=True))):
            with self.subTest(field=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                full.verify(self.saved)

    def test_receipt_name_mode_and_exclusive_creation(self):
        env = {name: "synthetic" for name in squad.core.TOKENS.values()}
        with TemporaryDirectory() as folder, patch.dict(squad.os.environ, env), patch("builtins.print"):
            root = Path(folder).resolve()
            path = root / ("p5fullsquad494-" + "1" * 32 + ".json")
            other = root / ("p5shortsquad494-" + "1" * 32 + ".json")
            with patch.object(squad.core, "LOCAL", root), patch.object(full, "prepare", return_value=self.saved) as create:
                for args in (["--prepare", other], ["--assault", "--prepare", path], ["--submit", path]):
                    with self.assertRaises(SystemExit):
                        full.main(args)
                create.assert_not_called()
                full.main(["--prepare", path])
                with self.assertRaises(FileExistsError):
                    full.main(["--prepare", path])
                create.assert_called_once_with()
                full.main(["--verify", path])
                self.assertEqual(self.sent.call_count, 3)
