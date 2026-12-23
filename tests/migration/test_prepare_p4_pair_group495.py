"""Synthetic Standard 49.5.0 player GETs through the first Scout hit opportunity."""

import io
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_declare495.py"))))
first, probe, A, B = prior.first, prior.probe, prior.A, prior.B
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-group-scout-first", "--verify-pair-group-deep-first"


def replies(viewer, deep=False, *, pool=None, faces=(2, 6), anchor=0, boundary=0):
    meta, data, delta = prior.replies(viewer, deep)
    view, events = data["projection"], delta["events"]
    issued = events[-1]["payload"]
    # A's first and last options correspond to pools 3 and 1. Neither
    # the group_ids list nor the order of B's options gives A's order.
    if pool is None:
        pool = 1 if deep else 3
    selected, = [o for o in issued["options"] if o["payload"]["gathered_group"]["pool_indices"] == [pool]]

    def alias(family, i=0):
        return f"view-{family}-{first.BASE[viewer] + 700 + i:064x}"

    answer = dict(actor_id=A, decision_type="select_attack_weapon_group", result_id=alias("result"),
                  request_id=issued["request_id"], selected_option_id=selected["option_id"],
                  payload=deepcopy(selected["payload"]))
    record = dict(record_id=alias("record"), request=deepcopy(issued), result=answer)
    events.append(dict(event_id=alias("event"), event_type="decision_recorded", payload=record))
    for index, face in enumerate(faces, 1):
        attack = f"{viewer}-sequence:pool-{pool + 1:03d}:attack-{index:03d}"
        spec = dict(roll_type="attack_sequence.hit", actor_id=A, expression=dict(quantity=1, sides=6, modifier=0),
                    reason="Hit roll for core-bolt-rifle:standard attack " + attack, reroll_forbidden_rule_ids=[])
        roll = dict(roll_id=alias("roll", index), source="rng", values=[face], total=face, spec=spec)
        events.append(dict(event_id=alias("event", index), event_type="dice_rolled", payload=roll))
    prior.pair.skip.finish(meta, data, delta)
    linked, sequence = events[-2 + anchor], events[-1]["sequence_number"] + boundary
    # Reuse the synthetic opportunity envelopes with independent legal action
    # and option orders. Replace their save trigger by the selected hit.
    fixture = prior.full.prior.armour
    pending = view["pending_decision"]
    pending.update(request_id=alias("request"), decision_type="use_stratagem")
    fixture.offer(viewer, view, [deepcopy(linked), {}, None], faces[anchor])
    names = {fixture.GAME: first.GAME, fixture.ROLL: "attack_sequence.hit", "movement": "shooting",
             "synthetic save": linked["payload"]["spec"]["reason"], viewer + "-timing": alias("derived"),
             viewer + "-save-window": alias("window")}

    def bind(value):
        if isinstance(value, list):
            return [bind(x) for x in value]
        if isinstance(value, dict):
            return {key: sequence if key == "sequence_number" else bind(item) for key, item in value.items()}
        return names.get(value, value)

    pending = view["pending_decision"] = bind(pending)
    use, = [o["payload"] for o in pending["options"] if o["label"] == "Command Re-roll"]
    catalog = use["catalog_record"]
    catalog.update(record_id=alias("record", 1))
    definition = catalog["definition"]
    definition.update(source_id="gw-11e-core-stratagems:core:command-reroll", category="battle_tactic",
        effect_payload=None, effect_descriptor="reroll that dice roll", target_descriptor="That unit or model.",
        when_descriptor="after dice roll", restrictions_descriptor="same stratagem and same targeted unit per phase",
        eligible_roll_types=["advance_roll", "charge_roll", "damage_roll", "hazardous_test", "hit_roll",
                             "number_of_attacks_roll", "save_roll", "wound_roll"],
        restriction_policy=dict(same_stratagem_per_phase=True, same_unit_target_per_phase=True, once_per_turn=False,
                                once_per_battle=False, once_per_target_per_phase=False, allow_battle_shocked_targets=False))
    definition["target_spec"].update(required_keywords=[], required_keywords_any=[], required_faction_keywords=[],
                                     excluded_keywords=[], excluded_faction_keywords=[])
    events.append(dict(event_id=alias("event", 3), event_type="decision_requested",
                       payload=deepcopy(probe.fresh.decision(pending))))
    meta["lifecycle_status"].update(pending_request_id=alias("request"), decision_type="use_stratagem")
    view["battlefield_view"]["interaction"].update(request_id=alias("request"), selected_or_acting_entity_ids=[])
    return prior.pair.skip.finish(meta, data, delta)


class PairGroup495(unittest.TestCase):
    get = prior.PairDeclare495.get
    setUp = prior.PairDeclare495.setUp

    def stage(self, deep=False, **kwargs):
        self.responses = {p: replies(p, deep, **kwargs) for p in (A, B)}

    def verify(self, mode=SCOUT_FIRST):
        probe.verify_pair_group(self.saved, mode)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_first_and_last_issued_rifle_two_dice_and_no_answer(self):
        for deep, mode, other in ((False, SCOUT_FIRST, DEEP_FIRST), (True, DEEP_FIRST, SCOUT_FIRST)):
            for face in range(1, 7):
                with self.subTest(deep=deep, face=face):
                    self.stage(deep, faces=(face, 7 - face))
                    before = deepcopy((self.saved, self.responses))
                    self.verify(mode)
                    self.assertEqual(before, (self.saved, self.responses))
            for viewer in (A, B):
                events = self.responses[viewer][2]["events"]
                self.assertEqual(len(events), 95 if viewer == A else 94)
                self.assertEqual(sum(e["event_type"] == "decision_recorded" for e in events), 17)
            with self.assertRaisesRegex(SystemExit, "Movement order"):
                self.verify(other)
            self.stage(deep, pool=3 if deep else 1)
            with self.assertRaisesRegex(SystemExit, "finite answer"):
                self.verify(mode)

    def test_dedicated_mode_and_original_receipt_previous_stop_still_distinct(self):
        self.calls.clear()
        with self.assertRaisesRegex(SystemExit, "wrong Scout group mode"):
            self.verify(prior.SCOUT_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        with self.assertRaisesRegex(SystemExit, "wrong Scout declaration mode"):
            probe.verify_pair_declare(self.saved, SCOUT_FIRST)
        self.assertFalse(self.calls)
        with self.assertRaises(SystemExit):
            probe.verify_pair_declare(self.saved, prior.SCOUT_FIRST)
        self.responses = {p: prior.replies(p) for p in (A, B)}
        probe.verify_pair_declare(self.saved, prior.SCOUT_FIRST)
        with self.assertRaises(SystemExit):
            self.verify()

    def test_consistent_local_evidence_still_requires_the_same_bearer_and_dice(self):
        self.stage(faces=(4, 4))
        self.verify()
        for pool, faces in ((0, (4, 4)), (1, (4, 4)), (3, (3, 4)), (3, (4, 5))):
            self.responses[B] = replies(B, pool=pool, faces=faces)
            with self.subTest(pool=pool, faces=faces), self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify()

    def test_issued_offer_and_result_bind_every_group_and_bearer(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            offer, answer = [e["payload"] for e in events[-5:-3]]
            result, accepted = answer["result"], answer["result"]["payload"]
            group = accepted["gathered_group"]
            for row, change in (
                (offer, dict(actor_id=B)), (offer, dict(decision_type="other")), (offer, dict(extra=True)),
                (offer["options"][2]["payload"]["gathered_group"], dict(total_attacks=1)),
                (answer, dict(record_id=events[-7]["payload"]["record_id"])),
                (result, dict(request_id=events[-1]["payload"]["request_id"])), (result, dict(actor_id=B)),
                (result, dict(selected_option_id="foreign")), (result, dict(decision_type="other")),
                (result, dict(result_id=events[-7]["payload"]["result"]["result_id"])),
                (accepted, dict(sequence_id="other")), (accepted, dict(target_unit_instance_id=prior.SCOUT)),
                (group, dict(pool_indices=[4])), (group, dict(group_id="other")),
                (group["contributions"][0], dict(attacker_model_instance_id=prior.UNITS[prior.SCOUT][4])),
                (group["contributions"][0], dict(weapon_instance_id="other")),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change):
                    with patch.dict(answer, request=offer), self.assertRaises(SystemExit):
                        self.verify()
            with patch.dict(answer["request"], request_id="other"), self.assertRaises(SystemExit):
                self.verify()

    def test_both_dice_are_distinct_d6_events_from_the_same_selected_pool(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            first_hit, second_hit = events[-3:-1]
            for event, other in ((first_hit, second_hit), (second_hit, first_hit)):
                die = event["payload"]
                spec = die["spec"]
                for row, change in (
                    (event, dict(event_id=other["event_id"])), (event, dict(sequence_number=other["sequence_number"])),
                    (die, dict(roll_id=other["payload"]["roll_id"])), (die, dict(roll_id="roll-000007")),
                    (die, dict(source="manual")), (die, dict(values=[True], total=True)),
                    (die, dict(total=7, values=[7])), (die, dict(values=[1, 2])), (die, dict(extra=True)),
                    (spec, dict(reason=other["payload"]["spec"]["reason"])), (spec, dict(actor_id=B)),
                    (spec, dict(reason=spec["reason"].replace("pool-004", "pool-005"))),
                    (spec, dict(roll_type="attack_sequence.wound")), (spec["expression"], dict(modifier=1)),
                    (spec["expression"], dict(quantity=2)), (spec["expression"], dict(sides=3)),
                ):
                    with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                        self.verify()

    def test_first_hit_offer_anchor_and_second_event_boundary_are_independent(self):
        for viewer in (A, B):
            for anchor, boundary in ((1, 0), (0, -1), (0, 1)):
                self.stage(faces=(3, 3))
                self.responses[viewer] = replies(viewer, faces=(3, 3), anchor=anchor, boundary=boundary)
                with self.subTest(viewer=viewer, anchor=anchor, boundary=boundary), self.assertRaises(SystemExit):
                    self.verify()

    def test_both_issued_actions_must_bind_the_same_window_die_target_and_cost(self):
        for viewer in (A, B):
            meta, data, delta = self.responses[viewer]
            pending = data["projection"]["pending_decision"]
            offer = delta["events"][-1]
            payload = pending["payload"]
            window = payload["opportunity_window"]
            skip, use = sorted(pending["options"], key=lambda o: o["option_id"])
            paid = use["payload"]
            trigger = payload["stratagem_context"]["trigger_payload"]
            definition = paid["catalog_record"]["definition"]
            for row, change in (
                (pending, dict(actor_id=B)), (pending, dict(options=[use])), (payload, dict(finite=False)),
                (payload, dict(opportunity_window_id="foreign")), (payload, dict(legal_action_fingerprint="c" * 64)),
                (window, dict(default_action_id=use["option_id"])), (window, dict(acting_player_id=B)),
                (window, dict(state_hash="d" * 64)), (window, dict(anchor_event_ids=[])), (window, dict(revision=True)),
                (window["timing_window"]["descriptor"], dict(descriptor_id="other")),
                (window["legal_actions"][1]["cost"][0], dict(amount=0)),
                (trigger, dict(affected_unit_instance_id=prior.TARGET)), (trigger, dict(source_phase="movement")),
                (trigger["dice_roll_state"], dict(rerolls=[{}])), (trigger["dice_roll_state"], dict(current_total=1)),
                (paid["target_binding"], dict(target_unit_instance_id=prior.TARGET)),
                (paid["opportunity_submission"], dict(revision=2)), (skip["payload"], dict(submission_kind="other")),
                (skip["payload"]["opportunity_submission"], dict(action=paid["opportunity_submission"]["action"])),
                (definition, dict(command_point_cost=0)), (definition, dict(eligible_roll_types=["save_roll"])),
                (definition, dict(source_id="other")), (definition, dict(effect_payload={})),
                (definition["restriction_policy"], dict(once_per_turn=True)),
                (definition["target_spec"], dict(required_keywords=["vehicle"])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change):
                    with patch.dict(offer, payload=probe.fresh.decision(pending)), self.assertRaises(SystemExit):
                        self.verify()

    def test_fresh_player_scope_ledger_endpoints_and_unanswered_projection(self):
        for viewer, other in ((A, B), (B, A)):
            meta, data, delta = self.responses[viewer]
            view = data["projection"]
            pending = view["pending_decision"]
            rows = view["battlefield_view"]["authoritative"]["models_by_id"]
            for row, change in (
                (meta, dict(server_contract_version="49.4.0")), (meta["visibility"], dict(player_id=other)),
                (meta["lifecycle_status"], dict(pending_request_id="other")), (view, dict(viewer_player_id=other)),
                (view, dict(public_stratagem_use_records=[{}])), (view["public_command_point_ledgers"][0], dict(command_points=0)),
                (view["public_victory_point_ledgers"][1], dict(victory_points=1)), (view, dict(pending_proposal={})),
                (rows[prior.UNITS[prior.SCOUT][1]]["pose"]["position"], dict(x_inches=4)),
                (pending, dict(is_parameterized=True)), (pending["interaction"], dict(selected_entity_ids=[prior.SCOUT])),
                (pending["interaction"]["constraints"], dict(candidate_option_ids=[])),
                (view["battlefield_view"]["interaction"], dict(legal_candidate_refs=[{}])),
                (delta, dict(supplied_cursor=self.saved["baseline"][other]["cursor"])), (delta, dict(has_more=True)),
                (delta["events"][-1]["payload"], dict(request_id=delta["events"][-5]["payload"]["request_id"])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_no_extra_or_missing_group_die_or_followup(self):
        for viewer in (A, B):
            for kind in ("decision_recorded", "attack_sequence_auto_selection_recorded", "dice_rolled",
                         "attack_sequence_step", "command_reroll_resolved", None):
                reply = self.responses[viewer] = replies(viewer)
                events = reply[2]["events"]
                if kind is None:
                    del events[-2]
                else:
                    events.append(dict(event_id="view-event-" + "f" * 64, event_type=kind, payload={}))
                prior.pair.skip.finish(*reply)
                with self.subTest(viewer=viewer, kind=kind), self.assertRaises(SystemExit):
                    self.verify()
            self.stage()

    def test_cli_reuses_private_range_receipt_and_reports_no_alias_or_secret(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            self.responses = {p: prior.board(prior.pair.replies(p)) for p in (A, B)}
            receipt = root / ("p4rd495-" + ("d" if deep else "a") * 32 + ".json")
            probe.run(["--prepare-pair-range", str(receipt)])
            saved = receipt.read_bytes()
            self.stage(deep)
            probe.run([mode, str(receipt)])
            self.responses[B][2]["events"][-2]["payload"]["spec"].update(reason="synthetic")
            with self.assertRaises(SystemExit) as error:
                probe.run([mode, str(receipt)])
            self.assertEqual(receipt.read_bytes(), saved)
        report = output.getvalue()
        self.assertEqual(report.count("Two hit dice rolled"), 2)
        for text in ("first displayed group", "last displayed group", "vehicle then Deep Strike", "Deep Strike then vehicle"):
            self.assertIn(text, report)
        for private in ("synthetic", "view-", "group-", "copy-", prior.SCOUT, prior.TARGET, first.SESSION, str(root)):
            self.assertNotIn(private, report + str(error.exception))


if __name__ == "__main__":
    unittest.main()
