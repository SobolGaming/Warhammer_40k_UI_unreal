"""Synthetic player histories for the 49.4 Counteroffensive check. No host or live credentials."""

import importlib.util
import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch
from urllib.parse import urlencode

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("prepare_p5_co494", here / "prepare_p5_co494.py")
co = importlib.util.module_from_spec(spec)
spec.loader.exec_module(co)
returned = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_return_fight.py")))
A, B = co.PLAYERS
GAME = "p5co494-" + "1" * 32
SESSION = "session-" + GAME
models, units = returned.models, returned.units
TRIGGER = "just_after_enemy_unit_has_fought"
TYPE = "submit_stratagem_target_proposal"
SUBMIT = "submit_parameterized_payload"
KIND = "stratagem_target_binding"
SCHEMA = "decision-request-view-v6-viewer-identities"
SUBMISSION = "proposal-payload.schema.json#/$defs/stratagem_target_submission"
DECLINE = "decline_stratagem_window"
EVENTS = ["decision_recorded", "stratagem_window_declined", "reaction_window_resolved",
          "reaction_parent_resumed", "decision_requested", "fight_activation_selection_requested"]


def opening_offer(viewer):
    # History references differ by viewer. Players and units are common.
    actor = dict(returned.activation(B), request_id="activate-" + viewer, result_id="selected-" + viewer)
    turn = dict(game_id=GAME, phase="fight", active_player_id=B, battle_round=1)
    id_ = "proposal-" + viewer
    window = "window-" + viewer
    fought = "fought-" + viewer
    trigger = dict(fought_unit_instance_id=units[B], fought_selection=actor, trigger_event_id=fought,
                   eligible_unit_instance_ids=[units[A]])
    descriptor = dict(descriptor_id="core-counteroffensive-after-enemy-fought", source_rule_id="core:counteroffensive",
                      phase="fight", source_step="fight", trigger_kind=TRIGGER, metadata=trigger)
    timing = dict(turn, window_id=window, descriptor=descriptor, trigger_event_id=fought)
    reaction = dict(timing_window=timing, eligible_player_ids=[A], blocks_parent=True)
    context = dict(turn, player_id=A, trigger_kind=TRIGGER, timing_window_id=window, trigger_payload=trigger)
    target = dict(target_kind="friendly_unit", target_policy_id="counteroffensive_unit", enumerable=False,
                  required_keywords=[], required_keywords_any=[], required_faction_keywords=[],
                  excluded_keywords=[], excluded_faction_keywords=[])
    definition = dict(stratagem_id="counteroffensive", name="Counteroffensive", command_point_cost=2,
                      category="strategic_ploy", source_id="gw-11e-core-stratagems:core:counteroffensive",
                      handler_id="core:counteroffensive", eligible_roll_types=[], target_spec=target,
                      timing=dict(trigger_kind=TRIGGER, phase="fight", timing_window_id=None),
                      restriction_policy=dict(same_stratagem_per_phase=True), effect_payload=dict(requires_opponent_turn=True))
    catalog = dict(record_id="record-" + viewer, disabled=False, availability_kind="core",
                   detachment_id=None, definition=definition)
    proposal = dict(request_id=id_, actor_id=A, decision_type=TYPE, proposal_kind=KIND, context=context,
                    catalog_record=catalog, target_binding=None, effect_selection=None)
    handler = dict(proposal_request=proposal, declinable=True)
    payload = dict(handler, handler_payload=deepcopy(handler), reaction_window=deepcopy(reaction), interrupts_parent=True,
                   parent=dict(phase="fight", step="fight"))
    option = dict(option_id=SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    constraints = dict(candidate_option_ids=[SUBMIT], entity_kinds=["target"], minimum_selections=1, maximum_selections=1,
                       submission_schema_ref="parameterized-submission.schema.json",
                       proposal_schema_ref=SUBMISSION)
    variant = dict(variant_id=KIND, interaction_kind="entity_selection", required_inputs=["selected_entities"],
                   proposal_schema_ref=SUBMISSION)
    interaction = dict(schema_version="interaction-descriptor-v2-variants", submission_variants=[variant],
                       interaction_kind="entity_selection", submission_kind="parameterized", proposal_kind=KIND,
                       selected_entity_ids=[], required_inputs=["selected_entities"], constraints=constraints)
    request = dict(actor_id=A, request_id=id_, decision_type=TYPE, options=[option], payload=payload, interaction=interaction,
                   schema_version=SCHEMA, is_parameterized=True)
    phase = dict(game_id=GAME, phase="fight", battle_round=1, activation_selection=actor)
    common = dict(phase, attack_sequence_id="seq")
    rows = [
        ("melee_attack_sequence_completed", dict(phase, phase_body_status="melee_attack_sequence_completed")),
        ("fight_selection_completed", dict(common, has_fought=True, phase_body_status="fight_selection_completed")),
        ("unit_has_fought", dict(common, phase_body_status="unit_fought")),
        ("fight_activation_completed", actor),
        ("reaction_window_opened", dict(reaction_window=reaction, parent_phase="fight", parent_step="fight", request_id=id_)),
        ("decision_requested", returned.fields(request))]
    return request, rows, fought


def vehicle_view():
    shape = dict(kind="rectangle", radius_inches=None, vertices=[], center=dict(x_inches=0, y_inches=0),
                 rotation_degrees=0, length_inches=7.5, width_inches=5)
    rows = {}
    for actor, x, angle in ((A, 21.5, 0), (B, 29.25, 180)):
        pose = dict(position=dict(x_inches=x, y_inches=57.46, z_inches=0.0), facing_degrees=angle)
        rows[models[actor]] = dict(entity_kind="model", model_instance_id=models[actor], owner_player_id=actor,
                                   unit_instance_id=units[actor], rules_unit_instance_id=units[actor], state="placed",
                                   state_context=dict(reserve_kind=None, transport_unit_instance_id=None), pose=pose,
                                   geometry=dict(support_shape=shape, measurement_shapes=[shape]))
    displays = {models[p]: dict(model_instance_id=models[p], unit_instance_id=units[p], visible_status="visible",
                                starting_wounds=24, wounds_remaining=24) for p in (A, B)}
    board = dict(authoritative=dict(models_by_id=rows, objectives_by_id=deepcopy(returned.OBJECTIVES)))
    return dict(model_display_by_id=displays, battlefield_view=board)


def player(viewer, revision):
    reaction, tail, fought = opening_offer(viewer)
    proposal = reaction["payload"]["proposal_request"]
    ledger = [dict(player_id=p, command_points=2, transactions=[]) for p in (A, B)]
    view = vehicle_view()
    view.update(viewer_role="player", viewer_player_id=viewer, game_id=GAME, current_battle_phase="fight",
                current_setup_step=None, stage="battle", battle_round=1, active_player_id=B,
                pending_decision=reaction, pending_proposal=deepcopy(proposal), projection_state_hash="a" * 64,
                public_command_point_ledgers=ledger, public_stratagem_use_records=[], nested_interaction_requests=[])
    view["model_display_by_id"][models[A]]["wounds_remaining"] = 20
    # Only the final Fight records matter for this synthetic opening. The live helper plays the real Sweep.
    source = dict(actor_id=A, request_id="defense-" + viewer, decision_type="use_stratagem",
                  payload=dict(stratagem_context=dict(trigger_payload=dict(attack_sequence_id="seq"))),
                  options=[dict(option_id=DECLINE, payload=dict(submission_kind=DECLINE))])
    recorded = dict(record_id="defended-" + viewer, request=source, result=dict(result_id="kept-" + viewer))
    complete = returned.rebind(returned.completion(B)[:2], {returned.GAME: GAME})
    setup = [("decision_recorded", recorded), *complete, *tail]
    opening = returned.events(setup, revision - len(setup))
    opening[-4]["event_id"] = fought
    row = dict(viewer=viewer, revision=revision - len(opening), cursor="defense-" + viewer,
               request=source["request_id"], decision=co.digest(source), ledgers=co.digest({p["player_id"]: p for p in ledger}),
               models=co.digest(view["battlefield_view"]["authoritative"]["models_by_id"]),
               objectives=co.digest(returned.OBJECTIVES))
    defense = SimpleNamespace(row=row, request=source)
    next_request, opened = returned.rebind(returned.fighter(), {returned.GAME: GAME, "activate": "next-" + viewer})
    next_request.update(schema_version=SCHEMA)
    after = dict(deepcopy(view), pending_decision=next_request, pending_proposal=None, projection_state_hash="b" * 64)
    result = dict(actor_id=A, request_id=reaction["request_id"], decision_type=TYPE, result_id="declined-" + viewer,
                  selected_option_id=SUBMIT, payload=dict(submission_kind=DECLINE))
    record = dict(request=co.decision(reaction), result=result, record_id="record-" + viewer)
    declined = dict(game_id=GAME, phase="fight", battle_round=1, active_player_id=B, player_id=A,
                    request_id=reaction["request_id"], decision_type=TYPE, result_id=result["result_id"],
                    timing_window_id=proposal["context"]["timing_window_id"], trigger_kind=TRIGGER)
    resolved = dict(parent_phase="fight", parent_step="fight",
                    reaction_window=reaction["payload"]["reaction_window"], decision_record=record)
    bodies = [record, declined, resolved, resolved, co.decision(next_request), opened]
    delta = returned.events(zip(EVENTS, bodies, strict=True), revision)
    return SimpleNamespace(before=view, after=after, defense=defense, opening=opening, delta=delta, revision=revision)


def metadata(viewer, revision, view):
    req = view["pending_decision"]
    status = dict(stage="battle", status_kind="waiting_for_decision", pending_request_id=req["request_id"],
                  decision_type=req["decision_type"], actor_id=req["actor_id"])
    return dict(schema_version="session-metadata-v47-contract", session_id=SESSION, game_id=GAME,
                server_contract_version="49.4.0", engine_build_id=co.ow.BUILD, session_state="active",
                visibility=dict(role="player", player_id=viewer), lifecycle_status=status, session_revision=revision,
                event_cursor=f"{viewer}-{revision}", projection_state_hash=view["projection_state_hash"])


class CommandTests(unittest.TestCase):
    def test_separate_command_prefix_and_no_retry_on_mismatched_receipt(self):
        meta = metadata(B, 107, player(B, 107).before)
        checkpoint = dict(visibility_role="player", viewer_player_id=B, session_revision=107,
                          projection_state_hash=meta["projection_state_hash"], event_cursor=meta["event_cursor"])
        cid = "p5co494-" + "c" * 32
        outcome = dict(schema_version="session-command-outcome-v47-contract", command_id=cid, accepted=True,
                       operation="submit_finite_decision", outcome_code="command_committed", committed=True,
                       session=meta, checkpoint=checkpoint)
        answer = dict(submission_kind="finite_option", option_id=DECLINE)
        with patch.object(co.ow.secrets, "token_hex", return_value="c" * 32), \
                patch.object(co.core, "request", return_value=outcome) as send:
            co.ow.command(SESSION, B, 89, answer, "save", prefix=co.PREFIX)
            envelope = send.call_args.args[2]
            self.assertEqual(envelope["command_id"], cid)
            self.assertEqual(envelope["expected_session_revision"], 89)
            self.assertEqual(envelope["submission"], answer)
            send.reset_mock()
            with patch.dict(outcome, command_id="p5ow494-" + "c" * 32), self.assertRaises(SystemExit):
                co.ow.command(SESSION, B, 93, answer, "another", prefix=co.PREFIX)
            send.assert_called_once()


class CounteroffensiveTests(unittest.TestCase):
    def setUp(self):
        self.players = {A: player(A, 387), B: player(B, 415)}
        self.enterContext(patch.dict(co.os.environ, WH_P5CO494_DISPOSABLE_SESSION=SESSION))
        self.enterContext(patch.object(co, "create", return_value=SESSION))
        self.enterContext(patch.object(co, "reach_sweep"))
        # collect_sweep advances each defense cursor. Every attempt needs its own starting frame.
        self.enterContext(patch.object(co, "finish_sweep", side_effect=lambda route: {
            p: deepcopy(v.defense) for p, v in self.players.items()
        }))
        self.enterContext(patch.object(co.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(co.core, "request", side_effect=self.read))
        self.commands = self.enterContext(patch.object(co.ow, "command"))
        self.meta_changes = {}
        self.delta_changes = {}
        self.saved = json.loads(json.dumps(self.prepare()))
        self.reads.reset_mock()

    def prepare(self):
        self.ready = False
        try:
            return co.prepare()
        finally:
            self.ready = True

    def projection(self, session, actor):
        self.assertEqual(session, SESSION)
        data = self.players[actor]
        return (data.revision + len(data.delta), data.after) if self.ready else (data.revision, data.before)

    def read(self, actor, path):
        revision, view = self.projection(SESSION, actor)
        data = self.players[actor]
        if path == f"/sessions/{SESSION}":
            return dict(metadata(actor, revision, view), **self.meta_changes.get(actor, {}))
        if self.ready:
            events, old, cursor = data.delta, data.revision, f"{actor}-{data.revision}"
        else:
            events, old, cursor = data.opening, data.defense.row["revision"], data.defense.row["cursor"]
        query = urlencode(dict(cursor=cursor, limit=500))
        self.assertEqual(path, f"/sessions/{SESSION}/events?{query}")
        delta = dict(schema_version="event-delta-v6-viewer-identities", visibility_role="player", session_id=SESSION,
                     game_id=GAME, supplied_cursor=cursor, from_revision=old, to_revision=revision, events=events,
                     has_more=False, resync_required=False, projection_state_hash=view["projection_state_hash"])
        return dict(delta, **self.delta_changes.get(actor, {}))

    def test_independent_cursors_and_request_aliases_no_command(self):
        rows = self.saved["baseline"]
        self.assertEqual([rows[p]["revision"] for p in (A, B)], [387, 415])
        self.assertNotEqual(rows[A]["request"], rows[B]["request"])
        self.assertNotIn("proposal_request", json.dumps(self.saved))
        self.assertLess(len(json.dumps(self.saved)), 8192)
        co.verify(self.saved)
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.commands.assert_not_called()

    def test_reject_wrong_offer_or_unrelated_fought_event(self):
        self.assertEqual(self.prepare(), self.saved)
        view = self.players[B].before
        request = view["pending_decision"]
        payload = request["payload"]
        ui = request["interaction"]
        proposal = view["pending_proposal"]
        definition = proposal["catalog_record"]["definition"]
        # Check the catalog directly so mismatched copies cannot mask a malformed definition.
        for obj, key, bad in (
                (definition, "command_point_cost", 2.0),
                (definition, "handler_id", "other"),
                (definition["target_spec"], "target_kind", "enemy_unit")):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaisesRegex(
                    SystemExit, "wrong stratagem, cost or target policy"):
                co.check_definition(proposal["catalog_record"])
        with patch.dict(proposal, target_binding={}), self.assertRaisesRegex(SystemExit, "inconsistent pending request"):
            self.prepare()
        # Keep the proposal copies consistent so each mutation reaches the offer validator.
        for obj, key, bad, reason in (
                (proposal, "target_binding", {"target_player_id": A}, "wrong Fight offer"),
                (proposal["context"], "timing_window_id", "stale", "wrong Fight offer"),
                (proposal["context"]["trigger_payload"], "eligible_unit_instance_ids", [units[B]],
                 "wrong completed activation or eligible unit")):
            with (self.subTest(key=key), patch.dict(obj, {key: bad}),
                  patch.dict(payload, proposal_request=proposal),
                  patch.dict(payload["handler_payload"], proposal_request=proposal),
                  self.assertRaisesRegex(SystemExit, reason)):
                self.prepare()
        old_ref = "proposal-payload.schema.json#/$defs/stratagem_target_binding"
        for obj, key, bad in (
                (request, "actor_id", B),
                (payload, "declinable", False),
                (payload["handler_payload"], "declinable", False),
                (payload["parent"], "resume_token", "private"),
                (ui["constraints"], "minimum_selections", True),
                (payload["parent"], "step", "consolidate"),
                (payload["reaction_window"], "eligible_player_ids", [B]),
                (ui["submission_variants"][0], "proposal_schema_ref", old_ref),
                (ui["constraints"], "proposal_schema_ref", old_ref),
                (ui["constraints"], "maximum_selections", True),
                (ui["submission_variants"][0], "variant_id", "stratagem_target_submission"),
                (self.players[B].opening[-4], "event_id", "another-fighter"),
                (self.players[B].opening[-3]["payload"], "player_id", A),
                (self.players[B].opening[-2]["payload"], "parent_phase", "movement")):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                self.prepare()

    def test_reject_stale_cross_view_or_wrong_build_receipt_before_traffic(self):
        for obj, key, bad in (
                (self.saved, "session_id", "session-p3rect-" + "1" * 32),
                (self.saved, "version", "49.3.0"),
                (self.saved, "build", co.core.BUILD),
                (self.saved["baseline"][B], "revision", True),
                (self.saved["baseline"][B], "viewer", A),
                (self.saved["baseline"][B], "decision", "bad"),
                (co.os.environ, co.ENV, "session-p5co494-" + "2" * 32)):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                co.verify(self.saved)
        self.reads.assert_not_called()

    def test_wrong_metadata_or_history_pagination(self):
        for container, changes in (
                (self.meta_changes, dict(engine_build_id=co.core.BUILD)),
                (self.meta_changes, dict(server_contract_version="49.3.0")),
                (self.meta_changes, dict(game_id="other")),
                (self.meta_changes, dict(visibility=dict(role="player", player_id=A))),
                (self.meta_changes, dict(session_revision=421.0)),
                (self.delta_changes, dict(supplied_cursor="player-a-387")),
                (self.delta_changes, dict(from_revision=387)),
                (self.delta_changes, dict(has_more=True)),
                (self.delta_changes, dict(resync_required=True))):
            with self.subTest(changes=changes), patch.dict(container, {B: changes}), self.assertRaises(SystemExit):
                co.verify(self.saved)

    def test_only_exact_matching_decline_and_parent_resume(self):
        events = self.players[B].delta
        record, decline, resolved, resumed, asked, opened = (e["payload"] for e in events)
        for obj, key, bad in (
                (record["result"], "actor_id", B),
                (record["result"], "request_id", "stale"),
                (record["result"], "selected_option_id", DECLINE),
                (record["result"], "payload", dict(submission_kind=DECLINE, proposal={})),
                (decline, "result_id", "unrelated"),
                (decline, "timing_window_id", "other"),
                (resolved, "parent_step", "end"),
                (resumed["decision_record"]["result"], "result_id", "changed"),
                (asked, "request_id", record["request"]["request_id"]),
                (opened, "player_id", B),
                (events[4], "event_id", events[1]["event_id"]),
                (events[3], "event_type", "stratagem_window_declined"),
                (events[2], "sequence_number", events[1]["sequence_number"])):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                co.verify(self.saved)

    def test_reject_extra_event_spend_or_another_action(self):
        for kind in ("stratagem_used", "command_points_spent", "decision_recorded", "stratagem_window_declined"):
            extra = dict(event_type=kind, event_id="extra", sequence_number=422, payload={})
            data = self.players[B]
            with self.subTest(kind=kind), patch.object(data, "delta", [*data.delta, extra]), self.assertRaises(SystemExit):
                co.verify(self.saved)
        self.commands.assert_not_called()

    def test_reject_wrong_public_state_or_next_fighter(self):
        view = self.players[A].after
        board = view["battlefield_view"]["authoritative"]
        request = view["pending_decision"]
        for obj, key, bad in (
                (view, "active_player_id", A),
                (view, "current_battle_phase", "charge"),
                (view, "public_stratagem_use_records", [dict(stratagem_id="counteroffensive")]),
                (view["public_command_point_ledgers"][0], "command_points", 0),
                (view["public_command_point_ledgers"][1], "transactions", [dict(amount=-1)]),
                (view["model_display_by_id"][co.models[A]], "wounds_remaining", 19),
                (board["models_by_id"][co.models[B]]["pose"]["position"], "x_inches", 30),
                (board, "objectives_by_id", {}),
                (request, "actor_id", B),
                (request["payload"], "ordering_band", "fights_first"),
                (request["options"][0]["payload"], "fight_type", "overrun"),
                (request["interaction"]["constraints"], "minimum_selections", False)):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                co.verify(self.saved)

    def test_collect_sweep_uses_a_fresh_anchor_for_each_player(self):
        baselines = {viewer: SimpleNamespace(row=dict(viewer=viewer, revision=offset, cursor=viewer))
                     for viewer, offset in ((A, 10), (B, 20))}

        def frame(viewer, revision):
            return SimpleNamespace(session=SESSION, viewer=viewer, revision=revision, view={},
                                   meta=dict(event_cursor=f"{viewer}-{revision}"))

        def delta(session, viewer, before, after, view):
            self.assertEqual(session, SESSION)
            offset = baselines[viewer].row["revision"]
            expected = viewer if before["revision"] == offset else f"{viewer}-{before['revision']}"
            self.assertEqual(before["cursor"], expected)
            self.assertLessEqual(after["revision"] - before["revision"], 128)
            return list(range(before["revision"] + 1, after["revision"] + 1))

        with patch.object(co.ow.multi, "viewer_events", side_effect=delta):
            for advance in (65, 140, 185):
                for viewer, original in baselines.items():
                    offset = original.row["revision"]
                    actual = co.collect_sweep(original, frame(viewer, offset + advance))
                    self.assertEqual(actual, list(range(offset + 1, offset + advance + 1)))
            for bad in (frame(A, 195), frame(B, 220)):
                with self.assertRaises(SystemExit):
                    co.collect_sweep(baselines[A], bad)
            with patch.object(co.ow.multi, "viewer_events", side_effect=SystemExit("expired")):
                with self.assertRaises(SystemExit):
                    co.collect_sweep(baselines[B], frame(B, 210))
            self.assertEqual(baselines[B].anchor["revision"], 205)

    def test_setup_cannot_answer_counteroffensive_or_repeat_a_choice(self):
        self.ready = False
        route = co.Setup(SESSION)
        route.current(SESSION)
        with self.assertRaises(SystemExit):
            route.send(dict(submission_kind="parameterized_payload", payload=dict(submission_kind=DECLINE)))
        self.commands.assert_not_called()
        # A generic finite setup choice, with an issued ID and A's revision.
        data = self.players[A]
        choice = dict(option_id="decline", payload=dict(submission_kind=DECLINE))
        finite = dict(schema_version=SCHEMA, actor_id=A, request_id="setup-a", decision_type="use_stratagem",
                      payload={}, options=[choice], is_parameterized=False)
        with patch.dict(data.before, pending_decision=finite, pending_proposal=None):
            route = co.Setup(SESSION)
            route.current(SESSION)
            route.choose_id("decline")
            with self.assertRaises(SystemExit):
                route.current(SESSION)
        submission = dict(submission_kind="finite_option", option_id="decline")
        self.assertEqual(self.commands.call_args_list, [call(SESSION, A, 387, submission, "setup-a", prefix="p5co494-")])


if __name__ == "__main__":
    unittest.main()
