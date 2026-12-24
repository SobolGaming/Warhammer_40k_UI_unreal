"""Synthetic Standard 49.5.0 histories through the fifth rifle and A's remaining Shooting choice."""

import io
import json
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from functools import cache
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

auto = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_scout_auto495.py"))))
first, probe, A, B, loop = auto.first, auto.probe, auto.A, auto.B, auto.loop
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-scout-last-scout-first", "--verify-pair-scout-last-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
EMPTY, LOSS, PASS, INJURY = loop.EMPTY, loop.LOSS, loop.PASS, loop.INJURY
DEFAULT = EMPTY, PASS, EMPTY, INJURY, LOSS
TARGET, UNIT = loop.declare.TARGET, loop.declare.SCOUT
DEPARTURE = "primary_battlefield_departure_recorded"
KEYWORDS = ["BATTLELINE", "CORE INTERCESSOR-LIKE INFANTRY", "INFANTRY", "REDEPLOY", "SCOUTS"]


def wipeout(pages, view, events, add):
    edge = events[-1]["payload"]["primary_battlefield_departure_state"]
    edge["departed_component_unit_instance_ids"] = [TARGET]
    destroyed, = [e for e in events if e["event_type"] == "model_destroyed"]
    origin = destroyed["payload"]
    witness = dict(rules_unit_instance_id=UNIT, component_unit_instance_ids=[UNIT], objective_marker_witnesses=[])
    origin.update(source_rules_unit_objective_proximity_witness=witness)
    member, = [m for m in view["primary_rules_unit_turn_start_snapshots"][0]["rules_unit_memberships"]
               if m["rules_unit_instance_id"] == TARGET]
    component, = member["component_memberships"]
    ids = [e["payload"]["primary_battlefield_departure_state"]["departure_id"] for page in pages
           for e in page[2]["events"] if e["event_type"] == DEPARTURE]
    source = dict(destruction_provenance=origin["destruction_provenance"], destroying_player_id=A,
                  attacking_unit_instance_id=UNIT, attacking_model_instance_id=origin["attacking_model_instance_id"],
                  source_rules_unit_instance_id=UNIT, source_model_instance_id=origin["source_model_instance_id"])
    turn = dict(game_id=first.GAME, active_player_id=A, battle_round=1, phase="shooting",
                source_model_destroyed_event_id=destroyed["event_id"])
    info = dict(turn, destruction_id="primary-unit-destruction:" + "4" * 64, destroying_player_id=A, destroyed_player_id=B,
                source_id=edge["source_id"], destroyed_unit_instance_id=TARGET, destruction_attribution=deepcopy(source),
                source_rules_unit_objective_proximity_witness=deepcopy(witness), unattributed_cause=None,
                source_mutation_id=None, source_battlefield_departure_ids=sorted([*ids, edge["departure_id"]]),
                started_turn_terrain_feature_ids=component["logical_terrain_area_ids"],
                started_turn_objective_marker_ids=[w["objective_marker_id"] for w in component["objective_marker_witnesses"]])
    add("primary_unit_destruction_recorded", dict(turn, primary_unit_destruction_state=info))


@cache
def pages(viewer, deep, specs, wrong_choice=None):
    # Reuse the fourth page's sole automatic record, adding the fifth
    # batch's two dice and first offer before splitting at the prompt.
    history = deepcopy(auto.pages(viewer, deep, specs[:4]))
    old_meta, old_data, old_delta = history[-1]
    prior = loop.pages(viewer, deep, specs[:4])[-1]
    meta, data, delta = loop.rifle(prior, viewer, deep, 5, specs[4], any(s[1] for s in specs[:4]), None, wrong_choice)
    events = delta["events"]

    def shift(item):
        if isinstance(item, list):
            for value in item:
                shift(value)
        elif isinstance(item, dict):
            for key, value in item.items():
                if key == "sequence_number":
                    item[key] += 1  # automatic selection evidence
                else:
                    shift(value)

    shift(events)
    record, die1, die2, asked = events[:4]
    del events[:4]
    old = old_delta["events"]
    offset = next(i for i, e in enumerate(old) if e["event_type"] == "attack_sequence_auto_selection_recorded")
    old[offset]["payload"]["result_id"] = record["payload"]["result"]["result_id"]
    old[offset - 1] = record
    old[offset + 1:offset + 3] = [die1, die2]
    old[-1] = asked
    key = asked["payload"]["request_id"]
    old_data["projection"]["pending_decision"].update(deepcopy(asked["payload"]))
    old_data["projection"]["battlefield_view"]["interaction"]["request_id"] = key
    old_meta["lifecycle_status"]["pending_request_id"] = key
    auto.finish(*history[-1])
    delta.update(from_revision=old_delta["to_revision"], supplied_cursor=old_delta["next_cursor"])

    # Replace the group fixture's placeholder after the fifth completion.
    # The last model and unit receipts follow the completion before A acts.
    deferred = [events.pop()] if events[-1]["event_type"] == DEPARTURE else []
    events.pop()

    def add(kind, payload):
        alias = f"view-event-{first.BASE[viewer] + 70000 + len(events):064x}"
        events.append(dict(event_type=kind, event_id=alias, payload=payload))

    add("attack_sequence_completed", dict(sequence_id=events[-1]["payload"]["sequence_id"],
                                         attacking_unit_instance_id=UNIT, attacker_player_id=A))
    events.extend(deferred)
    view = data["projection"]
    if not any(view["model_display_by_id"][model]["wounds_remaining"] for model in loop.MODELS):
        wipeout(history, view, events, add)
    updated, template, _ = loop.declare.prior.replies(viewer, deep)
    meta["lifecycle_status"] = updated["lifecycle_status"]
    view["pending_decision"] = template["projection"]["pending_decision"]
    view["battlefield_view"]["interaction"] = template["projection"]["battlefield_view"]["interaction"]
    add("decision_requested", deepcopy(probe.fresh.decision(view["pending_decision"])))
    history.append(auto.finish(meta, data, delta))
    for _, snapshot, _ in history:
        board = snapshot["projection"]
        cards = board["model_display_by_id"]
        for model in loop.MODELS:
            cards[model].update(keywords=KEYWORDS[:], faction_keywords=["CORE MARINES"])
        alive = any(cards[m]["wounds_remaining"] for m in loop.MODELS)
        board["unit_display_by_id"][TARGET].update(keywords=KEYWORDS[:] if alive else [],
                                                   faction_keywords=["CORE MARINES"] if alive else [])
    return history


class PairScoutLast495(unittest.TestCase):
    get = loop.PairScoutLoop495.get
    setUp = loop.PairScoutLoop495.setUp

    def stage(self, deep=False, specs=DEFAULT, **kwargs):
        self.pages = {p: deepcopy(pages(p, deep, specs, **kwargs)) for p in (A, B)}
        self.index = 0
        self.calls.clear()

    def advance(self):
        self.index += 1
        self.assertLessEqual(self.index, 5)
        self.assertEqual(self.calls, [A, A, A, B, B, B] * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots = probe.verify_pair_scout_last(self.saved, mode)
        self.assertEqual((self.index, self.calls), (5, [A, A, A, B, B, B] * 6))
        return shots

    def test_both_orders_resolve_all_five_rifles_and_stop_at_deep_strike(self):
        for deep, mode in ORDERS:
            for specs in (DEFAULT, (EMPTY,) * 5, (PASS,) * 5, (LOSS,) * 5, (LOSS,) * 4 + (PASS,),
                          (LOSS,) * 3 + (INJURY, LOSS), (EMPTY, EMPTY, INJURY, INJURY, INJURY)):
                with self.subTest(deep=deep, specs=specs):
                    self.stage(deep, specs)
                    before = deepcopy((self.saved, self.pages))
                    shots = self.verify(mode)
                    self.assertEqual(before, (self.saved, self.pages))
                    self.assertEqual([shot["pool"] for shot in shots], [1, 3, 0, 4, 2] if deep else [3, 1, 4, 0, 2])
                    self.assertEqual(shots[3]["automatic"]["faces"], shots[4]["faces"])
                    self.assertEqual(sum(len(shot["effects"]) for shot in shots), 10)
                    for viewer in (A, B):
                        events = self.pages[viewer][-1][2]["events"]
                        self.assertEqual(events[0]["event_type"], "decision_recorded")
                        self.assertEqual(events[-1]["payload"]["decision_type"], probe.SHOOTING)
                        self.assertLessEqual(len(events), 128)
                        self.assertFalse(any(e["event_type"] == "dice_rolled" and
                                             e["payload"]["spec"]["roll_type"] == "attack_sequence.hit" for e in events))

    def test_a_wounded_casualty_and_a_fresh_injury_change_two_cards(self):
        for deep, mode in ORDERS:
            for specs, explicit in ((DEFAULT, True), ((LOSS,) * 3 + (INJURY, LOSS), False)):
                self.stage(deep, specs)
                shots = self.verify(mode)
                earlier, = shots[3]["allocations"]
                casualty, wounded = shots[4]["allocations"]
                self.assertEqual((casualty["model"], casualty["chosen"], casualty["remaining"]),
                                 (earlier["model"], False, 0))
                self.assertNotEqual(wounded["model"], casualty["model"])
                self.assertEqual((wounded["chosen"], wounded["remaining"]), (explicit, 1))
                for viewer in (A, B):
                    view = self.pages[viewer][-1][1]["projection"]
                    cards = view["model_display_by_id"]
                    self.assertEqual(cards[casualty["model"]]["wounds_remaining"], 0)
                    self.assertEqual(cards[wounded["model"]]["wounds_remaining"], 1)
                    with patch.dict(cards[wounded["model"]], wounds_remaining=2), \
                            self.assertRaisesRegex(SystemExit, "Scout wounds disagree"):
                        self.verify(mode)

    def test_sole_healthy_scout_is_forced_even_if_both_saves_pass(self):
        for spec, remaining in ((LOSS, [1, 0]), (PASS, [2, 2]), (loop.HANDOFF, [1, 1])):
            self.stage(specs=(LOSS,) * 4 + (spec,))
            results = self.verify()[-1]["allocations"]
            self.assertEqual([r["remaining"] for r in results], remaining)
            self.assertEqual(len({r["model"] for r in results}), 1)
            self.assertFalse(any(r["chosen"] for r in results))
            for viewer in (A, B):
                events = self.pages[viewer][-1][2]["events"]
                self.assertFalse(any(e["event_type"] == "decision_requested" and
                                     e["payload"]["decision_type"] == probe.ALLOCATE_MODEL for e in events))
                self.assertEqual(sum(e["event_type"] == "primary_unit_destruction_recorded" for e in events),
                                 int(spec == LOSS))

    def test_last_survivor_saves_after_the_wounded_scout_falls(self):
        for deep, mode in ORDERS:
            self.stage(deep, (LOSS,) * 3 + (INJURY, loop.HANDOFF))
            shots = self.verify(mode)
            earlier, = shots[3]["allocations"]
            lost, survivor = shots[4]["allocations"]
            self.assertEqual(lost["model"], earlier["model"])
            self.assertNotEqual(lost["model"], survivor["model"])
            self.assertEqual((lost["remaining"], survivor["remaining"]), (0, 2))
            self.assertFalse(lost["chosen"] or survivor["chosen"])

    def test_scout_keywords_are_verified_at_declaration_and_between_rifles(self):
        self.stage(specs=(LOSS,) * 5)
        for viewer in (A, B):
            views = [data["projection"] for _, data, _ in self.pages[viewer]]
            for index, field in ((0, "keywords"), (2, "faction_keywords"), (4, "keywords")):
                view = views[index]
                for card in (view["unit_display_by_id"][TARGET], view["model_display_by_id"][loop.MODELS[0]]):
                    with self.subTest(viewer=viewer, index=index, field=field), patch.dict(card):
                        del card[field]
                        with self.assertRaisesRegex(SystemExit, "Scout .*keywords"):
                            self.verify()
                        self.assertEqual(self.index, index)
        # A consistent but incorrect declaration cannot become the reference.
        for history in self.pages.values():
            view = history[0][1]["projection"]
            for card in [view["unit_display_by_id"][TARGET], *(view["model_display_by_id"][m] for m in loop.MODELS)]:
                card["keywords"] = KEYWORDS[:-1]
        with self.assertRaisesRegex(SystemExit, "Scout .*keywords"):
            self.verify()
        self.assertEqual(self.index, 0)

    def test_each_scout_keeps_both_keyword_lists_after_wipeout(self):
        self.stage(specs=(LOSS,) * 5)
        for viewer in (A, B):
            cards = self.pages[viewer][-1][1]["projection"]["model_display_by_id"]
            for model in loop.MODELS:
                for field in ("keywords", "faction_keywords"):
                    for wrong in ([], ["changed"]):
                        with self.subTest(viewer=viewer, model=model, field=field, wrong=wrong), \
                                patch.dict(cards[model], {field: wrong}), \
                                self.assertRaisesRegex(SystemExit, "Scout model keywords"):
                            self.verify()

    def test_only_a_wiped_out_unit_clears_both_keyword_lists(self):
        for final in (PASS, LOSS):
            self.stage(specs=(LOSS,) * 4 + (final,))
            for viewer in (A, B):
                view = self.pages[viewer][-1][1]["projection"]
                unit = view["unit_display_by_id"][TARGET]
                cards = view["model_display_by_id"]
                for field, expected in (("keywords", KEYWORDS), ("faction_keywords", ["CORE MARINES"])):
                    for wrong in ((expected, None) if final == LOSS else ([], ["changed"])):
                        with self.subTest(viewer=viewer, final=final, field=field, wrong=wrong), \
                                patch.dict(unit, {field: wrong}), \
                                self.assertRaisesRegex(SystemExit, "Scout unit keywords"):
                            self.verify()
                    if final == PASS:
                        survivor, = [cards[m] for m in loop.MODELS if cards[m]["wounds_remaining"]]
                        with self.subTest(viewer=viewer, field=field), patch.dict(survivor, {field: []}), \
                                self.assertRaisesRegex(SystemExit, "Scout model keywords"):
                            self.verify()

    def test_fifth_allocations_restart_at_the_correct_end_and_match_both_histories(self):
        specs = (EMPTY,) * 4 + (PASS,)
        for deep, mode in ORDERS:
            for ordinal in (0, 1):
                self.stage(deep, specs, wrong_choice=(5, ordinal))
                with self.assertRaisesRegex(SystemExit, "finite answer"):
                    self.verify(mode)
                self.pages[B] = pages(B, deep, specs)
                with self.assertRaisesRegex(SystemExit, "players disagree"):
                    self.verify(mode)

    def test_resumption_binds_the_original_first_offer_and_both_automatic_dice(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            *_, fourth, last = self.pages[viewer]
            old = fourth[2]["events"]
            meta, data, delta = last
            events = delta["events"]
            record, decline = events[0]["payload"], events[1]["payload"]
            offered = [e["payload"] for e in events if e["event_type"] == "decision_requested"]
            die = offered[0]["payload"]["stratagem_context"]["trigger_payload"]
            previous = old[-1]["payload"]
            hits = loop.prior.saves.wounds.steps(events, "hit")
            for row, change in (
                (delta, dict(supplied_cursor=self.pages[other][-2][0]["event_cursor"])),
                (delta, dict(from_revision=delta["from_revision"] - 1)), (delta, dict(resync_required=True)),
                (data, dict(visibility_role="administrator")), (meta["visibility"], dict(player_id=other)),
                (record, dict(request=old[3]["payload"])), (record, dict(record_id=old[0]["payload"]["record_id"])),
                (record["result"], dict(selected_option_id="unknown")), (decline, dict(player_id=B)),
                (decline, dict(request_id=offered[0]["request_id"])), (events[0], dict(event_id=old[-1]["event_id"])),
                (die, dict(roll_id=old[-3]["payload"]["roll_id"])), (hits[1], dict(attack_index=0)),
                (offered[0], dict(request_id=previous["request_id"])),
                (offered[0]["payload"], dict(legal_action_fingerprint=previous["payload"]["legal_action_fingerprint"])),
                (offered[0]["payload"]["opportunity_window"], dict(anchor_event_ids=[old[-3]["event_id"]])),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_wipeout_binds_all_five_departures_last_casualty_and_live_board(self):
        self.stage(specs=(LOSS,) * 5)
        for viewer in (A, B):
            meta, data, delta = self.pages[viewer][-1]
            view, events = data["projection"], delta["events"]
            destroyed, = [e for e in events if e["event_type"] == "model_destroyed"]
            target = destroyed["payload"]["model_instance_id"]
            edge = events[-3]["payload"]["primary_battlefield_departure_state"]
            receipt = events[-2]["payload"]
            unit = receipt["primary_unit_destruction_state"]
            departures = unit["source_battlefield_departure_ids"]
            self.assertEqual(len(set(departures)), 5)
            self.assertEqual(receipt["source_model_destroyed_event_id"], destroyed["event_id"])
            self.assertEqual(edge["departed_component_unit_instance_ids"], [TARGET])
            pieces = view["battlefield_view"]["authoritative"]["models_by_id"]
            for row, change in (
                (edge, dict(departed_component_unit_instance_ids=[])), (edge, dict(removed_model_instance_ids=[])),
                (receipt, dict(source_model_destroyed_event_id=events[-3]["event_id"])),
                (unit, dict(destroyed_player_id=A)), (unit, dict(source_battlefield_departure_ids=departures[:-1])),
                (unit, dict(source_battlefield_departure_ids=departures[1:] + departures[1:2])),
                (unit, dict(source_id=edge["occurrence_id"])), (unit, dict(started_turn_objective_marker_ids=["stale"])),
                (unit["destruction_attribution"], dict(attacking_model_instance_id=target)),
                (pieces[target], dict(state="placed")), (view["model_display_by_id"][target], dict(wounds_remaining=1)),
                (view["unit_display_by_id"][TARGET], dict(model_instance_ids=[])),
                (view["public_army_rosters"][1], dict(unit_selections=[])),
                (view["public_command_point_ledgers"][0], dict(command_points=0)),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                (view["public_secondary_mission_card_states"][2], dict(status="discarded")),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_only_the_exact_completion_and_unanswered_deep_strike_stop(self):
        self.stage()
        for viewer in (A, B):
            meta, data, delta = self.pages[viewer][-1]
            view, events = data["projection"], delta["events"]
            bearer, completion, request = [e["payload"] for e in events[-3:]]
            pending = view["pending_decision"]
            for row, change in (
                (bearer, dict(model_instance_ids=[])), (completion, dict(attack_phase="shooting")),
                (completion, dict(sequence_id="foreign")), (completion, dict(attacker_player_id=B)),
                (meta["lifecycle_status"], dict(actor_id=B)), (view, dict(current_battle_phase="charge")),
                (request, dict(actor_id=B)), (request, dict(options=[])),
                (pending["options"][0]["payload"], dict(unit_instance_id=UNIT)),
                (pending["options"][1]["payload"], dict(skipped_unit_ids=[UNIT, probe.DEEP])),
                (pending["interaction"]["constraints"], dict(candidate_option_ids=[])),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()
            extra = deepcopy((meta, data, delta))
            extra[2]["events"].append(dict(event_type="decision_recorded", event_id="view-event-" + "e" * 64,
                                           payload={}))
            with patch.dict(self.pages, {viewer: [*self.pages[viewer][:-1], auto.finish(*extra)]}), \
                    self.assertRaisesRegex(SystemExit, "answered Deep Strike"):
                self.verify()

    def test_mode_and_last_prompt_are_distinct_from_automatic_stop(self):
        self.stage()
        with self.assertRaisesRegex(SystemExit, "last Scout rifle mode"):
            self.verify(auto.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "automatic selection mode"):
            probe.verify_pair_scout_auto(self.saved, SCOUT_FIRST)
        with patch("builtins.input", side_effect=lambda: self.advance() if self.index < 4 else "skip"), \
                redirect_stdout(io.StringIO()), self.assertRaisesRegex(SystemExit, "empty line"):
            probe.verify_pair_scout_last(self.saved, SCOUT_FIRST)
        self.assertEqual(self.index, 4)

    def test_cli_summary_never_reveals_receipts_aliases_or_models(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        before = receipt.read_bytes()
        output = self.enterContext(redirect_stdout(io.StringIO()))
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, mode in ORDERS:
            self.stage(deep, (LOSS,) * 5)
            probe.run([mode, str(receipt)])
        self.stage()
        del self.pages[B][-1][2]["events"][-2]["payload"]["sequence_id"]
        with self.assertRaises(SystemExit) as error:
            probe.run([SCOUT_FIRST, str(receipt)])
        self.assertEqual(receipt.read_bytes(), before)
        report = output.getvalue()
        self.assertEqual(report.count("PASS - both histories"), 2)
        self.assertEqual(report.count("Press Enter with A's Deep Strike or End Shooting choice unanswered."), 3)
        for text in ("first displayed group four times", "last displayed group four times",
                     "declined 30 Command Re-rolls for free", "B made 4 allocation choices", "B lost 5 Scouts.",
                     "Core handled 6 automatically", "1 CP and 0 VP each", "All ten hit dice kept."):
            self.assertIn(text, report)
        for private in ("synthetic", "view-", first.SESSION, UNIT, TARGET, str(root)):
            self.assertNotIn(private, report + str(error.exception))
