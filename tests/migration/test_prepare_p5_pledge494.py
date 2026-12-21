"""Synthetic P5-QTY1 projections and histories. No server or installed Core required."""

import importlib.util
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

spec = importlib.util.spec_from_file_location("pledge494", Path(__file__).with_name("prepare_p5_pledge494.py"))
p = importlib.util.module_from_spec(spec)
spec.loader.exec_module(p)
A, B = p.PLAYERS
GAME = "p5pledge494-" + "a" * 32
SESSION = "session-" + GAME
SUBMIT = "submit_faction_rule_battle_round_quantity"
VARIANT = "battle_round_quantity"
MODEL = "court-a:fulgrim:000004077:fulgrim-epic-hero:001"


def offered(viewer):
    key = "offer-" + viewer
    identity = dict(actor_id=A, request_id=key, decision_type=SUBMIT)
    payload = dict(game_id=GAME, model_instance_id=MODEL, battle_round=1, hook_id=p.HOOK,
                   label="Pledge enemy units destroyed this battle round", source_rule_id=p.SOURCE)
    option = dict(option_id="submit_parameterized_payload", label="Submit Parameterized Payload",
                  payload=dict(submission_kind="parameterized"))
    schema = "proposal-payload.schema.json#/$defs/battle_round_quantity"
    variant = dict(variant_id=VARIANT, interaction_kind="quantity_selection", required_inputs=["quantity"],
                   display_label="Confirm Quantity", proposal_schema_ref=schema)
    limits = dict(candidate_option_ids=[option["option_id"]], entity_kinds=[], exact_model_count=None,
                  maximum_distance_in=None, minimum_enemy_distance_in=None, minimum_selections=None,
                  maximum_selections=None, may_enter_engagement_range=None, must_preserve_coherency=None,
                  placement_kinds=[], proposal_schema_ref=schema, submission_schema_ref="parameterized-submission.schema.json")
    ui = dict(schema_version="interaction-descriptor-v2-variants", submission_kind="parameterized",
              interaction_kind="quantity_selection", proposal_kind=VARIANT, selected_entity_ids=[MODEL],
              required_inputs=["quantity"], constraints=limits, submission_variants=[variant],
              display_hints=dict(confirm_label="Confirm Quantity", decline_label=None))
    req = dict(identity, schema_version="decision-request-view-v6-viewer-identities", payload=payload,
               options=[option], is_parameterized=True, interaction=ui)
    view = dict(game_id=GAME, pending_proposal=dict(payload, **identity))
    status = dict(stage="battle", status_kind="waiting_for_decision", actor_id=A, decision_type=SUBMIT,
                  pending_request_id=key)
    return SimpleNamespace(view=view, viewer=viewer, request=req, meta=dict(lifecycle_status=status))


def scenario(viewer, revision):
    issued = p.ow.decision(offered(viewer).request)
    before = dict(viewer=viewer, cursor="cursor-" + viewer, revision=revision, request=issued["request_id"],
                  decision=p.digest(issued), board="f" * 64)
    result = dict(actor_id=A, decision_type=SUBMIT, request_id=before["request"], result_id="result-" + viewer,
                  selected_option_id="submit_parameterized_payload", payload=dict(submission_kind=SUBMIT, quantity=1))
    record = dict(record_id="record-" + viewer, request=issued, result=result)
    pledged = dict(player_id=A, faction_id="emperors-children", source_rule_id=p.SOURCE, setup_step="declare_battle_formations",
                   state_kind="emperors_children_coterie_pledge", state_id=p.HOOK + ":1:player-a",
                   request_id=result["request_id"], result_id=result["result_id"],
                   payload=dict(battle_round=1, warlord_model_instance_id=MODEL, quantity=1))
    gains, ledgers = [], []
    for actor in (A, B):
        source = dict(player_id=actor, source_id="faction-app:emperors-children:army-rules", source_kind="other",
                      battle_round=1)
        tx = dict(source, transaction_id="tx-" + actor, amount=1, cap_exempt=False)
        gains.append(dict(source, transaction=tx, applied_amount=1, requested_amount=1, status="applied", capped_reason=None))
        ledgers.append(dict(player_id=actor, command_points=1, transactions=[deepcopy(tx)]))
    windows = [dict(timing_window=dict(game_id=GAME, battle_round=1, descriptor=dict(trigger_kind=t)))
               for t in ("start_battle_round", "start_turn")]
    mission = dict(game_id=GAME, phase="command", battle_round=1, player_id=A, primary_mission_id="primary-punishment",
                   choice_kind="punishment_condemnation", source_descriptor_id="punishment-condemn-enemy-units",
                   legal_target_ids=["court-b:fulgrim"], selected_target_ids=[])
    option = dict(option_id="target-" + viewer, payload=dict(mission, selected_target_ids=["court-b:fulgrim"]))
    req = dict(request_id="next-" + viewer, decision_type="select_primary_mission_choice", actor_id=A,
               payload=mission, options=[option], is_parameterized=False,
               interaction=dict(submission_kind="finite", constraints=dict(candidate_option_ids=[option["option_id"]])))
    asked = p.ow.decision(req)
    notice = dict(actor_id=A, decision_type=req["decision_type"], request_id=req["request_id"],
                  battle_round=1, phase="command", game_id=GAME)
    payloads = [record, pledged, *gains, *windows, deepcopy(asked), notice]
    kinds = ["decision_recorded", "emperors_children_coterie_pledged", "command_points_gained",
             "command_points_gained", "timing_window_resolved", "timing_window_opened",
             "decision_requested", "primary_mission_choice_requested"]
    events = [dict(event_id=f"e-{i}", sequence_number=i, event_type=k, payload=d)
              for i, (k, d) in enumerate(zip(kinds, payloads, strict=True), revision + 1)]
    frame = SimpleNamespace(session=SESSION, viewer=viewer, request=req, issued=asked, revision=events[-1]["sequence_number"],
                            view=dict(game_id=GAME, public_command_point_ledgers=ledgers),
                            row=dict(request=req["request_id"], revision=revision + len(events), board=before["board"]))
    return SimpleNamespace(before=before, frame=frame, events=events)


class PledgeTests(unittest.TestCase):
    def setUp(self):
        self.games = {A: scenario(A, 40), B: scenario(B, 37)}
        self.saved = dict(session_id=SESSION, version="49.4.0", build=p.ow.BUILD,
                          baseline={player: game.before for player, game in self.games.items()})
        self.enterContext(patch.object(p, "os", SimpleNamespace(environ={p.ENV: SESSION})))
        self.frames = self.enterContext(patch.object(p, "snapshot", side_effect=lambda s, v, k: self.games[v].frame))
        self.events = self.enterContext(patch.object(p.ow.multi, "viewer_events",
                                                     side_effect=lambda s, v, *args: self.games[v].events))
        self.commands = self.enterContext(patch.object(p.ow, "command", side_effect=AssertionError("write")))

    def test_both_scoped_histories_and_unanswered_choice(self):
        p.verify(self.saved)
        self.assertEqual(self.frames.call_args_list, [call(SESSION, v, "select_primary_mission_choice") for v in (A, B)])
        self.assertEqual(self.events.call_args_list, [
            call(SESSION, v, g.before, g.frame.row, g.frame.view) for v, g in self.games.items()])
        self.commands.assert_not_called()

    def test_live_flat_layout_and_descriptor(self):
        frame = offered(A)
        p.check_quantity(frame)
        req, ui = frame.request, frame.request["interaction"]
        for obj, key, wrong in (
            (req, "actor_id", B), (req["payload"], "proposal_request", {}),
            (req["payload"], "battle_round", True), (req["payload"], "model_instance_id", "other"),
            (frame.meta["lifecycle_status"], "pending_request_id", "old"),
            (frame.view["pending_proposal"], "request_id", "old"), (ui, "selected_entity_ids", []),
            (ui["submission_variants"][0], "variant_id", SUBMIT), (ui["constraints"], "maximum_selections", 1),
            (ui["display_hints"], "decline_label", "Decline"),
        ):
            with self.subTest(field=key), patch.dict(obj, {key: wrong}), self.assertRaises(SystemExit):
                p.check_quantity(frame)

    def test_invalid_receipt_rejected_before_read(self):
        for obj, key, bad in ((self.saved, "version", "49.3.0"), (self.saved, "session_id", SESSION + "x"),
                              (self.games[A].before, "revision", True), (self.games[B].before, "viewer", A),
                              (self.games[B].before, "request", self.games[A].before["request"]),
                              (p.os.environ, p.ENV, "wrong-session")):
            with self.subTest(field=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                p.verify(self.saved)
        self.frames.assert_not_called()

    def test_reject_wrong_pledge_or_continuation(self):
        for game in self.games.values():
            record, pledged, gain, _, closed, _, asked, notice = [e["payload"] for e in game.events]
            result = record["result"]
            for obj, key, wrong in (
                (result["payload"], "submission_kind", VARIANT), (result["payload"], "quantity", 0),
                (result["payload"], "quantity", -1), (result["payload"], "quantity", True),
                (result["payload"], "quantity", 1.0), (result["payload"], "quantity", "1"),
                (record["request"], "request_id", "other"), (result, "actor_id", B),
                (pledged, "result_id", "other"), (pledged["payload"], "quantity", 2),
                (pledged["payload"], "warlord_model_instance_id", "other"), (gain["transaction"], "amount", True),
                (closed["timing_window"], "battle_round", 2), (asked["payload"], "legal_target_ids", []),
                (notice, "request_id", "other"), (game.frame.row, "board", "bad"),
                (game.events[-1], "event_type", "decision_recorded"), (game.events[-1], "sequence_number", 1),
            ):
                with self.subTest(viewer=game.frame.viewer, field=key, value=wrong), patch.dict(obj, {key: wrong}), \
                        self.assertRaises(SystemExit):
                    p.verify(self.saved)
        self.commands.assert_not_called()


if __name__ == "__main__":
    unittest.main()
