"""Offline controls for the Ranger path receipt and both public histories."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).resolve().parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p4_ranger_path.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_surge.py")))
A, B, SESSION = prior.A, prior.B, prior.SESSION


def moved(player, frame):
    """Extend the reaction fixture independently of the verifier's answer builder."""
    def alias(kind, index):
        return f"view-{kind}-" + check.digest([player, kind, index])

    view, meta = deepcopy((frame["view"], frame["meta"]))
    old = check.surge.decision(view["pending_decision"])
    timing = old["payload"]["proposal_request"]["context"]["descriptor"]["trigger_timing"]
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    paths, moved_rows, displacements = [], [], []
    valid = dict(is_valid=True, violations=[])
    for model, row in sorted(rows.items()):
        if row["owner_player_id"] != B:
            continue
        point = row["pose"]["position"]
        x, y = point["x_inches"], point["y_inches"]
        point["x_inches"] += 0.25
        poses = [dict(position=dict(x=value, y=y, z=0), facing=dict(degrees=180)) for value in (x, x + 0.25)]
        path = dict(model_id=model, poses=poses)
        endpoints = dict(model_instance_id=model, start_pose=poses[0], end_pose=poses[1])
        paths.append(path)
        moved_rows.append(dict(endpoints, movement_inches=4, path_validation_result=valid, terrain_path_legality_result=valid))
        displacements.append(dict(endpoints, source_phase="movement", source_step=timing["source_step"],
                                  source_rule_id=prior.SOURCE, source_event_id=timing["source_event_id"],
                                  displacement_kind="triggered_move", path_witness=dict(model_paths=[path])))
    answer = dict(proposal_request_id=old["request_id"], proposal_kind="surge_move", movement_phase_action="surge_move",
                  unit_instance_id=prior.UNIT, witness=dict(model_paths=paths))
    result = dict(request_id=old["request_id"], result_id=alias("result", 2), actor_id=B,
                  decision_type="submit_movement_proposal", selected_option_id="submit_parameterized_payload", payload=answer)
    resolved = dict(game_id=prior.GAME, battle_round=1, active_player_id=A, phase="movement", unit_instance_id=prior.UNIT,
                    request_id=old["request_id"], result_id=result["result_id"], phase_body_status="triggered_movement_resolved",
                    source_rule_id=prior.SOURCE, trigger_timing=timing, triggered_movement_kind="triggered",
                    displacement_kind="triggered_move", movement_mode="normal", movement_phase_action=None, movement_inches=4,
                    transition_batch=dict(placements=[], removals=[], displacements=displacements), model_movements=moved_rows,
                    path_validation_results=[valid] * 5, terrain_path_legality_results=[valid] * 5,
                    coherency_result=dict(status="coherent", unit_instance_id=prior.UNIT, violations=[],
                                          model_instance_ids=[p["model_id"] for p in paths]))
    unit = check.surge.NEXT
    choice = dict(unit_instance_id=unit, unit_location="battlefield", component_unit_instance_ids=[unit],
                  model_instance_ids=[m for m, row in rows.items() if row["unit_instance_id"] == unit])
    issued = dict(actor_id=A, decision_type="select_movement_unit", request_id=alias("request", 3), payload={},
                  options=[dict(option_id=unit, label="Rangers", payload=choice)])
    view.update(pending_proposal=None, pending_decision=dict(issued, is_parameterized=False,
                schema_version="decision-request-view-v6-viewer-identities"))
    history = [("decision_recorded", dict(request=old, result=result)), ("triggered_movement_resolved", resolved),
               ("decision_requested", issued)]
    rev = meta["session_revision"]
    events = [dict(sequence_number=rev + i, event_id=alias("event", 3 + i), event_type=kind, payload=value)
              for i, (kind, value) in enumerate(history, 1)]
    state_hash = check.digest([player, rev + 3])
    delta = dict(schema_version="event-delta-v6-viewer-identities", session_id=SESSION, game_id=prior.GAME,
                 visibility_role="player", supplied_cursor=meta["event_cursor"], from_revision=rev, to_revision=rev + 3,
                 events=events, projection_state_hash=state_hash, has_more=False, resync_required=False)
    meta.update(session_revision=rev + 3, event_cursor="done-" + player, projection_state_hash=state_hash)
    view.update(projection_state_hash=state_hash)
    # Changes to a wire copy must not silently change its siblings.
    return json.loads(json.dumps(dict(view=view, meta=meta, delta=delta)))


class RangerPathTests(unittest.TestCase):
    def setUp(self):
        data = {p: prior.scenario(p) for p in (A, B)}
        self.frames = {p: data[p]["before"] for p in (A, B)}
        self.readers = []
        offer = self.frames[B]["view"]["pending_decision"]["request_id"]
        self.enterContext(patch.dict(check.surge.prepare.__globals__, start=lambda: (SESSION, prior.REVISION[B], offer)))
        self.enterContext(patch.object(check.core, "projection", side_effect=self.projection))
        self.enterContext(patch.object(check.core, "request", side_effect=self.get))

        def select(*args):
            for p in (A, B):
                self.frames[p] = dict(data[p]["after"], delta=data[p]["delta"])

        sent = self.enterContext(patch.object(check.core, "command", side_effect=select))
        self.saved = json.loads(json.dumps(check.prepare()))
        sent.assert_called_once_with(SESSION, B, prior.REVISION[B],
                                     {"submission_kind": "finite_option", "option_id": prior.ACCEPT}, offer)
        sent.reset_mock()
        self.addCleanup(sent.assert_not_called)
        self.frames = {p: moved(p, frame) for p, frame in self.frames.items()}
        self.readers.clear()

    def projection(self, session, player):
        self.assertEqual(session, SESSION)
        frame = self.frames[player]
        return frame["meta"]["session_revision"], frame["view"]

    def get(self, player, path):
        frame = self.frames[player]
        if path == f"/sessions/{SESSION}":
            return frame["meta"]
        cursor = frame["delta"]["supplied_cursor"]
        self.assertEqual(path, f"/sessions/{SESSION}/events?cursor={cursor}&limit=500")
        self.readers.append(player)
        return frame["delta"]

    def reject(self, item, **changes):
        with patch.dict(item, changes), self.assertRaises(SystemExit):
            check.verify(self.saved)

    def test_preparation_chooses_once_verification_only_reads(self):
        check.verify(self.saved)
        self.assertCountEqual(self.readers, [A, B])
        self.assertLessEqual(len(json.dumps(self.saved).encode()), 8192)

    def test_stale_or_cross_viewer_receipt(self):
        before = self.saved["baseline"]
        self.reject(before, **{B: before[A]})
        self.reject(before[A], request=before[B]["request"])
        self.reject(self.frames[B]["meta"], session_revision=before[B]["revision"])
        self.reject(self.frames[A]["delta"], has_more=True)

    def test_unlinked_or_repeated_result(self):
        for frame in self.frames.values():
            events = frame["delta"]["events"]
            result = events[0]["payload"]["result"]
            self.reject(result, actor_id=A)
            self.reject(result, selected_option_id=prior.ACCEPT)
            self.reject(result, request_id="stale")
            self.reject(events[1]["payload"], result_id="stale")
            self.reject(events[2], event_id=events[0]["event_id"])

    def test_wrong_witness_or_extra_mode(self):
        payload = self.frames[B]["delta"]["events"][0]["payload"]["result"]["payload"]
        paths = payload["witness"]["model_paths"]
        self.reject(payload, movement_mode="normal")
        self.reject(payload["witness"], model_paths=paths[:-1])
        self.reject(paths[0], model_id=paths[1]["model_id"])
        self.reject(paths[0]["poses"][1]["position"], x=28.5)
        self.reject(paths[2]["poses"][0]["position"], z=False)

    def test_wrong_distance_or_displacement(self):
        resolved = self.frames[A]["delta"]["events"][1]["payload"]
        moves = resolved["transition_batch"]["displacements"]
        self.reject(resolved, movement_inches=0.25)
        self.reject(self.saved["baseline"][A], limit=6)
        self.reject(moves[0], path_witness=moves[1]["path_witness"])
        self.reject(moves[2], source_event_id="stale")
        self.reject(resolved["model_movements"][3], end_pose=moves[2]["end_pose"])

    def test_unverified_movement(self):
        resolved = self.frames[B]["delta"]["events"][1]["payload"]
        self.reject(resolved["path_validation_results"][0], is_valid=False)
        self.reject(resolved["terrain_path_legality_results"][1], violations=["blocked"])
        self.reject(resolved["coherency_result"], model_instance_ids=[])

    def test_changed_identity_positions_or_cp(self):
        view = self.frames[A]["view"]
        rows = view["battlefield_view"]["authoritative"]["models_by_id"]
        self.reject(view["public_command_point_ledgers"][1], command_points=0)
        for player in (A, B):
            one, two, *_ = [row for row in rows.values() if row["owner_player_id"] == player]
            self.reject(one, model_instance_id=two["model_instance_id"])
            self.reject(one["pose"]["position"], x_inches=0)
            first = one["pose"]
            with patch.dict(one, pose=two["pose"]), patch.dict(two, pose=first), self.assertRaises(SystemExit):
                check.verify(self.saved)

    def test_wrong_next_actor_unit_or_issued_copy(self):
        frame = self.frames[B]
        request = frame["view"]["pending_decision"]
        self.reject(request, actor_id=B)
        self.reject(request["options"][0], option_id=prior.MOVER)
        self.reject(frame["delta"]["events"][2]["payload"], request_id="stale")
