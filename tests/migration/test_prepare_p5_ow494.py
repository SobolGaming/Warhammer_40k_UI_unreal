"""Synthetic 49.4.0 Fire Overwatch controls. No live credentials or network."""

import importlib.util
import json
import unittest
from copy import deepcopy
from pathlib import Path
from unittest.mock import patch
from urllib.parse import urlencode

spec = importlib.util.spec_from_file_location("prepare_p5_ow494", Path(__file__).with_name("prepare_p5_ow494.py"))
ow = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ow)
A, B, ADMIN = ow.A, ow.B, ow.core.ADMIN
GAME = "p5ow494-" + "a" * 32
SESSION = "session-" + GAME
TURN = dict(game_id=GAME, active_player_id=A, battle_round=1)
STEP = "end_movement_phase_reactions"
SUBMIT = "submit_parameterized_payload"
SCOUTS = {p: [f"{p}-{i}" for i in range(5)] for p in (A, B)}


def board():
    rows = {}
    for owner, (x, y, facing) in ((A, (2, 50, 0)), (B, (3, 3, 180))):
        unit = ow.p4.setup.UNITS[owner]
        for i, key in enumerate(SCOUTS[owner]):
            position = dict(x_inches=x + 1.8 * (i // 3), y_inches=y + 1.8 * (i % 3), z_inches=0)
            rows[key] = dict(model_instance_id=key, entity_kind="model", owner_player_id=owner, state="placed",
                             unit_instance_id=unit, rules_unit_instance_id=unit,
                             pose=dict(position=position, facing_degrees=facing), state_context=dict(reserve_kind=None))
    for i in range(4):
        key = f"reserve-{i}"
        rows[key] = dict(model_instance_id=key, owner_player_id=A, state="reserves", pose=None,
                         unit_instance_id=ow.p4.normal.RESERVES[int(i == 3)],
                         state_context=dict(reserve_kind="strategic_reserves" if i == 3 else "deep_strike"))
    return dict(authoritative=dict(models_by_id=rows))


def fixture(viewer):
    schema = "proposal-payload.schema.json#/$defs/stratagem_target_submission"
    who = dict(actor_id=B, decision_type="submit_stratagem_target_proposal", request_id=viewer + "-offer")
    trigger = dict(timing_window_id=viewer + "-window", trigger_window="end_opponent_movement_phase")
    ctx = dict(TURN, phase="movement", player_id=B, timing_window_id=trigger["timing_window_id"], trigger_kind="end_phase")
    target = dict(enumerable=False, target_kind="friendly_unit", target_policy_id="out_of_phase_shooting_unit")
    definition = dict(stratagem_id="fire-overwatch", command_point_cost=1, handler_id="core:fire-overwatch",
                      timing=dict(phase="movement", trigger_kind="end_phase", timing_window_id=None), target_spec=target)
    proposal = dict(who, proposal_kind="stratagem_target_binding", target_binding=None, effect_selection=None,
                    context=dict(ctx, trigger_payload=trigger), catalog_record=dict(disabled=False, definition=definition))
    descriptor = dict(descriptor_id="core-fire-overwatch-end-opponent-movement", source_rule_id="core:fire-overwatch",
                      phase="movement", trigger_kind="end_phase", source_step=STEP, metadata=trigger)
    timing = dict(TURN, phase="movement", window_id=ctx["timing_window_id"], trigger_event_id=None, descriptor=descriptor)
    reaction = dict(eligible_player_ids=[B], blocks_parent=True, timing_window=timing)
    handler = dict(declinable=True, proposal_request=proposal)
    payload = dict(handler, interrupts_parent=True, reaction_window=reaction, handler_payload=deepcopy(handler),
                   parent=dict(phase="movement", step=STEP))
    option = dict(option_id=SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    fields = dict(interaction_kind="entity_selection", required_inputs=["selected_entities"])
    variant = dict(fields, variant_id="stratagem_target_binding", proposal_schema_ref=schema)
    limits = dict(candidate_option_ids=[SUBMIT], entity_kinds=["target"], minimum_selections=1, maximum_selections=1,
                  proposal_schema_ref=schema, submission_schema_ref="parameterized-submission.schema.json")
    ui = dict(fields, schema_version="interaction-descriptor-v2-variants", submission_kind="parameterized",
              selected_entity_ids=[], proposal_kind="stratagem_target_binding", constraints=limits, submission_variants=[variant])
    decision_schema = "decision-request-view-v6-viewer-identities"
    offer = dict(who, schema_version=decision_schema, payload=payload, is_parameterized=True, options=[option], interaction=ui)
    start = dict(TURN, viewer_player_id=viewer, viewer_role="player", stage="battle", current_setup_step=None,
                 current_battle_phase="movement", nested_interaction_requests=[], projection_state_hash="b" * 64,
                 pending_decision=offer, pending_proposal=deepcopy(proposal), battlefield_view=board(),
                 public_command_point_ledgers=[dict(player_id=p, command_points=1) for p in (A, B)],
                 public_stratagem_use_records=[])
    unit = "army-alpha:scout-redeploy-unit"
    options = [dict(option_id=unit, payload=dict(unit_instance_id=unit)),
               dict(option_id="complete_shooting_phase", payload=dict(skipped_unit_ids=[unit]))]
    next_request = dict(schema_version=decision_schema, actor_id=A, decision_type="select_shooting_unit",
                        request_id=viewer + "-next", is_parameterized=False, payload=dict(TURN, phase="shooting"), options=options)
    end = dict(deepcopy(start), current_battle_phase="shooting", projection_state_hash="c" * 64,
               pending_decision=next_request, pending_proposal=None)
    result = dict(who, result_id=viewer + "-result", selected_option_id=SUBMIT,
                  payload=dict(submission_kind="decline_stratagem_window"))
    record = dict(record_id=viewer + "-record", request=ow.decision(offer), result=result)
    decline = dict(ctx, decision_type=who["decision_type"], request_id=who["request_id"], result_id=result["result_id"])
    resume = dict(parent_phase="movement", parent_step=STEP, reaction_window=reaction, decision_record=record)
    transition = dict(TURN, completed_phase="movement", next_phase="shooting", phase_body_status="move_units_complete")
    opened = dict(timing_window=dict(phase="shooting"))
    bodies = [record, decline, resume, resume, dict(timing_window=dict(phase="movement")), transition,
              opened, opened, ow.decision(next_request)]
    events = [dict(event_id=f"{viewer}-{n}", event_type=kind, payload=deepcopy(body))
              for n, (kind, body) in enumerate(zip(ow.EVENTS, bodies, strict=True))]
    return start, end, events


def metadata(actor, revision, state="active"):
    return dict(schema_version="session-metadata-v47-contract", session_id=SESSION, game_id=GAME, session_state=state,
                session_revision=revision, server_contract_version="49.4.0", engine_build_id=ow.BUILD,
                projection_state_hash="b" * 64, event_cursor=f"{actor}-{revision}",
                visibility=dict(role=ADMIN if actor == ADMIN else "player", player_id=None if actor == ADMIN else actor))


class OverwatchTests(unittest.TestCase):
    def setUp(self):
        self.views = {actor: fixture(actor) for actor in (A, B)}
        self.revisions = {A: 92, B: 64}
        self.index = 0
        self.enterContext(patch.dict(ow.os.environ, WH_P5OW494_DISPOSABLE_SESSION=SESSION))
        self.enterContext(patch.object(ow, "start", return_value=(SESSION, SCOUTS)))
        self.enterContext(patch.object(ow.core, "projection", side_effect=self.projection))
        self.requests = self.enterContext(patch.object(ow.core, "request", side_effect=self.read))
        self.saved = json.loads(json.dumps(ow.prepare()))
        self.requests.reset_mock()
        self.index = 1

    def projection(self, session, viewer):
        self.assertEqual(session, SESSION)
        return self.revisions[viewer] + self.index * len(self.views[viewer][2]), self.views[viewer][self.index]

    def read(self, actor, path):
        revision, view = self.projection(SESSION, actor)
        meta = metadata(actor, revision)
        meta["projection_state_hash"] = view["projection_state_hash"]
        pending = view["pending_decision"]
        meta["lifecycle_status"] = dict(status_kind="waiting_for_decision", stage="battle", actor_id=pending["actor_id"],
                                        decision_type=pending["decision_type"], pending_request_id=pending["request_id"])
        if path == "/sessions/" + SESSION:
            return meta
        old = self.revisions[actor]
        cursor = f"{actor}-{old}"
        self.assertEqual(path, f"/sessions/{SESSION}/events?" + urlencode(dict(cursor=cursor, limit=500)))
        events = [dict(event, sequence_number=old + n) for n, event in enumerate(self.views[actor][2], 1)]
        return dict(schema_version="event-delta-v6-viewer-identities", visibility_role="player", session_id=SESSION,
                    game_id=GAME, supplied_cursor=cursor, from_revision=old, to_revision=revision, events=events,
                    projection_state_hash=view["projection_state_hash"], has_more=False, resync_required=False)

    def test_independent_player_histories_and_read_only_verification(self):
        ow.verify(self.saved)
        self.assertEqual([call.args[0] for call in self.requests.call_args_list], [A, A, B, B])

    def test_reject_foreign_receipt_before_reading(self):
        for change in (dict(session_id="session-p4rx-" + "a" * 32), dict(session_id=SESSION.upper()),
                       dict(session_id="session-p5ow494-" + "e" * 32), dict(version="49.3.0"), dict(build=ow.core.BUILD),
                       dict(baseline={A: self.saved["baseline"][B], B: self.saved["baseline"][A]})):
            with self.subTest(keys=list(change)), self.assertRaises(SystemExit):
                ow.verify(dict(self.saved, **change))
        self.requests.assert_not_called()

    def test_both_schema_references_and_unbound_offer(self):
        before = self.views[B][0]
        request = before["pending_decision"]
        ui = request["interaction"]
        # The full descriptor must remain valid JSON, including optional display data.
        with patch.dict(ui, display_hints={"value": float("inf")}), self.assertRaises(ValueError):
            ow.offer(before)
        old = "proposal-payload.schema.json#/$defs/stratagem_target_binding"
        for target, change in ((ui["constraints"], dict(proposal_schema_ref=old)),
                               (ui["submission_variants"][0], dict(proposal_schema_ref=old)),
                               (ui["submission_variants"][0], dict(variant_id="stratagem_target_submission")),
                               (request["payload"]["handler_payload"], dict(declinable=False)),
                               (before["pending_proposal"], dict(target_binding={})),
                               (request, dict(actor_id=A))):
            with self.subTest(keys=list(change)), patch.dict(target, change), self.assertRaises(SystemExit):
                ow.offer(before)

    def test_one_decline_matches_the_same_window_and_original_request(self):
        events = self.views[B][2]
        record, declined, _, resumed = (e["payload"] for e in events[:4])
        for target, change in ((record["request"], dict(request_id=A + "-offer")),
                               (record["result"], dict(actor_id=A)),
                               (record["result"]["payload"], dict(proposal={})),
                               (declined, dict(result_id=A + "-result")),
                               (declined, dict(timing_window_id=A + "-window")),
                               (resumed["decision_record"], dict(record_id="other")),
                               (events[-1]["payload"], dict(request_id="other")),
                               (events[3], dict(event_type="stratagem_used"))):
            with self.subTest(keys=list(change)), patch.dict(target, change), self.assertRaises(SystemExit):
                ow.verify(self.saved)
        events.append(dict(events[0], event_id="duplicate"))
        with self.assertRaises(SystemExit):
            ow.verify(self.saved)

    def test_unchanged_balances_models_and_unanswered_next_choice(self):
        after = self.views[A][1]
        rows = after["battlefield_view"]["authoritative"]["models_by_id"]
        for target, change in ((after["public_command_point_ledgers"][1], dict(command_points=0)),
                               (after["public_command_point_ledgers"][0], dict(command_points=True)),
                               (after, dict(public_stratagem_use_records=[dict(stratagem_id="fire-overwatch")])),
                               (rows[SCOUTS[A][0]], dict(pose=None)), (rows["reserve-0"], dict(state="placed")),
                               (after["pending_decision"], dict(actor_id=B)),
                               (after, dict(pending_proposal={})), (after, dict(current_battle_phase="movement"))):
            with self.subTest(keys=list(change)), patch.dict(target, change), self.assertRaises(SystemExit):
                ow.verify(self.saved)


class SetupTests(unittest.TestCase):
    def test_setup_stops_after_start_and_eighteen_decisions(self):
        # Player revisions come from the current projection, independently for each actor.
        replies = []
        for index, (actor, kind, option) in enumerate(ow.p4.STEPS):
            key = f"{actor}-setup-{index}"
            offered = dict(actor_id=actor, request_id=key, decision_type=kind, is_parameterized=option is None,
                           schema_version="decision-request-view-v6-viewer-identities", options=[dict(option_id=option)])
            proposal = None
            if option is None:
                proposal = dict(request_id=key, game_id=GAME, player_id=actor, unit_instance_id=ow.p4.setup.UNITS[actor],
                                proposal_kind="deployment_placement", model_instance_ids=SCOUTS[actor],
                                ruleset_descriptor_hash="c" * 64, setup_step="deployment", placement_kind="ground", context={})
                offered["payload"] = dict(proposal_request=proposal)
            revision = (80 if actor == A else 19) + 2 * index
            replies.append((revision, dict(game_id=GAME, pending_decision=offered, pending_proposal=proposal)))
        with (
            patch.object(ow.secrets, "token_hex", side_effect=["a" * 32, "d" * 64]),
            patch.object(ow.core, "request", return_value=metadata(ADMIN, 0, "created")) as create,
            patch.object(ow.core, "projection", side_effect=replies),
            patch.object(ow, "command") as send,
        ):
            self.assertEqual(ow.start(), (SESSION, SCOUTS))
        create.assert_called_once()
        self.assertEqual(create.call_args.args[2]["config"]["private_rng_seed"], "d" * 64)
        self.assertEqual(send.call_count, 19)
        self.assertEqual(send.call_args_list[0].args, (SESSION, ADMIN, 0, dict(submission_kind="start_session")))
        for sent, (revision, view) in zip(send.call_args_list[1:], replies, strict=True):
            request = view["pending_decision"]
            self.assertEqual(sent.args[:3], (SESSION, request["actor_id"], revision))
            self.assertEqual(sent.args[4], request["request_id"])
            if request["is_parameterized"]:
                self.assertEqual(sent.args[3]["payload"]["proposal_request_id"], request["request_id"])
            else:
                self.assertEqual(sent.args[3]["option_id"], request["options"][0]["option_id"])

    def test_wrong_contract_or_build_stops_at_creation(self):
        for change in (dict(server_contract_version="49.3.0"), dict(engine_build_id=ow.core.BUILD)):
            created = dict(metadata(ADMIN, 0, "created"), **change)
            with patch.object(ow.secrets, "token_hex", side_effect=["a" * 32, "d" * 64]), \
                    patch.object(ow.core, "request", return_value=created) as request, self.assertRaises(SystemExit):
                ow.start()
            self.assertEqual(request.call_count, 1)

    def test_wrong_command_build_or_identity_is_never_retried(self):
        current = metadata(B, 72)
        checkpoint = dict(visibility_role="player", viewer_player_id=B, session_revision=72,
                          projection_state_hash=current["projection_state_hash"], event_cursor=current["event_cursor"])
        receipt = dict(schema_version="session-command-outcome-v47-contract", command_id="p5ow494-" + "b" * 32,
                       operation="submit_finite_decision", outcome_code="command_committed", accepted=True,
                       committed=True, session=current, checkpoint=checkpoint)
        submission = dict(submission_kind="finite_option", option_id="complete_redeploys")
        with patch.object(ow.secrets, "token_hex", return_value="b" * 32), \
                patch.object(ow.core, "request", return_value=receipt) as send:
            ow.command(SESSION, B, 69, submission, "redeploy")
            self.assertEqual(send.call_args.args[2]["expected_session_revision"], 69)
            for target, change in ((current, dict(engine_build_id=ow.core.BUILD)),
                                   (current, dict(server_contract_version="49.3.0")),
                                   (receipt, dict(command_id="other")), (receipt, dict(accepted=False)),
                                   (checkpoint, dict(viewer_player_id=A))):
                send.reset_mock()
                with patch.dict(target, change), self.assertRaises(SystemExit):
                    ow.command(SESSION, B, 69, submission, "redeploy")
                send.assert_called_once()


if __name__ == "__main__":
    unittest.main()
