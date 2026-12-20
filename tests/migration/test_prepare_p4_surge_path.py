"""Synthetic two-viewer Surge controls. No network, process or private session data."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).resolve().parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p4_surge_path.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_fury.py")))
A, B, MODEL = prior.A, prior.B, prior.MODEL
VEHICLE, RANGERS = prior.TARGET, prior.SHOOTER
GAME = "p4surgepath-" + "a" * 32
SESSION = "session-" + GAME
SUBMIT = "submit_parameterized_payload"
MOVE = "submit_movement_proposal"
FACES = range(1, 7)


def rows(view):
    return view["battlefield_view"]["authoritative"]["models_by_id"]


def geometry(view):
    shape = dict(kind="ellipse", center=dict(x_inches=0, y_inches=0), rotation_degrees=0,
                 length_inches=120 / 25.4, width_inches=92 / 25.4, vertices=[], radius_inches=None)
    rows(view)[MODEL]["geometry"] = dict(support_shape=shape, measurement_shapes=[deepcopy(shape)])
    return view


def history(player, face):
    view, delta = prior.history(player, face)
    geometry(view)
    selection = deepcopy(delta["events"][-2]["payload"])
    take = selection["options"][1]["payload"]
    result = dict(request_id=selection["request_id"], result_id="target-" + player, actor_id=B,
                  decision_type="select_triggered_movement", selected_option_id=prior.SURGE, payload=deepcopy(take))
    target = dict(request=selection, result=result, record_id="selected-" + player)
    timing, key = take["trigger_timing"], "path-" + player
    context = dict(context_kind="triggered_movement", selection_option_id=prior.SURGE,
                   selection_request_id=selection["request_id"], selection_result_id=result["result_id"],
                   descriptor=deepcopy(take["descriptor"]), selected_unit=deepcopy(take["eligible_unit"]),
                   surge_target_unit_instance_id=RANGERS, take_to_the_skies=False)
    proposal = dict(request_id=key, decision_type=MOVE, actor_id=B, game_id=GAME, battle_round=1, phase="shooting",
                    unit_instance_id=VEHICLE, proposal_kind="surge_move", movement_phase_action="surge_move",
                    spatial_context_hash="4" * 64, placement_kinds=[], source_decision_request_id=result["request_id"],
                    source_decision_result_id=result["result_id"], context=context)
    issued = dict(actor_id=B, request_id=key, decision_type=MOVE, payload=dict(proposal_request=proposal),
                  options=[dict(option_id=SUBMIT, payload=dict(submission_kind="parameterized"))])
    source = dict(game_id=GAME, battle_round=1, phase="shooting", active_player_id=A, unit_instance_id=VEHICLE,
                  triggered_movement_kind="surge", source_rule_id=prior.SOURCE, trigger_timing=deepcopy(timing))
    selected = dict(source, request_id=result["request_id"], result_id=result["result_id"], proposal_request_id=key,
                    eligible_unit=deepcopy(take["eligible_unit"]), phase_body_status="triggered_movement_proposal_pending")
    poses = [dict(position=dict(x=x, y=58, z=0), facing=dict(degrees=180)) for x in (41, 41 - face)]
    witness = dict(model_paths=[dict(model_id=MODEL, poses=deepcopy(poses))])
    body = dict(proposal_request_id=key, proposal_kind="surge_move", movement_phase_action="surge_move",
                unit_instance_id=VEHICLE, witness=deepcopy(witness))
    answer = dict(request_id=key, actor_id=B, decision_type=MOVE, result_id="moved-" + player,
                  selected_option_id=SUBMIT, payload=body)
    record = dict(record_id="submitted-" + player, request=deepcopy(issued), result=answer)
    motion = dict(model_instance_id=MODEL, start_pose=poses[0], end_pose=poses[1])
    shift = dict(motion, source_phase="shooting", source_rule_id=prior.SOURCE, source_step=prior.STEP,
                 source_event_id=timing["source_event_id"], displacement_kind="surge_move", path_witness=witness)
    valid = dict(is_valid=True, violations=[])
    moved = dict(deepcopy(motion), movement_inches=face, path_validation_result=deepcopy(valid),
                 terrain_path_legality_result=deepcopy(valid))
    end = dict(source_rule_id="gw-11e-core-surge:surge-move", model_instance_id=MODEL, component_unit_instance_id=VEHICLE,
               target_unit_instance_id=RANGERS, engagement_status="unreachable", approach_status="optimal_bound",
               distance_before_inches=34.25, distance_after_inches=34.25 - face, distance_lower_bound_inches=34.25 - face,
               alternative_witness=None)
    resolved = dict(deepcopy(source), request_id=key, result_id=answer["result_id"],
                    phase_body_status="triggered_movement_resolved", displacement_kind="surge_move",
                    movement_mode="normal", movement_phase_action=None, movement_inches=float(face),
                    surge_target_unit_instance_id=RANGERS, take_to_the_skies=False, surge_model_endpoints=[end],
                    transition_batch=dict(displacements=[shift], placements=[], removals=[]), model_movements=[moved],
                    path_validation_results=[deepcopy(valid)], terrain_path_legality_results=[deepcopy(valid)],
                    coherency_result=dict(status="coherent", unit_instance_id=VEHICLE, model_instance_ids=[MODEL], violations=[]))
    rows(view)[MODEL]["pose"]["position"]["x_inches"] = 41 - face
    gains = []
    for ledger in view["public_command_point_ledgers"]:
        p = ledger["player_id"]
        shared = dict(player_id=p, battle_round=1, source_kind="command_phase_start",
                      source_id="gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-b")
        tx = dict(shared, amount=1, transaction_id="gain-" + p, cap_exempt=True)
        ledger["command_points"] += 1
        ledger["transactions"].append(deepcopy(tx))
        gains.append(dict(shared, transaction=tx, requested_amount=1, applied_amount=1, status="applied", capped_reason=None))
    step = dict(game_id=GAME, active_player_id=B, battle_round=1, phase="command", command_point_gains=deepcopy(gains))
    view.update(current_battle_phase="movement", active_player_id=B)
    unit = dict(unit_instance_id=VEHICLE, component_unit_instance_ids=[VEHICLE], model_instance_ids=[MODEL],
                unit_location="battlefield")
    request = view["pending_decision"]
    request.update(actor_id=B, request_id="next-" + player, decision_type="select_movement_unit",
                   payload=dict(game_id=GAME, battle_round=1, active_player_id=B, phase="movement"),
                   options=[dict(option_id=VEHICLE, payload=unit)])
    next_choice = deepcopy(check.decision(request))
    records = [("decision_recorded", target), ("decision_requested", issued), ("triggered_movement_unit_selected", selected),
               ("decision_recorded", record), ("triggered_movement_resolved", resolved),
               ("command_points_gained", gains[0]), ("command_points_gained", gains[1]),
               ("command_step_started", step), ("decision_requested", next_choice)]
    old = delta["to_revision"]
    events = [dict(event_id=f"event-{player}-{i}", sequence_number=old + i, event_type=k, payload=p)
              for i, (k, p) in enumerate(records, 1)]
    delta.update(from_revision=old, to_revision=old + len(events), events=events)
    return SimpleNamespace(view=view, meta=prior.metadata(view, delta["to_revision"]), delta=delta, events=events,
                           target=target, selected=selected, proposal=proposal, record=record, resolved=resolved,
                           moved=moved, shift=shift, end=end, next=request)


class SurgePath(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch.dict(prior.history.__globals__, GAME=GAME, SESSION=SESSION))
        self.command = self.enterContext(patch.object(check.core, "command"))
        self.read = self.enterContext(patch.object(check.core, "projection"))
        self.get = self.enterContext(patch.object(check.core, "request"))
        self.setup = self.enterContext(patch.object(check.fury, "prepare"))
        self.offer = {p: geometry(prior.offer(p)) for p in (A, B)}
        self.read.side_effect = [(prior.REVS[p], view) for p, view in self.offer.items()]
        self.get.side_effect = [prior.metadata(view, prior.REVS[p]) for p, view in self.offer.items()]
        before = {p: check.fury.snapshot(SESSION, p, "use_stratagem")[0] for p in (A, B)}
        self.setup.return_value = dict(session_id=SESSION, baseline=before)
        self.after = [history(p, 4) for p in (A, B)]

    def prepare(self, face=4):
        reads = [(prior.REVS[B], self.offer[B])]
        replies = [prior.metadata(self.offer[B], prior.REVS[B])]
        for p in (A, B, A, B):
            view, delta = prior.history(p, face)
            reads.append((delta["to_revision"], geometry(view)))
            replies.extend([prior.metadata(view, delta["to_revision"]), delta])
        self.read.side_effect, self.get.side_effect = reads, replies
        return json.loads(json.dumps(check.prepare()))

    def verify(self, saved):
        self.read.side_effect = [(f.delta["to_revision"], f.view) for f in self.after]
        self.get.side_effect = [item for f in self.after for item in (f.meta, f.delta)]
        return check.verify(saved)

    def reject(self, saved, *changes):
        for obj, change in changes:
            with self.subTest(field=next(iter(change))), patch.dict(obj, change), self.assertRaises(SystemExit):
                self.verify(saved)

    def test_prepare_only_pays_then_verify_both_viewers_read_only_for_every_roll(self):
        for face in FACES:
            with self.subTest(face=face):
                self.setup.reset_mock()
                self.command.reset_mock()
                saved = self.prepare(face)
                self.setup.assert_called_once_with(prefix="p4surgepath-")
                self.command.assert_called_once_with(SESSION, B, prior.REVS[B],
                    dict(submission_kind="finite_option", option_id=prior.USE), "pay-" + B)
                self.assertEqual(saved["distance"], face)
                self.assertLess(len(json.dumps(saved)), 8192)
                self.command.reset_mock()
                self.read.reset_mock()
                self.after = [history(p, face) for p in (A, B)]
                self.assertEqual(self.verify(saved), face)
                self.assertEqual(self.read.call_args_list, [call(SESSION, A), call(SESSION, B)])
                self.command.assert_not_called()

    def test_prepare_does_not_pay_foreign_or_changed_offer_or_retry_payment(self):
        with patch.dict(self.setup.return_value, session_id="session-p4fury-" + "a" * 32), self.assertRaises(SystemExit):
            self.prepare()
        with patch.dict(self.offer[B]["pending_decision"], request_id="other"), self.assertRaises(SystemExit):
            self.prepare()
        self.command.assert_not_called()
        self.command.side_effect = SystemExit("uncertain")
        with self.assertRaisesRegex(SystemExit, "uncertain"):
            self.prepare()
        self.command.assert_called_once()

    def test_block_wrong_game_distance_or_viewer_before_reading(self):
        saved = self.prepare()
        self.read.reset_mock()
        self.reject(saved, (saved, dict(session_id="session-p4fury-" + "b" * 32)), (saved, dict(distance=True)),
                    (saved, dict(distance=7)), (saved["baseline"][B], dict(viewer=A)))
        self.read.assert_not_called()

    def test_reject_changed_target_in_either_history_and_reissued_wrong_path(self):
        saved = self.prepare()
        self.command.reset_mock()
        for f in self.after:
            target = f.target["result"]
            self.reject(saved, (target, dict(selected_option_id="decline_triggered_movement")),
                        (target["payload"], dict(surge_target_unit_instance_id=VEHICLE)),
                        (target, dict(actor_id=A)), (f.selected, dict(result_id="wrong")),
                        (f.selected["eligible_unit"], dict(unit_instance_id=RANGERS)),
                        (f.record["result"], dict(result_id=target["result_id"])))
            recorded = f.record["request"]["payload"]["proposal_request"]
            for change in (dict(source_decision_request_id="foreign"), dict(spatial_context_hash="bad"),
                           dict(context=dict(f.proposal["context"], surge_target_unit_instance_id=VEHICLE)),
                           dict(context=dict(f.proposal["context"], movement_mode="normal"))):
                with self.subTest(field=next(iter(change))), patch.dict(recorded, change), patch.dict(
                        f.proposal, change), self.assertRaises(SystemExit):
                    self.verify(saved)
        self.command.assert_not_called()

    def test_exact_witness_movement_and_core_evidence(self):
        saved = self.prepare()
        self.command.reset_mock()
        for f in self.after:
            result = f.record["result"]
            body = result["payload"]
            path, = body["witness"]["model_paths"]
            self.reject(saved, (result, dict(selected_option_id="other")), (body, dict(movement_mode="normal")),
                        (body, dict(proposal_request_id="foreign")), (path, dict(model_id="ranger-0")),
                        (path, dict(poses=path["poses"] + [path["poses"][1]])), (path["poses"][0]["position"], dict(x=40)),
                        (path["poses"][1]["position"], dict(x=38)), (path["poses"][1]["facing"], dict(degrees=0)),
                        (f.shift, dict(path_witness={})), (f.shift, dict(source_event_id="other")),
                        (f.resolved, dict(surge_target_unit_instance_id=VEHICLE)),
                        (f.resolved, dict(movement_inches=5)), (f.moved, dict(movement_inches=0)),
                        (f.moved["path_validation_result"], dict(is_valid=False)), (f.end, dict(engagement_status="unresolved")),
                        (f.end, dict(target_unit_instance_id=VEHICLE)), (f.end, dict(distance_lower_bound_inches=2)))
        self.command.assert_not_called()

    def test_matching_final_projection_cannot_hide_extra_answer_or_invalid_path(self):
        saved = self.prepare()
        self.command.reset_mock()
        for f in self.after:
            for kind in ("decision_recorded", "triggered_movement_invalid", "command_points_spent"):
                extra = dict(event_id="extra", event_type=kind, payload={})
                events = deepcopy([*f.events[:5], extra, *f.events[5:]])
                for i, event in enumerate(events, f.delta["from_revision"] + 1):
                    event.update(sequence_number=i)
                revision = f.delta["to_revision"] + 1
                with self.subTest(kind=kind), patch.dict(f.delta, events=events, to_revision=revision), patch.dict(
                        f.meta, session_revision=revision), self.assertRaises(SystemExit):
                    self.verify(saved)
        self.command.assert_not_called()

    def test_both_full_histories_unmodified_rangers_health_points_and_unanswered_choice(self):
        saved = self.prepare()
        self.command.reset_mock()
        for f in self.after:
            models = rows(f.view)
            self.reject(saved, (models[MODEL]["pose"]["position"], dict(x_inches=38)),
                        (models[MODEL]["geometry"]["support_shape"], dict(kind="rectangle")),
                        (models["ranger-0"]["pose"]["position"], dict(y_inches=42)),
                        (f.view["model_display_by_id"][MODEL], dict(wounds_remaining=8)),
                        (f.view["public_command_point_ledgers"][1], dict(command_points=2)),
                        (f.view["public_victory_point_ledgers"][0], dict(victory_points=10)),
                        (f.delta, dict(supplied_cursor="other")), (f.delta, dict(has_more=True)),
                        (f.events[-1], dict(event_type="decision_recorded")), (f.events[3], dict(event_id=f.events[0]["event_id"])),
                        (f.next, dict(request_id="different")), (f.meta["lifecycle_status"], dict(actor_id=A)),
                        (f.view, dict(viewer_player_id="other")))
        self.command.assert_not_called()


if __name__ == "__main__":
    unittest.main()
