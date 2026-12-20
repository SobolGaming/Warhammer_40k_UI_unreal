"""Synthetic Normal Scout hit histories. No host, private files or credentials."""

import json
import runpy
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).resolve().parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_normal_hit494.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_normal_order494.py")))
A, B, SESSION = prior.A, prior.B, prior.SESSION
VARIABLE = "WH_P5NORMALHIT494_DISPOSABLE_SESSION"


def kept(viewer, groups, issued, faces, *, offered=1, successful=False, critical=False):
    skip, = (o for o in issued["options"] if o["option_id"] == "decline_stratagem_window")
    ids = dict(request_id=issued["request_id"], result_id=viewer + "-decline", decision_type="use_stratagem")
    result = dict(ids, actor_id=A, selected_option_id=skip["option_id"], payload=deepcopy(skip["payload"]))
    record = dict(record_id=viewer + "-record-keep", request=deepcopy(issued), result=result)
    ctx = issued["payload"]["stratagem_context"]
    declined = dict(ids, **prior.prior.TURN, player_id=A, trigger_kind="after_dice_roll",
                    timing_window_id=ctx["timing_window_id"])
    detail = dict(roll_state=deepcopy(ctx["trigger_payload"]["dice_roll_state"]), unmodified_roll=faces[0],
                  skipped=False, successful=successful, critical=critical, weapon_profile_id="core-bolt-rifle:standard",
                  selected_weapon_ability_ids=[], is_psychic_attack=False)
    step = dict(step="hit", sequence_id=viewer + "-sequence", pool_index=1, attack_index=0,
                attack_context_id=viewer + "-sequence:pool-002:attack-001", payload=detail)
    rows = [("decision_recorded", record), ("stratagem_window_declined", declined), ("attack_sequence_step", step)]
    if critical:
        rows.append(("attack_sequence_step", dict(deepcopy(step), step="critical_hit")))
    end, _ = prior.resolved(viewer, groups, faces, offered)
    # A new window and request point at an original die, without rolling again.
    window = ctx["timing_window_id"]
    request = json.loads(json.dumps(end["pending_decision"]).replace(window, window + "-second"))
    request["request_id"] = viewer + "-next-hit"
    end["pending_decision"] = request
    rows.append(("decision_requested", deepcopy(check.ow.decision(request))))
    events = [dict(event_id=f"{viewer}-kept-{i}", event_type=kind, payload=body)
              for i, (kind, body) in enumerate(rows)]
    return end, events


class NormalHitTests(prior.prior.prior.SnapCase):
    def setUp(self):
        self.base, self.stage, self.delta = {A: 90, B: 57}, 0, {}
        self.views, self.events = {}, {}
        for viewer in (A, B):
            views, decline = prior.prior.setup_views(viewer)
            groups, declaration = prior.prior.history(viewer, views[-1])
            self.views[viewer] = [*views, groups]
            self.events[viewer] = [[], decline, [{}], [{}], declaration]
        self.enterContext(patch.object(check.os, "environ", {VARIABLE: SESSION}))
        self.enterContext(patch.object(check.use, "prepare", side_effect=self.opening))
        self.projections = self.enterContext(patch.object(check.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(check.core, "request", side_effect=self.read))
        self.sent = self.enterContext(patch.object(check.ow, "command", side_effect=self.advance))

    def opening(self):
        baseline = {p: check.use.before_use(SESSION, p)[0] for p in (A, B)}
        return dict(session_id=SESSION, version="49.4.0", build=check.ow.BUILD, baseline=baseline)

    def advance(self, *args, **kwargs):
        self.assertLess(self.stage, 5, "unexpected answer to A's hit offer")
        self.stage += 1
        if self.stage == 5:
            # The new interval includes the declaration from the same cursor.
            for viewer in (A, B):
                self.events[viewer][4] = []

    def scenario(self, faces=(2, 3), *, first_anchor=0):
        self.faces = faces
        for viewer in (A, B):
            groups, declaration = self.views[viewer][4], self.events[viewer][4]
            end, suffix = prior.resolved(viewer, groups, faces, first_anchor)
            self.views[viewer].append(end)
            self.events[viewer].append([*deepcopy(declaration), *suffix])

    def prepare(self):
        saved, faces = check.prepare()
        self.assertEqual(faces, self.faces)
        self.assertEqual(self.sent.call_count, 5)
        self.assertEqual(self.sent.call_args, call(
            SESSION, A, 107, dict(submission_kind="finite_option", option_id=A + "-weapon-group-1"),
            A + "-groups", prefix="p5normalhit494-"))
        self.assertNotIn("roll_id", json.dumps(saved))
        self.assertNotIn("weapon_instance_id", json.dumps(saved))
        self.projections.reset_mock()
        self.reads.reset_mock()
        return json.loads(json.dumps(saved))

    def answer(self, **kwargs):
        for viewer in (A, B):
            events = self.events[viewer][5]
            end, suffix = kept(viewer, self.views[viewer][4], events[-1]["payload"], self.faces, **kwargs)
            events.extend(suffix)
            self.views[viewer][5] = end

    def test_a_selects_by_position_once_then_only_client_keeps_first_die(self):
        self.scenario()
        # Put A's intended group last and keep the synthetic offer, projection
        # and eventual record consistent. B has separate option identities.
        request = self.views[A][4]["pending_decision"]
        request["options"].reverse()
        request["payload"]["group_ids"].reverse()
        request["interaction"]["constraints"]["candidate_option_ids"] = request["payload"]["group_ids"][:]
        for event in (self.events[A][4][-1], self.events[A][5][-5]):
            event["payload"] = deepcopy(check.ow.decision(request))
        self.events[A][5][-4]["payload"]["request"] = deepcopy(check.ow.decision(request))
        saved = self.prepare()
        self.answer()
        self.assertEqual(check.verify(saved), (2, 3))
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.assertEqual(self.sent.call_count, 5)

    def test_stale_a_offer_never_submitted(self):
        self.scenario()
        original = check.order.prepare

        def stale():
            saved = original()
            self.views[A][4]["pending_decision"]["options"].reverse()
            return saved

        with patch.object(check.order, "prepare", side_effect=stale), self.assertRaises(SystemExit):
            check.prepare()
        self.assertEqual(self.sent.call_count, 4)

    def test_wrong_a_rifle_rejected_after_one_submission(self):
        self.scenario()
        record = self.events[A][5][-4]["payload"]
        other = record["request"]["options"][1]
        record["result"].update(selected_option_id=other["option_id"], payload=other["payload"])
        with self.assertRaises(SystemExit):
            check.prepare()
        self.assertEqual(self.sent.call_count, 5)

    def test_equal_faces_cannot_swap_first_anchor_during_preparation(self):
        self.scenario((3, 3), first_anchor=1)
        with self.assertRaises(SystemExit):
            check.prepare()
        self.assertEqual(self.sent.call_count, 5)

    def test_equal_faces_cannot_reuse_first_die_for_next_window(self):
        self.scenario((4, 4))
        saved = self.prepare()
        self.answer(successful=True)
        self.assertEqual(check.verify(saved), (4, 4))
        events = self.events[B][5]
        end, suffix = kept(B, self.views[B][4], events[-5]["payload"], self.faces, offered=0, successful=True)
        self.views[B][5], events[-4:] = end, suffix
        with self.assertRaises(SystemExit):
            check.verify(saved)

    def test_critical_hit_must_repeat_the_kept_attack(self):
        self.scenario((6, 1))
        saved = self.prepare()
        self.answer(successful=True, critical=True)
        self.assertEqual(check.verify(saved), (6, 1))
        events = self.events[A][5]
        with patch.dict(events[-2]["payload"], attack_index=1), self.assertRaises(SystemExit):
            check.verify(saved)
        del events[-2]
        with self.assertRaises(SystemExit):
            check.verify(saved)

    def test_wrong_actor_option_decline_window_or_attack(self):
        self.scenario()
        saved = self.prepare()
        self.answer()
        events = self.events[A][5]
        record, declined, hit, asked = (e["payload"] for e in events[-4:])
        wrong = record["request"]["options"][0]
        for obj, change in ((record["request"], dict(request_id="foreign")),
                            (record["result"], dict(selected_option_id=wrong["option_id"], payload=wrong["payload"])),
                            (record["result"], dict(actor_id=B)), (record["result"], dict(payload={})),
                            (declined, dict(timing_window_id="stale")), (declined, dict(result_id="other")),
                            (hit, dict(pool_index=0)), (hit, dict(attack_index=1)), (hit, dict(attack_index=False)),
                            (hit["payload"]["roll_state"], dict(rerolls=[{}])), (hit["payload"], dict(successful=True)),
                            (events[-1], dict(event_id=events[0]["event_id"])), (asked, dict(request_id="other"))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                check.verify(saved)

    def test_extra_mutation_changed_history_points_or_models_fail(self):
        self.scenario()
        saved = self.prepare()
        with self.assertRaises(SystemExit):
            check.verify(saved)
        self.answer()
        events, view = self.events[B][5], self.views[B][5]
        models = view["battlefield_view"]["authoritative"]["models_by_id"]
        for obj, change in ((events[0], dict(event_id="changed")), (self.delta, dict(has_more=True)),
                            (view["public_command_point_ledgers"][0], dict(command_points=0)),
                            (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                            (models[prior.prior.SCOUTS[B][0]], dict(state="destroyed"))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                check.verify(saved)
        for kind in ("decision_recorded", "dice_rolled", "command_points_spent"):
            self.events[B][5] = [*events, dict(event_type=kind, event_id="extra")]
            with self.subTest(kind=kind), self.assertRaises(SystemExit):
                check.verify(saved)
        self.assertEqual(self.sent.call_count, 5)

    def test_wrong_session_build_or_swapped_viewers_fail_before_reads(self):
        self.scenario()
        saved = self.prepare()
        for change in (dict(session_id="session-p5owuse494-" + "b" * 32), dict(version="49.3.0"), dict(build="wrong"),
                       dict(baseline={A: saved["baseline"][B], B: saved["baseline"][A]})):
            with self.subTest(keys=list(change)), self.assertRaises(SystemExit):
                check.verify(dict(saved, **change))
        self.projections.assert_not_called()
        self.reads.assert_not_called()
