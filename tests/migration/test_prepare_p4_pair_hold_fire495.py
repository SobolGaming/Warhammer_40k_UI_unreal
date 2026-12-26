"""Synthetic 49.5.0 player GETs through A's explicit empty Scout declaration."""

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

allocation = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_allocate495.py"))))
declare = allocation.prior
pair, first, probe, A, B = declare.pair, declare.first, declare.probe, declare.A, declare.B
SCOUT, TARGET, UNITS = declare.SCOUT, declare.TARGET, declare.UNITS
SCOUT_FIRST = "--verify-pair-hold-fire-scout-first"
DEEP_FIRST = "--verify-pair-hold-fire-deep-first"


def replies(viewer, deep=False):
    # Reuse the range fixture with intact public rosters through acceptance.
    # The no-target fixture supplies only the next unanswered Shooting offer.
    meta, data, delta = allocation.prefix(viewer, deep, (allocation.WOUND, allocation.WOUND), (5, 2))
    view, events = data["projection"], delta["events"]
    at = next(i for i, event in enumerate(events) if event["event_type"] == "shooting_declaration_accepted")
    del events[at + 1:]
    events[-2]["payload"]["result"]["payload"]["declarations"] = []
    events[-1]["payload"].update(attack_pools=[], weapons_without_attacks=[], ranged_attack_history_record=None)
    sequence = dict(sequence_id=viewer + "-sequence", attacking_unit_instance_id=SCOUT)
    participants = dict(declare.prior.PHASE, **sequence, attack_phase="shooting", model_instance_ids=[])
    for kind, payload in (("attack_sequence_models_attacked", participants),
                          ("attack_sequence_completed", dict(sequence, attacker_player_id=A))):
        alias = f"view-event-{first.BASE[viewer] + 900 + len(events):064x}"
        events.append(dict(event_id=alias, event_type=kind, payload=payload))
    stop, projection, history = declare.prior.replies(viewer, deep=True, reverse=not deep)
    meta["lifecycle_status"] = stop["lifecycle_status"]
    view["pending_decision"] = projection["projection"]["pending_decision"]
    view["battlefield_view"]["interaction"] = projection["projection"]["battlefield_view"]["interaction"]
    events.append(history["events"][-1])
    return pair.skip.finish(meta, data, delta)


class PairHoldFire495(unittest.TestCase):
    get = declare.PairDeclare495.get
    setUp = declare.PairDeclare495.setUp

    def stage(self, deep=False):
        self.responses = {p: replies(p, deep) for p in (A, B)}

    def verify(self, mode=SCOUT_FIRST):
        probe.verify_pair_hold_fire(self.saved, mode)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_one_empty_declaration_in_each_view_and_both_movement_orders(self):
        for deep, mode, other in ((False, SCOUT_FIRST, DEEP_FIRST), (True, DEEP_FIRST, SCOUT_FIRST)):
            self.stage(deep)
            before = deepcopy((self.saved, self.responses))
            self.verify(mode)
            self.assertEqual(before, (self.saved, self.responses))
            self.assertEqual([len(r[2]["events"]) for r in self.responses.values()], [90, 89])
            with self.assertRaisesRegex(SystemExit, "Movement order"):
                self.verify(other)
            with self.assertRaises(SystemExit):
                probe.verify_pair_declare(self.saved, declare.DEEP_FIRST if deep else declare.SCOUT_FIRST)

    def test_modes_receipts_and_automatic_completion_are_distinct(self):
        self.calls.clear()
        for mode in (declare.SCOUT_FIRST, declare.prior.DEEP_FIRST, "--verify-pair-return-declare-scout-first"):
            with self.assertRaisesRegex(SystemExit, "wrong Scout Hold fire mode"):
                self.verify(mode)
        for profile in (probe.PAIR, probe.PAIR_COHERENCY):
            with patch.dict(self.saved, profile=profile), self.assertRaisesRegex(SystemExit, "invalid receipt"):
                self.verify()
        self.assertFalse(self.calls)
        for viewer, reply in self.responses.items():
            events = reply[2]["events"]
            automatic = declare.prior.replies(viewer, deep=True)[2]["events"][-2]
            with patch.dict(reply[2], events=events[:-7] + [automatic, events[-1]]), self.assertRaises(SystemExit):
                pair.skip.finish(*reply)
                self.verify()
            pair.skip.finish(*reply)

    def test_requires_five_eligible_rifles_and_each_viewers_own_sources(self):
        for viewer, other in ((A, B), (B, A)):
            events = self.responses[viewer][2]["events"]
            request, notice, record = [e["payload"] for e in events[-7:-4]]
            proposal = request["payload"]["proposal_request"]
            candidate = proposal["target_candidates"][0]
            foreign = self.responses[other][2]["events"][-7]["payload"]["request_id"]
            for row, edit in (
                (request, dict(actor_id=B)), (proposal, dict(selected_shooting_type="snap")),
                (proposal, dict(source_decision_request_id=foreign)), (notice, dict(request_id=foreign)),
                (proposal, dict(available_weapons=proposal["available_weapons"][:-1])),
                (candidate, dict(is_legal=False)), (candidate, dict(target_unit_instance_id=first.DEEP)),
                (candidate, dict(target_in_range_model_ids=[])), (candidate, dict(targeting_rule_ids=["unknown"])),
                (candidate["line_of_sight_witness"], dict(unit_visible=False)),
            ):
                with self.subTest(viewer=viewer, edit=edit), patch.dict(row, edit), patch.dict(record, request=request):
                    with self.assertRaises(SystemExit):
                        self.verify()
        # The order of the candidates can differ. Their public evidence cannot.
        events = self.responses[B][2]["events"]
        request, record = events[-7]["payload"], events[-5]["payload"]
        candidates = request["payload"]["proposal_request"]["target_candidates"]
        candidates.reverse()
        with patch.dict(record, request=request):
            self.verify()
            candidate = next(c for c in candidates if not c["targeting_rule_ids"])
            with patch.dict(candidate, targeting_rule_ids=["core-rules:benefit-of-cover"]), \
                    self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify()
            rifles = request["payload"]["proposal_request"]["available_weapons"]
            weapon = next(w for w in rifles if w["weapon_instance_id"] == candidate["weapon_instance_id"])
            target = candidate["weapon_ability_selection_context"]["target_profiles"][0]
            changed = dict(weapon["weapon_profile"], keywords=[])
            with patch.dict(weapon, weapon_profile=changed), patch.dict(target, weapon_profile=changed):
                with self.assertRaisesRegex(SystemExit, "players disagree"):
                    self.verify()

    def test_explicit_empty_array_and_empty_completion_with_no_participation_or_spend(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            record, accepted, models, done = [e["payload"] for e in events[-5:-1]]
            result = record["result"]
            body = result["payload"]
            rifle = declare.replies(viewer)[2]["events"][-6]["payload"]["result"]["payload"]["declarations"][0]
            for row, edit in (
                (result, dict(selected_option_id="hold")), (result, dict(actor_id=B)),
                (result, dict(payload={k: v for k, v in body.items() if k != "declarations"})),
                (body, dict(declarations=None)), (body, dict(declarations=[rifle])),
                (body, dict(declarations=[dict(rifle, target_unit_instance_id=None)])),
                (body, dict(source_decision_result_id=result["result_id"])), (body, dict(visibility_cache_key="other")),
                (body, dict(firing_deck_selection={})), (accepted, dict(request_id="old")),
                (accepted, dict(result_id=body["source_decision_result_id"])), (accepted, dict(attack_pools=[{}])),
                (accepted, dict(weapons_without_attacks=[{}])), (accepted, dict(one_shot_weapon_use_records=[{}])),
                (accepted, dict(ranged_attack_history_record={})),
                (accepted, dict(ineligible_unit_instance_ids=[SCOUT])),
                (models, dict(sequence_id=" ")), (models, dict(model_instance_ids=[UNITS[SCOUT][0]])),
                (models, dict(attack_phase="fight")), (done, dict(attacker_player_id=B)),
                (done, dict(attacking_unit_instance_id=TARGET)), (done, dict(sequence_id="other")),
            ):
                with self.subTest(viewer=viewer, edit=edit), patch.dict(row, edit), self.assertRaises(SystemExit):
                    self.verify()
            del accepted["weapons_without_attacks"]
            with self.assertRaisesRegex(SystemExit, "empty Scout declaration"):
                self.verify()
            accepted["weapons_without_attacks"] = []

    def test_no_extra_answers_dice_attack_steps_or_phase_completion(self):
        for viewer, reply in self.responses.items():
            events = reply[2]["events"]
            for kind in ("decision_recorded", "dice_rolled", "attack_sequence_auto_selection_recorded",
                         "attack_sequence_step", "shooting_phase_completed", "stratagem_window_declined"):
                at = len(events) if kind == "decision_recorded" else len(events) - 3
                extra = dict(event_type=kind, event_id="view-event-" + "f" * 64, payload={})
                with self.subTest(viewer=viewer, kind=kind), patch.dict(
                        reply[2], events=events[:at] + [extra] + events[at:]), self.assertRaises(SystemExit):
                    pair.skip.finish(*reply)
                    self.verify()
                pair.skip.finish(*reply)

    def test_intact_models_ledgers_and_only_deep_strike_pending_in_both_views(self):
        for viewer, (meta, data, delta) in self.responses.items():
            view = data["projection"]
            pending = view["pending_decision"]
            models = view["battlefield_view"]["authoritative"]["models_by_id"]
            for row, edit in (
                (meta, dict(server_contract_version="49.4.0")), (delta, dict(has_more=True)),
                (view, dict(pending_proposal={})), (view, dict(public_stratagem_use_records=[{}])),
                (view["public_command_point_ledgers"][0], dict(command_points=0)),
                (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                (view["public_secondary_mission_card_states"][1], dict(status="discarded")),
                (models[UNITS[SCOUT][4]]["pose"]["position"], dict(x_inches=1)),
                (models[UNITS[first.VEHICLE][0]], dict(state="placed")),
                (view["model_display_by_id"][UNITS[TARGET][1]], dict(wounds_remaining=1)),
                (pending, dict(actor_id=B)), (pending["options"][0], dict(option_id=SCOUT)),
                (pending["options"][1]["payload"], dict(skipped_unit_ids=[SCOUT, first.DEEP])),
            ):
                with self.subTest(viewer=viewer, edit=edit), patch.dict(row, edit):
                    changed = probe.fresh.decision(pending)
                    with patch.dict(delta["events"][-1], payload=changed), self.assertRaises(SystemExit):
                        self.verify()

    def test_cli_is_read_only_and_report_omits_private_details(self):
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
            self.responses[B][2]["events"][-4]["payload"]["weapons_without_attacks"] = ["synthetic"]
            with self.assertRaises(SystemExit) as error:
                probe.run([mode, str(path)])
            self.assertEqual(before, path.read_bytes())
        report = output.getvalue()
        self.assertEqual(report.count("one empty declaration"), 2)
        self.assertEqual(report.count("Deep Strike or End Shooting unanswered"), 2)
        for detail in (first.SESSION, "synthetic", SCOUT, TARGET, "view-", "copy-", str(root)):
            self.assertNotIn(detail, report + str(error.exception))


if __name__ == "__main__":
    unittest.main()
