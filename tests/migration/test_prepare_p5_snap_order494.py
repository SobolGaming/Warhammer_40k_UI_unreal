"""Synthetic first Overwatch group histories. No transport, host or credentials."""

import importlib.util
import json
import runpy
import unittest
from contextlib import nullcontext
from copy import deepcopy
from io import StringIO
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("prepare_p5_snap_order494", Path(__file__).with_name("prepare_p5_snap_order494.py"))
order = importlib.util.module_from_spec(spec)
spec.loader.exec_module(order)
prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p5_snap494.py"))))
A, B, GAME, SESSION = prior.A, prior.B, prior.GAME, prior.SESSION
SHOOTER, TARGET, SCOUTS = prior.SHOOTER, prior.TARGET, prior.SCOUTS
GROUP, REROLL = "select_attack_weapon_group", "use_stratagem"
ORDER, ALLOCATE = "select_allocation_order", "select_damage_allocation_model"
RIFLE = "core-bolt-rifle:standard"


def rolled(viewer, kind, index, total):
    actor = A if kind == "save.armour" else B
    spec = dict(actor_id=actor, roll_type="attack_sequence." + kind, expression=dict(quantity=1, sides=6, modifier=0),
                reroll_forbidden_rule_ids=["core:snap-shooting"] if kind == "hit" else [])
    die = dict(spec=spec, roll_id=f"{viewer}-{kind}-{index}", source="rng", total=total, values=[total])
    return dict(original_result=die, current_total=total, current_values=[total], rerolls=[], result_override=None)


def defender_request(viewer, kind, context, groups, allocation, save, anchor):
    if kind == REROLL:
        roll = save["original_result"]
        target = dict(roll_id=roll["roll_id"], roll_type="attack_sequence.save.armour", affected_unit_instance_id=TARGET)
        trigger = dict(target, source_phase="shooting", dice_roll_state=save)
        key = viewer + "-window"
        ctx = dict(player_id=A, trigger_kind="after_dice_roll", trigger_payload=trigger, timing_window_id=key)
        actions = [dict(action_kind="pass", action_id="decline_stratagem_window"),
                   dict(action_kind="reroll", action_id=viewer + "-reroll", controller_id=A, target_ids=[TARGET],
                        source_id="core:command-reroll", target_spec=target, payload=dict(roll_state=save),
                        cost=[dict(amount=1, resource="cp")])]
        window = dict(window_id=key, anchor_event_ids=[anchor], eligible_player_ids=[A], legal_actions=actions)
        body = dict(submission_family="opportunity_window", stratagem_context=ctx, opportunity_window=window,
                    opportunity_window_id=key)
        options = [dict(option_id=a["action_id"], payload=dict(submission_kind=a["action_kind"])) for a in actions]
    elif kind == ORDER:
        body = dict(selection_kind="allocation_group_order", allocation_groups=groups, allocation_context=allocation,
                    attack_context=dict(context, attack_context_id=viewer + "-grouped", attack_index=0), attack_contexts=[context])
        options = [dict(option_id=f"{viewer}-order-{n}", payload=dict(submission_kind=kind, ordered_groups=rows,
                                                                      ordered_group_ids=[g["group_id"] for g in rows]))
                   for n, rows in enumerate((groups, groups[::-1]))]
    else:
        body = dict(selection_kind="damage_allocation_model", allocation_context=allocation, allocation_group=groups[0],
                    legal_model_ids=SCOUTS[A][:], attack_context=context,
                    save_die=dict(attack_context=context, roll_state=save, value=save["current_total"]))
        options = [dict(option_id=m, label=m, payload=dict(submission_kind=kind, selected_model_id=m)) for m in SCOUTS[A]]
    interaction = {REROLL: "opportunity_window", ORDER: "ordered_sequencing", ALLOCATE: "entity_selection"}[kind]
    ui = dict(submission_kind="finite", interaction_kind=interaction,
              constraints=dict(candidate_option_ids=[o["option_id"] for o in options]))
    return dict(request_id=viewer + "-defend", decision_type=kind, actor_id=A, is_parameterized=False,
                schema_version="decision-request-view-v6-viewer-identities", payload=body, options=options, interaction=ui)


def resolved(viewer, start, volley, outcome="miss", last="miss"):
    events = []

    def emit(kind, payload):
        events.append(dict(event_type=kind, payload=deepcopy(payload), event_id=f"{viewer}-order-{len(events)}"))

    issued = order.ow.decision(start["pending_decision"])
    # The rifle at (1, 17) is last in the synthetic four-rifle declaration
    # and first in a pair or trio. The offered lists differ across viewers.
    pool = 3 if len(issued["options"]) == 4 else 0
    chosen, = (o for o in issued["options"] if o["option_id"] == f"{viewer}-weapon-group-{pool}")
    result = dict(request_id=viewer + "-group", actor_id=B, decision_type=GROUP, selected_option_id=chosen["option_id"],
                  result_id=viewer + "-group-result", payload=chosen["payload"])
    record = dict(record_id=viewer + "-selection", request=issued, result=result)
    emit("decision_recorded", record)
    resume = dict(volley[-1]["payload"], decision_record=record)
    phase = "movement"
    request = resolve_pool(viewer, events, emit, outcome, pool, 0)
    if request is None:
        request = deepcopy(start["pending_decision"])
        request["request_id"] = viewer + "-next-group"
        request["options"] = [o for o in request["options"][::-1] if o["option_id"] != chosen["option_id"]]
        sync_ids(request)
        choice = order.ow.decision(request)
        emit("decision_requested", choice)
        if len(request["options"]) == 1:
            option, = request["options"]
            auto = dict(result, request_id=request["request_id"], result_id=viewer + "-last-result",
                        selected_option_id=option["option_id"], payload=option["payload"])
            emit("decision_recorded", dict(record_id=viewer + "-automatic", request=choice, result=auto))
            emit("attack_sequence_auto_selection_recorded", {k: auto[k] for k in (
                "request_id", "result_id", "decision_type", "selected_option_id")})
            request = resolve_pool(viewer, events, emit, last, 1, 1)
            if request is None:
                phase = "shooting"
                del resume["next_request_id"]
                attack = dict(sequence_id=viewer + "-sequence", attacker_player_id=B, attacking_unit_instance_id=SHOOTER)
                request = prior.shooting(viewer, emit, attack, resume)
    if phase == "movement":
        emit("reaction_window_continued", dict(resume, next_request_id=request["request_id"]))
    return dict(deepcopy(start), current_battle_phase=phase, pending_decision=deepcopy(request),
                projection_state_hash="e" * 64), events


def resolve_pool(viewer, events, emit, outcome, pool, shooter):
    base = dict(sequence_id=viewer + "-sequence", pool_index=pool)
    key = viewer + "-last" if shooter else viewer
    hit = outcome != "miss"
    wound = outcome in (ORDER, REROLL, ALLOCATE)
    rolls = [rolled(key, "hit", 0, 2), rolled(key, "hit", 1, 6 if hit else 4)]
    for roll in rolls:
        emit("dice_rolled", roll["original_result"])
    for i, roll in enumerate(rolls):
        passed = hit and i == 1
        payload = dict(weapon_profile_id=RIFLE, unmodified_roll=roll["current_total"], minimum_unmodified_success=6,
                       skipped=False, successful=passed, critical=passed, roll_state=roll)
        step = dict(base, attack_index=i, attack_context_id=f"{key}-attack-{i}", step="hit", payload=payload)
        emit("attack_sequence_step", step)
        if passed:
            emit("attack_sequence_step", dict(step, step="critical_hit"))
    if hit:
        roll = rolled(key, "wound", 1, 6 if wound else 1)
        emit("dice_rolled", roll["original_result"])
        payload = dict(weapon_profile_id=RIFLE, unmodified_roll=roll["current_total"], skipped=False,
                       successful=wound, critical=wound, roll_state=roll)
        emit("attack_sequence_step", dict(step, step="wound", payload=payload))
        if wound:
            emit("attack_sequence_step", dict(step, step="critical_wound", payload=payload))
    if not wound:
        emit("attack_sequence_models_attacked", dict(game_id=GAME, active_player_id=A, phase="movement", battle_round=1,
                                                     sequence_id=base["sequence_id"], attack_phase="shooting",
                                                     attacking_unit_instance_id=SHOOTER, model_instance_ids=[SCOUTS[B][shooter]]))
        return None
    else:
        context = dict(base, attack_context_id=key + "-attack-1", attack_index=1, attacker_player_id=B,
                       defender_player_id=A, attacker_model_instance_id=SCOUTS[B][shooter], attacking_unit_instance_id=SHOOTER,
                       weapon_instance_id=f"{viewer}-copy-{shooter}", target_unit_instance_id=TARGET, weapon_profile_id=RIFLE)
        allocation = dict(target_unit_instance_id=TARGET, alive_model_ids=SCOUTS[A][:])
        split = (SCOUTS[A][:2], SCOUTS[A][2:]) if outcome == ORDER else (SCOUTS[A][:],)
        groups = [dict(group_id=f"{viewer}-allocation-{i}", model_ids=ids, target_unit_instance_id=TARGET)
                  for i, ids in enumerate(split)]
        evidence = dict(allocation_context=allocation, allocation_groups=groups, attack_context_ids=[key + "-attack-1"],
                        forced=outcome != ORDER, grouped_save_before_allocation=True)
        allocate = dict(base, attack_index=0, attack_context_id=viewer + "-grouped", step="allocate", payload=evidence)
        save = rolled(key, "save.armour", 1, 2)
        if outcome != ORDER:
            emit("attack_sequence_step", allocate)
            emit("dice_rolled", save["original_result"])
        request = defender_request(viewer, outcome, context, groups, allocation, save, events[-1]["event_id"])
        emit("decision_requested", order.ow.decision(request))
        if outcome == ORDER:
            emit("attack_sequence_step", allocate)
        return request


def sync_ids(request):
    ids = [o["option_id"] for o in request["options"]]
    request["payload"]["group_ids"] = ids
    request["interaction"]["constraints"]["candidate_option_ids"] = ids[:]


class OrderCase(unittest.TestCase):
    # Same synthetic viewer delta checks and independently increasing revisions
    # as the existing two-player volley fixtures, with one additional stage.
    projection = prior.SnapCase.projection
    read = prior.SnapCase.read
    count, copies = 4, (4, 1, 3, 0)
    variable = "WH_P5ORDER494_DISPOSABLE_SESSION"

    def setUp(self):
        self.base, self.stage = {A: 88, B: 61}, 0
        self.views, self.events, self.delta = {}, {}, {}
        for viewer in (A, B):
            before, view, activation = prior.matrix(viewer, grouped=True)
            start, volley = prior.history(viewer, view, activation, grouped=True, copies=self.copies)
            end, events = resolved(viewer, start, volley)
            self.views[viewer] = [before, view, start, end]
            self.events[viewer] = [[], activation, volley, events]
        self.enterContext(patch.dict(order.os.environ, {self.variable: SESSION}))
        self.enterContext(patch.object(order.snap.use, "start", return_value=SESSION))
        self.projections = self.enterContext(patch.object(order.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(order.core, "request", side_effect=self.read))
        self.sent = self.enterContext(patch.object(order.ow, "command", side_effect=self.submit))
        self.saved = json.loads(json.dumps(order.prepare(count=self.count)))
        self.assertEqual(self.stage, 2)
        self.stage = 3
        self.reads.reset_mock()
        self.projections.reset_mock()

    def submit(self, *args, **kwargs):
        self.assertIn(self.stage, (0, 1), "only activation and volley may be sent")
        self.stage += 1

    def change_outcome(self, outcome, viewers=(A, B), *, last="miss"):
        for viewer in viewers:
            self.views[viewer][3], self.events[viewer][3] = resolved(
                viewer, self.views[viewer][2], self.events[viewer][2], outcome, last)


class OrderTests(OrderCase):
    def test_preparation_declares_in_b_order_and_verification_only_reads(self):
        order.verify(self.saved)
        self.assertEqual(self.sent.call_count, 2)
        activate, declare = self.sent.call_args_list
        self.assertEqual(activate.args[:3], (SESSION, B, 61))
        self.assertEqual(declare.args[:3], (SESSION, B, 70))
        self.assertEqual(declare.args[4], B + "-declare")
        self.assertEqual(declare.kwargs, dict(prefix="p5order494-"))
        body = self.events[B][2][0]["payload"]["result"]["payload"]
        self.assertEqual(declare.args[3], dict(submission_kind="parameterized_payload", payload=body))
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        for viewer, row in self.saved["baseline"].items():
            self.assertEqual(row["request"], viewer + "-group")
            self.assertEqual(row["revision"], self.base[viewer] + 16)
        self.assertNotIn("weapon_instance_id", json.dumps(self.saved))

    def test_stale_b_projection_blocks_declaration(self):
        self.stage = 0
        self.sent.reset_mock()

        def stale(session, viewer):
            revision, view = self.projection(session, viewer)
            if self.stage == 1 and viewer == B and self.projections.call_count == 5:
                revision += 1
            return revision, view

        self.projections.side_effect = stale
        with self.assertRaisesRegex(SystemExit, "stale declaration"):
            order.prepare()
        self.sent.assert_called_once()

    def test_declaration_requires_verified_four_pools_from_each_viewer(self):
        for viewer in (A, B):
            self.stage = 0
            self.sent.reset_mock()
            pool = self.events[viewer][2][1]["payload"]["attack_pools"][3]
            with patch.dict(pool, attacks=1), self.assertRaises(SystemExit):
                order.prepare()
            self.assertEqual(self.sent.call_count, 2)

    def test_failed_wound_or_defender_interrupt_stays_unanswered(self):
        for outcome in ("failed wound", REROLL, ALLOCATE, ORDER):
            with self.subTest(outcome=outcome):
                self.change_outcome(outcome)
                order.verify(self.saved)
                self.assertEqual(self.sent.call_count, 2)

    def test_wrong_session_profile_viewer_and_receipt_are_rejected_before_reads(self):
        for change in (dict(session_id="session-p5order494-" + "a" * 32), dict(version="49.3.0"), dict(build="other"),
                       dict(baseline={A: self.saved["baseline"][B], B: self.saved["baseline"][A]})):
            with self.subTest(change=list(change)), self.assertRaises(SystemExit):
                order.verify(dict(self.saved, **change))
        with patch.dict(order.os.environ, WH_P5ORDER494_DISPOSABLE_SESSION="other"), self.assertRaises(SystemExit):
            order.verify(self.saved)
        with patch.dict(self.saved["baseline"][B], descriptor="other"), self.assertRaises(SystemExit):
            order.verify(self.saved)
        self.reads.assert_not_called()
        self.projections.assert_not_called()

    def test_invalid_paths_and_modes_are_not_echoed(self):
        name = "p5order494-" + "a" * 32 + ".json"
        for mode, path in (("--prepare", name), ("--verify", order.core.ROOT / name),
                           ("--verify", order.core.LOCAL / name.replace("p5order", "p5volley")),
                           ("--verify-group", order.core.LOCAL / name)):
            with self.subTest(mode=mode), self.assertRaises(SystemExit) as error:
                order.main([mode, str(path)])
            self.assertNotIn(str(path), str(error.exception))
        self.projections.assert_not_called()

    def test_reject_wrong_group_even_with_matching_result_or_reaction(self):
        for viewer in (A, B):
            events = self.events[viewer][3]
            record = events[0]["payload"]
            other = record["request"]["options"][0]
            self.assertNotEqual(record["result"]["selected_option_id"], other["option_id"])
            record["result"].update(selected_option_id=other["option_id"], payload=deepcopy(other["payload"]))
            events[-1]["payload"]["decision_record"] = deepcopy(record)
            with self.assertRaisesRegex(SystemExit, "wrong rifle"):
                order.verify(self.saved)
            self.change_outcome("miss")

    def test_reject_wrong_record_dice_context_and_completion(self):
        events = self.events[B][3]
        record, first, second, hit, other, done, asked, continued = (e["payload"] for e in events)
        for obj, change in ((record["request"], dict(request_id=A + "-group")), (record["result"], dict(actor_id=A)),
                            (record["result"], dict(payload={})), (first["spec"], dict(actor_id=A)),
                            (first["spec"], dict(reroll_forbidden_rule_ids=[])), (first, dict(total=True)),
                            (second, dict(roll_id=first["roll_id"])), (other, dict(attack_index=0)),
                            (other, dict(attack_context_id=hit["attack_context_id"])), (hit, dict(pool_index=0)),
                            (hit, dict(pool_index=True)), (hit, dict(sequence_id=A + "-sequence")),
                            (hit["payload"], dict(weapon_profile_id="other")), (hit["payload"], dict(successful=0)),
                            (hit["payload"]["roll_state"], dict(original_result=second)),
                            (done, dict(model_instance_ids=[SCOUTS[B][1]])), (done, dict(attack_phase="movement")),
                            (asked, dict(request_id=A + "-next-group")), (continued, dict(reaction_window={})),
                            (continued, dict(decision_record={})), (continued, dict(next_request_id="other"))):
            with self.subTest(change=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                order.verify(self.saved)

    def test_no_extra_answer_spend_roll_duplicate_or_missing_event(self):
        events = self.events[A][3]
        changes = [events[:i] + events[i + 1:] for i in range(len(events))]
        changes.append(events[:3] + [events[4], events[3]] + events[5:])
        for kind in ("decision_recorded", "command_points_spent", "attack_sequence_auto_selection_recorded",
                     "dice_rolled", "attack_sequence_completed", "decision_requested"):
            extra = dict(event_id="extra", event_type=kind, payload={})
            changes.extend((events + [extra], events[:5] + [extra] + events[5:]))
        for replacement in changes:
            self.events[A][3] = replacement
            with self.subTest(types=[e["event_type"] for e in replacement]), self.assertRaises(SystemExit):
                order.verify(self.saved)
        self.assertEqual(self.sent.call_count, 2)

    def test_no_repeated_omitted_or_changed_remaining_option_even_if_view_matches_history(self):
        request = self.views[B][3]["pending_decision"]
        options = request["options"]
        chosen, = (o for o in self.views[B][2]["pending_decision"]["options"]
                   if o["option_id"] == B + "-weapon-group-3")
        for rows in (options[:2], options[:2] + [chosen], options[:2] + options[:1], options + [chosen],
                     options[:2] + [dict(options[2], label="changed")]):
            changed = dict(deepcopy(request), options=deepcopy(rows))
            sync_ids(changed)
            with self.subTest(size=len(rows)), patch.dict(self.views[B][3], pending_decision=changed), \
                    patch.dict(self.events[B][3][-2], payload=order.ow.decision(changed)), self.assertRaises(SystemExit):
                order.verify(self.saved)

    def test_reject_drifted_snapshot_delta_or_balance(self):
        view = self.views[A][3]
        for obj, change in ((view, dict(viewer_player_id=B)), (view, dict(current_battle_phase="shooting")),
                            (view, dict(public_command_point_ledgers=[])), (view, dict(public_stratagem_use_records=[])),
                            (view, dict(public_victory_point_ledgers=[])), (view["battlefield_view"]["authoritative"], dict(models_by_id={})),
                            (view["pending_decision"]["interaction"], dict(submission_kind="parameterized")),
                            (self.delta, dict(has_more=True)), (self.delta, dict(resync_required=True))):
            with self.subTest(change=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                order.verify(self.saved)

    def test_both_histories_must_agree_on_the_outcome(self):
        self.change_outcome(REROLL, (A,))
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            order.verify(self.saved)
        self.change_outcome("miss")
        events = self.events[B][3]
        die = events[1]["payload"]
        die.update(total=5, values=[5])
        detail = events[3]["payload"]["payload"]
        detail.update(unmodified_roll=5)
        detail["roll_state"].update(original_result=deepcopy(die), current_total=5, current_values=[5])
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            order.verify(self.saved)

    def test_only_a_matching_defender_interruption_is_accepted(self):
        for kind in (ORDER, REROLL, ALLOCATE):
            self.change_outcome(kind)
            request = self.views[B][3]["pending_decision"]
            asked, = (e for e in self.events[B][3] if e["event_type"] == "decision_requested")
            changed = deepcopy(request)
            payload = changed["payload"]
            if kind == REROLL:
                payload["stratagem_context"]["trigger_payload"]["affected_unit_instance_id"] = SHOOTER
            elif kind == ORDER:
                payload["attack_context"]["pool_index"] = 0
            else:
                payload["save_die"]["roll_state"]["original_result"]["roll_id"] = "unrelated"
            for replacement in (changed, dict(request, actor_id=B), dict(request, decision_type="other")):
                with self.subTest(kind=kind), patch.dict(self.views[B][3], pending_decision=replacement), \
                        patch.dict(asked, payload=order.ow.decision(replacement)), self.assertRaises(SystemExit):
                    order.verify(self.saved)

    def test_models_in_the_defender_groups_must_agree_even_when_counts_match(self):
        self.change_outcome(ORDER)
        request = self.views[B][3]["pending_decision"]
        groups = request["payload"]["allocation_groups"]
        first, second = (g["model_ids"] for g in groups)
        first[0], second[0] = second[0], first[0]
        events = self.events[B][3]
        events[-3]["payload"] = deepcopy(order.ow.decision(request))
        events[-2]["payload"]["payload"]["allocation_groups"] = deepcopy(groups)
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            order.verify(self.saved)


class ShortOrderChecks:
    def verify(self):
        order.verify(self.saved, count=self.count)

    def test_declare_only_the_requested_bearers_then_verify_without_submitting(self):
        self.verify()
        activate, declare = self.sent.call_args_list
        self.assertEqual(activate.args[:3], (SESSION, B, 61))
        self.assertEqual(declare.args[:3], (SESSION, B, 70))
        self.assertEqual(declare.args[4], B + "-declare")
        self.assertEqual(declare.kwargs, dict(prefix=self.prefix))
        body = declare.args[3]["payload"]
        self.assertEqual(body, self.events[B][2][0]["payload"]["result"]["payload"])
        self.assertEqual([s["weapon_instance_id"] for s in body["declarations"]], [f"{B}-copy-{i}" for i in self.copies])
        self.assertEqual([call.args[0] for call in self.reads.call_args_list], [A, A, B, B])
        self.assertEqual(self.saved["rifles"], self.count)
        self.assertNotIn("weapon_instance_id", json.dumps(self.saved))

    def test_cli_pair_and_trio_receipts_stay_separate(self):
        stream = StringIO()
        local = SimpleNamespace()
        local.resolve = lambda: local
        path = SimpleNamespace(name=self.prefix + "a" * 32 + ".json", parent=local, is_absolute=lambda: True,
                               is_file=lambda: True, read_bytes=lambda: stream.getvalue().encode(),
                               stat=lambda: SimpleNamespace(st_size=len(stream.getvalue())))
        path.resolve = lambda: path

        def create(mode, *, encoding):
            self.assertEqual((mode, encoding), ("x", "utf-8"))
            return nullcontext(stream)

        path.open = create
        self.enterContext(patch.object(order, "Path", return_value=path))
        self.enterContext(patch.object(order.core, "LOCAL", local))
        self.enterContext(patch.object(order.core, "TOKENS", {A: "FAKE_A", B: "FAKE_B", order.core.ADMIN: "FAKE_ADMIN"}))
        self.enterContext(patch.object(order.os, "environ", {"FAKE_A": "a", "FAKE_B": "b", "FAKE_ADMIN": "c"}))
        output = self.enterContext(patch("builtins.print"))
        self.stage = 0
        self.sent.reset_mock()
        for other in ("", "-pair", "-trio"):
            if other != self.suffix:
                for operation in ("--prepare", "--verify"):
                    with self.assertRaisesRegex(SystemExit, "private receipt"):
                        order.main([operation + other, "private"])
        self.sent.assert_not_called()
        order.main(["--prepare" + self.suffix, "private"])
        self.assertEqual(json.loads(stream.getvalue()), self.saved)
        self.stage = 3
        order.main(["--verify" + self.suffix, "private"])
        self.assertEqual(self.sent.call_count, 2)
        self.assertTrue(output.call_args.args[0].startswith("PASS"))
        self.assertNotIn(SESSION, str(output.call_args_list))
        self.assertNotIn(path.name, str(output.call_args_list))

    def test_wrong_size_or_session_fails_before_reads(self):
        for count in {2, 3, 4} - {self.count}:
            with self.assertRaises(SystemExit):
                order.verify(self.saved, count=count)
        with patch.dict(order.os.environ, {self.variable: "other"}), self.assertRaises(SystemExit):
            self.verify()
        with patch.dict(self.saved, rifles=float(self.count)), self.assertRaises(SystemExit):
            self.verify()
        self.reads.assert_not_called()
        self.projections.assert_not_called()

    def test_declared_order_pool_and_offer_checked_for_each_viewer(self):
        for viewer in (A, B):
            volley = self.events[viewer][2]
            body = volley[0]["payload"]["result"]["payload"]
            accepted = volley[1]["payload"]
            request = self.views[viewer][2]["pending_decision"]
            signature = request["options"][0]["payload"]["gathered_group"]["signature"]
            for obj, change in ((body, dict(declarations=body["declarations"][::-1])),
                                (accepted, dict(attack_pools=accepted["attack_pools"][:-1])),
                                (signature, dict(target_visible_model_ids=[])),
                                (request["interaction"], dict(selected_entity_ids=[SHOOTER]))):
                self.stage = 0
                self.sent.reset_mock()
                with self.subTest(viewer=viewer, field=list(change)), patch.dict(obj, change), \
                        patch.dict(volley[5], payload=deepcopy(order.ow.decision(request))), self.assertRaises(SystemExit):
                    order.prepare(count=self.count)
                self.assertEqual(self.sent.call_count, 2)

    def test_first_interruption_stops_before_any_other_group(self):
        for outcome in (ORDER, REROLL, ALLOCATE):
            self.change_outcome(outcome)
            self.verify()
            self.assertEqual(self.sent.call_count, 2)
            self.events[A][3].append(dict(event_type="decision_recorded", payload={}, event_id="extra"))
            with self.assertRaises(SystemExit):
                self.verify()

    def test_no_changed_board_second_payment_or_other_selected_rifle(self):
        for viewer in (A, B):
            view = self.views[viewer][3]
            record = self.events[viewer][3][0]["payload"]
            other, = (o for o in record["request"]["options"] if o["option_id"] == viewer + "-weapon-group-1")
            for obj, change in ((view["battlefield_view"]["authoritative"], dict(models_by_id={})),
                                (view, dict(public_command_point_ledgers=[])), (view, dict(public_stratagem_use_records=[])),
                                (record["result"], dict(selected_option_id=other["option_id"], payload=other["payload"]))):
                with self.subTest(viewer=viewer, field=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify()


class TrioTests(ShortOrderChecks, OrderCase):
    count, copies = 3, (0, 1, 3)
    suffix, prefix, variable = "-trio", "p5trio494-", "WH_P5TRIO494_DISPOSABLE_SESSION"

    def test_only_two_unchanged_groups_may_remain_even_after_a_failed_wound(self):
        self.change_outcome("failed wound")
        self.verify()
        request = self.views[A][3]["pending_decision"]
        options = request["options"]
        self.assertEqual(len(options), 2)
        initial = self.views[A][2]["pending_decision"]
        chosen, = (o for o in initial["options"] if o["option_id"] == A + "-weapon-group-0")
        for rows in (options[:1], options + [chosen], [options[0], chosen], options[:1] * 2,
                     [options[0], dict(options[1], label="other")]):
            changed = dict(deepcopy(request), options=deepcopy(rows))
            sync_ids(changed)
            with patch.dict(self.views[A][3], pending_decision=changed), \
                    patch.dict(self.events[A][3][-2], payload=order.ow.decision(changed)), self.assertRaises(SystemExit):
                self.verify()
        with patch.dict(request["interaction"], proposal_kind="wrong"), self.assertRaises(SystemExit):
            self.verify()


class PairTests(ShortOrderChecks, OrderCase):
    count, copies = 2, (0, 1)
    suffix, prefix, variable = "-pair", "p5pair494-", "WH_P5PAIR494_DISPOSABLE_SESSION"

    def test_interruption_on_the_automatic_rifle_is_not_answered(self):
        for outcome in ("failed wound", ORDER, REROLL, ALLOCATE):
            self.change_outcome("failed wound", last=outcome)
            self.verify()
            self.assertEqual(self.sent.call_count, 2)
            events = self.events[B][3]
            auto, = (e["payload"] for e in events if e["event_type"] == "decision_recorded" and
                     e["payload"]["record_id"] == B + "-automatic")
            for event in events:
                if event["event_type"] in ("reaction_window_continued", "reaction_window_resolved", "reaction_parent_resumed"):
                    event["payload"]["decision_record"] = deepcopy(auto)
            with self.assertRaisesRegex(SystemExit, "unrelated reaction"):
                self.verify()

    def test_automatic_choice_must_be_the_exact_remaining_option_and_context(self):
        for viewer in (A, B):
            events = self.events[viewer][3]
            user = events[0]["payload"]
            asked, recorded, proof = (e["payload"] for e in events[6:9])
            selected = next(o for o in user["request"]["options"] if o["option_id"] == viewer + "-weapon-group-0")
            for option in (selected, dict(asked["options"][0], label="wrong")):
                choice = dict(asked, options=[option], payload=dict(asked["payload"], group_ids=[option["option_id"]]))
                result = dict(recorded["result"], selected_option_id=option["option_id"], payload=option["payload"])
                with patch.dict(events[6], payload=choice), patch.dict(recorded, request=choice, result=result), \
                        patch.dict(proof, selected_option_id=option["option_id"]), self.assertRaises(SystemExit):
                    self.verify()
            changed = dict(asked, payload=dict(asked["payload"], phase="movement"))
            with patch.dict(events[6], payload=changed), patch.dict(recorded, request=changed), self.assertRaises(SystemExit):
                self.verify()

    def test_automatic_ids_cannot_reuse_a_previous_or_pending_choice(self):
        events = self.events[A][3]
        user = events[0]["payload"]
        asked, recorded, proof = (e["payload"] for e in events[6:9])
        for request_id in (user["request"]["request_id"], self.saved["baseline"][A]["request"],
                           self.views[A][3]["pending_decision"]["request_id"], ""):
            with patch.dict(asked, request_id=request_id), patch.dict(recorded["request"], request_id=request_id), \
                    patch.dict(recorded["result"], request_id=request_id), patch.dict(proof, request_id=request_id), \
                    self.assertRaises(SystemExit):
                self.verify()
        for result_id in (user["result"]["result_id"], ""):
            with patch.dict(recorded["result"], result_id=result_id), patch.dict(proof, result_id=result_id), \
                    self.assertRaises(SystemExit):
                self.verify()
        with patch.dict(recorded, record_id=user["record_id"]), self.assertRaises(SystemExit):
            self.verify()

    def test_each_event_and_only_one_automatic_selection_is_required(self):
        events = self.events[A][3]
        changes = [events[:i] + events[i + 1:] for i in range(len(events))]
        changes.extend((events[:7] + [events[8], events[7]] + events[9:], events[:6] + events[9:]))
        for kind in ("decision_recorded", "attack_sequence_auto_selection_recorded", "command_points_spent",
                     "dice_rolled", "reaction_window_continued"):
            extra = dict(event_id="extra", event_type=kind, payload={})
            changes.extend((events[:9] + [extra] + events[9:], events + [extra]))
        for changed in changes:
            self.events[A][3] = changed
            with self.subTest(types=[e["event_type"] for e in changed]), self.assertRaises(SystemExit):
                self.verify()

    def test_automatic_evidence_original_pool_and_shooting_transition_are_bound(self):
        events = self.events[B][3]
        auto, proof, first, second, hit, other, done, finished, closed, resume, resumed, movement, transition, opened, \
            resolved, asked = (e["payload"] for e in events[7:])
        for obj, change in ((auto["result"], dict(payload={})), (auto["result"], dict(actor_id=A)),
                            (proof, dict(selected_option_id="other")), (proof, dict(result_id="other")),
                            (first, dict(roll_id=events[1]["payload"]["roll_id"])), (second["spec"], dict(actor_id=A)),
                            (hit, dict(pool_index=0)), (hit, dict(pool_index=True)), (other, dict(sequence_id="wrong")),
                            (hit, dict(attack_context_id=events[3]["payload"]["attack_context_id"])),
                            (done, dict(model_instance_ids=[SCOUTS[B][0]])), (done, dict(attack_phase="movement")),
                            (finished, dict(attacker_player_id=A)), (closed, dict(source_rule_id="other")),
                            (resume, dict(reaction_window={})), (resumed, dict(decision_record={})),
                            (movement["timing_window"], dict(phase="shooting")), (transition, dict(next_phase="charge")),
                            (opened["timing_window"], dict(phase="movement")), (resolved, dict(timing_window={})),
                            (asked, dict(request_id=A + "-next"))):
            with self.subTest(field=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                self.verify()

    def test_both_players_must_agree_about_the_second_pool(self):
        self.change_outcome("miss", viewers=(B,), last=ORDER)
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            self.verify()
        self.change_outcome("miss", viewers=(B,), last="failed wound")
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            self.verify()


if __name__ == "__main__":
    unittest.main()
