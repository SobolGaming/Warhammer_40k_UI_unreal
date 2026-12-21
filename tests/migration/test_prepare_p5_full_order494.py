"""Synthetic five-group Normal Scout histories. No live host, credentials or sessions."""

import importlib.util
import json
import runpy
from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("prepare_p5_full_order494", here / "prepare_p5_full_order494.py")
full = importlib.util.module_from_spec(spec)
spec.loader.exec_module(full)
formation = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_full_squad494.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_normal_order494.py")))
order, squad = full.order, full.squad
A, B, SESSION, SCOUTS = formation.A, formation.B, formation.SESSION, formation.SCOUTS
COPIES = (4, 1, 2, 0, 3)  # A's issued order. B's inventory uses a different order.
PREFIX = "p5fullorder494-"
VARIABLE = "WH_P5FULLORDER494_DISPOSABLE_SESSION"


def five_groups(viewer):
    views, events = formation.full_views(viewer)
    proposal = views[3]["pending_proposal"]
    candidates = {c["weapon_instance_id"]: c for c in proposal["target_candidates"]}
    declaration = events[4]
    body = declaration[0]["payload"]["result"]["payload"]
    accepted = declaration[1]["payload"]
    request = views[4]["pending_decision"]
    # Extend the two-rifle fixture using the same literal profile and signature.
    shots, pools, options = [], [], []
    for index, copy in enumerate(COPIES):
        key = f"{viewer}-copy-{copy}"
        model = SCOUTS[A][copy]
        candidate = candidates[key]
        shot = dict(body["declarations"][0], weapon_instance_id=key, attacker_model_instance_id=model)
        fields = {k: candidate[k] for k in ("target_visible_model_ids", "target_in_range_model_ids", "targeting_rule_ids")}
        pool = dict(accepted["attack_pools"][0], **fields, weapon_instance_id=key, attacker_model_instance_id=model,
                    weapon_selection_context=candidate["weapon_ability_selection_context"])
        option = deepcopy(request["options"][0])
        option["option_id"] = option["label"] = f"{viewer}-group-{index}"
        group = option["payload"]["gathered_group"]
        group.update(group_id=option["option_id"], pool_indices=[index])
        group["signature"].update(fields, attacker_model_instance_id=model)
        group["contributions"][0].update(pool_index=index, weapon_instance_id=key, attacker_model_instance_id=model)
        shots.append(shot)
        pools.append(pool)
        options.append(option)
    body["declarations"] = shots
    accepted["attack_pools"] = deepcopy(pools)
    # Pool 3 at (1, 39) appears first for A and second for B, as in the prior hit fixture.
    indices = (3, 4, 2, 0, 1) if viewer == A else (2, 3, 1, 4, 0)
    request["options"] = [options[i] for i in indices]
    ids = [o["option_id"] for o in request["options"]]
    request["payload"]["group_ids"] = ids
    request["interaction"]["constraints"]["candidate_option_ids"] = ids[:]
    declaration[-1]["payload"] = deepcopy(order.ow.decision(request))
    return views, events


def resolved(viewer, groups, faces=(2, 3), offered=0):
    # Shift the two-rifle fixture's hit and every nested reference from pool 2 to pool 4.
    result = prior.resolved(viewer, groups, faces, offered)
    return json.loads(json.dumps(result).replace("-sequence:pool-002:", "-sequence:pool-004:"))


class FullOrderTests(formation.prior.prior.SnapCase):
    def setUp(self):
        self.base, self.delta, self.stage = {A: 90, B: 57}, {}, 0
        self.views, self.events = {}, {}
        for viewer in (A, B):
            views, events = five_groups(viewer)
            end, suffix = resolved(viewer, views[4])
            self.views[viewer] = [*views, end]
            self.events[viewer] = [*events, [*deepcopy(events[4]), *suffix]]
        self.enterContext(patch.object(order.os, "environ", {VARIABLE: SESSION}))
        self.start = self.enterContext(patch.object(order.use, "prepare", side_effect=self.opening))
        self.projections = self.enterContext(patch.object(order.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(order.core, "request", side_effect=self.read))
        self.sent = self.enterContext(patch.object(order.ow, "command", side_effect=self.advance))

    def opening(self, *, layout):
        rows = {viewer: order.use.before_use(SESSION, viewer, layout=layout)[0] for viewer in (A, B)}
        return dict(session_id=SESSION, version="49.4.0", build=order.ow.BUILD, baseline=rows)

    def advance(self, *args, **kwargs):
        self.assertLess(self.stage, 4, "unexpected group choice or re-roll")
        self.stage += 1

    def prepare(self):
        saved = json.loads(json.dumps(full.prepare()))
        self.start.assert_called_once_with(layout="full")
        self.assertEqual(self.stage, 4)
        self.assertEqual(self.sent.call_count, 4)
        body = self.events[A][4][0]["payload"]["result"]["payload"]
        self.assertEqual(self.sent.call_args, call(SESSION, A, 101, dict(submission_kind="parameterized_payload",
                                                                        payload=body), A + "-declare", prefix=PREFIX))
        for field in ("weapon_instance_id", "private_rng_seed", "target_candidates", "gathered_group"):
            self.assertNotIn(field, json.dumps(saved))
        for viewer in (A, B):
            self.events[viewer][4] = []  # Read again from each pre-declaration cursor.
        self.stage = 5
        self.reads.reset_mock()
        self.projections.reset_mock()
        return saved

    def test_declare_all_five_once_and_read_both_histories_after_client_choice(self):
        saved = self.prepare()
        self.assertEqual(full.verify(saved), (2, 3))
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.assertEqual(self.sent.call_count, 4)
        self.assertEqual(self.sent.call_args_list[2], call(
            SESSION, A, 100, dict(submission_kind="finite_option", option_id="normal"), A + "-type", prefix=PREFIX))

    def test_wrong_layout_or_assault_stops_before_decline(self):
        for layout, mode in (("standard", "normal"), ("short", "normal"), ("full", "assault")):
            with self.subTest(layout=layout, mode=mode), self.assertRaises(SystemExit):
                squad.begin_shooting({}, PREFIX, mode, layout=layout, all_five=True)
        self.sent.assert_not_called()

    def test_stale_authority_or_ineligible_fifth_rifle_stops_before_declaration(self):
        original = squad.begin_shooting

        def stale(*args, **kwargs):
            saved = original(*args, **kwargs)
            saved["baseline"][A]["revision"] -= 1
            return saved

        with patch.object(squad, "begin_shooting", side_effect=stale), self.assertRaises(SystemExit):
            full.prepare()
        self.assertEqual(self.sent.call_count, 3)
        self.stage = 0
        self.sent.reset_mock()
        view = self.views[B][3]
        candidate = view["pending_proposal"]["target_candidates"][0]
        candidate.update(is_legal=False, shooting_types=[])
        view["pending_decision"]["payload"]["proposal_request"] = deepcopy(view["pending_proposal"])
        with self.assertRaises(SystemExit):
            full.prepare()
        self.assertEqual(self.sent.call_count, 3)

    def test_all_five_pools_and_issued_cover_required_without_retry(self):
        events = self.events[B][4]
        accepted = events[1]["payload"]
        pools = accepted["attack_pools"]
        shots = events[0]["payload"]["result"]["payload"]["declarations"]
        for obj, change in ((accepted, dict(attack_pools=pools[:-1])), (pools[4], dict(targeting_rule_ids=[])),
                            (pools[3], dict(targeting_rule_ids=["core-rules:benefit-of-cover"])),
                            (pools[2], dict(attacks=3)), (shots[4], dict(weapon_instance_id=A + "-copy-3"))):
            self.stage = 0
            self.sent.reset_mock()
            with self.subTest(field=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                full.prepare()
            self.assertEqual(self.sent.call_count, 4)

    def test_missing_duplicate_or_foreign_group_even_if_event_and_projection_agree(self):
        request = self.views[B][4]["pending_decision"]
        options = request["options"]
        group = options[3]["payload"]["gathered_group"]
        for obj, change in ((request, dict(options=options[:-1])), (group, dict(pool_indices=[3])),
                            (group, dict(pool_indices=[5])), (group, dict(pool_indices=[True])),
                            (group["signature"], dict(targeting_rule_ids=[])),
                            (group["contributions"][0], dict(weapon_instance_id=A + "-copy-3"))):
            self.stage = 0
            self.sent.reset_mock()
            with self.subTest(field=list(change)), patch.dict(obj, change):
                with patch.dict(self.events[B][4][-1], payload=order.ow.decision(request)), self.assertRaises(SystemExit):
                    full.prepare()
            self.assertEqual(self.sent.call_count, 4)

    def test_wrong_rifle_foreign_option_or_changed_offer(self):
        saved = self.prepare()
        events = self.events[B][-1]
        record = events[-4]["payload"]
        other = record["request"]["options"][0]
        for change in (dict(selected_option_id=other["option_id"], payload=other["payload"]),
                       dict(selected_option_id=A + "-group-3"), dict(payload=other["payload"]), dict(actor_id=B)):
            with self.subTest(field=list(change)), patch.dict(record["result"], change), self.assertRaises(SystemExit):
                full.verify(saved)
        with patch.dict(events[5]["payload"], options=record["request"]["options"][:-1]), self.assertRaises(SystemExit):
            full.verify(saved)

    def test_first_die_must_belong_to_chosen_pool_and_match_both_players(self):
        saved = self.prepare()
        spec = self.events[B][-1][-3]["payload"]["spec"]
        with patch.dict(spec, reason=spec["reason"].replace("pool-004", "pool-002")), self.assertRaises(SystemExit):
            full.verify(saved)
        for viewer in (A, B):
            end, suffix = resolved(viewer, self.views[viewer][4], (6, 6))
            self.views[viewer][-1], self.events[viewer][-1][-4:] = end, suffix
        self.assertEqual(full.verify(saved), (6, 6))
        for faces, offered in (((6, 6), 1), ((5, 6), 0), ((6, 5), 0)):
            end, suffix = resolved(B, self.views[B][4], faces, offered)
            self.views[B][-1], self.events[B][-1][-4:] = end, suffix
            with self.subTest(faces=faces, offered=offered), self.assertRaises(SystemExit):
                full.verify(saved)

    def test_changed_points_board_incomplete_delta_or_extra_answer(self):
        saved = self.prepare()
        view = self.views[B][-1]
        models = view["battlefield_view"]["authoritative"]["models_by_id"]
        for obj, change in ((view["public_command_point_ledgers"][0], dict(command_points=0)),
                            (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                            (models[SCOUTS[A][2]], dict(state="destroyed")), (self.delta, dict(has_more=True))):
            with self.subTest(field=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                full.verify(saved)
        self.events[B][-1].append(dict(event_type="decision_recorded"))
        with self.assertRaises(SystemExit):
            full.verify(saved)
        self.assertEqual(self.sent.call_count, 4)

    def test_receipt_bound_to_build_session_viewers_and_five_groups(self):
        saved = self.prepare()
        for change in (dict(version="49.3.0"), dict(build="wrong"), dict(session_id="session-p5owuse494-" + "b" * 32),
                       dict(baseline={A: saved["baseline"][B], B: saved["baseline"][A]})):
            with self.subTest(field=list(change)), self.assertRaises(SystemExit):
                full.verify(dict(saved, **change))
        self.projections.assert_not_called()
        self.reads.assert_not_called()
        with self.assertRaises(SystemExit):
            order.verify(saved)

    def test_private_receipt_name_modes_and_exclusive_creation(self):
        saved = self.prepare()
        env = {name: "synthetic" for name in order.core.TOKENS.values()}
        with TemporaryDirectory() as folder, patch.dict(order.os.environ, env), patch("builtins.print"):
            root = Path(folder).resolve()
            path = root / (PREFIX + "1" * 32 + ".json")
            other = root / ("p5normalorder494-" + "1" * 32 + ".json")
            with patch.object(order.core, "LOCAL", root), patch.object(full, "prepare", return_value=saved) as create:
                for args in (["--prepare", other], ["--assault", "--prepare", path], ["--submit", path]):
                    with self.assertRaises(SystemExit):
                        full.main(args)
                create.assert_not_called()
                full.main(["--prepare", path])
                with self.assertRaises(FileExistsError):
                    full.main(["--prepare", path])
                create.assert_called_once_with()
                full.main(["--verify", path])
                self.assertEqual(self.sent.call_count, 4)
