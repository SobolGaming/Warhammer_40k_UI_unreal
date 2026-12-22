"""Synthetic B Shooting histories on Core 49.4. No real host, sessions or credentials."""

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
spec = importlib.util.spec_from_file_location("prepare_p5_bshoot494", here / "prepare_p5_bshoot494.py")
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)
prior = SimpleNamespace(**runpy.run_path(str(check.root / "tests/migration/test_prepare_p5_skip494.py")))
snap = prior.volley.squad.prior
A, B, GAME, SESSION = snap.A, snap.B, snap.GAME, snap.SESSION
UNIT, TARGET = snap.SHOOTER, snap.TARGET
TURN = dict(game_id=GAME, active_player_id=B, battle_round=1)
SHOOTING = dict(TURN, phase="shooting")
SCHEMA = "decision-request-view-v6-viewer-identities"


def normal(viewer, base, source):
    # B's synthetic Snap matrix has the right positions and viewer-specific copies.
    # Keep B's weapon order opposite A's and the candidate order independent.
    _, template, activation = snap.matrix(viewer, grouped=True)
    request, proposal = template["pending_decision"], template["pending_proposal"]
    proposal.update(SHOOTING, **source, selected_shooting_type="normal")
    for c in proposal["target_candidates"]:
        if c["is_legal"]:
            c.update(shooting_types=["normal"])
    request["payload"].update(proposal_request=deepcopy(proposal), request_context=None)
    view = dict(deepcopy(base), pending_decision=request, pending_proposal=proposal)
    end, events = snap.history(viewer, view, activation, grouped=True, copies=(1, 0))
    events.pop()  # No out-of-phase reaction continuation.
    record = events[0]["payload"]
    body = record["result"]["payload"]
    body.update(source)
    for shot in body["declarations"]:
        shot.update(shooting_type="normal")
    accepted = events[1]["payload"]
    for key in ("player_id", "parent_phase", "source_rule_id", "attack_sequence_id"):
        del accepted[key]
    accepted.update(SHOOTING, phase_body_status="declaration_accepted", ineligible_unit_instance_ids=[])
    accepted["ranged_attack_history_record"].update(phase="shooting", active_player_id=B)
    for pool in accepted["attack_pools"]:
        pool.update(shooting_type="normal", targeting_rule_ids=[])
    events[1].update(event_type="shooting_declaration_accepted")
    for option in end["pending_decision"]["options"]:
        option["payload"]["gathered_group"]["signature"].update(shooting_type="normal", targeting_rule_ids=[])
    events[-1].update(payload=deepcopy(check.ow.decision(end["pending_decision"])))
    return view, end, events


def fixture(viewer, reaction=True):
    views, events = json.loads(json.dumps(prior.fixture(viewer)).replace(prior.ow.GAME, GAME))
    for view in views:
        view["battlefield_view"] = snap.prior.board()
    movement = views[-1]

    def pending(kind, tag, context, options):
        return dict(schema_version=SCHEMA, decision_type=kind, request_id=viewer + tag, actor_id=B,
                    is_parameterized=False, payload=context, options=options)

    def step(key, view):
        issued = check.ow.decision(views[-1]["pending_decision"])
        payload = next(o["payload"] for o in issued["options"] if o["option_id"] == key)
        if key == snap.SUBMIT:
            payload = dict(submission_kind="decline_stratagem_window")
        result = dict(actor_id=issued["actor_id"], request_id=issued["request_id"], decision_type=issued["decision_type"],
                      result_id=viewer + "-result-" + key, selected_option_id=key, payload=deepcopy(payload))
        record = dict(record_id=viewer + "-record-" + key, request=deepcopy(issued), result=result)
        events.append([dict(event_id=viewer + "-selected-" + key, event_type="decision_recorded", payload=record),
                       dict(event_id=viewer + "-offer-" + key, event_type="decision_requested",
                            payload=deepcopy(check.ow.decision(view["pending_decision"])))])
        ids = dict(request_id=issued["request_id"], result_id=result["result_id"])
        if key == "remain_stationary":
            completed = dict(TURN, **ids, **stationary, phase="movement", phase_body_status="activation_complete")
            events[-1].insert(1, dict(event_id=viewer + "-stationary", event_type="movement_activation_completed",
                                      payload=completed))
        if key == snap.SUBMIT:
            declined = dict(TURN, **ids, phase="movement", trigger_kind="end_phase", player_id=A,
                            timing_window_id=viewer + "-window", decision_type="submit_stratagem_target_proposal")
            events[-1].insert(1, dict(event_id=viewer + "-decline", event_type="stratagem_window_declined", payload=declined))
        views.append(view)

    stationary = dict(movement_phase_action="remain_stationary", unit_instance_id=UNIT, model_movements=[],
                      movement_inches=0, witness=None)
    action = pending("select_movement_action", "-action", dict(movement["pending_decision"]["payload"], unit_instance_id=UNIT),
                     [dict(option_id="normal_move", payload={}), dict(option_id="remain_stationary", payload=stationary)])
    step(UNIT, dict(deepcopy(movement), pending_decision=action))
    if reaction:
        offer = deepcopy(views[0]["pending_decision"])
        offer.update(actor_id=A, request_id=viewer + "-reaction")
        payload = offer["payload"]
        payload["reaction_window"].update(eligible_player_ids=[A])
        payload["reaction_window"]["timing_window"].update(active_player_id=B)
        p = payload["proposal_request"]
        p.update(actor_id=A, request_id=offer["request_id"])
        p["context"].update(player_id=A, active_player_id=B)
        payload["handler_payload"]["proposal_request"] = deepcopy(p)
        step("remain_stationary", dict(deepcopy(movement), pending_decision=offer, pending_proposal=deepcopy(p)))
    complete = dict(SHOOTING, phase_body_status="shooting_phase_complete",
                    submission_kind="complete_shooting_phase", skipped_unit_ids=[UNIT])
    shooter = pending("select_shooting_unit", "-shooter", SHOOTING.copy(), [
        dict(option_id="complete_shooting_phase", payload=complete), dict(option_id=UNIT, payload=dict(unit_instance_id=UNIT))])
    shooting = dict(deepcopy(movement), current_battle_phase="shooting", pending_decision=shooter)
    step(snap.SUBMIT if reaction else "remain_stationary", shooting)
    source = dict(source_decision_request_id=shooter["request_id"], source_decision_result_id=viewer + "-result-" + UNIT)
    context = dict(SHOOTING, unit_instance_id=UNIT, **source)
    option = dict(option_id="normal", payload=dict(context, shooting_type="normal", submission_kind="select_shooting_type"))
    types = pending("select_shooting_type", "-type", dict(context, legal_shooting_types=["normal"]), [option])
    step(UNIT, dict(deepcopy(shooting), pending_decision=types))
    declaration, end, history = normal(viewer, shooting, source)
    step("normal", declaration)
    return [*views, end], [*events, history]


class BNormalTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch.object(check.http.client, "HTTPConnection", side_effect=AssertionError("unexpected HTTP")))
        self.enterContext(patch.object(check.squad.os, "environ", {check.VARIABLE: SESSION}))
        self.stage, self.base = 0, {A: 105, B: 65}
        self.views, self.events, self.delta = {}, {}, {}
        self.reset()
        self.enterContext(patch.object(check.use, "prepare", side_effect=self.opening))
        self.sent = self.enterContext(patch.object(check.ow, "command", side_effect=self.advance))
        self.projections = self.enterContext(patch.object(check.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(check.core, "request", side_effect=self.read))
        self.saved = json.loads(json.dumps(check.prepare()))
        self.assertEqual(self.stage, len(self.views[B]) - 2)
        self.stage += 1
        self.projections.reset_mock()
        self.reads.reset_mock()

    def reset(self, *, reaction=True):
        self.stage = 0
        for player in (A, B):
            self.views[player], self.events[player] = fixture(player, reaction)

    def opening(self):
        baseline = {viewer: check.use.before_use(SESSION, viewer)[0] for viewer in (A, B)}
        return dict(session_id=SESSION, version="49.4.0", build=check.ow.BUILD, baseline=baseline)

    def projection(self, session, viewer):
        self.assertEqual(session, SESSION)
        revision = self.base[viewer] + sum(len(part) for part in self.events[viewer][:self.stage + 1])
        return revision, self.views[viewer][self.stage]

    def read(self, viewer, path):
        revision, view = self.projection(SESSION, viewer)
        if path == "/sessions/" + SESSION:
            req = view["pending_decision"]
            status = dict(status_kind="waiting_for_decision", stage="battle", actor_id=req["actor_id"],
                          pending_request_id=req["request_id"], decision_type=req["decision_type"])
            return dict(snap.prior.metadata(viewer, revision), lifecycle_status=status, terminal_reason=None,
                        projection_state_hash=view["projection_state_hash"])
        current = self.events[viewer][self.stage]
        start = revision - len(current)
        cursor = f"{viewer}-{start}"
        self.assertEqual(path, f"/sessions/{SESSION}/events?" + urlencode(dict(cursor=cursor, limit=500)))
        delta = dict(schema_version="event-delta-v6-viewer-identities", visibility_role="player",
                     session_id=SESSION, game_id=GAME, supplied_cursor=cursor, from_revision=start, to_revision=revision,
                     events=[dict(e, sequence_number=i) for i, e in enumerate(current, start + 1)],
                     projection_state_hash=view["projection_state_hash"], has_more=False, resync_required=False)
        return dict(delta, **self.delta) if viewer == A else delta

    def advance(self, session, actor, revision, submission, key, *, prefix):
        expected, view = self.projection(session, actor)
        self.assertEqual((revision, key, prefix), (expected, view["pending_decision"]["request_id"], "p5bshoot494-"))
        self.assertEqual(actor, view["pending_decision"]["actor_id"])
        self.assertNotIn(view["pending_decision"]["decision_type"], ("submit_shooting_declaration", "select_attack_weapon_group"))
        self.stage += 1

    def test_prepare_stops_before_declaration_and_verify_only_reads_both_histories(self):
        check.verify(self.saved)
        decline = dict(submission_kind="parameterized_payload", payload=dict(submission_kind="decline_stratagem_window"))

        def finite(key):
            return dict(submission_kind="finite_option", option_id=key)

        self.assertEqual([(c.args[1], c.args[3]) for c in self.sent.call_args_list], [
            (B, decline), (A, finite("complete_shooting_phase")), (B, finite(UNIT)), (B, finite("remain_stationary")),
            (A, decline), (B, finite(UNIT)), (B, finite("normal"))])
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.assertNotIn("weapon_instance_id", json.dumps(self.saved))

    def test_missing_a_reaction_stops_before_shooter_selection(self):
        for missing in ((A,), (B,), (A, B)):
            with self.subTest(missing=missing):
                self.reset()
                for viewer in missing:
                    self.views[viewer], self.events[viewer] = fixture(viewer, reaction=False)
                self.sent.reset_mock()
                with self.assertRaisesRegex(SystemExit, "unexpected phase, acting player or request"):
                    check.prepare()
                self.assertEqual([c.args[1] for c in self.sent.call_args_list], [B, A, B, B])
                self.assertEqual(self.stage, 4)

    def test_reject_wrong_game_build_or_viewer_before_reads(self):
        rows = self.saved["baseline"]
        for change in (dict(version="49.3.0"), dict(build="wrong"), dict(session_id=SESSION.upper()),
                       dict(session_id="session-p5owuse494-" + "c" * 32), dict(baseline={A: rows[B], B: rows[A]})):
            with self.subTest(keys=list(change)), self.assertRaises(SystemExit):
                check.verify(dict(self.saved, **change))
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_reject_wrong_stationary_reaction_shooter_or_type_before_submission(self):
        action, reaction, shooter, types = self.views[B][3:7]
        for step, obj, change in (
            (3, action["pending_decision"]["options"][1]["payload"], dict(unit_instance_id=TARGET)),
            (4, reaction["pending_proposal"]["context"], dict(active_player_id=A)),
            (4, reaction["pending_decision"]["payload"], dict(declinable=False)),
            (5, shooter["pending_decision"]["options"][1]["payload"], dict(unit_instance_id=TARGET)),
            (6, types["pending_decision"]["payload"], dict(source_decision_request_id="stale")),
        ):
            self.stage = 0
            with self.subTest(step=step, change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                pending = self.views[B][step]["pending_decision"]
                with patch.dict(self.events[B][step][-1], payload=deepcopy(check.ow.decision(pending))):
                    check.prepare()
            self.assertEqual(self.stage, step)

    def test_require_both_stationary_and_decline_records(self):
        for step, change in ((4, dict(movement_inches=1)), (5, dict(player_id=B))):
            self.stage = 0
            with self.subTest(step=step), patch.dict(self.events[A][step][1]["payload"], change), self.assertRaises(SystemExit):
                check.prepare()
            self.assertEqual(self.stage, step)

    def test_guard_all_physical_copies_and_independent_visibility(self):
        view = self.views[B][-2]
        proposal = view["pending_proposal"]
        source = {key: proposal[key] for key in ("source_decision_request_id", "source_decision_result_id")}
        rifles, targets = proposal["available_weapons"], proposal["target_candidates"]
        check.declaration(view, source, None)
        for obj, change in (
            (rifles[0], dict(weapon_instance_id=rifles[2]["weapon_instance_id"])),
            (targets[0], dict(observer_model_id=rifles[2]["model_instance_id"])),
            (targets[1], dict(target_visible_model_ids=[])), (targets[2], dict(target_unit_instance_id=UNIT)),
            (targets[3], dict(violation_code="other")), (targets[4], dict(shooting_types=["snap"])),
            (proposal, dict(source_decision_result_id="stale")), (proposal, dict(selected_shooting_type="assault")),
        ):
            payload = view["pending_decision"]["payload"]
            with self.subTest(keys=list(change)), patch.dict(obj, change), patch.dict(payload, proposal_request=deepcopy(proposal)):
                with self.assertRaises(SystemExit):
                    check.declaration(view, source, None)

    def test_reject_extra_group_submission_attack_or_incomplete_delta(self):
        for kind in ("decision_recorded", "dice_rolled", "attack_sequence_step", "command_points_spent"):
            extra = dict(event_type=kind, event_id="extra", payload={})
            self.events[A][-1].append(extra)
            with self.subTest(kind=kind), self.assertRaises(SystemExit):
                check.verify(self.saved)
            self.events[A][-1].pop()
        for change in (dict(has_more=True), dict(resync_required=True), dict(supplied_cursor="other"),
                       dict(from_revision=True), dict(visibility_role="administrator")):
            self.delta = change
            with self.subTest(change=change), self.assertRaises(SystemExit):
                check.verify(self.saved)

    def test_require_unmodified_models_points_and_turn_for_each_viewer(self):
        for viewer in (A, B):
            end = self.views[viewer][-1]
            models = end["battlefield_view"]["authoritative"]["models_by_id"]
            for obj, change in (
                (end, dict(active_player_id=A)), (end, dict(battle_round=True)),
                (end, dict(current_battle_phase="movement")), (end, dict(public_stratagem_use_records=[{}])),
                (end["pending_decision"], dict(actor_id=A)), (models["reserve-0"], dict(state="placed")),
                (end["model_display_by_id"][snap.SCOUTS[A][0]], dict(wounds_remaining=1)),
                (end["public_command_point_ledgers"][1], dict(command_points=1)),
                (end["public_command_point_ledgers"][0], dict(transactions=[])),
                (end["public_victory_point_ledgers"][0], dict(victory_points=1)),
            ):
                with self.subTest(viewer=viewer, keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                    check.verify(self.saved)

    def test_reject_wrong_order_acceptance_or_automatic_target_in_either_history(self):
        for viewer in (A, B):
            record, accepted, choice, auto, evidence, _ = (e["payload"] for e in self.events[viewer][-1])
            body = record["result"]["payload"]
            for obj, change in (
                (record["result"], dict(actor_id=A)), (body, dict(declarations=list(reversed(body["declarations"])))),
                (accepted, dict(active_player_id=A)), (accepted["ranged_attack_history_record"], dict(phase="movement")),
                (accepted["attack_pools"][0], dict(attacks=3)), (accepted["attack_pools"][0], dict(targeting_rule_ids=["other"])),
                (choice["payload"], dict(attacker_player_id=A)), (auto["result"]["payload"], dict(target_unit_instance_id=UNIT)),
                (evidence, dict(request_id="stale")),
            ):
                with self.subTest(viewer=viewer, keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                    check.verify(self.saved)

    def test_reject_correlated_group_drift_even_if_request_and_history_match(self):
        request = self.views[A][-1]["pending_decision"]
        group = request["options"][0]["payload"]["gathered_group"]
        for obj, change in (
            (group, dict(total_attacks=3)), (group, dict(target_unit_instance_id=UNIT)), (group, dict(pool_indices=[True])),
            (group["contributions"][0], dict(weapon_instance_id="other")), (group["signature"], dict(shooting_type="snap")),
            (request["interaction"], dict(selected_entity_ids=[UNIT])), (request["payload"], dict(sequence_id="other")),
        ):
            with self.subTest(keys=list(change)), patch.dict(obj, change), patch.dict(
                    self.events[A][-1][-1], payload=deepcopy(check.ow.decision(request))), self.assertRaises(SystemExit):
                check.verify(self.saved)

    def test_private_receipt_is_exclusive_and_verification_needs_only_players(self):
        with TemporaryDirectory(dir=here) as temp, patch.object(check.core, "LOCAL", Path(temp).resolve()), patch("builtins.print"):
            path = check.core.LOCAL / ("p5bshoot494-" + "c" * 32 + ".json")
            check.squad.os.environ.update({key: "synthetic" for key in check.core.TOKENS.values()})
            self.stage = 0
            check.main(["--prepare", str(path)])
            self.assertEqual(json.loads(path.read_bytes()), self.saved)
            with self.assertRaises(FileExistsError):
                check.main(["--prepare", str(path)])
            self.stage += 1
            del check.squad.os.environ[check.core.TOKENS[check.core.ADMIN]]
            check.main(["--verify", str(path)])
            for args in (["--verify", path.name], ["--verify", str(path.with_name("foreign.json"))],
                         ["--verify", str(path.parent.parent / path.name)], ["--submit", str(path)]):
                with self.subTest(mode=args[0]), self.assertRaises(SystemExit):
                    check.main(args)


if __name__ == "__main__":
    unittest.main()
