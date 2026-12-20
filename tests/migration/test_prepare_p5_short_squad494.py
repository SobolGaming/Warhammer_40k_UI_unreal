"""Synthetic shorter Scout move and shooting histories. No service or real credentials."""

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
spec = importlib.util.spec_from_file_location("prepare_p5_short_squad494", here / "prepare_p5_short_squad494.py")
short = importlib.util.module_from_spec(spec)
spec.loader.exec_module(short)
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_normal_squad494.py")))
opening = prior.prior.prior
squad, use = short.squad, short.squad.use
A, B, SESSION, SCOUTS = prior.A, prior.B, prior.SESSION, prior.SCOUTS


def short_views(viewer):
    views, decline = prior.setup_views(viewer)
    for view in views:
        rows = view["battlefield_view"]["authoritative"]["models_by_id"]
        rows[SCOUTS[A][4]]["pose"]["position"]["y_inches"] = 42.6
    declaration = views[-1]
    proposal = declaration["pending_proposal"]
    # The synthetic viewers already have distinct IDs and independent inventory order.
    copy, = (c for c in proposal["target_candidates"] if c["weapon_instance_id"] == viewer + "-copy-4")
    copy.update(is_legal=False, violation_code="out_of_range", shooting_types=[], targeting_rule_ids=[],
                observer_model_id=None, line_of_sight_witness=None, target_visible_model_ids=[], target_in_range_model_ids=[])
    declaration["pending_decision"]["payload"]["proposal_request"] = deepcopy(proposal)
    end, events = prior.history(viewer, declaration)
    return [*views, end], [[], decline, [{}], [{}], events]


class ShortMoveTests(unittest.TestCase):
    def setup_path(self, *, short_move):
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
            self.assertEqual(use.start(short=short_move), SESSION)
        self.assertEqual(commands.call_count, 20)
        submitted = [c.args[3] for c in commands.call_args_list]
        move, = (s for s in submitted if s.get("payload", {}).get("proposal_kind") == "normal_move")
        paths = move["payload"]["witness"]["model_paths"]
        self.assertEqual(len(paths), 5)
        self.assertEqual({p["model_id"] for p in paths}, set(SCOUTS[A]))
        return submitted, {p["model_id"]: p["poses"] for p in paths}

    def test_only_one_endpoint_changes_even_in_reversed_model_order(self):
        original, straight = self.setup_path(short_move=False)
        submitted, paths = self.setup_path(short_move=True)
        self.assertEqual(sum(before != after for before, after in zip(original, submitted, strict=True)), 1)
        changed = SCOUTS[A][4]
        self.assertEqual([k for k in paths if paths[k] != straight[k]], [changed])
        self.assertEqual(paths[changed], [use.pose(2.8, 44.8, 0), use.pose(2.8, 42.6, 0)])
        self.assertEqual(straight[changed][-1], use.pose(2.8, 40.8, 0))

    def test_short_move_never_advances(self):
        with patch.object(use.core, "request") as create, self.assertRaises(SystemExit):
            use.start(advance=True, short=True)
        create.assert_not_called()

    def test_short_and_original_inventories_are_distinct(self):
        original = prior.setup_views(A)[0][-1]
        shifted = short_views(A)[0][3]
        self.assertEqual(set(squad.inventory(original)), {(1, 39), (1, 40.8), (2.8, 39), (2.8, 40.8)})
        self.assertEqual(set(squad.inventory(shifted, short=True)), {(1, 39), (1, 40.8), (2.8, 39)})
        for view, kwargs in ((original, dict(short=True)), (shifted, {}), (shifted, dict(short=True, shooting_type="assault"))):
            with self.subTest(options=kwargs), self.assertRaises(SystemExit):
                squad.inventory(view, **kwargs)


class ShortSquadTests(prior.prior.SnapCase):
    def setUp(self):
        self.base, self.delta, self.stage = {A: 90, B: 57}, {}, 0
        self.views, self.events = {}, {}
        for player in (A, B):
            self.views[player], self.events[player] = short_views(player)
        self.enterContext(patch.dict(squad.os.environ, {short.VARIABLE: SESSION}))
        self.start = self.enterContext(patch.object(use, "prepare", side_effect=self.opening))
        self.projections = self.enterContext(patch.object(squad.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(squad.core, "request", side_effect=self.read))
        self.sent = self.enterContext(patch.object(squad.ow, "command", side_effect=self.advance))
        self.saved = json.loads(json.dumps(short.prepare()))
        self.assertEqual(self.stage, 3)
        self.stage = 4
        self.reads.reset_mock()
        self.projections.reset_mock()

    def advance(self, *args, **kwargs):
        self.stage += 1

    def opening(self, *, short):
        rows = {viewer: use.before_use(SESSION, viewer, short=short)[0] for viewer in (A, B)}
        return dict(session_id=SESSION, version="49.4.0", build=squad.ow.BUILD, baseline=rows)

    def test_decline_and_select_normal_then_read_both_histories_without_answering(self):
        short.verify(self.saved)
        self.start.assert_called_once_with(short=True)
        decline = dict(submission_kind="parameterized_payload", payload=dict(submission_kind="decline_stratagem_window"))
        self.assertEqual(self.sent.call_args_list, [
            call(SESSION, B, 57, decline, B + "-offer", prefix=short.PREFIX),
            call(SESSION, A, 99, dict(submission_kind="finite_option", option_id=prior.UNIT), A + "-next", prefix=short.PREFIX),
            call(SESSION, A, 100, dict(submission_kind="finite_option", option_id="normal"), A + "-type", prefix=short.PREFIX),
        ])
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.assertNotIn("weapon_instance_id", json.dumps(self.saved))

    def test_wrong_move_on_either_view_stops_before_overwatch_decline(self):
        for player in (A, B):
            self.stage = 0
            self.sent.reset_mock()
            rows = self.views[player][0]["battlefield_view"]["authoritative"]["models_by_id"]
            with patch.dict(rows[SCOUTS[A][4]]["pose"]["position"], y_inches=40.8), self.assertRaises(SystemExit):
                short.prepare()
            self.sent.assert_not_called()

    def test_unavailable_and_unchosen_evidence_required(self):
        view = self.views[A][3]
        by_id = {c["weapon_instance_id"]: c for c in view["pending_proposal"]["target_candidates"]}
        for number in (2, 4):
            unavailable = by_id[A + f"-copy-{number}"]
            for change in (dict(violation_code="other"), dict(is_legal=True), dict(observer_model_id=SCOUTS[A][number]),
                           dict(target_in_range_model_ids=SCOUTS[B][:1]), dict(shooting_types=["normal"]),
                           dict(targeting_rule_ids=["core-rules:benefit-of-cover"])):
                with self.subTest(copy=number, field=list(change)), patch.dict(unavailable, change), self.assertRaises(SystemExit):
                    squad.inventory(view, short=True)
        third = by_id[A + "-copy-3"]
        for change in (dict(targeting_rule_ids=["unknown"]), dict(observer_model_id=SCOUTS[A][0]),
                       dict(target_visible_model_ids=SCOUTS[B][:2]), dict(visibility_cache_key="stale")):
            with self.subTest(field=list(change)), patch.dict(third, change), self.assertRaises(SystemExit):
                squad.inventory(view, short=True)

    def test_reject_wrong_receipt_before_reading(self):
        for data in (dict(version="49.3.0"), dict(build="wrong"), dict(session_id="session-p5owuse494-" + "b" * 32),
                     dict(baseline={A: self.saved["baseline"][B], B: self.saved["baseline"][A]})):
            with self.subTest(field=list(data)), self.assertRaises(SystemExit):
                short.verify(dict(self.saved, **data))
        self.reads.assert_not_called()
        self.projections.assert_not_called()

    def test_both_histories_must_match_the_original_pair_and_order(self):
        for player in (A, B):
            events = self.events[player][-1]
            body = events[0]["payload"]["result"]["payload"]
            first, second = body["declarations"]
            for wrong in ([second, first], [first, first], [first, dict(second, weapon_instance_id=player + "-copy-4")]):
                with patch.dict(body, declarations=wrong), self.assertRaises(SystemExit):
                    short.verify(self.saved)
            with patch.dict(events[1]["payload"]["attack_pools"][0], attacks=3), self.assertRaises(SystemExit):
                short.verify(self.saved)
            with patch.dict(events[-1], event_type="dice_rolled"), self.assertRaises(SystemExit):
                short.verify(self.saved)
        self.assertEqual(self.sent.call_count, 3)

    def test_group_and_board_drift_or_incomplete_history(self):
        view = self.views[B][-1]
        request = view["pending_decision"]
        group = request["options"][0]["payload"]["gathered_group"]
        with patch.dict(group, total_attacks=1), patch.dict(self.events[B][-1][-1], payload=squad.ow.decision(request)):
            with self.assertRaises(SystemExit):
                short.verify(self.saved)
        rows = view["battlefield_view"]["authoritative"]["models_by_id"]
        for obj, change in ((rows[SCOUTS[A][4]]["pose"]["position"], dict(y_inches=40.8)),
                            (view["public_command_point_ledgers"][0], dict(command_points=0)),
                            (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                            (self.delta, dict(has_more=True))):
            with self.subTest(field=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                short.verify(self.saved)

    def test_exclusive_private_receipt_and_read_only_verification(self):
        env = {name: "synthetic" for name in squad.core.TOKENS.values()}
        with TemporaryDirectory() as folder, patch.dict(squad.os.environ, env), patch("builtins.print"):
            root = Path(folder).resolve()
            path = root / ("p5shortsquad494-" + "1" * 32 + ".json")
            normal = root / ("p5squad494-" + "1" * 32 + ".json")
            with patch.object(squad.core, "LOCAL", root), patch.object(short, "prepare", return_value=self.saved) as create:
                for args in (["--prepare", normal], ["--assault", "--prepare", path], ["--submit", path]):
                    with self.assertRaises(SystemExit):
                        short.main(args)
                create.assert_not_called()
                short.main(["--prepare", path])
                with self.assertRaises(FileExistsError):
                    short.main(["--prepare", path])
                create.assert_called_once_with()
                short.main(["--verify", path])
                self.assertEqual(self.sent.call_count, 3)
