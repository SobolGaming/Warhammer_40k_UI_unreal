"""Offline controls for the two views of Path of the Outcast. No host or installed Core."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import Mock, patch

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_surge.py"))))
A, B = check.A, check.B
GAME = "p4surge-" + "0" * 32
SESSION = "session-" + GAME
UNIT, MOVER = check.REACTOR, check.MOVER
HOOK = "catalog-ir:movement-end-reactive-normal-move"
SOURCE = "data-package:core-v2:court-of-slaughter-anvanth-bridge:2026-08:Datasheets_abilities:000000592:4"
ACCEPT, DECLINE = "triggered:" + UNIT, "decline_triggered_movement"
REVISION = {A: 39, B: 32}


def models():
    rows = {}
    for unit in (MOVER, check.NEXT, UNIT):
        for i, (x, y, facing) in enumerate(check.points(unit, True), 1):
            key = f"{unit}:ranger:{i:03}"
            pose = dict(position=dict(x_inches=x, y_inches=y, z_inches=0), facing_degrees=facing)
            rows[key] = dict(model_instance_id=key, entity_kind="model", state="placed", unit_instance_id=unit,
                             rules_unit_instance_id=unit, owner_player_id=B if unit == UNIT else A, pose=pose)
    return rows


def scenario(viewer, limit=4.0):
    # Separate aliases and cursors. Keep all repeated wire copies independent after JSON roundtrip.
    def alias(kind, sequence):
        return f"view-{kind}-" + check.digest([viewer, kind, sequence])

    revision, cursor = REVISION[viewer], "cursor-" + viewer
    offer_id, result_id, path_id = alias("request", 1), alias("result", 1), alias("request", 2)
    timing = dict(phase="movement", window_kind="rule_trigger", source_step="after_enemy_unit_ends_move",
                  source_event_id=alias("event", 0))
    descriptor = dict(movement_kind="triggered", source_rule_id=SOURCE, trigger_timing=timing,
                      max_distance_inches=limit, movement_mode="normal", allow_battle_shocked=True,
                      allow_within_engagement_range=False, one_per_phase=False, optional=True)
    distance = dict(kind="dice", dice_expression=dict(quantity=1, sides=6, modifier=0), fixed_distance_inches=None)
    replay = dict(consumer_id=HOOK, triggering_unit_instance_id=MOVER, trigger_event_id=timing["source_event_id"],
                  movement_phase_action="normal_move", source_component_unit_instance_id=UNIT,
                  source_rules_unit_instance_id=UNIT, trigger_distance_inches=8, distance_spec=distance,
                  distance_bonus_inches=0)
    unit = dict(unit_instance_id=UNIT, hook_id=HOOK, source_id=SOURCE, replay_payload=replay,
                decision_effect_payload=None, distance_roll_state=None, distance_roll_bonus_inches=0,
                distance_reroll_permission=None)
    common = dict(triggered_movement_kind="triggered", descriptor=descriptor, source_rule_id=SOURCE, trigger_timing=timing)
    decline = dict(common, displacement_kind="triggered_move", requires_movement_proposal=False,
                   movement_phase_action=None, declined=True)
    accept = dict(common, displacement_kind="triggered_move", requires_movement_proposal=True,
                  movement_phase_action="surge_move", unit_instance_id=UNIT, eligible_unit=unit,
                  take_to_the_skies=False, flying_model_instance_ids=[], flight_penalty_inches=0.0)
    payload = dict(common, game_id=GAME, battle_round=1, active_player_id=A, player_id=B, current_phase="movement",
                   requires_movement_proposal=True, movement_phase_action="surge_move", eligible_units=[unit])
    choices = [dict(option_id=DECLINE, label="Decline Triggered Movement", payload=decline),
               dict(option_id=ACCEPT, label="Triggered " + UNIT, payload=accept)]
    offer = dict(actor_id=B, decision_type=check.SELECT, request_id=offer_id, options=choices, payload=payload)
    result = dict(actor_id=B, decision_type=check.SELECT, request_id=offer_id, selected_option_id=ACCEPT,
                  result_id=result_id, payload=accept)
    links = dict(selection_request_id=offer_id, selection_result_id=result_id)
    context = dict(links, context_kind="triggered_movement", selection_option_id=ACCEPT, descriptor=descriptor,
                   selected_unit=unit, take_to_the_skies=False)
    proposal = dict(request_id=path_id, actor_id=B, decision_type=check.MOVE, game_id=GAME, phase="movement",
                    battle_round=1, unit_instance_id=UNIT, proposal_kind="surge_move", movement_phase_action="surge_move",
                    source_decision_request_id=offer_id, source_decision_result_id=result_id, context=context,
                    placement_kinds=[], spatial_context_hash="e" * 64)
    submit = dict(option_id="submit_parameterized_payload", label="Submit Parameterized Payload",
                  payload=dict(submission_kind="parameterized"))
    path = dict(actor_id=B, decision_type=check.MOVE, request_id=path_id, options=[submit],
                payload=dict(proposal_request=proposal))
    selected = dict(game_id=GAME, battle_round=1, active_player_id=A, phase="movement", unit_instance_id=UNIT,
                    triggered_movement_kind="triggered", source_rule_id=SOURCE, trigger_timing=timing,
                    request_id=offer_id, result_id=result_id, proposal_request_id=path_id, eligible_unit=unit,
                    decision_persisting_effect=None, phase_body_status="triggered_movement_proposal_pending")
    # These are the player-visible events. The internal active-player scope is absent from both streams.
    history = [("decision_recorded", dict(request=offer, result=result)),
               ("decision_requested", path), ("triggered_movement_unit_selected", selected)]
    events = [dict(event_id=alias("event", i), sequence_number=revision + i, event_type=kind, payload=data)
              for i, (kind, data) in enumerate(history, 1)]
    frames = []
    for decision, pending, interaction in ((offer, None, "opportunity_window"), (path, proposal, "path_editor")):
        number = revision if pending is None else revision + len(events)
        state_hash = check.digest([viewer, number])
        request = dict(decision, schema_version="decision-request-view-v6-viewer-identities",
                       is_parameterized=pending is not None, interaction=dict(interaction_kind=interaction))
        view = dict(stage="battle", current_setup_step=None, battle_round=1, current_battle_phase="movement",
                    active_player_id=A, viewer_player_id=viewer, game_id=GAME, projection_state_hash=state_hash,
                    pending_decision=request, pending_proposal=pending,
                    battlefield_view=dict(authoritative=dict(models_by_id=models())),
                    public_command_point_ledgers=[dict(player_id=p, command_points=1, transactions=[]) for p in (A, B)])
        meta = dict(schema_version="session-metadata-v47-contract", server_contract_version="49.3.0",
                    engine_build_id=check.core.BUILD, visibility=dict(role="player", player_id=viewer),
                    session_id=SESSION, game_id=GAME, session_state="active", session_revision=number,
                    event_cursor=cursor if pending is None else "next-" + cursor, projection_state_hash=state_hash)
        frames.append(dict(view=view, meta=meta))
    delta = dict(schema_version="event-delta-v6-viewer-identities", visibility_role="player", session_id=SESSION,
                 game_id=GAME, supplied_cursor=cursor, from_revision=revision, to_revision=revision + len(events),
                 events=events, projection_state_hash=frames[1]["view"]["projection_state_hash"],
                 has_more=False, resync_required=False)
    return json.loads(json.dumps(dict(before=frames[0], after=frames[1], delta=delta)))


class RangerReactionTests(unittest.TestCase):
    def setUp(self):
        self.data = {p: scenario(p) for p in (A, B)}
        self.stage = "before"
        self.readers = []
        self.start = Mock(return_value=(SESSION, REVISION[B], self.offer(B)["request_id"]))
        self.enterContext(patch.dict(check.prepare.__globals__, start=self.start))
        self.enterContext(patch.object(check.core, "projection", side_effect=self.projection))
        self.enterContext(patch.object(check.core, "request", side_effect=self.get))
        sent = self.enterContext(patch.object(check.core, "command"))
        self.addCleanup(sent.assert_not_called)

    def offer(self, player):
        return self.data[player]["before"]["view"]["pending_decision"]

    def projection(self, session, player):
        self.assertEqual(session, SESSION)
        frame = self.data[player][self.stage]
        return frame["meta"]["session_revision"], frame["view"]

    def get(self, player, path):
        if path == f"/sessions/{SESSION}":
            return self.data[player][self.stage]["meta"]
        self.assertEqual(self.stage, "after")
        self.assertEqual(path, f"/sessions/{SESSION}/events?cursor=cursor-{player}&limit=500")
        self.readers.append(player)
        return self.data[player]["delta"]

    def prepare(self):
        self.stage = "before"
        serialized = json.dumps(check.prepare())
        self.assertLessEqual(len(serialized.encode()), 8192)
        self.stage = "after"
        return json.loads(serialized)

    def test_one_answer_leaves_both_viewers_at_unanswered_path(self):
        saved = self.prepare()
        for player in (A, B):
            row = saved["baseline"][player]
            self.assertEqual((row["revision"], row["request"], row["option"], row["limit"]),
                             (REVISION[player], self.offer(player)["request_id"], ACCEPT, 4))
        self.start.assert_called_once()
        check.verify(saved)
        self.assertCountEqual(self.readers, [A, B])

    def test_stale_actor_offer(self):
        for stale in ((SESSION, REVISION[A], self.offer(B)["request_id"]),
                      (SESSION, REVISION[B], self.offer(A)["request_id"])):
            self.start.return_value = stale
            with self.assertRaises(SystemExit):
                self.prepare()

    def test_wrong_viewer_actor_or_turn(self):
        for player in (A, B):
            frame = self.data[player]["before"]
            for item, change in ((frame["view"], dict(active_player_id=B)), (self.offer(player), dict(actor_id=A)),
                                 (frame["meta"]["visibility"], dict(player_id=B if player == A else A)),
                                 (self.offer(player)["payload"], dict(player_id=A))):
                with patch.dict(item, change), self.assertRaises(SystemExit):
                    self.prepare()

    def test_only_matching_core_d6_allowances(self):
        for limit in (1, 6.0):
            self.data = {p: scenario(p, limit) for p in (A, B)}
            check.verify(self.prepare())
        for limit in (True, 0, 2.5, 7, "4"):
            self.data = {p: scenario(p, limit) for p in (A, B)}
            with self.assertRaises(SystemExit):
                self.prepare()
        self.data = {A: scenario(A, 3), B: scenario(B, 4)}
        with self.assertRaises(SystemExit):
            self.prepare()

    def test_reject_mismatched_offer_or_trigger(self):
        request = self.offer(B)
        payload = request["payload"]
        trigger = payload["eligible_units"][0]["replay_payload"]
        decline, accept = request["options"]
        for item, change in ((payload, dict(source_rule_id="other")), (payload["descriptor"], dict(optional=False)),
                             (trigger, dict(triggering_unit_instance_id=check.NEXT)), (trigger, dict(trigger_event_id="old")),
                             (trigger["distance_spec"]["dice_expression"], dict(sides=3)),
                             (decline, dict(option_id=ACCEPT)), (accept["payload"], dict(eligible_unit={})),
                             (accept["payload"], dict(requires_movement_proposal=False)),
                             (request["interaction"], dict(interaction_kind="path_editor"))):
            with patch.dict(item, change), self.assertRaises(SystemExit):
                self.prepare()

    def test_reject_incomplete_or_duplicate_histories(self):
        saved = self.prepare()
        for player in (A, B):
            delta = self.data[player]["delta"]
            events = delta["events"]
            for item, change in ((delta, dict(has_more=True)), (delta, dict(events=events[:-1])),
                                 (events[1], dict(sequence_number=99)), (events[2], dict(event_id=events[0]["event_id"])),
                                 (events[2], dict(event_type="triggered_movement_declined"))):
                with patch.dict(item, change), self.assertRaises(SystemExit):
                    check.verify(saved)

    def test_reject_wrong_result_or_selection_links(self):
        saved = self.prepare()
        for player in (A, B):
            record, issued, selected = [e["payload"] for e in self.data[player]["delta"]["events"]]
            for item, change in ((record["result"], dict(actor_id=A)), (record["result"], dict(selected_option_id=DECLINE)),
                                 (record["result"], dict(payload={})), (selected, dict(active_player_id=B)),
                                 (selected, dict(result_id="old")), (issued, dict(request_id="old")),
                                 (selected, dict(proposal_request_id="old")), (selected, dict(unit_instance_id=MOVER))):
                with patch.dict(item, change), self.assertRaises(SystemExit):
                    check.verify(saved)

    def test_reject_wrong_path_even_if_all_copies_agree(self):
        saved = self.prepare()
        for player in (A, B):
            view = self.data[player]["after"]["view"]
            request = view["pending_decision"]
            issued = self.data[player]["delta"]["events"][1]["payload"]
            for changes in (dict(movement_mode="normal"), dict(take_to_the_skies=True), dict(selection_option_id=DECLINE),
                            dict(selection_request_id="old"), dict(selected_unit={})):
                wrong = deepcopy(view["pending_proposal"])
                wrong["context"].update(changes)
                with patch.dict(view, pending_proposal=wrong), patch.dict(request["payload"], proposal_request=wrong), \
                        patch.dict(issued["payload"], proposal_request=wrong), self.assertRaises(SystemExit):
                    check.verify(saved)
            with patch.dict(request["interaction"], interaction_kind="opportunity_window"), self.assertRaises(SystemExit):
                check.verify(saved)

    def test_reject_changed_poses_membership_or_cp(self):
        saved = self.prepare()
        for player in (A, B):
            view = self.data[player]["after"]["view"]
            rows = view["battlefield_view"]["authoritative"]["models_by_id"]
            one, two = list(rows.values())[:2]
            for item, change in ((one, dict(owner_player_id=B)), (one, dict(rules_unit_instance_id=check.NEXT)),
                                 (one["pose"]["position"], dict(x_inches=0)), (one, dict(pose=two["pose"])),
                                 (view["public_command_point_ledgers"][0], dict(command_points=0))):
                with patch.dict(item, change), self.assertRaises(SystemExit):
                    check.verify(saved)
            # The set of occupied poses alone cannot detect a swap of physical models.
            first_pose = one["pose"]
            with patch.dict(one, pose=two["pose"]), patch.dict(two, pose=first_pose), self.assertRaises(SystemExit):
                check.verify(saved)

    def test_reject_cross_viewer_receipt(self):
        saved = self.prepare()
        rows = saved["baseline"]
        with patch.dict(rows, {B: rows[A]}), self.assertRaises(SystemExit):
            check.verify(saved)
