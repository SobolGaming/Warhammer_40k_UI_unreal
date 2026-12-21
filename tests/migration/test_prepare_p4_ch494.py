"""Synthetic histories for B's optional Charge Move decline. No host or live tokens."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch
from urllib.parse import urlencode

here = Path(__file__).resolve().parent
ch = SimpleNamespace(**runpy.run_path(str(here / "prepare_p4_ch494.py")))
target = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_charge_target.py")))
base = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_co494.py")))
returned, GAME, SESSION = base.returned, base.GAME, base.SESSION
A, B = ch.PLAYERS
SCHEMA = "proposal-payload.schema.json#/$defs/charge_move"
REQUIRED = "charge_move_required_target_unit_instance_ids"
SUBMIT = "submit_parameterized_payload"


def move(viewer, revision):
    opening, _, req, proposal = returned.rebind(target.history(viewer), {target.GAME: GAME})
    for number, event in enumerate(opening, revision - len(opening) + 1):
        event["sequence_number"] = number
    inputs = ["model_paths", "final_poses"]
    variant = dict(variant_id="charge_move", interaction_kind="path_editor", required_inputs=inputs,
                   proposal_schema_ref=SCHEMA, display_label="Submit Paths")
    limits = dict(proposal_schema_ref=SCHEMA, submission_schema_ref="parameterized-submission.schema.json",
                  entity_kinds=["unit", "model"], candidate_option_ids=[SUBMIT],
                  must_preserve_coherency=True, may_enter_engagement_range=True)
    req["interaction"].update(required_inputs=inputs, submission_variants=[variant], constraints=limits,
                              display_hints=dict(confirm_label="Submit Paths"))
    board = base.old.board()
    board[ch.models[B]]["pose"]["position"].update(x_inches=31.25)
    view = base.old.prior.view()
    for row in view["model_display_by_id"].values():
        row.update(starting_wounds=24, wounds_remaining=24)
    view["battlefield_view"]["authoritative"].update(models_by_id=board, objectives_by_id=deepcopy(returned.OBJECTIVES))
    ledger = [dict(player_id=player, command_points=2, transactions=[]) for player in (A, B)]
    view.update(viewer_role="player", viewer_player_id=viewer, game_id=GAME, current_battle_phase="charge",
                current_setup_step=None, stage="battle", battle_round=1, active_player_id=B,
                pending_decision=req, pending_proposal=proposal, projection_state_hash="b" * 64,
                public_command_point_ledgers=ledger, public_stratagem_use_records=[], nested_interaction_requests=[])
    choice = dict(deepcopy(opening[0]["payload"]["request"]), schema_version=base.SCHEMA, is_parameterized=False)
    before = dict(deepcopy(view), pending_decision=choice, pending_proposal=None, projection_state_hash="a" * 64)
    return opening, before, view


def completed(viewer, view, revision):
    req = view["pending_decision"]
    key = req["request_id"]
    answer = dict(proposal_request_id=key, proposal_kind="charge_move", unit_instance_id=ch.units[B],
                  movement_mode="charge", movement_phase_action="charge_move", charge_target_unit_instance_ids=[])
    result = dict(request_id=key, result_id="decline-" + viewer, actor_id=B, selected_option_id=SUBMIT,
                  decision_type="submit_movement_proposal", payload=answer)
    record = dict(record_id="record-" + viewer, request=ch.co.decision(req), result=result)
    valid = dict(proposal_request_id=key, proposal_kind="charge_move", status="valid", is_valid=True, violations=[])
    turn = dict(game_id=GAME, active_player_id=B, battle_round=1)
    declined = dict(turn, request_id=key, proposal_request_id=key, result_id=result["result_id"], phase="charge",
                    unit_instance_id=ch.units[B], phase_body_status="charge_move_declined", proposal_validation=valid)
    done = dict(turn, phase="charge", phase_body_status="charge_phase_complete", skipped_unit_ids=[])
    advance = dict(turn, completed_phase="charge", next_phase="fight", phase_body_status="charge_phase_complete")
    opening = [("decision_recorded", record), ("charge_move_declined", declined), ("charge_phase_completed", done),
               ("end_boundary_objective_control_determined", dict(turn, phase="charge", record_ids=["control"])),
               ("timing_window_opened", {}), ("timing_window_resolved", {}), ("battle_phase_completed", advance),
               ("timing_window_opened", {}), ("timing_window_resolved", {})]
    ending, following = returned.rebind(returned.handoff(viewer), {returned.GAME: GAME, "bless": "bless-" + viewer})
    for name in ("fight_phase_started", "pile_in_step_completed", "fight_step_completed"):
        opening.append((name, dict(turn, phase="fight", phase_body_status=name, fight_phase_state={})))
    for _, payload in (*opening, *ending):
        if "fight_phase_state" in payload:
            order = dict(fights_first_registry=dict(sources=[]), engaged_at_fight_step_start_unit_ids=[],
                         selected_to_fight_unit_ids=[], activation_selections=[])
            payload["fight_phase_state"].update(fight_order_state=order, active_activation=None, attack_sequence=None,
                                               pile_in_state=dict(completed_unit_ids=[]),
                                               consolidate_state=dict(completed_unit_ids=[]))
    following["schema_version"] = base.SCHEMA
    after = dict(deepcopy(view), battle_round=2, active_player_id=A, current_battle_phase="command",
                 pending_decision=following, pending_proposal=None, projection_state_hash="c" * 64)
    return returned.events(opening + ending, revision), after


class ChargeDeclineTests(unittest.TestCase):
    def setUp(self):
        self.players = {}
        for viewer, revision in ((A, 170), (B, 190)):
            opening, first, offer = move(viewer, revision)
            delta, after = completed(viewer, offer, revision)
            self.players[viewer] = SimpleNamespace(first=first, opening=opening, offer=offer, delta=delta,
                                                   after=after, revision=revision)
        self.enterContext(patch.dict(ch.os.environ, WH_P4CH494_DISPOSABLE_SESSION=SESSION))
        self.enterContext(patch.object(ch.co, "create", return_value=SESSION))
        self.enterContext(patch.object(ch.co, "charge_target", side_effect=self.target))
        self.commands = self.enterContext(patch.object(ch.ow, "command", side_effect=self.command))
        self.projections = self.enterContext(patch.object(ch.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(ch.core, "request", side_effect=self.read))
        self.meta, self.changes = {}, {}
        self.saved = json.loads(json.dumps(ch.prepare()))
        self.mode = "after"
        self.reads.reset_mock()
        self.projections.reset_mock()

    def target(self, route):
        self.mode = "first"
        self.route = route
        actor, _, _, req = route.current(SESSION)
        self.assertEqual(actor, B)
        route.choose_id(req["options"][0]["option_id"])
        return req

    def command(self, session, actor, revision, submission, key, *, prefix):
        self.assertEqual(self.mode, "first")
        self.mode = "offer"

    def projection(self, session, viewer):
        self.assertEqual(session, SESSION)
        p = self.players[viewer]
        if self.mode == "first":
            return p.revision - len(p.opening), p.first
        if self.mode == "offer":
            return p.revision, p.offer
        return p.revision + len(p.delta), p.after

    def read(self, viewer, path):
        revision, view = self.projection(SESSION, viewer)
        if path == f"/sessions/{SESSION}":
            return dict(base.metadata(viewer, revision, view), **self.meta.get(viewer, {}))
        p = self.players[viewer]
        events = p.delta if self.mode == "after" else p.opening
        start = revision - len(events)
        cursor = f"{viewer}-{start}"
        query = urlencode(dict(cursor=cursor, limit=500))
        self.assertEqual(path, f"/sessions/{SESSION}/events?{query}")
        delta = dict(schema_version="event-delta-v6-viewer-identities", visibility_role="player",
                     session_id=SESSION, game_id=GAME, supplied_cursor=cursor, from_revision=start,
                     to_revision=revision, events=events, has_more=False, resync_required=False,
                     projection_state_hash=view["projection_state_hash"])
        return dict(delta, **self.changes.get(viewer, {}))

    def test_prepare_stops_after_the_target_and_verify_only_reads_both_views(self):
        baseline = self.saved["baseline"]
        self.assertEqual([baseline[p]["revision"] for p in (A, B)], [170, 190])
        self.assertNotEqual(baseline[A]["request"], baseline[B]["request"])
        self.assertNotIn("proposal_request", json.dumps(self.saved))
        self.assertLess(len(json.dumps(self.saved)), 8192)
        ch.verify(self.saved)
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        choice = dict(submission_kind="finite_option", option_id="charge-targets:0000")
        self.assertEqual(self.commands.call_args_list, [call(SESSION, B, 186, choice, "targets-" + B, prefix="p5co494-")])
        self.mode = "offer"
        self.route.current(SESSION)
        with self.assertRaises(SystemExit):
            self.route.send(dict(submission_kind="parameterized_payload", payload={}))
        self.commands.assert_called_once()

    def test_decline_requires_explicit_empty_required_targets_and_both_schema_references(self):
        self.mode = "offer"
        frame = ch.snapshot(SESSION, B, ch.target.MOVE)
        proposal = ch.optional_move(frame)
        self.assertEqual(ch.decline(proposal), self.players[B].delta[0]["payload"]["result"]["payload"])
        ctx = proposal["context"]
        ui = frame.request["interaction"]
        for obj, key, bad in (
                (ctx, REQUIRED, None), (ctx, REQUIRED, [ch.units[A]]), (ctx, REQUIRED, False),
                (ctx["target_selection"], "target_ids", []), (ctx["charge_roll"]["request"], "take_to_the_skies", True),
                (proposal, "actor_id", A), (proposal, "request_id", "stale"), (proposal, "battle_round", True),
                (proposal, "unit_instance_id", ch.units[A]), (proposal, "phase", "movement"),
                (ui["submission_variants"][0], "display_label", "Confirm Path"),
                (ui["display_hints"], "confirm_label", "Confirm Path"),
                (ui["constraints"], "proposal_schema_ref", "other"),
                (ui["submission_variants"][0], "proposal_schema_ref", "other"),
                (ui, "required_inputs", []), (ui, "selected_entity_ids", [])):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), \
                    patch.dict(frame.request["payload"], proposal_request=deepcopy(proposal)), self.assertRaises(SystemExit):
                ch.optional_move(frame)
        del ctx[REQUIRED]
        with patch.dict(frame.request["payload"], proposal_request=deepcopy(proposal)), self.assertRaises(SystemExit):
            ch.optional_move(frame)

    def test_reject_stale_target_selection_or_changed_source(self):
        events = self.players[A].opening
        for obj, key, bad in ((events[1]["payload"], "request_id", "other"),
                              (events[1]["payload"], "result_id", "other"),
                              (events[-1]["payload"], "source_decision_request_id", "different"),
                              (events[-1]["payload"], "maximum_distance_inches", 1)):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                ch.prepare()

    def test_validate_receipt_before_traffic(self):
        for obj, key, bad in (
                (self.saved, "session_id", "session-p4ch494-" + "a" * 32),
                (self.saved, "session_id", "session-p5co494-" + "A" * 32),
                (self.saved, "version", "49.3.0"), (self.saved, "build", ch.core.BUILD),
                (self.saved["baseline"][B], "revision", True), (self.saved["baseline"][B], "viewer", A),
                (self.saved["baseline"][A], "decision", "bad"), (ch.os.environ, ch.ENV, SESSION + "x")):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                ch.verify(self.saved)
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_wrong_runtime_cursor_or_incomplete_history(self):
        for container, change in (
                (self.meta, dict(server_contract_version="49.3.0")), (self.meta, dict(engine_build_id=ch.core.BUILD)),
                (self.meta, dict(game_id="other")), (self.meta, dict(visibility=dict(role="player", player_id=A))),
                (self.changes, dict(supplied_cursor="player-a-170")), (self.changes, dict(from_revision=170)),
                (self.changes, dict(has_more=True)), (self.changes, dict(resync_required=True))):
            with self.subTest(change=change), patch.dict(container, {B: change}), self.assertRaises(SystemExit):
                ch.verify(self.saved)

    def test_only_one_matching_decline_without_witness_or_effect(self):
        events = self.players[A].delta
        record, declined = (e["payload"] for e in events[:2])
        result = record["result"]
        source = dict(effect_kind="charge_grants_fights_first", unit_instance_id=ch.units[B])
        order = events[9]["payload"]["fight_phase_state"]["fight_order_state"]
        for obj, key, bad in (
                (result, "actor_id", A), (result, "request_id", "different"), (result, "selected_option_id", "decline"),
                (result["payload"], "charge_target_unit_instance_ids", [ch.units[A]]),
                (result["payload"], "witness", None), (result["payload"], "witness", dict(model_paths=[])),
                (declined, "result_id", "other"), (declined, "persisting_effect", source),
                (declined, "transition_batch", dict(displacements=[])),
                (declined["proposal_validation"], "is_valid", 1), (declined["proposal_validation"], "status", "invalid"),
                (events[1], "event_type", "charge_move_completed"), (events[4], "event_id", events[0]["event_id"]),
                (events[2], "sequence_number", 1), (order["fights_first_registry"], "sources", [source]),
                (order, "selected_to_fight_unit_ids", [ch.units[B]])):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                ch.verify(self.saved)
        p = self.players[B]
        for kind in ("decision_recorded", "charge_move_declined", "charge_move_completed", "stratagem_used"):
            extra = dict(event_id="extra", event_type=kind, sequence_number=p.revision + len(p.delta) + 1, payload={})
            with self.subTest(kind=kind), patch.object(p, "delta", [*p.delta, extra]), self.assertRaises(SystemExit):
                ch.verify(self.saved)

    def test_wrong_public_pose_cp_wounds_or_next_choice(self):
        view = self.players[B].after
        board = view["battlefield_view"]["authoritative"]
        ask = view["pending_decision"]
        for obj, key, bad in (
                (board["models_by_id"][ch.models[B]]["pose"]["position"], "x_inches", 29.5),
                (board["models_by_id"][ch.models[A]]["pose"], "facing_degrees", False),
                (board, "objectives_by_id", {}), (view["model_display_by_id"][ch.models[A]], "wounds_remaining", 23),
                (view["public_command_point_ledgers"][0], "command_points", 1),
                (view["public_command_point_ledgers"][1], "transactions", [dict(amount=-1)]),
                (view, "active_player_id", B), (view, "current_battle_phase", "fight"),
                (ask, "actor_id", B), (ask, "decision_type", "select_charging_unit"),
                (ask["interaction"], "submission_kind", "parameterized"), (ask["payload"], "battle_round", 1),
                (self.players[B].delta[-1]["payload"], "request_id", "stale")):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                ch.verify(self.saved)


if __name__ == "__main__":
    unittest.main()
