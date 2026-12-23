"""Synthetic GETs through ordinary round-two Ingress and B's unanswered Fire Overwatch."""

import io
import os
import runpy
import tempfile
import unittest
from contextlib import ExitStack, redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_second495.py"))))
pair, first, probe, A, B = prior.pair, prior.first, prior.probe, prior.A, prior.B
SCOUT_FIRST = "--verify-pair-arrival-scout-first"
DEEP_FIRST = "--verify-pair-arrival-deep-first"
payloads = prior.payloads
VEHICLE = first.VEHICLE
MODEL, = first.prior.UNITS[VEHICLE]
KIND = "strategic_reserves"
ARRIVE = "submit_placement_proposal"


def reserve():
    destruction = dict(source_id="gw-11e-warhammer-event-companion-v1-1-2026-07:scoring:player-a:"
                                 "primary-immovable-object:reserve-destruction",
                       timing_kind="end_of_battle_round_n", battle_round=3, only_declare_battle_formations=True,
                       exclude_during_battle_strategic_reserves=True)
    return dict(status="in_reserves", player_id=A, unit_instance_id=VEHICLE, reserve_kind=KIND,
                declared_during_step="declare_battle_formations", reserve_origin="declare_battle_formations",
                points_contribution=300, source_rule_ids=[KIND], embarked_unit_instance_ids=[],
                entered_reserves_battle_round=None, entered_reserves_phase=None, required_arrival_battle_round=None,
                required_arrival_phase=None, required_arrival_placement_kind=None, required_arrival_source_rule_id=None,
                arrived_battle_round=None, arrived_phase=None, post_arrival_restrictions=[], restriction_battle_round=None,
                large_model_exception_used=False, destruction_deadline_policy=destruction,
                destroyed_at_end_of_battle=False, destroyed_battle_round=None)


def replies(viewer, deep=False):
    meta, data, delta = prior.replies(viewer, deep)
    view = data["projection"]
    events = delta["events"]
    unit, selection, selected, action = [deepcopy(e["payload"]) for e in events[-4:]]
    scope = dict(game_id=first.GAME, battle_round=2, active_player_id=A, phase="movement", step="move_units",
                 unit_instance_id=VEHICLE)

    def alias(family):
        return f"view-{family}-{first.BASE[viewer] + 3000 + len(events):064x}"

    def add(kind, body):
        events.append(dict(event_id=alias("event"), event_type=kind, payload=deepcopy(body)))
        return events[-1]["event_id"]

    def answer(request, body=None):
        option = request["options"][0]
        result = dict(actor_id=A, decision_type=request["decision_type"], request_id=request["request_id"],
                      result_id=alias("result"), selected_option_id=option["option_id"],
                      payload=body if body is not None else option["payload"])
        add("decision_recorded", dict(request=request, result=result, record_id=alias("record")))
        return dict(request_id=result["request_id"], result_id=result["result_id"])

    for rejected in ((True, False) if deep else (False,)):
        result = answer(action)
        add("reinforcement_unit_selected", dict(scope, **result, selected_move_type="ingress",
                                                phase_body_status="reinforcement_unit_selected"))
        source = dict(request_id=alias("request"), source_decision_request_id=result["request_id"],
                      source_decision_result_id=result["result_id"], spatial_context_hash="a" * 64,
                      placement_kinds=[KIND], proposal_kind="strategic_reserves_placement")
        context = dict(step="move_units", reserve_state=reserve(), component_unit_instance_ids=[VEHICLE],
                       model_instance_ids=[MODEL])
        proposal = dict(source, context=context, game_id=first.GAME, phase="movement", battle_round=2, actor_id=A,
                        decision_type=ARRIVE, unit_instance_id=VEHICLE, movement_phase_action=None)
        option = dict(option_id="submit_parameterized_payload", label="Submit Parameterized Payload",
                      payload=dict(submission_kind="parameterized"))
        request = dict(request_id=source["request_id"], actor_id=A, decision_type=ARRIVE,
                       options=[option], payload=dict(proposal_request=proposal))
        add("decision_requested", request)
        add("placement_proposal_requested", dict(scope, **source, phase_body_status="placement_proposal_required"))
        pose = dict(position=dict(x=7, y=55 if rejected else 57, z=0), facing=dict(degrees=0))
        owner = dict(player_id=A, unit_instance_id=VEHICLE, army_id="army-alpha")
        placement = dict(owner, model_placements=[dict(owner, model_instance_id=MODEL, pose=pose)])
        body = dict(proposal_request_id=request["request_id"], proposal_kind=source["proposal_kind"],
                    placement_kind=KIND, unit_instance_id=VEHICLE, attempted_placement=placement)
        outcome = dict(scope, **answer(request, body), placement_kind=KIND)
        if rejected:
            violation = dict(violation_code="strategic_reserves_edge_distance", model_instance_id=MODEL,
                             message="Strategic Reserves model is not wholly within 6 inches of an edge.",
                             blocker_id=None, battlefield_edge=None)
            policy = dict(policy_kind="neighbor_count", max_horizontal_inches=2, max_vertical_inches=5,
                          max_unit_span_inches=9, max_all_models_distance_inches=None,
                          large_unit_model_count_threshold=None, required_neighbors_small_unit=1,
                          required_neighbors_large_unit=None)
            coherence = dict(status="coherent", ruleset_descriptor_hash=meta["ruleset_descriptor_hash"],
                             unit_instance_id=VEHICLE, coherency_policy=policy, model_instance_ids=[MODEL],
                             offending_model_instance_ids=[], violations=[])
            event_id = add("reinforcement_placement_invalid", dict(outcome, violations=[violation],
                           phase_body_status="reinforcement_placement_invalid", coherency_result=coherence))
            add("movement_setup_failed", dict(game_id=first.GAME, battle_round=2, active_player_id=A, phase="movement",
                unit_instance_id=VEHICLE, request_id=outcome["request_id"], result_id=outcome["result_id"],
                invalid_event_id=event_id, selection_request_id=unit["request_id"],
                selection_result_id=selection["result"]["result_id"], source_observation_row_id="rule:03:03.02.01:1",
                source_observation_sha256="28bc62101a93e202a54e55347fd55736350d1afd0fb33eec725ee818b01d48e8"))
            unit.update(request_id=alias("request"))
            add("decision_requested", unit)
            add("movement_unit_selected", dict(selected, **answer(unit)))
            action.update(request_id=alias("request"))
            add("decision_requested", action)
            continue
        transition = dict(model_instance_id=MODEL, pose=pose, placement_kind=KIND, source_rule_id=KIND,
                          source_step="move_units", source_phase="movement", source_event_id=None)
        add("reinforcement_unit_arrived", dict(outcome, player_id=A, component_unit_instance_ids=[VEHICLE],
            phase_body_status="reinforcement_unit_arrived", movement_phase_action="set_up",
            large_model_exception_used=False, post_arrival_restrictions=[],
            rules_unit_placement=dict(rules_unit_instance_id=VEHICLE, component_unit_placements=[placement]),
            transition_batch=dict(removals=[], displacements=[], placements=[transition])))

    # Reissue A's Movement end and B's unanswered reaction with new viewer aliases,
    # but the same catalog record as both earlier reactions.
    with patch.dict(first.BASE, {viewer: first.BASE[viewer] + 4000}):
        latest, final, stream = pair.replies(viewer, final=True, deep_first=deep, vehicle_second=not deep)
    tail = stream["events"][-5:]
    tail[0]["payload"]["unarrived_reserve_count"] = 0
    old = next(r for r in payloads(events, "decision_requested") if r["decision_type"] == probe.REACTION)
    catalog = old["payload"]["proposal_request"]["catalog_record"]
    end = final["projection"]

    def reissue(obj):
        if isinstance(obj, dict):
            if "battle_round" in obj:
                obj["battle_round"] = 2
            if "descriptor_id" in obj:
                obj["descriptor_id"] = obj["descriptor_id"].replace("round-01", "round-02")
            if "catalog_record" in obj:
                obj["catalog_record"] = deepcopy(catalog)
            for child in obj.values():
                reissue(child)
        elif isinstance(obj, list):
            for child in obj:
                reissue(child)

    meta["lifecycle_status"] = latest["lifecycle_status"]
    for name in ("pending_decision", "pending_proposal"):
        view[name] = end[name]
        reissue(view[name])
    reissue(tail)
    events.extend(tail)
    board = view["battlefield_view"]
    board["interaction"].update(end["battlefield_view"]["interaction"])
    board["authoritative"]["models_by_id"][MODEL].update(
        state="placed", pose=dict(position=dict(x_inches=7, y_inches=57, z_inches=0), facing_degrees=0))
    return pair.skip.finish(meta, data, delta)


class PairArrival495(unittest.TestCase):
    get = pair.Pair495.get
    prepare = prior.PairSecond495.prepare

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=first.SESSION))
        self.prepare()
        self.stage()

    def stage(self, deep=False):
        self.responses = {p: replies(p, deep) for p in (A, B)}

    def verify(self, mode=SCOUT_FIRST):
        probe.verify(self.saved, 23, pair_stop=mode)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_both_layouts_have_exact_history_and_no_reaction_answer(self):
        for deep, mode, other, sizes, count in ((False, SCOUT_FIRST, DEEP_FIRST, [236, 234], 25),
                                                (True, DEEP_FIRST, SCOUT_FIRST, [243, 241], 27)):
            self.prepare(deep)
            self.stage(deep)
            self.assertEqual([len(r[2]["events"]) for r in self.responses.values()], sizes)
            for reply in self.responses.values():
                events = reply[2]["events"]
                self.assertEqual(len(payloads(events, "decision_recorded")), count)
                self.assertEqual(len(payloads(events, "reinforcement_placement_invalid")), int(deep))
                self.assertEqual(events[-1]["payload"]["actor_id"], B)
            before = deepcopy(self.responses)
            self.verify(mode)
            self.assertEqual(self.responses, before)
            with self.assertRaisesRegex(SystemExit, "deployment layout"):
                self.verify(other)

    def test_each_player_must_show_the_issued_ingress_and_exact_arrival(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            ingress, placement = payloads(events, "decision_recorded")[-2:]
            proposal = events[-9]["payload"]["payload"]["proposal_request"]
            notice = events[-8]["payload"]
            arrival = events[-6]["payload"]
            attempted = placement["result"]["payload"]["attempted_placement"]
            applied = arrival["rules_unit_placement"]["component_unit_placements"][0]
            transition = arrival["transition_batch"]["placements"][0]
            for obj, change in (
                (ingress["result"], dict(selected_option_id="remain_stationary")),
                (events[-10]["payload"], dict(result_id=placement["result"]["result_id"])),
                (proposal, dict(source_decision_request_id=proposal["request_id"])),
                (proposal["context"]["reserve_state"], dict(embarked_unit_instance_ids=[first.DEEP])),
                (proposal["context"], dict(model_instance_ids=[first.DEEP])),
                (notice, dict(spatial_context_hash="b" * 64)),
                (placement["result"]["payload"], dict(placement_kind="deep_strike")),
                (attempted["model_placements"][0]["pose"]["position"], dict(y=55)),
                (applied["model_placements"][0], dict(model_instance_id=first.DEEP)),
                (arrival, dict(large_model_exception_used=True)),
                (transition["pose"]["position"], dict(x=8)), (transition, dict(source_step="other")),
                (events[-5]["payload"], dict(unarrived_reserve_count=1)),
                (events[-4]["payload"], dict(battle_round=1)),
                (events[-3]["payload"]["timing_window"], dict(active_player_id=B)),
                (events[-2]["payload"], dict(request_id=proposal["request_id"])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_rejection_requires_matching_invalid_event_and_fresh_reselection(self):
        self.prepare(True)
        self.stage(True)
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            records = payloads(events, "decision_recorded")[-6:]
            invalid, = payloads(events, "reinforcement_placement_invalid")
            failed, = payloads(events, "movement_setup_failed")
            attempted = records[2]["result"]["payload"]["attempted_placement"]
            for obj, change in (
                (attempted["model_placements"][0]["pose"]["position"], dict(y=57)),
                (invalid, dict(request_id=records[-1]["request"]["request_id"])),
                (invalid["violations"][0], dict(violation_code="not_edge_distance")),
                (invalid["coherency_result"], dict(model_instance_ids=[])),
                (failed, dict(invalid_event_id=events[-6]["event_id"])),
                (failed, dict(selection_result_id=records[3]["result"]["result_id"])),
                (records[3]["result"], dict(selected_option_id=first.SCOUT)),
                (records[4]["result"], dict(result_id=records[1]["result"]["result_id"])),
                (records[5]["result"], dict(request_id=records[2]["result"]["request_id"])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify(DEEP_FIRST)
            # Even if every retry reference is consistent, the first request cannot be reused.
            issued = records[0]["request"]["request_id"]
            for obj in (events[-15]["payload"], records[3]["request"], records[3]["result"], events[-13]["payload"]):
                obj["request_id"] = issued
            with self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                self.verify(DEEP_FIRST)
            self.stage(True)

    def test_final_board_reaction_cards_and_points_bind_both_views(self):
        for viewer in (A, B):
            meta, data, delta = self.responses[viewer]
            view = data["projection"]
            board = view["battlefield_view"]
            model = board["authoritative"]["models_by_id"][MODEL]
            for obj, change in (
                (model, dict(state="reserves", pose=None)),
                (model["state_context"], dict(reserve_kind=None)),
                (model["state_context"], dict(transport_unit_instance_id=VEHICLE)),
                (model["pose"]["position"], dict(y_inches=55)), (model["pose"], dict(facing_degrees=90)),
                (view["public_command_point_ledgers"][1], dict(command_points=2)),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                (view["public_secondary_mission_card_states"][0], dict(status="discarded")),
                (meta["lifecycle_status"], dict(actor_id=A)),
                (view["pending_decision"], dict(actor_id=A)),
                (view["pending_proposal"]["context"], dict(battle_round=1)),
                (board["interaction"], dict(selected_or_acting_entity_ids=[VEHICLE])),
                (delta["events"][-1]["payload"], dict(actor_id=A)),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_checkpoint_cannot_be_skipped_or_answered(self):
        with self.assertRaisesRegex(SystemExit, "wrong Fixed pair checkpoint"):
            probe.verify(self.saved, 21, pair_stop=SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "wrong Fixed pair checkpoint"):
            probe.verify(self.saved, 23, pair_stop=prior.SCOUT_FIRST)
        for viewer in (A, B):
            self.responses[viewer] = prior.replies(viewer)
            with self.assertRaises(SystemExit):
                self.verify()
            self.stage()
            reply = self.responses[viewer]
            events = reply[2]["events"]
            events.append(dict(event_id="view-event-" + "e" * 64, event_type="decision_recorded",
                               payload=events[-7]["payload"]))
            pair.skip.finish(*reply)
            with self.assertRaisesRegex(SystemExit, "incomplete or stale history"):
                self.verify()
            self.stage()

    def test_cli_reuses_the_private_receipt_and_prints_only_summary(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        for deep, start, stop in ((False, prior.SCOUT_FIRST, SCOUT_FIRST), (True, prior.DEEP_FIRST, DEEP_FIRST)):
            path = root / ("p4rd495-" + ("b" if deep else "a") * 32 + ".json")
            self.responses = {p: pair.replies(p, deep_first=deep) for p in (A, B)}
            probe.run(["--prepare-pair", str(path)])
            original = path.read_bytes()
            self.responses = {p: prior.replies(p, deep) for p in (A, B)}
            with ExitStack() as stack:
                _, enter = prior.prior.stationary.PairRound495.watch(self, probe, stack)
                probe.run([start, str(path)])
                self.assertEqual(enter.call_count, 2)
            self.stage(deep)
            with ExitStack() as stack:
                _, enter = prior.prior.stationary.PairRound495.watch(self, probe, stack)
                probe.run([stop, str(path)])
                self.assertEqual(enter.call_count, 2)
            self.assertEqual(path.read_bytes(), original)
        result = output.getvalue()
        self.assertEqual(result.count("B's unanswered Fire Overwatch"), 2)
        self.assertIn("reselection after a recorded rejection", result)
        self.assertIn("direct placement", result)
        for private in (first.SESSION, "synthetic", "view-", first.SCOUT, first.VEHICLE, str(root)):
            self.assertNotIn(private, result)


if __name__ == "__main__":
    unittest.main()
