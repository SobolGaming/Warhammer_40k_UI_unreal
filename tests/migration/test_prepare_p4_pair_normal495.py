"""Synthetic player GETs through A's five-model Normal Move on Core 49.5.0."""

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
first, probe, A, B = pair.first, pair.probe, pair.A, pair.B
SCOUT_FIRST = "--verify-pair-normal-scout-first"
DEEP_FIRST = "--verify-pair-normal-deep-first"
NORMAL, SUBMIT = "normal_move", "submit_parameterized_payload"


def replies(viewer, deep):
    # Keep the issued finite choices and replace the hold with Core's path flow.
    meta, data, delta = first.replies(viewer, 6, deep)
    view, events = data["projection"], delta["events"]
    start = pair.replies(viewer, deep_first=deep)[1]["projection"]
    for key in ("public_secondary_mission_choices", "public_secondary_mission_card_states"):
        view[key] = start[key]
    board = view["battlefield_view"]
    board["interaction"].update(measurement_overlays=[], path_overlays=[])
    models = board["authoritative"]["models_by_id"]
    paths = []
    for model in first.prior.UNITS[first.SCOUT]:
        point = models[model]["pose"]["position"]
        x, y = point["x_inches"], point["y_inches"]
        point["x_inches"] += -1 if deep else 4
        poses = [dict(position=dict(x=u, y=y, z=0), facing=dict(degrees=0)) for u in (x, point["x_inches"])]
        paths.append(dict(model_id=model, poses=poses))

    def alias(kind, n):
        return f"view-{kind}-{first.BASE[viewer] + n:064x}"

    def add(kind, payload):
        events.append(dict(event_id=alias("event", len(events) + 1), event_type=kind, payload=deepcopy(payload)))

    following = events.pop()["payload"]
    events.pop()  # stationary activation
    choice = events[-1]["payload"]
    action = choice["result"]
    action.update(selected_option_id=NORMAL, payload=deepcopy(choice["request"]["options"][1]["payload"]))
    phase = dict(first.MOVE, unit_instance_id=first.SCOUT, movement_phase_action=NORMAL)
    retry = {}
    for n in ((8,) if deep else (7, 8)):
        bad = n == 7
        key = alias("request", n)
        source = dict(request_id=key, source_decision_request_id=action["request_id"],
                      source_decision_result_id=action["result_id"], proposal_kind=NORMAL)
        subject = dict(request_id=key, decision_type="submit_movement_proposal", actor_id=A)
        context = dict(source_selected_option_id=NORMAL, movement_mode="normal",
                       selected_movement_action_grants=[], selected_movement_action_grant_hook_ids=[])
        proposal = dict(phase, **source, context=context, placement_kinds=[], spatial_context_hash=f"{n:064x}")
        del proposal["active_player_id"]
        proposal.update(subject)
        option = dict(option_id=SUBMIT, label="Submit Parameterized Payload",
                      payload=dict(submission_kind="parameterized"))
        request = dict(subject, payload=dict(proposal_request=proposal), options=[option])
        add("decision_requested", request)
        add("movement_proposal_requested",
            dict(phase, **source, **retry, phase_body_status="movement_proposal_required"))
        witness = dict(model_paths=deepcopy(paths))
        if bad:
            witness["model_paths"][0]["poses"].insert(1, dict(position=dict(x=12, y=50, z=0), facing=dict(degrees=0)))
        answer = dict(action["payload"], proposal_kind=NORMAL, proposal_request_id=key, witness=witness)
        result = dict(subject, result_id=alias("result", n), selected_option_id=SUBMIT, payload=answer)
        add("decision_recorded", dict(request=request, result=result, record_id=alias("record", n)))
        moves, shifts = [], []
        for i, path in enumerate(paths):
            model = path["model_id"]
            movement = dict(model_instance_id=model, start_pose=path["poses"][0], end_pose=path["poses"][1])
            violations = [dict(violation_code="movement_distance_exceeded", model_id=model)] if bad and i == 0 else []
            check = dict(is_valid=not violations, violations=violations)
            moves.append(dict(movement, movement_mode="normal", path_validation_result=check))
            shifts.append(dict(movement, source_phase="movement", source_step="move_units", displacement_kind=NORMAL,
                               path_witness=dict(model_paths=[path])))
        effect = dict(phase, proposal_request_id=key, movement_mode="normal", component_unit_instance_ids=[first.SCOUT],
                      model_movements=moves,
                      path_validation_results=deepcopy([m["path_validation_result"] for m in moves]))
        if bad:
            error = dict(violation_code="movement_distance_exceeded", field="witness",
                         message="Normal Move path is invalid.")
            validation = dict(proposal_request_id=key, proposal_kind=NORMAL, status="invalid",
                              is_valid=False, violations=[error])
            add("movement_proposal_invalid", dict(effect, phase_body_status="movement_action_invalid", request_id=key,
                result_id=result["result_id"], violation_code=error["violation_code"], proposal_validation=validation))
            retry = dict(previous_proposal_request_id=key, rejected_result_id=result["result_id"])
        else:
            batch = dict(placements=[], removals=[], displacements=shifts)
            add("movement_activation_completed", dict(effect, phase_body_status="activation_complete", witness=witness,
                request_id=action["request_id"], result_id=action["result_id"],
                displacement_kind=NORMAL, transition_batch=batch))
    add("decision_requested", following)
    return pair.skip.finish(meta, data, delta)


class PairNormal495(unittest.TestCase):
    get = pair.Pair495.get

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=first.SESSION))
        self.stage(False)

    def stage(self, deep):
        self.responses = {p: pair.replies(p, deep_first=deep) for p in (A, B)}
        self.saved = probe.prepare(pair=True)
        self.responses = {p: replies(p, deep) for p in (A, B)}

    def verify(self, mode=SCOUT_FIRST):
        probe.verify(self.saved, 6, pair_stop=mode)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_two_orders_use_different_answer_counts_and_their_original_receipts(self):
        for deep, mode, other, counts in ((False, SCOUT_FIRST, DEEP_FIRST, [56, 55]),
                                          (True, DEEP_FIRST, SCOUT_FIRST, [52, 51])):
            self.stage(deep)
            self.assertEqual([len(r[2]["events"]) for r in self.responses.values()], counts)
            before = deepcopy(self.responses)
            self.verify(mode)
            self.assertEqual(before, self.responses)
            with self.assertRaises(SystemExit):
                self.verify(other)
        self.calls.clear()
        for count, mode in ((10, DEEP_FIRST), (16, SCOUT_FIRST), (6, pair.SCOUT_FIRST)):
            with self.assertRaises(SystemExit):
                probe.verify(self.saved, count, pair_stop=mode)
        with patch.dict(self.saved, profile="old"), self.assertRaises(SystemExit):
            self.verify(DEEP_FIRST)
        self.assertFalse(self.calls)

    def test_rejection_and_replacement_must_close_the_issued_chain(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            action, issued, _, attempt, invalid, new, retry, corrected, activation, _ = [
                e["payload"] for e in events[-10:]]
            proposal = new["payload"]["proposal_request"]
            waypoints = attempt["result"]["payload"]["witness"]["model_paths"][0]["poses"]
            for row, change in (
                (action["result"], dict(selected_option_id="remain_stationary")),
                (issued["payload"]["proposal_request"], dict(spatial_context_hash="bad")),
                (waypoints[1]["position"], dict(x=11)), (invalid, dict(transition_batch={})),
                (invalid["proposal_validation"], dict(status="valid")),
                (invalid["proposal_validation"]["violations"][0], dict(field="unit_instance_id")),
                (invalid["model_movements"][0]["path_validation_result"], dict(is_valid=True)),
                (invalid, dict(path_validation_results=[])),
                (new, dict(request_id=issued["request_id"])), (proposal["context"], dict(movement_mode="advance")),
                (proposal, dict(source_decision_result_id=attempt["result"]["result_id"])),
                (retry, dict(previous_proposal_request_id=new["request_id"])),
                (retry, dict(rejected_result_id=action["result"]["result_id"])),
                (corrected["result"], dict(result_id=attempt["result"]["result_id"])),
                (activation, dict(proposal_request_id=issued["request_id"])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_rejection_cannot_be_omitted_or_another_unit_answered(self):
        for viewer in (A, B):
            for extra in (False, True):
                self.stage(False)
                reply = self.responses[viewer]
                events = reply[2]["events"]
                if extra:
                    events.append(deepcopy(events[-3]))
                else:
                    del events[-9:-5]
                pair.skip.finish(*reply)
                with self.subTest(viewer=viewer, extra=extra), self.assertRaisesRegex(SystemExit, "history"):
                    self.verify()

    def test_paths_and_board_bind_all_models_and_the_unanswered_choice(self):
        self.stage(True)
        for viewer, other in ((A, B), (B, A)):
            meta, data, delta = self.responses[viewer]
            view = data["projection"]
            rows = view["battlefield_view"]["authoritative"]["models_by_id"]
            paths = delta["events"][-3]["payload"]["result"]["payload"]["witness"]["model_paths"]
            effect = delta["events"][-2]["payload"]
            shifts = effect["transition_batch"]["displacements"]
            scout, deep, reserve = (first.prior.UNITS[u][0] for u in (first.SCOUT, first.DEEP, first.VEHICLE))
            for row, change in (
                (paths[0]["poses"][0]["position"], dict(x=3)), (paths[1], dict(model_id=scout)),
                (paths[2]["poses"][1]["facing"], dict(degrees=90)), (shifts[2], dict(path_witness={})),
                (effect["model_movements"][0], dict(model_instance_id=deep)),
                (effect["transition_batch"], dict(removals=[{}])),
                (rows[scout]["pose"]["position"], dict(x_inches=2)), (rows[deep]["pose"], dict(facing_degrees=90)),
                (rows[scout], dict(extra="geometry")), (rows[reserve], dict(state="placed")),
                (view["public_command_point_ledgers"][1], dict(command_points=2)),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                (view["pending_decision"], dict(actor_id=B)), (meta["lifecycle_status"], dict(payload={})),
                (delta["events"][-1]["payload"], dict(options=[])),
                (delta, dict(supplied_cursor=self.saved["baseline"][other]["cursor"])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify(DEEP_FIRST)

    def test_cli_reads_the_saved_receipt_without_printing_player_identifiers(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            path = root / ("p4rd495-" + ("b" if deep else "a") * 32 + ".json")
            self.responses = {p: pair.replies(p, deep_first=deep) for p in (A, B)}
            probe.run(["--prepare-pair", str(path)])
            saved = path.read_bytes()
            self.responses = {p: replies(p, deep) for p in (A, B)}
            offset = output.tell()
            probe.run([mode, str(path)])
            summary = output.getvalue()[offset:]
            self.assertIn("five Scouts moved 1 inch along -X" if deep else "five Scouts moved 4 inches along +X", summary)
            self.assertNotIn("along +X" if deep else "along -X", summary)
            self.assertEqual(saved, path.read_bytes())
        self.assertEqual(output.getvalue().count("PASS - both histories confirm A's Scout Normal Move"), 2)
        for private in ("synthetic", first.SESSION, "view-", first.SCOUT, str(root)):
            self.assertNotIn(private, output.getvalue())


if __name__ == "__main__":
    unittest.main()
