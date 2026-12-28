"""Synthetic Core 49.5.0 histories through B's first unanswered hit Command Re-roll."""

import io
import json
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_return_declare495.py"))))
first, end, probe, A, B = prior.first, prior.end, prior.probe, prior.A, prior.B
SHOOTER, SCOUTS, READS = prior.SHOOTER, prior.SCOUTS, prior.READS
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-return-group-scout-first", "--verify-pair-return-group-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
HIT = "use_stratagem"


def as_shooter(value):
    # Unlike B's earlier armour windows, the actor and active player are both B.
    if isinstance(value, list):
        return [as_shooter(item) for item in value]
    if isinstance(value, dict):
        return {key: as_shooter(item) for key, item in value.items()}
    if value == A:
        return B
    return value.replace(SCOUTS, SHOOTER) if isinstance(value, str) else value


def group_page(history, viewer, deep, *, pool=None, faces=(2, 6), anchor=0, boundary=0):
    meta, data, delta = deepcopy(history[13])
    view = data["projection"]
    issued = delta["events"][-1]["payload"]
    events = []

    def alias(family, i):
        return f"view-{family}-{first.BASE[viewer] + 880000 + i:064x}"

    def add(kind, payload):
        events.append(dict(event_id=alias("event", len(events)), event_type=kind, payload=deepcopy(payload)))

    # The declaration fixture reverses A's options and reverses group_ids
    # relative to B's displayed order. Pool indices omit ineligible rifles.
    if pool is None:
        pool = len(issued["options"]) - 1 if deep else 0
    selected, = [o for o in issued["options"] if o["payload"]["gathered_group"]["pool_indices"] == [pool]]
    result = dict(actor_id=B, decision_type=prior.GROUP, request_id=issued["request_id"], result_id=alias("result", 0),
                  selected_option_id=selected["option_id"], payload=deepcopy(selected["payload"]))
    add("decision_recorded", dict(record_id=alias("record", 0), request=issued, result=result))
    for index, face in enumerate(faces, 1):
        attack = f"{viewer}-return-sequence:pool-{pool + 1:03d}:attack-{index:03d}"
        spec = dict(actor_id=B, roll_type="attack_sequence.hit", expression=dict(quantity=1, sides=6, modifier=0),
                    reason="Hit roll for core-bolt-rifle:standard attack " + attack, reroll_forbidden_rule_ids=[])
        add("dice_rolled", dict(roll_id=alias("roll", index), source="rng", values=[face], total=face, spec=spec))

    # Keep this viewer's Command Re-roll catalog from A's fifth rifle.
    # The new window binds one die and the sequence after both were rolled.
    template = history[4][1]["projection"]["pending_decision"]
    offer = end.loop.prior.saves.wounds.hits.offer
    pending = as_shooter(offer(template, events[1 + anchor], alias, 91 if viewer == A else 92,
                               delta["to_revision"] + 3 + boundary))
    key = pending["request_id"]
    add("decision_requested", probe.fresh.decision(pending))
    meta["lifecycle_status"].update(pending_request_id=key, decision_type=HIT)
    view["pending_decision"] = pending
    view["battlefield_view"]["interaction"].update(request_id=key, selected_or_acting_entity_ids=[])
    delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=events)
    return end.finish(meta, data, delta)


class PairReturnGroup495(unittest.TestCase):
    get = prior.PairReturnDeclare495.get
    setUp = prior.PairReturnDeclare495.setUp

    def stage(self, deep=False, specs=end.last.DEFAULT, eligible=(0, 2, 3), **kwargs):
        self.pages = {v: prior.pages(v, deep, specs, eligible, alternatives=deep) for v in (A, B)}
        for viewer, history in self.pages.items():
            if len(history) == 14:
                history.append(group_page(history, viewer, deep, **kwargs))
        self.index = 0
        self.calls.clear()

    def advance(self):
        self.index += 1
        self.assertLessEqual(self.index, 14)
        self.assertEqual(self.calls, READS * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_return_group(self.saved, mode)
        self.assertEqual((self.index, self.calls), (14, READS * 15))
        self.assertEqual(len(shots), 5)
        return stop

    def test_both_orders_with_two_to_five_eligible_rifles_and_no_answer(self):
        for deep, mode in ORDERS:
            for specs, survivors, eligible in ((end.volley(2), 3, (0, 2)), (end.last.DEFAULT, 4, (0, 2, 3)),
                    ((end.last.INJURY,) + (end.last.EMPTY,) * 4, 5, (0, 2, 3, 4)), (end.volley(0), 5, tuple(range(5)))):
                with self.subTest(deep=deep, eligible=eligible):
                    self.stage(deep, specs, eligible)
                    before = end.loop.clone_history((self.saved, self.pages))
                    self.assertEqual(self.verify(mode), dict(owner=B, actor=B, kind=HIT, phase="shooting",
                        battle_round=1, cp=2, survivors=survivors, scout_assignments=len(eligible),
                        deep_assignments=2 if deep else 0))
                    self.assertEqual((self.saved, self.pages), before)

    def test_group_prompt_requires_original_range_receipt_and_two_verified_groups(self):
        self.stage(eligible=(0,))
        with self.assertRaisesRegex(SystemExit, "P5-RETURN-DECLARE495 incomplete"):
            self.verify()
        self.assertEqual(self.index, 12)
        self.stage()
        with self.assertRaisesRegex(SystemExit, "wrong return group mode"):
            self.verify(prior.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "wrong return declaration mode"):
            probe.verify_pair_return_declare(self.saved, SCOUT_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        for viewer in (A, B):
            meta, data, delta = self.pages[viewer][13]
            view = data["projection"]
            previous = self.pages[viewer][0][2]["events"][-1]["payload"]["request_id"]
            with patch.dict(meta["lifecycle_status"], pending_request_id=previous), \
                    patch.dict(view["battlefield_view"]["interaction"], request_id=previous), \
                    patch.dict(view["pending_decision"], request_id=previous), \
                    patch.dict(delta["events"][-1]["payload"], request_id=previous), \
                    self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                self.verify()
            self.assertEqual(self.index, 13)
        self.stage()
        with patch("builtins.input", side_effect=lambda: self.advance() if self.index < 13 else "skip"), \
                redirect_stdout(io.StringIO()), self.assertRaisesRegex(SystemExit, "empty line"):
            probe.verify_pair_return_group(self.saved, SCOUT_FIRST)
        self.assertEqual(self.index, 13)

    def test_only_b_display_order_controls_the_choice_independently_of_pool_order(self):
        for deep, mode in ORDERS:
            self.stage(deep, pool=1)
            with self.assertRaisesRegex(SystemExit, "unexpected finite answer"):
                self.verify(mode)
            # Move the middle pool to B's requested edge. A's middle option
            # still describes the same rifle, with a different group ID.
            history = self.pages[B]
            _, data, delta = history[13]
            decision = data["projection"]["pending_decision"]
            options = decision["options"]
            options.insert(2 if deep else 0, options.pop(1))
            decision["interaction"]["constraints"]["candidate_option_ids"] = [o["option_id"] for o in options]
            delta["events"][-1]["payload"] = deepcopy(probe.fresh.decision(decision))
            history[14] = group_page(history, B, deep, pool=1)
            self.verify(mode)

    def test_both_viewers_must_agree_on_the_bearer_pool_and_each_ordered_face(self):
        self.stage(faces=(3, 3))
        self.verify()
        history = self.pages[A]
        for pool, faces in ((1, (3, 3)), (0, (4, 3)), (0, (3, 4))):
            history[14] = group_page(history, A, False, pool=pool, faces=faces)
            with self.subTest(pool=pool, faces=faces), self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify()

    def test_group_record_must_answer_the_exact_local_offer_once(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            previous = self.pages[viewer][13][2]["events"][0]["payload"]
            foreign = self.pages[other][13][2]["events"][-1]["payload"]
            events = self.pages[viewer][14][2]["events"]
            record = events[0]["payload"]
            result = record["result"]
            payload = result["payload"]
            shot, = payload["gathered_group"]["contributions"]
            for row, change in (
                (record, dict(request=foreign)), (record, dict(record_id=previous["record_id"])),
                (result, dict(result_id=previous["result"]["result_id"])), (result, dict(actor_id=A)),
                (result, dict(decision_type="select_resolve_target_unit")),
                (result, dict(request_id=foreign["request_id"])), (result, dict(selected_option_id="foreign")),
                (payload, dict(sequence_id="other")), (payload, dict(target_unit_instance_id=prior.DEEP)),
                (shot, dict(weapon_instance_id="other")), (shot, dict(attacker_model_instance_id="other")),
                (shot, dict(pool_index=1)), (shot, dict(attacks=1)),
            ):
                with self.subTest(viewer=viewer, field=list(change)), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_exactly_two_distinct_ordered_b_hit_dice_from_the_selected_rifle(self):
        self.stage(faces=(4, 4))
        for viewer in (A, B):
            prior_die = self.pages[viewer][1][2]["events"][1]
            one, two = self.pages[viewer][14][2]["events"][1:3]
            for event, other in ((one, two), (two, one)):
                die = event["payload"]
                spec = die["spec"]
                for row, change in (
                    (event, dict(event_type="attack_sequence_step")), (event, dict(event_id=prior_die["event_id"])),
                    (event, dict(sequence_number=other["sequence_number"])),
                    (die, dict(roll_id=other["payload"]["roll_id"])),
                    (die, dict(roll_id=prior_die["payload"]["roll_id"])), (die, dict(source="manual")),
                    (die, dict(values=[True], total=True)), (die, dict(values=[7], total=7)),
                    (spec, dict(actor_id=A)), (spec, dict(roll_type="attack_sequence.wound")),
                    (spec, dict(reason=other["payload"]["spec"]["reason"])),
                    (spec, dict(reason=spec["reason"].replace("pool-001", "pool-002"))),
                    (spec["expression"], dict(quantity=2)), (spec["expression"], dict(sides=3)),
                ):
                    with self.subTest(viewer=viewer, die=event["sequence_number"], field=list(change)), \
                            patch.dict(row, change), self.assertRaises(SystemExit):
                        self.verify()

    def test_first_die_anchor_and_second_die_boundary_even_for_equal_faces(self):
        self.stage(faces=(3, 3))
        for viewer in (A, B):
            history = self.pages[viewer]
            original = history[14]
            for anchor, boundary in ((1, 0), (0, -1), (0, 1)):
                history[14] = group_page(history, viewer, False, faces=(3, 3), anchor=anchor, boundary=boundary)
                with self.subTest(viewer=viewer, anchor=anchor, boundary=boundary), \
                        self.assertRaisesRegex(SystemExit, "wrong Scout die"):
                    self.verify()
            history[14] = original

    def test_current_window_and_both_actions_bind_b_and_the_original_reroll_catalog(self):
        self.stage()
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
            for row, change, reason in (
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
            ):
                with self.subTest(viewer=viewer, field=list(change)), patch.dict(row, change), \
                        patch.dict(asked, payload=probe.fresh.decision(pending)), \
                        self.assertRaisesRegex(SystemExit, reason):
                    self.verify()

    def test_no_missing_reordered_or_extra_event_and_no_die_answer(self):
        self.stage()
        for viewer in (A, B):
            *prefix, page = self.pages[viewer]
            meta, data, delta = page
            events = delta["events"]
            changed = [events[:i] + events[i + 1:] for i in range(4)]
            changed.append([events[0], events[2], events[1], events[3]])
            for kind in ("decision_recorded", "stratagem_window_declined", "command_reroll_resolved",
                         "attack_sequence_step", "dice_rolled"):
                changed.append([*events, dict(event_id="view-event-" + "d" * 64, event_type=kind, payload={})])
            for variant in changed:
                final = end.finish(*deepcopy((meta, data, dict(delta, events=variant))))
                with self.subTest(viewer=viewer, kinds=[e["event_type"] for e in variant]), \
                        patch.dict(self.pages, {viewer: [*prefix, final]}), self.assertRaises(SystemExit):
                    self.verify()

    def test_projection_keeps_b_actor_missions_points_wounds_positions_and_reserve(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            meta, data, delta = self.pages[viewer][14]
            view = data["projection"]
            pending = view["pending_decision"]
            models = view["battlefield_view"]["authoritative"]["models_by_id"]
            cards = view["model_display_by_id"]
            wounded, = [m for m in end.MODELS if cards[m]["wounds_remaining"] == 1]
            removed, = [m for m in end.MODELS if cards[m]["wounds_remaining"] == 0]
            reserve, = [m for m in models if models[m]["state"] == "reserves"]
            for row, change in (
                (meta["visibility"], dict(player_id=other)), (delta, dict(has_more=True)),
                (delta, dict(supplied_cursor=self.pages[other][13][0]["event_cursor"])),
                (meta["lifecycle_status"], dict(actor_id=A)), (view, dict(active_player_id=A)),
                (pending, dict(actor_id=A)), (pending, dict(decision_type="select_target_replacement")),
                (pending, dict(is_parameterized=True)), (view, dict(pending_proposal={})),
                (pending["interaction"]["constraints"], dict(candidate_option_ids=[])),
                (view["battlefield_view"]["interaction"], dict(selected_or_acting_entity_ids=[SHOOTER])),
                (pending["payload"], dict(legal_action_fingerprint="e" * 64)),
                (view, dict(public_stratagem_use_records=[{}])),
                (view["public_command_point_ledgers"][1], dict(command_points=1)),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                (view["public_secondary_mission_card_states"][0], dict(status="discarded")),
                (cards[wounded], dict(wounds_remaining=2)), (cards[removed], dict(wounds_remaining=1)),
                (cards[end.loop.declare.UNITS[SCOUTS][0]], dict(wounds_remaining=1)),
                (models[reserve], dict(state="placed")), (models[wounded]["pose"]["position"], dict(x_inches=99)),
            ):
                with self.subTest(viewer=viewer, field=list(change)), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_cli_checks_both_orders_without_printing_identities_or_altering_the_receipt(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root, player_credentials=lambda: None))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        original = receipt.read_bytes()
        output = self.enterContext(redirect_stdout(io.StringIO()))
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, mode in ORDERS:
            self.stage(deep)
            probe.run([mode, str(receipt)])
        self.assertEqual(receipt.read_bytes(), original)
        report = output.getvalue()
        self.assertEqual(report.count("PASS - both histories"), 2)
        for side in ("first", "last"):
            self.assertIn(f"As B choose the {side} displayed rifle group.", report)
            self.assertIn(f"B chose the {side} displayed group. Core rolled two hit dice.", report)
        self.assertEqual(report.count("B's first hit Command Re-roll unanswered."), 4)
        self.assertEqual(report.count("2 CP and 0 VP each."), 2)
        for private in ("view-", first.SESSION, SCOUTS, SHOOTER, str(root), "player-b-return",
                        "weapon-instance:", "los:"):
            self.assertNotIn(private, report)
