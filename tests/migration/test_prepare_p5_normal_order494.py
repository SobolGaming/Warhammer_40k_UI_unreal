"""Synthetic two-rifle histories. No host, real credentials or private files."""

import importlib.util
import json
import runpy
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("prepare_p5_normal_order494", here / "prepare_p5_normal_order494.py")
order = importlib.util.module_from_spec(spec)
spec.loader.exec_module(order)
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_normal_squad494.py")))
armour = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_snap_armour494.py")))
A, B, SESSION = prior.A, prior.B, prior.SESSION
VARIABLE = "WH_P5NORMALORDER494_DISPOSABLE_SESSION"


def resolved(viewer, groups, faces=(2, 3), offered=0):
    # In this fixture (1, 39) contributes pool 1. It is shown first to A and
    # second to B, with distinct issued options, weapon IDs and record IDs.
    issued = groups["pending_decision"]
    selected = issued["options"][0 if viewer == A else 1]
    result = dict(request_id=issued["request_id"], actor_id=A, decision_type="select_attack_weapon_group",
                  result_id=viewer + "-choice", selected_option_id=selected["option_id"], payload=selected["payload"])
    record = dict(record_id=viewer + "-record-choice", request=order.ow.decision(issued), result=result)
    chosen = dict(event_type="decision_recorded", event_id=viewer + "-chosen", payload=deepcopy(record))
    dice = []
    for i, face in enumerate(faces, 1):
        reason = f"Hit roll for core-bolt-rifle:standard attack {viewer}-sequence:pool-002:attack-{i:03d}"
        spec = dict(actor_id=A, roll_type="attack_sequence.hit", expression=dict(quantity=1, sides=6, modifier=0),
                    reason=reason, reroll_forbidden_rule_ids=[])
        roll = dict(roll_id=f"{viewer}-roll-{i}", source="rng", spec=spec, values=[face], total=face)
        dice.append(dict(event_type="dice_rolled", event_id=f"{viewer}-die-{i}", payload=roll))
    end = deepcopy(groups)
    request = end["pending_decision"]
    request.update(request_id=viewer + "-hit-offer", decision_type="use_stratagem")
    asked = dict(event_type="decision_requested", event_id=viewer + "-hit-window")
    # Reuse the same A squad's two finite Command Re-roll actions. Change only
    # the triggering roll, reason and current phase in that synthetic request.
    armour.offer(viewer, end, [deepcopy(dice[offered]), asked, None], faces[offered])
    encoded = json.dumps(request).replace('"movement"', '"shooting"').replace(armour.ROLL, "attack_sequence.hit")
    end["pending_decision"] = json.loads(encoded.replace("synthetic save", dice[offered]["payload"]["spec"]["reason"]))
    asked["payload"] = deepcopy(order.ow.decision(end["pending_decision"]))
    return end, [chosen, *dice, asked]


class NormalOrderTests(prior.prior.SnapCase):
    def setUp(self):
        self.base, self.stage, self.delta = {A: 90, B: 57}, 0, {}
        self.views, self.events = {}, {}
        for viewer in (A, B):
            views, decline = prior.setup_views(viewer)
            groups, declaration = prior.history(viewer, views[-1])
            end, suffix = resolved(viewer, groups)
            self.views[viewer] = [*views, groups, end]
            self.events[viewer] = [[], decline, [{}], [{}], declaration, [*deepcopy(declaration), *suffix]]
        self.enterContext(patch.object(order.os, "environ", {VARIABLE: SESSION}))
        self.enterContext(patch.object(order.use, "prepare", side_effect=self.opening))
        self.projections = self.enterContext(patch.object(order.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(order.core, "request", side_effect=self.read))
        self.sent = self.enterContext(patch.object(order.ow, "command", side_effect=self.advance))

    def opening(self):
        baseline = {p: order.use.before_use(SESSION, p)[0] for p in (A, B)}
        return dict(session_id=SESSION, version="49.4.0", build=order.ow.BUILD, baseline=baseline)

    def advance(self, *args, **kwargs):
        self.assertLess(self.stage, 4, "unexpected group or re-roll answer")
        self.stage += 1

    def prepare(self):
        saved = json.loads(json.dumps(order.prepare()))
        self.assertEqual(self.stage, 4)
        self.assertEqual(self.sent.call_count, 4)
        self.assertEqual(self.sent.call_args, call(
            SESSION, A, 101, dict(submission_kind="parameterized_payload",
                                  payload=self.events[A][4][0]["payload"]["result"]["payload"]),
            A + "-declare", prefix="p5normalorder494-"))
        self.assertNotIn("weapon_instance_id", json.dumps(saved))
        # The second delta starts at the same pre-declaration cursor.
        for viewer in (A, B):
            self.events[viewer][4] = []
        self.stage = 5
        self.reads.reset_mock()
        self.projections.reset_mock()
        return saved

    def test_prepare_stops_at_groups_and_verify_only_reads_each_public_history(self):
        saved = self.prepare()
        self.assertEqual(order.verify(saved), (2, 3))
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.assertEqual(self.sent.call_count, 4)

    def test_stale_declaration_never_sent(self):
        original = order.squad.prepare

        def stale():
            saved = original()
            saved["baseline"][A]["revision"] -= 1
            return saved

        with patch.object(order.squad, "prepare", side_effect=stale), self.assertRaises(SystemExit):
            order.prepare()
        self.assertEqual(self.sent.call_count, 3)

    def test_prepare_rejects_extra_event_on_second_view_without_retry(self):
        self.events[B][4].append(dict(event_type="dice_rolled"))
        with self.assertRaises(SystemExit):
            order.prepare()
        self.assertEqual(self.sent.call_count, 4)

    def test_wrong_session_build_or_swapped_viewer_fails_before_read(self):
        saved = self.prepare()
        for change in (dict(session_id="session-p5owuse494-" + "b" * 32), dict(version="49.3.0"), dict(build="other"),
                       dict(baseline={A: saved["baseline"][B], B: saved["baseline"][A]})):
            with self.subTest(keys=list(change)), self.assertRaises(SystemExit):
                order.verify(dict(saved, **change))
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_wrong_rifle_foreign_alias_or_stale_request_fails(self):
        saved = self.prepare()
        record = self.events[B][-1][-4]["payload"]
        other = record["request"]["options"][0]
        foreign = self.events[A][-1][-4]["payload"]["result"]["selected_option_id"]
        for change in (dict(selected_option_id=other["option_id"], payload=other["payload"]),
                       dict(selected_option_id=foreign), dict(payload=other["payload"]), dict(actor_id=B),
                       dict(request_id=B + "-target"), dict(result_id=B + "-automatic")):
            with self.subTest(keys=list(change)), patch.dict(record["result"], change), self.assertRaises(SystemExit):
                order.verify(saved)

    def test_reject_changed_prefix_repeated_event_or_extra_answer(self):
        saved = self.prepare()
        events = self.events[A][-1]
        with patch.dict(events[1]["payload"], attack_pools=[]), self.assertRaises(SystemExit):
            order.verify(saved)
        with patch.dict(events[-2], event_id=events[1]["event_id"]), self.assertRaises(SystemExit):
            order.verify(saved)
        events.append(dict(event_type="decision_recorded"))
        with self.assertRaises(SystemExit):
            order.verify(saved)

    def test_reject_wrong_step_pool_actor_or_repeated_die(self):
        saved = self.prepare()
        events = self.events[B][-1]
        second = events[-2]["payload"]
        spec = second["spec"]
        reason = spec["reason"]
        for obj, change in ((second, dict(roll_id=events[-3]["payload"]["roll_id"])),
                            (second, dict(total=True, values=[True])), (second, dict(source="manual")),
                            (spec, dict(actor_id=B)), (spec, dict(reroll_forbidden_rule_ids=["core:snap-shooting"])),
                            (spec, dict(reason=reason.replace("pool-002", "pool-001"))),
                            (spec, dict(reason=reason.replace("attack-002", "attack-001")))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                order.verify(saved)

    def test_equal_faces_require_first_roll_identity_and_agreement_between_viewers(self):
        saved = self.prepare()
        for viewer in (A, B):
            end, suffix = resolved(viewer, self.views[viewer][4], (6, 6))
            self.views[viewer][-1], self.events[viewer][-1][-4:] = end, suffix
        self.assertEqual(order.verify(saved), (6, 6))
        for faces, offered in (((6, 6), 1), ((5, 6), 0), ((6, 5), 0)):
            end, suffix = resolved(B, self.views[B][4], faces, offered)
            self.views[B][-1], self.events[B][-1][-4:] = end, suffix
            with self.subTest(faces=faces, offered=offered), self.assertRaises(SystemExit):
                order.verify(saved)

    def test_reject_changed_cp_models_or_incomplete_history(self):
        saved = self.prepare()
        end = self.views[B][-1]
        models = end["battlefield_view"]["authoritative"]["models_by_id"]
        for obj, change in ((end["public_command_point_ledgers"][0], dict(command_points=0)),
                            (models[prior.SCOUTS[B][0]], dict(state="destroyed")),
                            (self.delta, dict(has_more=True))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                order.verify(saved)

    def test_reject_wrong_offer_even_when_event_and_projection_agree(self):
        saved = self.prepare()
        request = self.views[A][-1]["pending_decision"]
        payload = request["payload"]
        window = payload["opportunity_window"]
        trigger = payload["stratagem_context"]["trigger_payload"]
        paid = request["options"][0]["payload"]
        for obj, change in ((request, dict(actor_id=B)), (request["interaction"], dict(submission_kind="parameterized")),
                            (window, dict(anchor_event_ids=[A + "-die-2"])), (trigger, dict(affected_unit_instance_id=prior.TARGET)),
                            (trigger, dict(source_phase="movement")), (paid["opportunity_submission"], dict(revision=2)),
                            (paid["catalog_record"]["definition"], dict(eligible_roll_types=["save_roll"]))):
            with self.subTest(keys=list(change)), patch.dict(obj, change):
                with patch.dict(self.events[A][-1][-1], payload=order.ow.decision(request)), self.assertRaises(SystemExit):
                    order.verify(saved)
