"""Offline Shooting completion controls. All player views and receipts are synthetic."""

import importlib.util
import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch
from urllib.parse import urlencode

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("prepare_p5_skip494", here / "prepare_p5_skip494.py")
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)
ow = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_ow494.py")))
volley = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_volley494.py")))
A, B, SESSION = ow.A, ow.B, ow.SESSION
UNIT = "army-alpha:scout-redeploy-unit"
COMPLETE = "complete_shooting_phase"


def movement(viewer, shooting):
    # Reuse only the synthetic no-combat turn transition after Shooting.
    views, _ = volley.squad.setup_views(viewer)
    groups, declaration = volley.squad.history(viewer, views[-1])
    groups["public_command_point_ledgers"] = deepcopy(shooting["public_command_point_ledgers"])
    journal = volley.Journal(viewer, groups, declaration, 200, 2)
    end, history = journal.finish(groups, volley.MISSES, volley.MISSES)
    start = next(i for i, event in enumerate(history) if event["event_type"] == "shooting_phase_completed")
    data = [end["pending_decision"], history[start + 1:]]
    request, tail = json.loads(json.dumps(data).replace(volley.squad.GAME, ow.GAME))
    return dict(deepcopy(shooting), active_player_id=B, current_battle_phase="movement", pending_decision=request,
                projection_state_hash="d" * 64, public_command_point_ledgers=end["public_command_point_ledgers"]), tail


def fixture(viewer):
    start, shooting, decline = ow.fixture(viewer)
    for view in (start, shooting):
        for ledger in view["public_command_point_ledgers"]:
            ledger["transactions"] = [volley.transaction(ledger["player_id"], A)]
        view["public_victory_point_ledgers"] = [dict(player_id=p, victory_points=0) for p in (A, B)]
        view["model_display_by_id"] = {
            m: dict(model_instance_id=m, unit_instance_id=ow.ow.p4.setup.UNITS[p],
                    visible_status="visible", starting_wounds=2, wounds_remaining=2)
            for p in (A, B) for m in ow.SCOUTS[p]
        }
    request = shooting["pending_decision"]
    done = dict(ow.TURN, phase="shooting", phase_body_status="shooting_phase_complete", skipped_unit_ids=[UNIT])
    choice = dict(done, submission_kind=COMPLETE)
    request["options"][0].update(label="Scouts")
    request["options"][1].update(label="Complete Shooting Phase", payload=deepcopy(choice))
    if viewer == B:
        request["options"].reverse()
    limits = dict(candidate_option_ids=[o["option_id"] for o in request["options"]], entity_kinds=["unit"])
    request.update(interaction=dict(schema_version="interaction-descriptor-v2-variants", submission_kind="finite",
                   interaction_kind="entity_selection", proposal_kind=None, constraints=limits))
    issued = ow.ow.decision(request)
    decline[-1]["payload"] = deepcopy(issued)
    result = dict(request_id=request["request_id"], actor_id=A, decision_type="select_shooting_unit",
                  result_id=viewer + "-skip-result", selected_option_id=COMPLETE, payload=choice)
    record = dict(record_id=viewer + "-skip-record", request=deepcopy(issued), result=result)
    prefix = [("decision_recorded", record), ("shooting_phase_completion_declared", done),
              ("shooting_phase_completed", dict(done, phase_body_status="complete"))]
    events = [dict(event_id=f"{viewer}-skip-{i}", event_type=kind, payload=deepcopy(row))
              for i, (kind, row) in enumerate(prefix)]
    end, tail = movement(viewer, shooting)
    return [start, shooting, end], [[], decline, events + tail]


class SkipTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch.object(check.http.client, "HTTPConnection", side_effect=AssertionError("unexpected HTTP")))
        self.enterContext(patch.object(check.os, "environ", {check.VARIABLE: SESSION}))
        self.stage, self.base = 0, {A: 71, B: 52}
        self.views, self.events, self.delta = {}, {}, {}
        for viewer in (A, B):
            self.views[viewer], self.events[viewer] = fixture(viewer)
        self.enterContext(patch.object(check.ow, "prepare", side_effect=self.opening))
        self.submit = self.enterContext(patch.object(check.ow, "command", side_effect=self.decline))
        self.projections = self.enterContext(patch.object(check.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(check.core, "request", side_effect=self.read))
        self.saved = json.loads(json.dumps(check.prepare()))
        self.assertEqual(self.stage, 1)
        self.stage = 2
        self.projections.reset_mock()
        self.reads.reset_mock()

    def projection(self, session, viewer):
        self.assertEqual(session, SESSION)
        revision = self.base[viewer] + sum(len(e) for e in self.events[viewer][:self.stage + 1])
        return revision, self.views[viewer][self.stage]

    def read(self, viewer, path):
        revision, view = self.projection(SESSION, viewer)
        if path == "/sessions/" + SESSION:
            pending = view["pending_decision"]
            status = dict(status_kind="waiting_for_decision", stage="battle", actor_id=pending["actor_id"],
                          pending_request_id=pending["request_id"], decision_type=pending["decision_type"])
            return dict(ow.metadata(viewer, revision), lifecycle_status=status, terminal_reason=None,
                        projection_state_hash=view["projection_state_hash"])
        current = self.events[viewer][self.stage]
        old = revision - len(current)
        cursor = f"{viewer}-{old}"
        self.assertEqual(path, f"/sessions/{SESSION}/events?" + urlencode(dict(cursor=cursor, limit=500)))
        events = [dict(e, sequence_number=i) for i, e in enumerate(current, old + 1)]
        delta = dict(schema_version="event-delta-v6-viewer-identities", visibility_role="player", session_id=SESSION,
                     game_id=ow.GAME, supplied_cursor=cursor, from_revision=old, to_revision=revision, events=events,
                     projection_state_hash=view["projection_state_hash"], has_more=False, resync_required=False)
        return dict(delta, **self.delta) if viewer == B else delta

    def opening(self):
        baseline = {p: check.ow.snapshot(SESSION, p)[0] for p in (A, B)}
        return dict(session_id=SESSION, version="49.4.0", build=check.ow.BUILD, baseline=baseline)

    def decline(self, *args, **kwargs):
        self.assertEqual(self.stage, 0)
        self.stage = 1

    def test_only_b_declines_then_two_read_only_histories(self):
        check.verify(self.saved)
        self.submit.assert_called_once_with(SESSION, B, self.base[B], dict(
            submission_kind="parameterized_payload", payload=dict(submission_kind="decline_stratagem_window")),
            B + "-offer", prefix="p5skip494-")
        self.assertEqual([call.args[0] for call in self.reads.call_args_list], [A, A, B, B])
        for viewer, row in self.saved["baseline"].items():
            self.assertEqual(row["request"], viewer + "-next")
            self.assertEqual(row["revision"], self.base[viewer] + 9)
        self.assertNotIn(UNIT, json.dumps(self.saved))

    def test_wrong_skip_payload_or_shooter_order(self):
        view = self.views[A][1]
        request = view["pending_decision"]
        body = request["options"][1]["payload"]
        for obj, change in ((body, dict(skipped_unit_ids=[])), (body, dict(skipped_unit_ids=[UNIT, UNIT])),
                            (body, dict(skipped_unit_ids=[UNIT.upper()])), (body, dict(active_player_id=B)),
                            (body, dict(phase_body_status="complete")), (body, dict(battle_round=True)),
                            (request["interaction"]["constraints"], dict(candidate_option_ids=[COMPLETE, UNIT]))):
            with self.subTest(change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                check.shooting_offer(view)

    def test_each_viewer_requires_the_exact_explicit_skip(self):
        for viewer in (A, B):
            events = self.events[viewer][2]
            record, declared, completed = (event["payload"] for event in events[:3])
            result = record["result"]
            for obj, change in ((record["request"], dict(request_id="other")), (result, dict(actor_id=B)),
                                (result, dict(selected_option_id=UNIT)), (result, dict(result_id=" ")),
                                (result["payload"], dict(skipped_unit_ids=[])), (declared, dict(phase="charge")),
                                (completed, dict(skipped_unit_ids=[])), (completed, dict(phase_body_status="shooting_phase_complete")),
                                (events[1], dict(event_type="shooting_without_attacks_completed")),
                                (events[-1], dict(event_id=events[0]["event_id"]))):
                with self.subTest(viewer=viewer, change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                    check.verify(self.saved)

    def test_attacks_extra_choices_and_incomplete_turn_fail(self):
        events = self.events[B][2]
        for kind in ("attack_sequence_completed", "shooting_declaration_accepted", "decision_recorded"):
            with self.subTest(kind=kind), self.assertRaises(SystemExit):
                self.events[B][2] = events[:3] + [dict(event_type=kind, event_id="extra", payload={})] + events[3:]
                check.verify(self.saved)
        for idx in (1, 2, 3, -2, -1):
            with self.subTest(idx=idx), self.assertRaises(SystemExit):
                self.events[B][2] = events.copy()
                self.events[B][2].pop(idx)
                check.verify(self.saved)

    def test_no_board_wound_or_scoring_drift_and_movement_left_open(self):
        view = self.views[B][2]
        board = view["battlefield_view"]["authoritative"]["models_by_id"]
        for obj, change in ((board["reserve-0"], dict(state="placed")), (board[ow.SCOUTS[A][0]], dict(pose=None)),
                            (view["model_display_by_id"][ow.SCOUTS[B][2]], dict(wounds_remaining=1)),
                            (view["public_command_point_ledgers"][0], dict(command_points=1)),
                            (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                            (view, dict(active_player_id=A)), (view, dict(current_battle_phase="shooting")),
                            (view["pending_decision"], dict(actor_id=A)),
                            (self.events[B][2][-1]["payload"], dict(request_id="changed"))):
            with self.subTest(change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                check.verify(self.saved)

    def test_foreign_receipts_fail_before_any_reads(self):
        old = self.saved["baseline"]
        for change in (dict(version="49.3.0"), dict(build="different"), dict(session_id=SESSION.upper()),
                       dict(session_id="session-p5ow494-" + "b" * 32), dict(baseline={A: old[B], B: old[A]})):
            with self.subTest(keys=list(change)), self.assertRaises(SystemExit):
                check.verify(dict(self.saved, **change))
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_delta_cursor_and_continuity(self):
        for change in (dict(has_more=True), dict(resync_required=True), dict(supplied_cursor="other"),
                       dict(from_revision=True), dict(visibility_role="administrator")):
            with self.subTest(change=change), self.assertRaises(SystemExit):
                self.delta = change
                check.verify(self.saved)

    def test_cli_private_receipt_exclusive_creation_and_player_only_verification(self):
        with TemporaryDirectory() as temp, patch.object(check.core, "LOCAL", Path(temp).resolve()), patch("builtins.print"):
            path = check.core.LOCAL / ("p5skip494-" + "c" * 32 + ".json")
            check.os.environ.update({key: "synthetic" for key in check.core.TOKENS.values()})
            self.stage = 0
            check.main(["--prepare", str(path)])
            self.assertEqual(json.loads(path.read_bytes()), self.saved)
            with self.assertRaises(FileExistsError):
                check.main(["--prepare", str(path)])
            self.stage = 2
            del check.os.environ[check.core.TOKENS[check.core.ADMIN]]
            check.main(["--verify", str(path)])
            for args in (["--verify", path.name], ["--verify", str(path.with_name("foreign.json"))],
                         ["--verify", str(path.parent.parent / path.name)], ["--submit", str(path)]):
                with self.subTest(mode=args[0]), self.assertRaises(SystemExit):
                    check.main(args)


if __name__ == "__main__":
    unittest.main()
