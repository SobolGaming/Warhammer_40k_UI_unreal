"""Synthetic Standard GETs for both Fixed players through A's first round-two Movement offer."""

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

pair = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair495.py"))))
first, skip, probe = pair.first, pair.skip, pair.probe
A, B, GAME = first.A, first.B, first.GAME
SCOUT = probe.SCOUT[B]
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-round-scout-first", "--verify-pair-round-deep-first"
SECOND = dict(game_id=GAME, active_player_id=B, battle_round=1)
THIRD = dict(game_id=GAME, active_player_id=A, battle_round=2)
CHECKPOINT = "primary_scoring_commit_checkpoint_recorded"


def payloads(events, kind):
    return [event["payload"] for event in events if event["event_type"] == kind]


def replies(viewer, *, deep=False, vehicle_second=True):
    meta, data, delta = skip.replies(viewer, vehicle_second, deep)
    view, events = data["projection"], delta["events"]
    events.pop()  # B has Fixed cards, so no Tactical draw.
    start = pair.replies(viewer, deep_first=deep)[1]["projection"]
    for key in ("public_secondary_mission_choices", "public_secondary_mission_card_states"):
        view[key] = start[key]

    def alias(kind, n):
        return f"view-{kind}-{first.BASE[viewer] + n:064x}"

    def add(kind, payload):
        events.append(dict(event_id=alias("event", len(events) + 1), event_type=kind, payload=deepcopy(payload)))

    def evidence(turn, snapshot, n):
        source = dict(turn, phase="command", timing="turn_start", record_id=alias("record", n))
        return dict(turn, primary_rules_unit_turn_start_snapshot=deepcopy(snapshot),
                    primary_objective_turn_start_state=dict(turn, player_id=turn["active_player_id"],
                                                            source_objective_control_record=source))

    snapshots = view["primary_rules_unit_turn_start_snapshots"]
    payloads(events, "primary_turn_start_evidence_recorded")[0].update(evidence(first.TURN, snapshots[0], 21))
    ledgers = view["public_command_point_ledgers"]
    gains = payloads(events, "command_points_gained")
    step = payloads(events, "command_step_started")[0]
    for i, ledger in enumerate(ledgers):
        tx = ledger["transactions"][0]
        tx["transaction_id"] = f"command-point:{ledger['player_id']}:round-01:000001"
        gains[i]["transaction"] = deepcopy(tx)
        step["command_point_gains"][i]["transaction"] = deepcopy(tx)

    def control(turn, phase, n):
        add("end_boundary_objective_control_determined", dict(game_id=GAME, battle_round=turn["battle_round"],
            phase=phase, record_ids=[alias("record", n)],
            source_rule_id="gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first"))

    def window_payload(turn, n, trigger, phase):
        prefix = f"timing-window:{GAME}:round-{turn['battle_round']:02d}"
        if trigger.endswith("_battle_round"):
            prefix += ":battle-round"
            step = "battle_round"
        else:
            prefix += ":turn:" + turn["active_player_id"]
            if phase:
                prefix += ":phase:" + phase
            step = phase or "player_turn"
        rule = "core-rules-lifecycle-timing"
        edge = trigger.split("_")[0]
        if trigger == "during_phase":
            edge, step, rule = "abilities", "command_abilities", "rule:08:08.04:1"
        descriptor = dict(descriptor_id=f"{prefix}:{edge}:descriptor", trigger_kind=trigger, phase=phase,
                          source_rule_id=rule, source_step=step, metadata=None)
        timing = dict(turn, window_id=alias("window", n), phase=phase, descriptor=descriptor, trigger_event_id=None)
        order = ["non_mission_rules", "mission_rules"] if edge == "end" else []
        return dict(timing_window=timing, resolution_order=order)

    # Supply all descriptor fields for the shortened opening fixture.
    for event in ("timing_window_opened", "timing_window_resolved"):
        for i, row in enumerate(payloads(events, event)[:6]):
            timing = row["timing_window"]
            row.update(window_payload(first.TURN, i, timing["descriptor"]["trigger_kind"], timing["phase"]))

    def window(turn, n, trigger, phase=None, *, body=None):
        opened = window_payload(turn, n, trigger, phase)
        add("timing_window_opened", opened)
        if body:
            body()
        add("timing_window_resolved", opened)

    def scoring(turn, phase, n):
        if viewer == turn["active_player_id"]:
            checkpoint = dict(turn, phase=phase, schema_version="primary-mission-boundary-checkpoint-v1",
                              player_id=viewer, boundary_kind="primary_scoring_commit", active_primary_marker_jsons=[],
                              active_secondary_mission_ids=["assassination", "bring-it-down"])
            add(CHECKPOINT, dict(scoring_player_id=viewer, checkpoint=checkpoint, scoring_boundary_kind="ordinary",
                                 objective_control_record_id=alias("record", n)))

    def transition(turn, before, after):
        status = "move_units_complete" if before == "movement" else before + "_phase_complete"
        add("battle_phase_completed", dict(turn, completed_phase=before, next_phase=after, phase_body_status=status))

    def command_end(turn, n):
        shock = deepcopy(payloads(events, "battle_shock_step_snapshot_created")[0])
        if turn == SECOND:
            scouts = shock["battle_shock_candidate_inventory"][1]
            scouts.update(unit_instance_id=SCOUT, component_unit_instance_ids=[SCOUT])
            scouts["below_half_strength_context"].update(player_id=B, unit_instance_id=SCOUT)
            shock["battle_shock_candidate_inventory"] = [scouts]
        add("battle_shock_step_snapshot_created", dict(shock, **turn))
        add("battle_shock_step_completed", dict(turn, phase="command", battle_shock_test_count=0,
                                               battle_shock_results=[], completed_battle_shock_test_request_ids=[]))
        window(turn, n, "during_phase", "command")
        control(turn, "command", n)
        window(turn, n + 1, "end_phase", "command")
        if turn == THIRD:
            scoring(turn, "command", n)
        transition(turn, "command", "movement")
        window(turn, n + 2, "start_phase", "movement")
        add("movement_phase_entered", dict(turn, phase="movement"))

    def answer(request, n, *, decline=False):
        add("decision_requested", request)
        selected = request["options"][-1]
        ids = dict(request_id=request["request_id"], result_id=alias("result", n))
        result = dict(ids, actor_id=request["actor_id"], decision_type=request["decision_type"],
                      selected_option_id=selected["option_id"], payload=dict(submission_kind="decline_stratagem_window")
                      if decline else selected["payload"])
        record = dict(request=request, record_id=alias("record", n), result=result)
        add("decision_recorded", record)
        return ids, record

    command_end(SECOND, 22)
    move = dict(SECOND, phase="movement")
    option = dict(option_id=SCOUT, label="CORE Intercessor-like Infantry", payload=dict(
        unit_instance_id=SCOUT, component_unit_instance_ids=[SCOUT], model_instance_ids=skip.UNITS[SCOUT],
        unit_location="battlefield"))
    select = dict(actor_id=B, request_id=alias("request", 12), decision_type="select_movement_unit",
                  payload=dict(move, source_rule_id=first.RULE), options=[option])
    ids, _ = answer(select, 23)
    add("movement_unit_selected", dict(move, **ids, source_rule_id=first.RULE, phase_body_status="unit_selected",
                                       unit_instance_id=SCOUT, unit_location="battlefield"))
    action = pair.holds.action_offer(alias("request", 13), SCOUT)
    action.update(actor_id=B)
    action["payload"].update(active_player_id=B)
    ids, _ = answer(action, 24)
    add("movement_activation_completed", dict(move, **ids, **action["options"][-1]["payload"],
                                              phase_body_status="activation_complete"))
    add("move_units_completed", dict(move, step="move_units", phase_body_status="move_units_complete",
                                     unarrived_reserve_count=0))
    control(SECOND, "movement", 25)

    def reaction():
        request = deepcopy(next(p for p in payloads(events, "decision_requested")
                                if p["decision_type"] == pair.holds.REACTION))
        key, timing_id = alias("request", 14), alias("window", 26)
        request.update(actor_id=A, request_id=key)
        payload = request["payload"]
        opening = payload["reaction_window"]
        opening["eligible_player_ids"] = [A]
        timing = opening["timing_window"]
        timing.update(active_player_id=B, window_id=timing_id)
        timing["descriptor"]["metadata"].update(timing_window_id=timing_id)
        for handler in (payload, payload["handler_payload"]):
            proposal = handler["proposal_request"]
            proposal.update(actor_id=A, request_id=key)
            proposal["context"].update(active_player_id=B, player_id=A, timing_window_id=timing_id)
            proposal["context"]["trigger_payload"].update(timing_window_id=timing_id)
        parent = dict(reaction_window=opening, parent_phase="movement", parent_step=pair.holds.STEP)
        add("reaction_window_opened", dict(parent, request_id=key))
        ids, record = answer(request, 26, decline=True)
        add("stratagem_window_declined", dict(move, **ids, player_id=A, decision_type=pair.holds.REACTION,
                                              trigger_kind="end_phase", timing_window_id=timing_id))
        for name in ("reaction_window_resolved", "reaction_parent_resumed"):
            add(name, dict(parent, decision_record=record))

    window(SECOND, 25, "end_phase", "movement", body=reaction)
    transition(SECOND, "movement", "shooting")
    window(SECOND, 27, "start_phase", "shooting")
    shooting = dict(SECOND, phase="shooting")
    done = dict(shooting, phase_body_status="shooting_phase_complete", skipped_unit_ids=[SCOUT])
    options = [dict(option_id=SCOUT, label=option["label"], payload=dict(unit_instance_id=SCOUT)),
               dict(option_id="complete_shooting_phase", label="Complete Shooting Phase",
                    payload=dict(done, submission_kind="complete_shooting_phase"))]
    answer(dict(actor_id=B, decision_type="select_shooting_unit", request_id=alias("request", 15),
                payload=shooting, options=options), 27)
    add("shooting_phase_completion_declared", done)
    add("shooting_phase_completed", dict(done, phase_body_status="complete"))
    control(SECOND, "shooting", 28)
    window(SECOND, 28, "end_phase", "shooting")
    transition(SECOND, "shooting", "charge")
    window(SECOND, 29, "start_phase", "charge")
    add("charge_phase_completed", dict(SECOND, phase="charge", skipped_unit_ids=[],
                                       phase_body_status="charge_phase_complete"))
    control(SECOND, "charge", 29)
    window(SECOND, 30, "end_phase", "charge")
    transition(SECOND, "charge", "fight")
    window(SECOND, 31, "start_phase", "fight")

    def fight(name):
        row = deepcopy(payloads(events, name)[0])
        row["active_player_id"] = B
        state = row["fight_phase_state"]
        state["active_player_id"] = B
        for key in ("pile_in_state", "consolidate_state"):
            state[key]["next_player_id"] = B
            # Keep the canonical [A, B] list from A's completed steps.
        add(name, row)

    for name in ("fight_phase_started", "pile_in_step_completed", "fight_step_completed", "consolidate_step_completed"):
        fight(name)
    control(SECOND, "fight", 30)
    window(SECOND, 32, "end_phase", "fight", body=lambda: fight("fight_phase_completed"))
    control(SECOND, "fight", 31)
    window(SECOND, 33, "end_turn", body=lambda: scoring(SECOND, "fight", 31))
    window(first.TURN, 34, "end_battle_round")
    snapshots.append(dict(THIRD, snapshot_id="turn-three",
                          rules_unit_memberships=deepcopy(snapshots[0]["rules_unit_memberships"])))
    add("primary_turn_start_evidence_recorded", evidence(THIRD, snapshots[2], 32))
    transition(THIRD, "fight", "command")
    window(THIRD, 35, "start_battle_round")
    window(THIRD, 36, "start_turn")
    window(THIRD, 37, "start_phase", "command")
    command = dict(THIRD, phase="command")
    for name in ("command_phase_start_synchronous_hooks_completed", "command_phase_start_effect_pass_completed",
                 "command_phase_start_boundary_completed"):
        add(name, command)
    gains = []
    for ledger in ledgers:
        player = ledger["player_id"]
        source = dict(player_id=player, battle_round=2, source_kind="command_phase_start",
                      source_id="gw-11e-core-rules:command-phase:gain-core-cp:round-02:active-player-a")
        tx = dict(source, amount=1, cap_exempt=True, transaction_id=f"command-point:{player}:round-02:000003")
        ledger["command_points"] = 3
        ledger["transactions"].append(tx)
        gain = dict(source, transaction=tx, requested_amount=1, applied_amount=1, status="applied", capped_reason=None)
        add("command_points_gained", gain)
        gains.append(gain)
    add("command_step_started", dict(command, command_point_gains=gains))
    add("command_phase_scoring_hooks_resolved", dict(command, timing="command_step_after_cp_before_battle_shock"))
    command_end(THIRD, 38)
    initial = first.replies(viewer, 4, deep)
    pending = initial[1]["projection"]["pending_decision"]
    key = alias("request", 16)
    pending.update(request_id=key)
    pending["payload"].update(battle_round=2)
    board = initial[1]["projection"]["battlefield_view"]["interaction"]
    board.update(request_id=key, measurement_overlays=[], path_overlays=[])
    view["battlefield_view"]["interaction"] = board
    view.update(active_player_id=A, battle_round=2, current_battle_phase="movement", pending_decision=pending)
    meta["lifecycle_status"].update(actor_id=A, pending_request_id=key, decision_type="select_movement_unit")
    add("decision_requested", {k: pending[k] for k in ("request_id", "actor_id", "decision_type", "payload", "options")})
    return skip.finish(meta, data, delta)


class PairRound495(unittest.TestCase):
    get = pair.Pair495.get

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=first.SESSION))
        self.prepare()
        self.stage()

    def prepare(self, deep=False):
        self.responses = {p: pair.replies(p, deep_first=deep) for p in (A, B)}
        self.saved = probe.prepare(pair=True)

    def stage(self, deep=False, *, reverse=False):
        self.responses = {p: replies(p, deep=deep, vehicle_second=deep == reverse) for p in (A, B)}

    def verify(self, mode=SCOUT_FIRST):
        probe.verify(self.saved, 16, pair_stop=mode)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_two_deployments_require_the_matching_hold_order_and_stop(self):
        for deep, mode, other in ((False, SCOUT_FIRST, DEEP_FIRST), (True, DEEP_FIRST, SCOUT_FIRST)):
            self.prepare(deep)
            self.stage(deep)
            self.assertEqual([len(reply[2]["events"]) for reply in self.responses.values()], [203, 201])
            self.verify(mode)
            with self.assertRaisesRegex(SystemExit, "deployment layout"):
                self.verify(other)
            self.stage(deep, reverse=True)
            with self.assertRaisesRegex(SystemExit, "Movement order"):
                self.verify(mode)
            self.responses[A] = replies(A, deep=deep, vehicle_second=not deep)
            with self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify(mode)
        self.calls.clear()
        for count, mode in ((10, SCOUT_FIRST), (16, pair.SCOUT_FIRST), (16, None), (15, DEEP_FIRST)):
            with self.assertRaises(SystemExit):
                probe.verify(self.saved, count, fixed=True, pair_stop=mode)
        with patch.dict(self.saved, profile="other"), self.assertRaises(SystemExit):
            self.verify(DEEP_FIRST)
        self.assertFalse(self.calls)

    def test_declines_must_resume_the_issued_offers_and_skip_each_army_once(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            records = payloads(events, "decision_recorded")
            self.assertEqual(len(records), 16)
            decline = payloads(events, "stratagem_window_declined")
            resumed = payloads(events, "reaction_parent_resumed")
            finished = payloads(events, "shooting_phase_completed")
            for i, wrong_actor in ((0, A), (1, B)):
                record = records[10 + i * 4]
                shooting = records[11 + i * 4]
                for obj, change in (
                    (record["result"]["payload"], dict(submission_kind="use_stratagem")),
                    (record["result"], dict(actor_id=wrong_actor)),
                    (decline[i], dict(result_id=decline[1 - i]["result_id"])),
                    (decline[i], dict(timing_window_id=decline[1 - i]["timing_window_id"])),
                    (resumed[i], dict(parent_phase="shooting")),
                    (resumed[i], dict(decision_record=resumed[1 - i]["decision_record"])),
                    (shooting["result"], dict(selected_option_id=shooting["request"]["options"][0]["option_id"])),
                    (finished[i], dict(skipped_unit_ids=finished[1 - i]["skipped_unit_ids"])),
                    (payloads(events, "shooting_phase_completion_declared")[i], dict(skipped_unit_ids=[])),
                ):
                    with self.subTest(viewer=viewer, turn=i, change=change), patch.dict(obj, change):
                        with self.assertRaises(SystemExit):
                            self.verify()

    def test_b_has_one_unit_no_reserve_and_empty_charge_and_fight(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            records = payloads(events, "decision_recorded")
            fight = payloads(events, "fight_phase_completed")[1]["fight_phase_state"]
            for obj, change in (
                (records[12]["result"], dict(selected_option_id=first.SCOUT)),
                (records[12]["request"]["options"][0]["payload"], dict(model_instance_ids=[])),
                (records[13]["result"], dict(selected_option_id="advance")),
                (payloads(events, "movement_unit_selected")[-1], dict(active_player_id=A)),
                (payloads(events, "movement_activation_completed")[-1], dict(movement_inches=1)),
                (payloads(events, "move_units_completed")[1], dict(unarrived_reserve_count=1)),
                (payloads(events, "charge_phase_completed")[1], dict(skipped_unit_ids=[SCOUT])),
                (fight["pile_in_state"], dict(completed_player_ids=[B, A])),
                (fight["consolidate_state"], dict(completed_player_ids=[B, A])),
                (fight["pile_in_state"], dict(next_player_id=A)),
                (fight["consolidate_state"], dict(next_player_id=A)),
                (fight["fight_order_state"], dict(selected_to_fight_unit_ids=[SCOUT])),
                (fight, dict(attack_sequence={})),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_round_windows_straddle_evidence_and_transition(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            at = max(i for i, event in enumerate(events) if event["event_type"] == "primary_turn_start_evidence_recorded")
            end, evidence, phase, start = [events[at + i]["payload"] for i in (-2, 0, 1, 2)]
            for window in (end["timing_window"], start["timing_window"]):
                for obj, change in (
                    (window, dict(active_player_id=B)), (window, dict(phase="command")),
                    (window["descriptor"], dict(source_step="player_turn")),
                    (window["descriptor"], dict(trigger_kind="end_turn")),
                    (window, dict(battle_round=3)),
                ):
                    with self.subTest(viewer=viewer, change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                        self.verify()
            for obj, change in (
                (end, dict(resolution_order=[])), (start, dict(resolution_order=["mission_rules"])),
                (evidence, dict(active_player_id=B)), (phase, dict(battle_round=1)), (phase, dict(active_player_id=B)),
                (evidence["primary_objective_turn_start_state"], dict(player_id=B)),
                (events[at + 3]["payload"]["timing_window"], dict(window_id=end["timing_window"]["window_id"])),
                (events[at + 4], dict(event_type="tactical_secondary_missions_drawn")),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify()
            events[at], events[at + 1] = events[at + 1], events[at]
            skip.finish(*self.responses[viewer])
            with self.assertRaisesRegex(SystemExit, "unexpected public event"):
                self.verify()
            self.stage()

    def test_owner_only_scoring_checkpoints_bind_to_the_correct_control(self):
        for viewer, other in ((A, B), (B, A)):
            events = self.responses[viewer][2]["events"]
            scores = payloads(events, CHECKPOINT)
            expected = [(1, "command"), (1, "fight"), (2, "command")] if viewer == A else [(1, "fight")]
            self.assertEqual([(s["checkpoint"]["battle_round"], s["checkpoint"]["phase"]) for s in scores], expected)
            for score in scores:
                for obj, change in (
                    (score, dict(scoring_player_id=other)),
                    (score, dict(objective_control_record_id=events[0]["payload"]["record_id"])),
                    (score["checkpoint"], dict(active_secondary_mission_card_jsons=["private"])),
                    (score["checkpoint"], dict(active_secondary_mission_ids=["bring-it-down", "cleanse"])),
                ):
                    with self.subTest(viewer=viewer, change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                        self.verify()
            extra = deepcopy(next(e for e in self.responses[other][2]["events"] if e["event_type"] == CHECKPOINT))
            extra["event_id"] = "view-event-" + "f" * 64
            events.insert(-1, extra)
            skip.finish(*self.responses[viewer])
            with self.assertRaises(SystemExit):
                self.verify()
            self.stage()

    def test_scoped_aliases_and_transactions_even_if_rewritten_consistently(self):
        for viewer in (A, B):
            for case in ("request", "catalog", "transaction", "snapshot"):
                self.stage()
                _, data, delta = self.responses[viewer]
                view = data["projection"]
                events = delta["events"]
                if case == "request":
                    key = events[0]["payload"]["request"]["request_id"]
                    for obj in (view["pending_decision"], view["battlefield_view"]["interaction"], events[-1]["payload"]):
                        obj["request_id"] = key
                    self.responses[viewer][0]["lifecycle_status"]["pending_request_id"] = key
                elif case == "catalog":
                    at = max(i for i, event in enumerate(events) if event["event_type"] == "stratagem_window_declined")
                    for request in (events[at - 2]["payload"], events[at - 1]["payload"]["request"],
                                    events[at + 1]["payload"]["decision_record"]["request"],
                                    events[at + 2]["payload"]["decision_record"]["request"]):
                        payload = request["payload"]
                        for handler in (payload, payload["handler_payload"]):
                            handler["proposal_request"]["catalog_record"]["record_id"] = "view-record-" + "f" * 64
                elif case == "transaction":
                    txs = view["public_command_point_ledgers"][1]["transactions"]
                    for obj in (txs[2], payloads(events, "command_points_gained")[-1]["transaction"],
                                payloads(events, "command_step_started")[-1]["command_point_gains"][1]["transaction"]):
                        obj["transaction_id"] = txs[0]["transaction_id"]
                else:
                    snapshots = view["primary_rules_unit_turn_start_snapshots"]
                    evidence = payloads(events, "primary_turn_start_evidence_recorded")[-1]
                    for obj in (snapshots[2], evidence["primary_rules_unit_turn_start_snapshot"]):
                        obj["snapshot_id"] = snapshots[1]["snapshot_id"]
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.verify()

    def test_full_round_two_offer_unchanged_board_cards_and_ledgers(self):
        for viewer, other in ((A, B), (B, A)):
            meta, data, delta = self.responses[viewer]
            view = data["projection"]
            pending = view["pending_decision"]
            rows = view["battlefield_view"]["authoritative"]["models_by_id"]
            for obj, change in (
                (view, dict(battle_round=1)), (view, dict(active_player_id=B)),
                (view, dict(public_stratagem_use_records=[{}])), (view, dict(pending_proposal={})),
                (meta["lifecycle_status"], dict(actor_id=B)), (pending, dict(options=pending["options"][:2])),
                (pending["payload"], dict(battle_round=1)),
                (pending["options"][2]["payload"], dict(unit_location="battlefield")),
                (pending["interaction"]["constraints"], dict(candidate_option_ids=[first.SCOUT])),
                (view["battlefield_view"]["interaction"], dict(selected_or_acting_entity_ids=[first.SCOUT])),
                (view["public_secondary_mission_card_states"][-1], dict(battle_round=2)),
                (view["public_secondary_mission_card_states"][1], dict(status="discarded")),
                (view["public_command_point_ledgers"][1], dict(command_points=2)),
                (view["public_command_point_ledgers"][0]["transactions"][2], dict(battle_round=1)),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                (view["primary_rules_unit_turn_start_snapshots"][2], dict(rules_unit_memberships=[])),
                (rows[skip.UNITS[first.VEHICLE][0]], dict(state="placed")),
                (rows[skip.UNITS[SCOUT][0]]["pose"], dict(facing_degrees=0)),
                (delta, dict(supplied_cursor=self.saved["baseline"][other]["cursor"])),
                (delta, dict(has_more=True)), (delta["events"][-1], dict(event_id=delta["events"][0]["event_id"])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify()
            delta["events"].append(dict(event_id="view-event-" + "e" * 64, event_type="decision_recorded",
                                        payload=delta["events"][0]["payload"]))
            skip.finish(meta, data, delta)
            with self.assertRaisesRegex(SystemExit, "incomplete or stale history"):
                self.verify()
            self.stage()

    def watch(self, verifier=probe, stack=None):
        # Model the real service's 128-event cursor lifetime. Every read must
        # start at this player's last cursor, including the final segment.
        pages = {}
        for player, (_, _, delta) in self.responses.items():
            events = delta["events"]
            cuts = [k + 1 for k, item in enumerate(events) if item["event_type"] == "decision_requested"
                    and item["payload"]["decision_type"] == probe.REACTION]
            self.assertGreaterEqual(len(cuts), 2)
            cuts = cuts[:2]
            cursor, lo = delta["supplied_cursor"], 0
            for index, hi in enumerate([*cuts, len(events)]):
                revision = delta["from_revision"] + hi
                page = dict(delta, events=events[lo:hi], from_revision=delta["from_revision"] + lo,
                            to_revision=revision, supplied_cursor=cursor, revision_retention_limit=128)
                if hi != len(events):
                    page.update(next_cursor=f"{revision:064d}", projection_state_hash=f"{revision:064x}")
                self.assertLessEqual(hi - lo, 128)
                pages[player, index] = page
                lo, cursor = hi, page["next_cursor"]

        def get(player, path):
            if "/events?" not in path:
                return self.get(player, path)
            page = pages[player, enter.call_count]
            self.assertEqual(path, f"/sessions/{first.SESSION}/events?cursor={page['supplied_cursor']}&limit=500")
            return page

        context = stack.enter_context if stack is not None else self.enterContext
        enter = context(patch("builtins.input", return_value=""))
        context(patch.object(verifier.fresh, "get", side_effect=get))
        return pages, enter

    def test_each_pause_requires_both_chained_cursors_and_unanswered_reactions(self):
        pages, enter = self.watch()
        for player in (A, B):
            for index, change in ((0, dict(resync_required=True)), (0, dict(revision_retention_limit=10)),
                                  (1, dict(from_revision=0)), (1, dict(has_more=True)), (2, dict(next_cursor=""))):
                enter.reset_mock()
                with self.subTest(player=player, index=index, change=change), patch.dict(pages[player, index], change):
                    with self.assertRaises(SystemExit):
                        probe.verify(self.saved, 16, pair_stop=SCOUT_FIRST, checkpoints=probe.collect_overwatch(self.saved))
            enter.reset_mock()
            with patch.dict(pages[player, 1]["events"][-1]["payload"], actor_id=B), self.assertRaises(SystemExit):
                probe.collect_overwatch(self.saved)
            enter.reset_mock()
            duplicate = pages[player, 0]["events"][0]["event_id"]
            with patch.dict(pages[player, 2]["events"][0], event_id=duplicate), self.assertRaises(SystemExit):
                probe.verify(self.saved, 16, pair_stop=SCOUT_FIRST, checkpoints=probe.collect_overwatch(self.saved))

    def test_cli_preserves_pair_receipt_and_keeps_identifiers_private(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            path = root / ("p4rd495-" + ("b" if deep else "a") * 32 + ".json")
            self.prepare(deep)
            probe.run(["--prepare-pair", str(path)])
            original = path.read_bytes()
            self.stage(deep)
            _, enter = self.watch()
            probe.run([mode, str(path)])
            self.assertEqual(enter.call_count, 2)
            enter.reset_mock()
            with self.assertRaises(SystemExit):
                probe.run([pair.DEEP_FIRST if deep else pair.SCOUT_FIRST, str(path)])
            self.assertEqual(path.read_bytes(), original)
        result = output.getvalue()
        self.assertEqual(result.count("PASS - P5-PAIR-ROUND495 both histories confirm"), 2)
        self.assertEqual(result.count("A's unanswered round-two Movement choice"), 2)
        for private in (first.SESSION, "synthetic", "view-", first.DEEP, SCOUT, str(root)):
            self.assertNotIn(private, result)


if __name__ == "__main__":
    unittest.main()
