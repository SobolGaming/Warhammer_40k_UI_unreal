"""49.5 two-view contract mutations at the return-fire boundaries of a complete volley."""

import io
import runpy
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

volley = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_return_volley495.py"))))
declared, probe, loop, end, first = volley.declared, volley.probe, volley.loop, volley.end, volley.first
A, B, GROUP, HIT = volley.A, volley.B, volley.GROUP, volley.HIT
SHOOTER, SCOUTS, DEEP, MEMBERS = volley.SHOOTER, volley.SCOUTS, declared.DEEP, volley.MEMBERS


class ReturnFireCheckpoints495(unittest.TestCase):
    get = volley.PairReturnVolley495.get
    setUp = volley.PairReturnVolley495.setUp

    def advance(self):
        self.assertEqual(self.calls, volley.READS * (self.index - self.start))
        self.index += 1
        self.assertLess(self.index, len(self.pages[A]))
        return ""

    def stage(self, checkpoint, *, deep=False, specs=(loop.LOSS, loop.EMPTY, loop.EMPTY),
              eligible=(0, 2, 3), **kwargs):
        # Run the real route once to validate the baseline and take a private
        # snapshot of the inputs just before this checkpoint consumes them.
        # Mutations below call the real checkpoint with independent state.
        volley.PairReturnVolley495.stage(self, deep, specs, eligible=eligible, alternatives=True, **kwargs)
        self.start = -1
        self.checkpoint = checkpoint
        self.inputs = None

        def observe(*args, **kwargs):
            self.assertIsNone(self.inputs)
            self.inputs = loop.clone_history((self.index, args, kwargs))
            return checkpoint(*args, **kwargs)

        mode = volley.DEEP_FIRST if deep else volley.SCOUT_FIRST
        with patch.dict(probe.verify_pair_return_volley.__globals__, {checkpoint.__name__: observe}):
            stop = volley.PairReturnVolley495.verify(self, mode)
        self.assertIsNotNone(self.inputs)
        return stop

    def verify(self):
        self.index, args, kwargs = loop.clone_history(self.inputs)
        self.start = self.index
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            try:
                result = self.checkpoint(*args, **kwargs)
            except SystemExit:
                expected = 12 if self.checkpoint is probe.return_checkpoints else self.start + 1
                self.assertEqual(self.index, expected)
                raise
        self.assertEqual(self.calls, volley.READS * (self.index - self.start))
        return result

    def reject_edits(self, viewer, changes):
        for i, (row, edit) in enumerate(changes):
            with self.subTest(viewer=viewer, case=i, field=list(edit)), patch.dict(row, edit), self.assertRaises(SystemExit):
                self.verify()

    def test_exclusions_and_public_sight_checked_before_confirmation(self):
        self.stage(probe.return_checkpoints)
        for viewer in (A, B):
            page = self.pages[viewer][12]
            proposal = page[2]["events"][2]["payload"]["payload"]["proposal_request"]
            rows = proposal["target_candidates"]
            legal = next(c for c in rows if c["target_unit_instance_id"] == SCOUTS and c["is_legal"])
            blocked, = [c for c in rows if c["violation_code"] == "not_visible"]
            distant = next(c for c in rows if c["violation_code"] == "out_of_range")
            deep = next(c for c in rows if c["target_unit_instance_id"] == DEEP and c["is_legal"])
            sight = legal["line_of_sight_witness"]
            compatibility = next(c["line_of_sight_witness"]["rng_compatibility_projection"] for c in rows
                                 if c["is_legal"] and "rng_compatibility_projection" in c["line_of_sight_witness"])
            for index, (row, change) in enumerate((
                (blocked, dict(line_of_sight_witness=None, observer_model_id=None)),
                (blocked, dict(violation_code="outside_detection_range", observer_model_id=None,
                               line_of_sight_witness=None)),
                (blocked["line_of_sight_witness"], dict(unit_visible=True)),
                (distant, dict(violation_code="not_visible", target_in_range_model_ids=end.loop.declare.UNITS[DEEP])),
                (sight, dict(context_fingerprint=blocked["line_of_sight_witness"]["context_fingerprint"])),
                (sight, dict(context_fingerprint="f" * 64)), (compatibility, dict(pairs=[])),
                (sight["model_records"][0]["evidence"], dict(model_visible=False)),
                (deep, dict(targeting_rule_ids=["core-rules:benefit-of-cover"])),
                (deep, dict(target_in_range_model_ids=end.loop.declare.UNITS[DEEP][:1])),
                (deep["weapon_ability_selection_context"], dict(target_profiles=[])),
            )):
                with self.subTest(viewer=viewer, case=index, field=list(change)), patch.dict(row, change):
                    declared.update_offer(page)
                    with self.assertRaises(SystemExit):
                        self.verify()
                    self.assertEqual(self.index, 12)
            declared.update_offer(page)

    def test_physical_identity_source_and_accepted_pools(self):
        self.stage(probe.return_declaration_checkpoint)
        for viewer, other in ((A, B), (B, A)):
            record, accepted = [e["payload"] for e in self.pages[viewer][13][2]["events"][:2]]
            request, result = record["request"], record["result"]
            foreign = self.pages[other][13][2]["events"][0]["payload"]
            body = result["payload"]
            shots, pools = body["declarations"], accepted["attack_pools"]
            history = accepted["ranged_attack_history_record"]
            type_result = self.pages[viewer][12][2]["events"][0]["payload"]["result"]
            excluded = f"weapon-instance:{first.BASE[viewer] + 1:064x}"
            self.reject_edits(viewer, [
                (record, dict(request=foreign["request"])), (request, dict(actor_id=A)),
                (result, dict(selected_option_id="hold")), (result, dict(actor_id=A)),
                (body, dict(proposal_request_id=foreign["request"]["request_id"])),
                (body, dict(visibility_cache_key="old")),
                (body, dict(source_decision_result_id=type_result["result_id"])),
                (body, dict(player_id=A)), (body, dict(declarations=[])), (body, dict(declarations=shots[:-1])),
                (body, dict(declarations=shots[::-1])), (body, dict(declarations=[shots[0], *shots[:-1]])),
                (shots[0], dict(target_unit_instance_id=DEEP)), (shots[1], dict(target_unit_instance_id=None)),
                (shots[2], dict(weapon_instance_id=excluded)), (shots[0], dict(shooting_type="snap")),
                (shots[0], dict(attacker_model_instance_id=shots[1]["attacker_model_instance_id"])),
                (accepted, dict(attack_pools=pools[::-1])), (accepted, dict(attack_pools=pools[1:])),
                (accepted, dict(weapons_without_attacks=[])), (accepted, dict(one_shot_weapon_use_records=[{}])),
                (history, dict(player_id=A)), (history, dict(request_id=foreign["request"]["request_id"])),
                (history, dict(result_id=body["source_decision_result_id"])), (pools[0], dict(targeting_rule_ids=[])),
                (pools[1], dict(attacks=True)), (pools[2], dict(attacks=1)),
                (pools[1], dict(target_visible_model_ids=[])),
                (pools[0], dict(target_in_range_model_ids=[])), (pools[0]["weapon_profile"], dict(profile_id="other")),
                (pools[1], dict(weapon_selection_context=pools[0]["weapon_selection_context"])),
                (pools[0], dict(target_unit_instance_id=DEEP)),
                (pools[0], dict(weapon_instance_id=shots[1]["weapon_instance_id"])),
            ])

    def test_automatic_target_evidence_and_group_request(self):
        self.stage(probe.return_declaration_checkpoint)
        for viewer in (A, B):
            meta, data, delta = self.pages[viewer][13]
            events = delta["events"]
            record, _, choice, auto, evidence, issued = [e["payload"] for e in events]
            result = auto["result"]
            view = data["projection"]
            pending = view["pending_decision"]
            self.reject_edits(viewer, [
                (choice, dict(actor_id=A)), (choice, dict(options=choice["options"] * 2)),
                (choice["payload"], dict(target_unit_instance_ids=[DEEP])), (choice["options"][0], dict(label=DEEP)),
                (auto, dict(record_id=record["record_id"])),
                (auto["request"], dict(request_id=record["request"]["request_id"])),
                (result, dict(actor_id=A)), (result, dict(selected_option_id="other")),
                (result, dict(result_id=record["result"]["result_id"])), (result["payload"], dict(sequence_id="other")),
                (evidence, dict(request_id=issued["request_id"])), (evidence, dict(selected_option_id="other")),
                (evidence, dict(decision_type=GROUP)), (issued, dict(request_id=choice["request_id"])),
                (events[4], dict(event_type="dice_rolled")), (events[5], dict(event_type="decision_recorded")),
                (pending, dict(decision_type="select_dice_reroll")),
                (pending, dict(decision_type="select_target_replacement")),
                (pending["interaction"], dict(selected_entity_ids=[SHOOTER])),
            ])
            for changed in (events[:-1], events + [dict(event_type="decision_recorded", payload={},
                                                        event_id="view-event-" + "f" * 64)]):
                page = end.finish(*deepcopy((meta, data, dict(delta, events=changed))))
                with self.subTest(viewer=viewer, size=len(changed)), \
                        patch.dict(self.pages, {viewer: [*self.pages[viewer][:13], page]}), \
                        self.assertRaisesRegex(SystemExit, "incomplete or stale history"):
                    self.verify()

    def test_group_signatures_and_contributions_must_bind_one_distinct_pool_each(self):
        self.stage(probe.return_declaration_checkpoint)
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][13]
            pending = data["projection"]["pending_decision"]
            issued = delta["events"][-1]
            options = pending["options"]
            selection = options[0]["payload"]
            group = selection["gathered_group"]
            signature, contribution = group["signature"], group["contributions"][0]
            duplicate = dict(options[1]["payload"]["gathered_group"], group_id=group["group_id"])
            for index, (row, change) in enumerate((
                (pending["payload"], dict(sequence_id="other")), (pending["payload"], dict(attacker_player_id=A)),
                (pending["payload"], dict(group_ids=[options[0]["option_id"]])),
                (selection, dict(gathered_group=duplicate)),
                (selection, dict(target_unit_instance_id=DEEP)), (group, dict(target_unit_instance_id=SHOOTER)),
                (group, dict(pool_indices=[True])), (group, dict(pool_indices=[3])), (group, dict(total_attacks=3)),
                (contribution, dict(pool_index=1)), (contribution, dict(attacks=1)),
                (contribution, dict(weapon_instance_id="other")), (contribution, dict(weapon_profile_id="other")),
                (signature, dict(target_visible_model_ids=[])), (signature, dict(targeting_rule_ids=["other"])),
                (signature, dict(target_in_range_model_ids=[])), (signature, dict(attacker_model_instance_id="other")),
            )):
                with self.subTest(viewer=viewer, case=index, field=list(change)), patch.dict(row, change), \
                        patch.dict(issued, payload=probe.fresh.decision(pending)), self.assertRaises(SystemExit):
                    self.verify()

    def test_group_binds_owner_display_order_even_when_pool_indices_differ(self):
        self.stage(probe.return_group_checkpoint)
        for viewer, history in self.pages.items():
            history[14] = declared.group_page(history, viewer, False, pool=1)
        with self.assertRaisesRegex(SystemExit, "unexpected finite answer"):
            self.verify()
        # Only B's order changes. Keep A's independently labelled offer intact.
        history = self.pages[B]
        _, data, delta = history[13]
        decision = data["projection"]["pending_decision"]
        options = decision["options"]
        options.insert(0, options.pop(1))
        decision["interaction"]["constraints"]["candidate_option_ids"] = [o["option_id"] for o in options]
        delta["events"][-1]["payload"] = deepcopy(probe.fresh.decision(decision))
        history[14] = declared.group_page(history, B, False, pool=1)
        _, (_, checkpoints, *_), _ = self.inputs
        with patch.dict(checkpoints[B][0], request=probe.fresh.decision(decision)):
            self.assertEqual(self.verify()["kind"], HIT)

    def test_bearer_pool_ordered_faces_and_equal_die_boundaries(self):
        self.stage(probe.return_group_checkpoint)
        for viewer, history in self.pages.items():
            history[14] = declared.group_page(history, viewer, False, faces=(3, 3))
        self.assertEqual(self.verify()["kind"], HIT)
        history = self.pages[A]
        for pool, faces in ((1, (3, 3)), (0, (4, 3)), (0, (3, 4))):
            page = declared.group_page(history, A, False, pool=pool, faces=faces)
            with self.subTest(pool=pool, faces=faces), patch.dict(self.pages, {A: history[:14] + [page]}), \
                    self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify()
        for viewer, history in self.pages.items():
            for anchor, boundary in ((1, 0), (0, -1), (0, 1)):
                page = declared.group_page(history, viewer, False, faces=(3, 3), anchor=anchor, boundary=boundary)
                with self.subTest(viewer=viewer, anchor=anchor, boundary=boundary), \
                        patch.dict(self.pages, {viewer: history[:14] + [page]}), \
                        self.assertRaisesRegex(SystemExit, "wrong Scout die"):
                    self.verify()

    def test_group_record_must_answer_the_exact_local_offer_once(self):
        self.stage(probe.return_group_checkpoint)
        for viewer, other in ((A, B), (B, A)):
            previous = self.pages[viewer][13][2]["events"][0]["payload"]
            foreign = self.pages[other][13][2]["events"][-1]["payload"]
            events = self.pages[viewer][14][2]["events"]
            record = events[0]["payload"]
            result = record["result"]
            payload = result["payload"]
            shot, = payload["gathered_group"]["contributions"]
            self.reject_edits(viewer, [
                (record, dict(request=foreign)), (record, dict(record_id=previous["record_id"])),
                (result, dict(result_id=previous["result"]["result_id"])), (result, dict(actor_id=A)),
                (result, dict(decision_type="select_resolve_target_unit")),
                (result, dict(request_id=foreign["request_id"])), (result, dict(selected_option_id="foreign")),
                (payload, dict(sequence_id="other")), (payload, dict(target_unit_instance_id=DEEP)),
                (shot, dict(weapon_instance_id="other")), (shot, dict(attacker_model_instance_id="other")),
                (shot, dict(pool_index=1)), (shot, dict(attacks=1)),
            ])

    def test_die_identity_origin_and_attack_ordinal(self):
        self.stage(probe.return_group_checkpoint)
        for viewer in (A, B):
            prior_die = self.pages[viewer][1][2]["events"][1]
            one, two = self.pages[viewer][14][2]["events"][1:3]
            for event, other in ((one, two), (two, one)):
                die = event["payload"]
                spec = die["spec"]
                for index, (row, change) in enumerate((
                    (event, dict(event_type="attack_sequence_step")), (event, dict(event_id=prior_die["event_id"])),
                    (event, dict(sequence_number=other["sequence_number"])),
                    (die, dict(roll_id=other["payload"]["roll_id"])),
                    (die, dict(roll_id=prior_die["payload"]["roll_id"])), (die, dict(source="manual")),
                    (die, dict(values=[True], total=True)), (die, dict(values=[7], total=7)),
                    (spec, dict(actor_id=A)), (spec, dict(roll_type="attack_sequence.wound")),
                    (spec, dict(reason=other["payload"]["spec"]["reason"])),
                    (spec, dict(reason=spec["reason"].replace("pool-001", "pool-002"))),
                    (spec["expression"], dict(quantity=2)), (spec["expression"], dict(sides=3)),
                )):
                    with self.subTest(viewer=viewer, die=event["sequence_number"], case=index, field=list(change)), \
                            patch.dict(row, change), self.assertRaises(SystemExit):
                        self.verify()

    def test_current_window_and_both_actions_bind_b_and_the_original_reroll_catalog(self):
        self.stage(probe.return_group_checkpoint)
        for viewer in (A, B):
            history = self.pages[viewer]
            earlier = history[1][2]["events"][3]["payload"]["payload"]
            old = earlier["opportunity_window"]
            overwatch = history[9][1]["projection"]["pending_proposal"]["catalog_record"]["record_id"]
            _, data, delta = history[14]
            pending = data["projection"]["pending_decision"]
            asked = delta["events"][-1]
            payload = pending["payload"]
            window = payload["opportunity_window"]
            timing = window["timing_window"]
            trigger = payload["stratagem_context"]["trigger_payload"]
            skip, use = sorted(pending["options"], key=lambda o: o["option_id"])
            paid = use["payload"]
            catalog = paid["catalog_record"]
            with patch.dict(asked["payload"], request_id=history[13][2]["events"][-1]["payload"]["request_id"]), \
                    self.assertRaisesRegex(SystemExit, "repeated viewer"):
                self.verify()
            for index, (row, change, reason) in enumerate((
                (window, dict(window_id=old["window_id"]), "repeated viewer"),
                (window, dict(state_hash=old["state_hash"]), "stale Scout window"),
                (payload, dict(legal_action_fingerprint=earlier["legal_action_fingerprint"]), "stale Scout window"),
                (catalog, dict(record_id=overwatch), "changed Scout Command Re-roll"),
                (catalog, dict(record_id="view-record-" + "f" * 64), "changed Scout Command Re-roll"),
                (catalog["definition"], dict(command_point_cost=0), "wrong Scout Command Re-roll"),
                (window, dict(acting_player_id=A), "wrong Scout die"),
                (window, dict(priority_order=[A]), "wrong Scout die"),
                (timing, dict(active_player_id=A), "wrong Scout die"),
                (trigger, dict(affected_unit_instance_id=SCOUTS), "wrong Scout die"),
                (trigger["dice_roll_state"], dict(current_total=5), "wrong Scout die"),
                (paid["target_binding"], dict(target_player_id=A), "Command Re-roll"),
                (paid["opportunity_submission"], dict(revision=2), "Command Re-roll"),
                (skip["payload"]["opportunity_submission"], dict(action={}), "decline option"),
            )):
                with self.subTest(viewer=viewer, case=index, field=list(change)), patch.dict(row, change), \
                        patch.dict(asked, payload=probe.fresh.decision(pending)), \
                        self.assertRaisesRegex(SystemExit, reason):
                    self.verify()

    def test_no_missing_reordered_or_extra_event_and_no_die_answer(self):
        self.stage(probe.return_group_checkpoint)
        for viewer in (A, B):
            *prefix, page = self.pages[viewer][:15]
            meta, data, delta = page
            events = delta["events"]
            changed = [events[:i] + events[i + 1:] for i in range(4)]
            changed.append([events[0], events[2], events[1], events[3]])
            for kind in ("decision_recorded", "stratagem_window_declined", "command_reroll_resolved",
                         "attack_sequence_step", "dice_rolled"):
                changed.append([*events, dict(event_id="view-event-" + "d" * 64, event_type=kind, payload={})])
            for index, variant in enumerate(changed):
                final = end.finish(*deepcopy((meta, data, dict(delta, events=variant))))
                with self.subTest(viewer=viewer, event_change=index), \
                        patch.dict(self.pages, {viewer: [*prefix, final]}), self.assertRaises(SystemExit):
                    self.verify()

    def test_viewer_progress_and_state_preservation(self):
        for step, checkpoint in ((13, probe.return_declaration_checkpoint), (14, probe.return_group_checkpoint),
                                 (15, probe.return_rifle_checkpoint)):
            with self.subTest(step=step):
                self.stage(checkpoint)
                for viewer, other in ((A, B), (B, A)):
                    self.check_view(viewer, other, step)

    def check_view(self, viewer, other, step):
        history = self.pages[viewer]
        meta, data, delta = history[step]
        view = data["projection"]
        pending = view["pending_decision"]
        cards = view["model_display_by_id"]
        models = view["battlefield_view"]["authoritative"]["models_by_id"]
        reserve, = [m for m in models if models[m]["state"] == "reserves"]
        wounded, = [m for m in end.MODELS if cards[m]["wounds_remaining"] == 1]
        removed, = [m for m in end.MODELS if cards[m]["wounds_remaining"] == 0]
        previous = history[step - 1][2]["events"][0]
        self.reject_edits(viewer, [
            (meta["visibility"], dict(player_id=other)), (delta, dict(has_more=True)),
            (delta, dict(supplied_cursor=self.pages[other][step - 1][0]["event_cursor"])),
            (meta["lifecycle_status"], dict(actor_id=A)), (view, dict(active_player_id=A)),
            (pending, dict(actor_id=A)), (pending, dict(is_parameterized=True)), (view, dict(pending_proposal={})),
            (pending["interaction"]["constraints"], dict(candidate_option_ids=[])),
            (view["battlefield_view"]["interaction"], dict(selected_or_acting_entity_ids=[SHOOTER])),
            (view, dict(public_stratagem_use_records=[{}])),
            (view["public_command_point_ledgers"][1], dict(command_points=1)),
            (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
            (view["public_secondary_mission_card_states"][0], dict(status="discarded")),
            (cards[wounded], dict(wounds_remaining=2)), (cards[removed], dict(wounds_remaining=1)),
            (models[wounded]["pose"]["position"], dict(x_inches=99)), (models[reserve], dict(state="placed")),
            (cards[loop.declare.UNITS[DEEP][0]], dict(wounds_remaining=1)),
        ])
        if step == 13:
            alias = history[0][2]["events"][-1]["payload"]["request_id"]
            with patch.dict(meta["lifecycle_status"], pending_request_id=alias), \
                    patch.dict(view["battlefield_view"]["interaction"], request_id=alias), \
                    patch.dict(pending, request_id=alias), patch.dict(delta["events"][-1]["payload"], request_id=alias), \
                    self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                self.verify()
            self.reject_edits(viewer, [
                (delta, dict(from_revision=0)), (delta["events"][0], dict(event_id=previous["event_id"])),
                (delta["events"][0]["payload"], dict(record_id=previous["payload"]["record_id"])),
                (view["public_command_point_ledgers"][0], dict(command_points=3)),
                (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
            ])
        if step == 14:
            self.reject_edits(viewer, [
                (pending, dict(decision_type="select_target_replacement")),
                (pending["payload"], dict(legal_action_fingerprint="e" * 64)),
            ])
        if step == 15:
            dead, = [m for m in MEMBERS if not cards[m]["wounds_remaining"]]
            self.reject_edits(viewer, [
                (cards[dead], dict(wounds_remaining=1)), (models[dead], dict(pose=models[wounded]["pose"])),
            ])
        alive = next(m for m in MEMBERS if cards[m]["wounds_remaining"] == 2)
        self.reject_edits(viewer, [(cards[alive], dict(wounds_remaining=1))])

    def test_free_declines_only_for_each_exact_local_die_anchor_catalog_and_window_boundary(self):
        self.stage(probe.return_rifle_checkpoint)
        for viewer, other in ((A, B), (B, A)):
            events = self.pages[viewer][15][2]["events"]
            declines = [e["payload"] for e in events if e["event_type"] == "decision_recorded"
                        and e["payload"]["result"]["decision_type"] == HIT]
            self.assertEqual([d["result"]["actor_id"] for d in declines], [B, B, B, B, A, A])
            original = self.pages[viewer][14][2]["events"]
            foreign = self.pages[other][14][2]["events"][-1]["payload"]
            self.reject_edits(viewer, [
                (declines[0], dict(request=foreign)),
                (declines[0]["result"], dict(request_id=foreign["request_id"])),
                (declines[0]["result"], dict(result_id=original[0]["payload"]["result"]["result_id"])),
                (events[1]["payload"], dict(timing_window_id=foreign["payload"]["opportunity_window_id"])),
                (declines[0], dict(record_id=original[0]["payload"]["record_id"])),
            ])
            for ordinal, record in enumerate(declines, 1):
                paid, = [o for o in record["request"]["options"] if o["option_id"] != probe.DECLINE]
                with self.subTest(decline=ordinal, actor=record["result"]["actor_id"]):
                    self.reject_edits(viewer, [
                        (record["result"], dict(selected_option_id=paid["option_id"], payload=paid["payload"])),
                    ])
            windows = [e["payload"] for e in events if e["event_type"] == "decision_requested"
                       and e["payload"]["decision_type"] == HIT]
            for i in (0, 1, 3):
                request = windows[i]
                body = request["payload"]
                window = body["opportunity_window"]
                trigger = body["stratagem_context"]["trigger_payload"]
                paid, = [o for o in request["options"] if o["option_id"] != probe.DECLINE]
                with self.subTest(window=i):
                    self.reject_edits(viewer, [
                        (request, dict(actor_id=A if i < 3 else B)),
                        (window, dict(anchor_event_ids=[original[1]["event_id"]])),
                        (window, dict(sequence_number=window["sequence_number"] - 1)),
                        (window, dict(state_hash=original[3]["payload"]["payload"]["opportunity_window"]["state_hash"])),
                        (window["timing_window"], dict(active_player_id=A)),
                        (trigger, dict(affected_unit_instance_id=SCOUTS if i < 3 else SHOOTER)),
                        (paid["payload"]["catalog_record"], dict(record_id="view-record-" + "f" * 64)),
                    ])

    def test_no_skipped_reordered_repeated_or_extra_events(self):
        self.stage(probe.return_rifle_checkpoint)
        for viewer in (A, B):
            meta, data, delta = self.pages[viewer][15]
            events = delta["events"]
            dice = [i for i, e in enumerate(events) if e["event_type"] == "dice_rolled"]
            changes = [events[1:], events[:-1], [*events, dict(event_type="decision_recorded", payload={},
                       event_id="view-event-" + "e" * 64)]]
            for index in (dice[1], dice[3]):
                # Move the second original die past the first opportunity.
                changes.append(events[:index] + [events[index + 1], events[index]] + events[index + 2:])
            for i, event in enumerate(events):
                if event["event_type"] in ("model_destroyed", end.last.DEPARTURE, "attack_sequence_models_attacked") \
                        or event["payload"].get("step") in ("critical_hit", "save", "damage"):
                    changes.append(events[:i] + events[i + 1:])
            for index, edited in enumerate(changes):
                page = end.finish(*deepcopy((meta, data, dict(delta, events=edited))))
                with self.subTest(viewer=viewer, event_change=index), \
                        patch.dict(self.pages, {viewer: [*self.pages[viewer][:15], page]}), self.assertRaises(SystemExit):
                    self.verify()
            self.reject_edits(viewer, [(events[dice[0]]["payload"], dict(roll_id=events[dice[-1]]["payload"]["roll_id"])),
                               (events[dice[1]]["payload"]["spec"], dict(actor_id=A)),
                               (events[dice[2]]["payload"]["spec"], dict(actor_id=B)),
                               (events[dice[3]]["payload"]["spec"], dict(reason="other"))])

    def test_allocation_and_issued_die_order(self):
        for spec, saves, order, choices in (
            (((loop.FAIL, loop.FAIL), (), ()), [], [], []),
            (((loop.MISS, loop.WOUND), (2,), (False,)), [(2, 2)], [2], [True]),
            (loop.HANDOFF, [(1, 5), (2, 2)], [2, 1], [True, False]),
            (((loop.WOUND, loop.WOUND), (3, 3), (True, False)), [(1, 3), (2, 3)], [1, 2], [True, True]),
            (loop.LOSS, [(1, 1), (2, 2)], [1, 2], [True, False]),
        ):
            with self.subTest(saves=saves):
                volley.PairReturnVolley495.stage(self, specs=(spec, loop.EMPTY))
                self.start = -1
                result = volley.PairReturnVolley495.verify(self)["volley"][0]
                self.assertEqual(result["saves"], saves)
                allocations = result["allocations"]
                self.assertEqual([item["outcome"][0] for item in allocations], order)
                self.assertEqual([item["chosen"] for item in allocations], choices)
                if len(choices) == 2 and not choices[1]:
                    self.assertEqual(allocations[0]["model"], allocations[1]["model"])
        for n in (0, 1):
            volley.PairReturnVolley495.stage(self, specs=(loop.PASS, loop.EMPTY), wrong_choice=(1, n))
            with self.subTest(ordinal=n), self.assertRaisesRegex(SystemExit, "unexpected finite answer"):
                volley.PairReturnVolley495.verify(self)

    def test_defender_and_save_binding(self):
        self.stage(probe.return_rifle_checkpoint)
        for viewer in (A, B):
            events = self.pages[viewer][15][2]["events"]
            request, = [e["payload"] for e in events if e["event_type"] == "decision_requested"
                        and e["payload"]["decision_type"] == probe.ALLOCATE_MODEL]
            body = request["payload"]
            save1, save2 = loop.prior.saves.wounds.steps(events, "save")
            self.reject_edits(viewer, [
                (request, dict(actor_id=B)), (body, dict(legal_model_ids=MEMBERS[:-1])),
                (body["attack_context"], dict(attacker_player_id=A)),
                (body["save_die"], dict(roll_state=save2["payload"]["roll_state"])),
                (body["allocation_context"], dict(wounded_model_ids=[MEMBERS[0]])),
                (body["allocation_group"], dict(role="character")),
                (save1, dict(attack_index=1)), (save2, dict(attack_index=0)),
                (save2["payload"], dict(allocated_model_id=MEMBERS[-1])),
            ])

    def test_armour_uses_issued_cover_and_success_even_for_the_same_face(self):
        spec = (loop.MISS, loop.WOUND), (3,), (True,)
        self.stage(probe.return_rifle_checkpoint, specs=(spec, loop.EMPTY, loop.EMPTY))
        for viewer in (A, B):
            events = self.pages[viewer][15][2]["events"]
            save = loop.prior.saves.wounds.steps(events, "save")[0]["payload"]
            damage = loop.prior.saves.wounds.steps(events, "damage")[0]["payload"]
            cover = dict(has_benefit=True, cover_effect="save_bonus")
            save["option"].update(target_number=3, cover_applied=True, cover_result=cover,
                                  source_rule_ids=["benefit_of_cover"])
            save.update(final_roll=3, save_options=[deepcopy(save["option"])])
            damage["saving_throw"].update(final_roll=3, option=deepcopy(save["option"]))
        allocation, = self.verify()["volley"][0]["allocations"]
        self.assertEqual(allocation["outcome"], (2, True, "armour_save", 3, 3, True))
        for viewer in (A, B):
            events = self.pages[viewer][15][2]["events"]
            save = loop.prior.saves.wounds.steps(events, "save")[0]["payload"]
            damage = loop.prior.saves.wounds.steps(events, "damage")[0]["payload"]
            with patch.dict(save["option"], cover_result=None), \
                    patch.dict(save["save_options"][0], cover_result=None), \
                    patch.dict(damage["saving_throw"]["option"], cover_result=None), \
                    self.assertRaisesRegex(SystemExit, "armour evidence"):
                self.verify()

    def test_core_damage_removal_and_primary_departure_must_match_a_and_the_original_bearer(self):
        self.stage(probe.return_rifle_checkpoint)
        for viewer in (A, B):
            events = self.pages[viewer][15][2]["events"]
            save = loop.prior.saves.wounds.steps(events, "save")[1]["payload"]
            damage = loop.prior.saves.wounds.steps(events, "damage")[1]["payload"]
            removal, = [e["payload"] for e in events if e["event_type"] == "model_destroyed"]
            departure, = [e["payload"]["primary_battlefield_departure_state"] for e in events
                          if e["event_type"] == end.last.DEPARTURE]
            self.reject_edits(viewer, [
                (save, dict(successful=True)), (save["option"], dict(cover_applied=True)),
                (damage, dict(saving_throw=None)), (damage["damage_application"], dict(target_unit_instance_id=SHOOTER)),
                (damage["damage_application"], dict(starting_wounds_remaining=2)),
                (damage["damage_application"], dict(destroyed=False)),
                (removal, dict(damage_event_id=events[0]["event_id"])), (removal, dict(destroying_player_id=A)),
                (removal, dict(attacking_model_instance_id=end.MODELS[-1])),
                (removal["destroyed_model_placement"], dict(player_id=B)),
                (removal["destroyed_model_placement"]["pose"]["position"], dict(x=99)),
                (removal["removal_record"], dict(source_event_id=events[0]["event_id"])),
                (departure, dict(removed_model_instance_ids=[end.MODELS[-1]])),
                (departure, dict(owner_player_id=B)), (departure, dict(departed_component_unit_instance_ids=[SCOUTS])),
                (departure, dict(source_id=departure["occurrence_id"])),
                (events[-2]["payload"], dict(model_instance_ids=[end.MODELS[-1]])),
            ])

    def test_remaining_groups_are_original_and_only_a_sole_rifle_is_automatic(self):
        self.stage(probe.return_rifle_checkpoint)
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][15]
            pending = data["projection"]["pending_decision"]
            group = pending["options"][0]["payload"]["gathered_group"]
            selected = self.pages[viewer][14][2]["events"][0]["payload"]["result"]
            with patch.dict(delta["events"][-1], payload=probe.fresh.decision(pending)):
                self.reject_edits(viewer, [
                    (group, dict(pool_indices=[0])), (group, dict(target_unit_instance_id=DEEP)),
                    (group["signature"], dict(target_visible_model_ids=[])),
                    (group["contributions"][0], dict(weapon_instance_id=declared.contribution(selected)["weapon_instance_id"])),
                    (pending["payload"], dict(sequence_id="other")),
                    (pending, dict(request_id=self.pages[viewer][14][0]["lifecycle_status"]["pending_request_id"])),
                ])
        self.stage(probe.return_rifle_checkpoint, specs=(loop.EMPTY, loop.EMPTY), eligible=(0, 2))
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][15]
            pending = data["projection"]["pending_decision"]
            asked, recorded, automatic, one, two, following = delta["events"][-6:]
            self.reject_edits(viewer, [
                (asked["payload"]["payload"], dict(group_ids=[])),
                (recorded["payload"]["result"], dict(actor_id=A)),
                (automatic["payload"], dict(request_id=following["payload"]["request_id"])),
                (one["payload"]["spec"], dict(actor_id=A)), (two["payload"]["spec"], dict(reason="other")),
                (following["payload"]["payload"]["opportunity_window"], dict(anchor_event_ids=[two["event_id"]])),
                (pending["interaction"]["constraints"], dict(candidate_option_ids=[])),
            ])

    def test_replacement_requires_unresolved_weapon_and_redacted_matching_deep_strike_plan(self):
        self.stage(probe.return_rifle_checkpoint, replace=(1, True))
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][15]
            pending = data["projection"]["pending_decision"]
            body = pending["payload"]
            plan = body["options"][0]["selection_payload"]
            pool = plan["replacement_pools"][0]["attack_pool"]
            with patch.dict(delta["events"][-1], payload=probe.fresh.decision(pending)):
                self.reject_edits(viewer, [
                    (body, dict(action_id="other")), (body, dict(selection_id="weapons:0")),
                    (body, dict(invalid_target_ids=[DEEP])), (body, dict(target_replacement_authority_sha256="a" * 64)),
                    (body, dict(actor_id=A)), (plan, dict(pool_indices=[0])), (pool, dict(weapon_instance_id="other")),
                    (pool, dict(target_unit_instance_id=SCOUTS)), (pool, dict(target_visible_model_ids=MEMBERS)),
                    (pending["options"][0]["payload"], dict(target_ids=[DEEP])),
                    (pending, dict(options=pending["options"][1:])),
                    (pending["interaction"], dict(selected_entity_ids=[SHOOTER])),
                ])

    def test_consistent_individual_views_must_agree_on_outcome_and_replacement(self):
        self.stage(probe.return_rifle_checkpoint)
        for spec, replace in ((loop.PASS, None), (loop.LOSS, (1, False))):
            other = volley.pages(B, False, (spec, loop.EMPTY, loop.EMPTY), end.last.DEFAULT, replace=replace,
                                 eligible=(0, 2, 3), alternatives=True)
            with self.subTest(replacement=replace), patch.dict(self.pages, {B: loop.clone_history(other)}), \
                    self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify()
