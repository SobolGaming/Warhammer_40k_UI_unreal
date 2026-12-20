"""Synthetic one-rifle histories. No host, real credentials or private sessions."""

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
spec = importlib.util.spec_from_file_location("prepare_p5_solo_scout494", here / "prepare_p5_solo_scout494.py")
solo = importlib.util.module_from_spec(spec)
spec.loader.exec_module(solo)
hits = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_second_hit494.py")))
normal, opening = hits.squad, hits.squad.prior.prior
squad, use = solo.squad, solo.use
A, B, SESSION, SCOUTS = normal.A, normal.B, normal.SESSION, normal.SCOUTS
POSITIONS = [(1, 40.8), (1, 42.6), (1, 44.4), (2.8, 42.6), (2.8, 44.4)]


def setup_views(viewer):
    views, decline = normal.setup_views(viewer)
    for view in views:
        rows = view["battlefield_view"]["authoritative"]["models_by_id"]
        for model, (x, y) in zip(SCOUTS[A], POSITIONS, strict=True):
            rows[model]["pose"]["position"].update(x_inches=x, y_inches=y)
    current = views[-1]
    proposal = current["pending_proposal"]
    # Weapon and candidate order differ. Only the first physical model fires.
    for candidate in proposal["target_candidates"]:
        if candidate["weapon_instance_id"] == viewer + "-copy-0":
            candidate["target_in_range_model_ids"] = SCOUTS[B][:2]
        else:
            candidate.update(is_legal=False, violation_code="out_of_range", shooting_types=[], targeting_rule_ids=[],
                             observer_model_id=None, line_of_sight_witness=None,
                             target_visible_model_ids=[], target_in_range_model_ids=[])
    current["pending_decision"]["payload"]["proposal_request"] = deepcopy(proposal)
    return views, decline


def history(viewer, view, revision, *, faces=(2, 3), offered=0):
    groups, events = normal.history(viewer, view)
    # The two-rifle fixture lists copy 0 second. Remove the other shot
    # independently of the verifier and retain only pool zero for copy 0.
    events[0]["payload"]["result"]["payload"]["declarations"].pop(0)
    events[1]["payload"]["attack_pools"].pop(0)
    issued = events[-1]["payload"]
    option, = (o for o in issued["options"] if o["payload"]["gathered_group"]["pool_indices"] == [1])
    key = "attack-group:" + ("a" if viewer == A else "b") * 16
    option.update(option_id=key, label=key)
    group = option["payload"]["gathered_group"]
    group.update(pool_indices=[0], group_id=key)
    group["contributions"][0]["pool_index"] = 0
    issued.update(options=[option])
    issued["payload"].update(group_ids=[key])
    ids = dict(request_id=issued["request_id"], decision_type="select_attack_weapon_group",
               result_id=viewer + "-auto-group", selected_option_id=key)
    result = dict(ids, actor_id=A, payload=option["payload"])
    record = dict(record_id=viewer + "-record-group", request=issued, result=result)
    rows = [("decision_recorded", record), ("attack_sequence_auto_selection_recorded", ids),
            *hits.new_rolls(viewer, "hit", (1, 2), faces)]
    events.extend(dict(event_type=k, event_id=f"{viewer}-auto-{i}", payload=deepcopy(v))
                  for i, (k, v) in enumerate(rows))
    groups["pending_decision"].update(decision_type="use_stratagem")
    end = hits.next_offer(viewer, groups, events, "hit", 2 - offered, revision)
    return end, events


class SoloMoveTests(unittest.TestCase):
    def test_solo_endpoints_are_bound_to_the_five_starts(self):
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
            self.assertEqual(use.start(solo=True), SESSION)
        self.assertEqual(commands.call_count, 20)
        move, = (c.args[3]["payload"] for c in commands.call_args_list
                 if c.args[3].get("payload", {}).get("proposal_kind") == "normal_move")
        paths = move["witness"]["model_paths"]
        starts = [(1, 43), (1, 44.8), (1, 46.6), (2.8, 43), (2.8, 44.8)]
        self.assertEqual(len(paths), 5)
        self.assertEqual({path["model_id"]: path["poses"] for path in paths},
                         {model: [use.pose(*start, 0), use.pose(*end, 0)]
                          for model, start, end in zip(SCOUTS[A], starts, POSITIONS, strict=True)})
        self.assertEqual(use.positions(B, True, solo=True), use.positions(B, False))

    def test_mixed_moves_block_before_creation(self):
        with patch.object(use.core, "request") as create:
            for other in ("short", "advance"):
                with self.subTest(other=other), self.assertRaises(SystemExit):
                    use.start(solo=True, **{other: True})
            create.assert_not_called()


class SoloScoutTests(normal.prior.SnapCase):
    def setUp(self):
        self.base, self.stage, self.delta = {A: 90, B: 57}, 0, {}
        self.views, self.events, self.revisions = {}, {}, {}
        for viewer in (A, B):
            views, decline = setup_views(viewer)
            self.revisions[viewer] = self.base[viewer] + len(decline) + 2
            end, events = history(viewer, views[-1], self.revisions[viewer])
            self.views[viewer] = [*views, end]
            self.events[viewer] = [[], decline, [{}], [{}], events]
        self.enterContext(patch.object(squad.os, "environ", {solo.VARIABLE: SESSION}))
        self.setup_game = self.enterContext(patch.object(use, "prepare", side_effect=self.opening))
        self.projections = self.enterContext(patch.object(squad.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(squad.core, "request", side_effect=self.read))
        self.sent = self.enterContext(patch.object(squad.ow, "command", side_effect=self.advance))
        self.saved = json.loads(json.dumps(solo.prepare()))
        self.assertEqual(self.stage, 3)
        self.stage = 4
        self.reads.reset_mock()
        self.projections.reset_mock()

    def opening(self, *, solo):
        rows = {viewer: use.before_use(SESSION, viewer, solo=solo)[0] for viewer in (A, B)}
        return dict(session_id=SESSION, version="49.4.0", build=squad.ow.BUILD, baseline=rows)

    def advance(self, *args, **kwargs):
        self.assertLess(self.stage, 3, "unexpected declaration, group selection or hit answer")
        self.stage += 1

    def reject(self, obj, **change):
        with self.subTest(field=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
            solo.verify(self.saved)

    def test_preparation_stops_at_declaration_and_verification_reads_both_histories(self):
        self.assertEqual(solo.verify(self.saved), (2, 3))
        self.setup_game.assert_called_once_with(solo=True)
        decline = dict(submission_kind="parameterized_payload", payload=dict(submission_kind="decline_stratagem_window"))
        self.assertEqual(self.sent.call_args_list, [
            call(SESSION, B, 57, decline, B + "-offer", prefix=solo.PREFIX),
            call(SESSION, A, 99, dict(submission_kind="finite_option", option_id=normal.UNIT), A + "-next", prefix=solo.PREFIX),
            call(SESSION, A, 100, dict(submission_kind="finite_option", option_id="normal"), A + "-type", prefix=solo.PREFIX),
        ])
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        for field in ("weapon_instance_id", "roll_id", "private_rng_seed"):
            self.assertNotIn(field, json.dumps(self.saved))

    def test_verify_only_one_eligible_bearer_and_four_unavailable(self):
        view = self.views[A][3]
        self.assertEqual(set(squad.inventory(view, solo=True)), {(1, 40.8)})
        candidates = view["pending_proposal"]["target_candidates"]
        for row in candidates:
            proposals = ([dict(target_in_range_model_ids=SCOUTS[B][:4]), dict(target_visible_model_ids=SCOUTS[B][:3]),
                          dict(targeting_rule_ids=["core-rules:benefit-of-cover"]), dict(observer_model_id=SCOUTS[A][1])]
                         if row["is_legal"] else [dict(is_legal=True), dict(violation_code="not_visible"),
                                                  dict(shooting_types=["normal"]), dict(target_in_range_model_ids=SCOUTS[B][:1])])
            for change in proposals:
                with patch.dict(row, change), self.assertRaises(SystemExit):
                    squad.inventory(view, solo=True)
        for kwargs in ({}, dict(short=True), dict(solo=True, shooting_type="assault")):
            with self.assertRaises(SystemExit):
                squad.inventory(view, **kwargs)

    def test_wrong_receipt_rejected_before_reads(self):
        for change in (dict(version="49.3.0"), dict(build="wrong"), dict(session_id="session-p5owuse494-" + "b" * 32),
                       dict(baseline={A: self.saved["baseline"][B], B: self.saved["baseline"][A]})):
            with self.assertRaises(SystemExit):
                solo.verify(dict(self.saved, **change))
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_wrong_copy_hold_fire_or_extra_pool(self):
        for viewer in (A, B):
            record, accepted = (e["payload"] for e in self.events[viewer][-1][:2])
            body = record["result"]["payload"]
            shot, = body["declarations"]
            pool, = accepted["attack_pools"]
            self.reject(body, declarations=[])
            self.reject(body, declarations=[shot, shot])
            self.reject(shot, weapon_instance_id=viewer + "-copy-3")
            self.reject(accepted, attack_pools=[pool, pool])
            self.reject(pool, attacks=True)
            self.reject(pool, target_visible_model_ids=SCOUTS[B][:3])

    def test_automatic_target_and_group_are_required(self):
        for viewer in (A, B):
            events = self.events[viewer][-1]
            for first in (2, 5):
                choice, record, proof = (e["payload"] for e in events[first:first + 3])
                self.reject(choice, actor_id=B)
                self.reject(record["result"], selected_option_id="foreign")
                self.reject(proof, request_id=viewer + "-declare")
                self.reject(events[first + 2], event_type="decision_requested")
            self.reject(events[-1], event_type="decision_recorded")
            self.reject(events[4], event_id=events[7]["event_id"])

    def test_tampered_group_even_if_repeated_in_record_and_result(self):
        events = self.events[B][-1]
        request = events[5]["payload"]
        record = events[6]["payload"]
        value = request["options"][0]["payload"]
        group = value["gathered_group"]
        for obj, change in ((group, dict(pool_indices=[False])), (group, dict(total_attacks=1)),
                            (group["signature"], dict(shooting_type="snap")),
                            (group["contributions"][0], dict(weapon_instance_id=A + "-copy-0")),
                            (value, dict(sequence_id="unrelated"))):
            with patch.dict(obj, change), patch.dict(record, request=request):
                self.reject(record["result"], payload=value)

    def test_same_faces_require_the_first_roll_and_shared_public_result(self):
        for viewer in (A, B):
            self.views[viewer][-1], self.events[viewer][-1] = history(
                viewer, self.views[viewer][3], self.revisions[viewer], faces=(6, 6))
        self.assertEqual(solo.verify(self.saved), (6, 6))
        for faces, anchor in (((6, 6), 1), ((5, 6), 0), ((6, 5), 0)):
            self.views[B][-1], self.events[B][-1] = history(B, self.views[B][3], self.revisions[B], faces=faces, offered=anchor)
            with self.subTest(faces=faces, anchor=anchor), self.assertRaises(SystemExit):
                solo.verify(self.saved)

    def test_roll_pool_index_reason_and_window_boundary(self):
        events = self.events[A][-1]
        second = events[-2]["payload"]
        self.reject(second, roll_id=events[-3]["payload"]["roll_id"])
        self.reject(second, values=[True], total=True)
        self.reject(second["spec"], reason=second["spec"]["reason"].replace("pool-001", "pool-002"))
        hits.bind_window(self.views[A][-1], events, self.revisions[A] + 1, "-bad")
        with self.assertRaises(SystemExit):
            solo.verify(self.saved)

    def test_unchanged_points_models_and_complete_events(self):
        end = self.views[B][-1]
        rows = end["battlefield_view"]["authoritative"]["models_by_id"]
        self.reject(rows[SCOUTS[A][4]]["pose"]["position"], y_inches=42.6)
        self.reject(end["public_command_point_ledgers"][1], command_points=0)
        self.reject(end["public_victory_point_ledgers"][0], victory_points=1)
        self.reject(self.delta, has_more=True)
        self.events[B][-1].append(dict(event_type="decision_recorded"))
        with self.assertRaises(SystemExit):
            solo.verify(self.saved)

    def test_exclusive_receipt_and_correct_mode(self):
        env = {name: "synthetic" for name in squad.core.TOKENS.values()}
        with TemporaryDirectory() as folder, patch.dict(squad.os.environ, env), patch("builtins.print"):
            root = Path(folder).resolve()
            path = root / ("p5soloscout494-" + "1" * 32 + ".json")
            other = root / ("p5shortsquad494-" + "1" * 32 + ".json")
            with patch.object(squad.core, "LOCAL", root), patch.object(solo, "prepare", return_value=self.saved) as create:
                for args in (["--prepare", other], ["--submit", path], ["--assault", "--prepare", path]):
                    with self.assertRaises(SystemExit):
                        solo.main(args)
                create.assert_not_called()
                solo.main(["--prepare", path])
                with self.assertRaises(FileExistsError):
                    solo.main(["--prepare", path])
                create.assert_called_once_with()
                solo.main(["--verify", path])
                self.assertEqual(self.sent.call_count, 3)
