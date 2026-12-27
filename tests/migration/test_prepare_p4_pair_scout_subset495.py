"""Synthetic 49.5.0 player GETs through A's first unanswered two or three Scout groups."""

import io
import json
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

hold = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_hold_fire495.py"))))
declare, pair, first, probe, A, B = hold.declare, hold.pair, hold.first, hold.probe, hold.A, hold.B
SCOUT, TARGET, UNITS = hold.SCOUT, hold.TARGET, hold.UNITS
SCOUT_FIRST = "--verify-pair-scout-subset-scout-first"
DEEP_FIRST = "--verify-pair-scout-subset-deep-first"


def physical_copy(viewer, index):
    return f"weapon-instance:{first.BASE[viewer] + index:064x}"


def bind_offer(viewer, events, pending):
    # Add 49.5.0 sight evidence to the older five-rifle fixture. Identities
    # are local to each viewer, while the same observer has the same witness.
    suffix = json.dumps([events[-8:], pending])
    for index in range(5):
        suffix = suffix.replace(f"{viewer}-copy-{index}", physical_copy(viewer, index))
    events[-8:], pending = json.loads(suffix)
    request, notice, record, accepted = [e["payload"] for e in events[-8:-4]]
    proposal = request["payload"]["proposal_request"]
    for item in (proposal, notice, record["result"]["payload"], accepted):
        item["visibility_cache_key"] = "los:1234567890abcdef"
    for candidate in proposal["target_candidates"]:
        candidate["visibility_cache_key"] = proposal["visibility_cache_key"]
        observer = UNITS[SCOUT].index(candidate["observer_model_id"])
        sight = candidate["line_of_sight_witness"]
        sight.update(context_fingerprint=f"{observer:064x}", los_cache_key=proposal["visibility_cache_key"])
        for row in sight["model_records"]:
            row["evidence"] = {k: row[k] for k in ("model_visible", "model_fully_visible")}
    record["request"] = deepcopy(request)
    return pending


def replies(viewer, deep=False, *, order=None):
    # Use A's issued positions in both histories. The five-shot fixture gives
    # B different copy IDs, inventory and candidate order, and group aliases.
    meta, data, delta = declare.replies(viewer, deep)
    view = data["projection"]
    intact = hold.replies(viewer, deep)[1]["projection"]
    for key in ("public_army_rosters", "unit_display_by_id", "model_display_by_id"):
        view[key] = intact[key]
    if order is None:
        order = (0, 2, 4) if deep else (0, 4)
    events = delta["events"]
    pending = view["pending_decision"] = bind_offer(viewer, events, view["pending_decision"])
    body = events[-6]["payload"]["result"]["payload"]
    accepted = events[-5]["payload"]
    body["declarations"] = [body["declarations"][i] for i in order]
    accepted["attack_pools"] = [accepted["attack_pools"][i] for i in order]
    kept = []
    for option in pending["options"]:
        group = option["payload"]["gathered_group"]
        old, = group["pool_indices"]
        if old in order:
            group["pool_indices"] = [order.index(old)]
            group["contributions"][0]["pool_index"] = order.index(old)
            kept.append(option)
    pending["options"] = kept
    ids = [o["option_id"] for o in kept]
    pending["payload"]["group_ids"] = ids[::-1]
    pending["interaction"]["constraints"]["candidate_option_ids"] = ids
    events[-1]["payload"] = deepcopy(probe.fresh.decision(pending))
    return meta, data, delta


class PairScoutSubset495(unittest.TestCase):
    get = declare.PairDeclare495.get
    setUp = declare.PairDeclare495.setUp

    def stage(self, deep=False, *, order=None):
        self.responses = {p: replies(p, deep, order=order) for p in (A, B)}

    def verify(self, mode=SCOUT_FIRST):
        probe.verify_pair_scout_subset(self.saved, mode)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_both_orders_compact_only_selected_bearers_and_stop_before_group_choice(self):
        for deep, mode, other in ((False, SCOUT_FIRST, DEEP_FIRST), (True, DEEP_FIRST, SCOUT_FIRST)):
            self.stage(deep)
            before = deepcopy((self.saved, self.responses))
            self.verify(mode)
            self.assertEqual(before, (self.saved, self.responses))
            self.assertEqual([len(r[2]["events"]) for r in self.responses.values()], [91, 90])
            with self.assertRaisesRegex(SystemExit, "Movement order"):
                self.verify(other)
            with self.assertRaises(SystemExit):
                probe.verify_pair_declare(self.saved, declare.DEEP_FIRST if deep else declare.SCOUT_FIRST)
            with self.assertRaises(SystemExit):
                probe.verify_pair_hold_fire(self.saved, hold.DEEP_FIRST if deep else hold.SCOUT_FIRST)

    def test_mode_receipt_and_existing_all_and_empty_declarations_stay_distinct(self):
        self.calls.clear()
        for mode in (declare.SCOUT_FIRST, hold.DEEP_FIRST, "--verify-pair-return-subset-scout-first"):
            with self.assertRaisesRegex(SystemExit, "wrong Scout subset mode"):
                self.verify(mode)
        for profile in (probe.PAIR, probe.PAIR_COHERENCY):
            with patch.dict(self.saved, profile=profile), self.assertRaisesRegex(SystemExit, "invalid receipt"):
                self.verify()
        self.assertFalse(self.calls)
        self.stage(order=range(5))
        probe.verify_pair_declare(self.saved, declare.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "subset size"):
            self.verify()
        self.responses = {p: hold.replies(p) for p in (A, B)}
        probe.verify_pair_hold_fire(self.saved, hold.SCOUT_FIRST)
        with self.assertRaises(SystemExit):
            self.verify()

    def test_reject_consistent_click_order_wrong_bearers_and_wrong_counts(self):
        for deep, mode, orders in (
            (False, SCOUT_FIRST, ((4, 0), (1, 4), (0, 3), (0, 2, 4), (0,))),
            (True, DEEP_FIRST, ((4, 2, 0), (0, 1, 4), (0, 2, 3), (0, 4), (0, 1, 2, 4))),
        ):
            for order in orders:
                with self.subTest(mode=mode, order=order), self.assertRaisesRegex(SystemExit, "Scout subset"):
                    self.stage(deep, order=order)
                    self.verify(mode)
            for order in orders[:3]:
                self.stage(deep)
                self.responses[B] = replies(B, deep, order=order)
                with self.subTest(mode=mode, order=order), self.assertRaisesRegex(SystemExit, "players disagree"):
                    self.verify(mode)

    def test_only_actor_inventory_binds_order_and_both_histories_prove_all_five_offers(self):
        for viewer in (B, A):
            events = self.responses[viewer][2]["events"]
            request, notice, record = [e["payload"] for e in events[-8:-5]]
            proposal = request["payload"]["proposal_request"]
            rifles = proposal["available_weapons"]
            unselected = next(c for c in proposal["target_candidates"]
                              if c["weapon_instance_id"] == physical_copy(viewer, 2))
            rules = [] if unselected["targeting_rule_ids"] else ["core-rules:benefit-of-cover"]
            sight = unselected["line_of_sight_witness"]
            another = next(c["line_of_sight_witness"] for c in proposal["target_candidates"] if c is not unselected)
            with patch.dict(record, request=request):
                for row, edit in (
                    (notice, dict(available_weapon_count=4)), (proposal, dict(available_weapons=rifles[:-1])),
                    (unselected, dict(is_legal=False)), (unselected, dict(target_unit_instance_id=first.DEEP)),
                    (unselected, dict(targeting_rule_ids=["other"])), (unselected, dict(target_in_range_model_ids=[])),
                    (unselected["weapon_ability_selection_context"], dict(source_request_id="foreign")),
                    (sight, dict(context_fingerprint=another["context_fingerprint"])),
                    (sight["model_records"][0]["evidence"], dict(model_visible=False)),
                ):
                    with self.subTest(viewer=viewer, edit=edit), patch.dict(row, edit), self.assertRaises(SystemExit):
                        self.verify()
                with patch.dict(unselected, targeting_rule_ids=rules), self.assertRaisesRegex(SystemExit, "players disagree"):
                    self.verify()
                with patch.dict(sight, context_fingerprint="a" * 64), self.assertRaisesRegex(SystemExit, "players disagree"):
                    self.verify()
                proposal["target_candidates"].reverse()
                self.verify()
                with patch.dict(proposal, available_weapons=rifles[::-1]):
                    if viewer == B:
                        self.verify()
                    else:
                        with self.assertRaisesRegex(SystemExit, "issued order"):
                            self.verify()
                proposal["target_candidates"].reverse()

    def test_own_aliases_contexts_exact_shots_pools_and_sole_automatic_target(self):
        self.stage(True)
        for viewer, other in ((A, B), (B, A)):
            events = self.responses[viewer][2]["events"]
            record, accepted, target, auto, evidence, pending = [e["payload"] for e in events[-6:]]
            result = record["result"]
            body = result["payload"]
            shots, pools = body["declarations"], accepted["attack_pools"]
            foreign = self.responses[other][2]["events"][-5]["payload"]["attack_pools"][1]
            for row, edit in (
                (result, dict(selected_option_id="hold")), (result, dict(actor_id=B)),
                (body, dict(source_decision_result_id=result["result_id"])), (body, dict(visibility_cache_key="other")),
                (body, dict(declarations=shots[:2] + shots[:1])), (body, dict(firing_deck_selection={})),
                (shots[0], dict(target_unit_instance_id=None)), (shots[1], dict(shooting_type="snap")),
                (shots[1], dict(weapon_instance_id=foreign["weapon_instance_id"])),
                (shots[2], dict(attacker_model_instance_id=shots[0]["attacker_model_instance_id"])),
                (shots[2], dict(selected_weapon_ability_ids=["other"])),
                (accepted, dict(attack_pools=pools[::-1])), (accepted, dict(attack_pools=pools + pools[:1])),
                (accepted, dict(weapons_without_attacks=[])), (accepted, dict(one_shot_weapon_use_records=[{}])),
                (accepted["ranged_attack_history_record"], dict(request_id=pending["request_id"])),
                (pools[1], dict(weapon_selection_context=foreign["weapon_selection_context"])),
                (pools[1], dict(target_visible_model_ids=[])), (pools[2], dict(attacks=1)),
                (target, dict(options=target["options"] * 2)), (auto["result"], dict(selected_option_id="other")),
                (evidence, dict(request_id=pending["request_id"])), (evidence, dict(result_id=result["result_id"])),
            ):
                with self.subTest(viewer=viewer, edit=edit), patch.dict(row, edit), self.assertRaises(SystemExit):
                    self.verify(DEEP_FIRST)

    def test_unanswered_groups_match_the_compact_pools_once_and_intact_board(self):
        for viewer, (meta, data, delta) in self.responses.items():
            view = data["projection"]
            pending = view["pending_decision"]
            groups = [o["payload"]["gathered_group"] for o in pending["options"]]
            first_group, second_group = groups
            copy = dict(second_group, group_id=first_group["group_id"])
            for row, edit in (
                (meta, dict(server_contract_version="49.4.0")), (delta, dict(has_more=True)),
                (view["public_command_point_ledgers"][0], dict(command_points=0)),
                (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                (view["model_display_by_id"][UNITS[TARGET][2]], dict(wounds_remaining=1)),
                (view["model_display_by_id"][UNITS[SCOUT][4]], dict(wounds_remaining=1)),
                (pending, dict(actor_id=B)), (pending["payload"], dict(sequence_id="other")),
                (pending["interaction"]["constraints"], dict(candidate_option_ids=[])),
                (pending["options"][0]["payload"], dict(gathered_group=copy)),
                (first_group, dict(pool_indices=[4])), (second_group, dict(total_attacks=4)),
                (first_group["contributions"][0], dict(weapon_instance_id="other")),
                (second_group["signature"], dict(targeting_rule_ids=["other"])),
            ):
                with self.subTest(viewer=viewer, edit=edit), patch.dict(row, edit), patch.dict(
                        delta["events"][-1], payload=probe.fresh.decision(pending)), self.assertRaises(SystemExit):
                    self.verify()

    def test_no_group_answer_extra_automatic_or_dice_in_either_history(self):
        for viewer, reply in self.responses.items():
            events = reply[2]["events"]
            for kind in ("decision_recorded", "attack_sequence_auto_selection_recorded", "dice_rolled",
                         "attack_sequence_step", "shooting_phase_completed"):
                extra = dict(event_type=kind, event_id="view-event-" + "f" * 64, payload={})
                with self.subTest(viewer=viewer, kind=kind), patch.dict(reply[2], events=events + [extra]):
                    pair.skip.finish(*reply)
                    with self.assertRaises(SystemExit):
                        self.verify()
                pair.skip.finish(*reply)

    def test_cli_is_read_only_and_report_does_not_disclose_private_details(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        path = root / ("p4rd495-" + "a" * 32 + ".json")
        path.write_text(json.dumps(self.saved), encoding="utf-8")
        before = path.read_bytes()
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            self.stage(deep)
            probe.run([mode, str(path)])
            self.responses[B][2]["events"][-5]["payload"]["attack_pools"].pop()
            with self.assertRaises(SystemExit) as error:
                probe.run([mode, str(path)])
            self.assertEqual(path.read_bytes(), before)
        report = output.getvalue()
        for phrase in ("first and fifth", "first, third and fifth", "2 unanswered", "3 unanswered"):
            self.assertIn(phrase, report)
        for private in (first.SESSION, "synthetic", SCOUT, TARGET, "view-", "weapon-instance:", "los:", str(root)):
            self.assertNotIn(private, report + str(error.exception))


if __name__ == "__main__":
    unittest.main()
