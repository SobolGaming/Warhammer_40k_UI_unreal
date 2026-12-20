"""Synthetic 49.4.0 player projections and histories. All transport is mocked."""

import importlib.util
import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch
from urllib.parse import urlencode

spec = importlib.util.spec_from_file_location("charge_pair", Path(__file__).with_name("prepare_p5_multi_charge494.py"))
ch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ch)
single = SimpleNamespace(**runpy.run_path(str(ch.root / "tests/migration/test_prepare_p5_charge_target.py")))
A, B = ch.PLAYERS
GAME = ch.PREFIX + "e" * 32
SESSION = "session-" + GAME
HERO, LORD, B_LORD = ch.HERO, ch.LORD, ch.CHARGER
TARGETS = [HERO, LORD]
SCHEMA = "decision-request-view-v6-viewer-identities"
INTERACTION = "interaction-descriptor-v2-variants"
REQUIRED = "charge_move_required_target_unit_instance_ids"


def model(unit, point):
    x, y, facing = point
    return dict(entity_kind="model", model_instance_id=ch.MODELS[unit], unit_instance_id=unit,
                rules_unit_instance_id=unit, owner_player_id=B if unit == B_LORD else A, state="placed",
                pose=dict(position=dict(x_inches=x, y_inches=y, z_inches=0), facing_degrees=facing))


def fixture(viewer, revision, faces=(3, 6)):
    events, _, move, proposal = single.history(viewer, faces)
    recorded, selected, _, notice = (e["payload"] for e in events)
    issued = recorded["request"]
    ctx = issued["payload"]
    roll = ctx["charge_roll"]
    roll["request"]["game_id"] = ctx["game_id"] = proposal["game_id"] = notice["game_id"] = GAME
    gaps = {LORD: 3.75, HERO: 3.9607}
    roll["reachable_target_distances_inches"] = gaps.copy()
    ctx["reachable_target_distances_inches"] = gaps.copy()
    options = [dict(option_id=f"charge-targets:{idx:04d}", label=", ".join(ids),
                    payload=dict(context=deepcopy(ctx), target_ids=ids.copy()))
               for idx, ids in enumerate(([HERO], [LORD], TARGETS))]
    options.append(dict(option_id="decline_charge_targets", label="Do not make a Charge move",
                        payload=dict(context=deepcopy(ctx), target_ids=None)))
    issued["options"] = options
    recorded["result"].update(selected_option_id=options[2]["option_id"], payload=deepcopy(options[2]["payload"]))
    selected["target_ids"] = TARGETS.copy()
    ui = dict(schema_version=INTERACTION, submission_kind="finite", interaction_kind="finite_option_list",
              selected_entity_ids=[B_LORD], proposal_kind=None,
              constraints=dict(candidate_option_ids=[o["option_id"] for o in options]))
    before = dict(deepcopy(issued), schema_version=SCHEMA, is_parameterized=False, interaction=ui)
    proposal["context"].update(target_selection=deepcopy(selected), charge_roll=deepcopy(roll),
                               reachable_target_unit_instance_ids=TARGETS.copy(),
                               reachable_target_distances_inches=gaps.copy())
    notice["reachable_target_unit_instance_ids"] = TARGETS.copy()
    move["payload"]["proposal_request"] = deepcopy(proposal)
    move["interaction"].update(required_inputs=["model_paths", "final_poses"],
                               constraints=dict(candidate_option_ids=["submit_parameterized_payload"]))
    events[2]["payload"] = deepcopy(ch.co.decision(move))
    for i, e in enumerate(events, 1):
        e["sequence_number"] = revision + i
    rows = {key: model(unit, ch.END[unit]) for unit, key in ch.MODELS.items()}
    display = {key: dict(model_instance_id=key, unit_instance_id=u, visible_status="visible",
                         datasheet_id="000002622" if u == HERO else "000002642",
                         wounds_remaining=5 if u == HERO else 24, starting_wounds=5 if u == HERO else 24)
               for u, key in ch.MODELS.items()}
    board = dict(models_by_id=rows, objectives_by_id={"center": dict(objective_id="center")})
    view = dict(viewer_player_id=viewer, viewer_role="player", game_id=GAME, stage="battle", battle_round=1,
                active_player_id=B, current_battle_phase="charge", current_setup_step=None, pending_decision=before,
                pending_proposal=None, nested_interaction_requests=[], projection_state_hash="a" * 64,
                battlefield_view=dict(authoritative=board), model_display_by_id=display,
                public_command_point_ledgers=[dict(player_id=p, command_points=2, transactions=[]) for p in (A, B)],
                public_victory_point_ledgers=[dict(player_id=p, victory_points=0, transactions=[]) for p in (A, B)],
                public_stratagem_use_records=[])
    after = dict(deepcopy(view), pending_decision=move, pending_proposal=proposal, projection_state_hash="b" * 64)
    return SimpleNamespace(before=view, after=after, revision=revision, events=events)


def steps(offer):
    """A small sequence through deployment and the two players' free decisions."""
    queue = []

    def step(actor, phase, kind, option=None, *, turn=None, key=None, proposal=None, **payload):
        key = key or "step-" + str(len(queue))
        if proposal is not None:
            proposal.update(request_id=key, decision_type=kind, actor_id=actor)
            payload["proposal_request"] = deepcopy(proposal)
        options = [dict(option_id=option or ch.ow.SUBMIT, payload={})]
        req = dict(schema_version=SCHEMA, request_id=key, decision_type=kind, actor_id=actor,
                   payload=payload, options=options, is_parameterized=proposal is not None)
        rows = {ch.MODELS[u]: model(u, point) for u, point in ch.START.items()}
        queue.append(dict(game_id=GAME, viewer_role="player", projection_state_hash="c" * 64,
                          stage="setup" if phase is None else "battle", battle_round=1,
                          current_battle_phase=phase, active_player_id=turn or actor, pending_decision=req,
                          public_stratagem_use_records=[], pending_proposal=proposal,
                          battlefield_view=dict(authoritative=dict(models_by_id=rows))))
        return req

    for p, u in ((A, LORD), (B, B_LORD), (A, HERO)):
        step(p, None, "select_deployment_unit", "deploy:" + u)
        step(p, None, "submit_deployment_placement", proposal=dict(
            proposal_kind="deployment_placement", game_id=GAME, unit_instance_id=u, player_id=p, context={},
            setup_step="deploy_armies", placement_kind="deployment", ruleset_descriptor_hash="d" * 64,
            model_instance_ids=[ch.MODELS[u]]))
    for p, units in ((A, [LORD, HERO]), (B, [B_LORD])):
        for u in units:
            step(p, "movement", "select_movement_unit", u)
            req = step(p, "movement", "select_movement_action", "normal_move", unit_instance_id=u)
            step(p, "movement", ch.MOVE, proposal=dict(
                game_id=GAME, battle_round=1, phase="movement", unit_instance_id=u,
                source_decision_request_id=req["request_id"], proposal_kind="normal_move", movement_phase_action="normal_move",
                context=dict(source_selected_option_id="normal_move", movement_mode="normal")))
        if p == B:
            rule = dict(handler_id="core:fire-overwatch", command_point_cost=1)
            ctx = dict(player_id=A, active_player_id=B, game_id=GAME, phase="movement", trigger_kind="end_phase",
                       trigger_payload=dict(trigger_window="end_opponent_movement_phase"))
            step(A, "movement", ch.ow.REACTION, turn=B, declinable=True, proposal=dict(
                proposal_kind=ch.ow.KIND, catalog_record=dict(disabled=False, definition=rule), context=ctx))
        step(p, "shooting", "select_shooting_unit", "complete_shooting_phase")
    ctx = offer["pending_decision"]["payload"]
    roll = ctx["charge_roll"]
    req = step(B, "charge", ch.CHOOSE, B_LORD, key=roll["request"]["source_decision_request_id"])
    req["options"][0]["payload"]["eligibility_context"] = dict(target_candidates=[
        dict(target_unit_instance_id=u, closest_distance_inches=g, is_legal=True, violation_code=None)
        for u, g in ctx["reachable_target_distances_inches"].items()])
    trigger = dict(dice_roll_state=deepcopy(roll["roll_state"]), charge_action_id=ctx["action_id"], source_phase="charge",
                   affected_unit_instance_id=B_LORD, roll_type="charge_roll",
                   roll_id=roll["roll_state"]["original_result"]["roll_id"])
    actions = [dict(action_kind="pass", cost=[]), dict(controller_id=B, source_id="core:command-reroll",
               target_ids=[B_LORD], cost=[dict(resource="cp", amount=1)])]
    step(B, "charge", "use_stratagem", "decline_stratagem_window", opportunity_window=dict(legal_actions=actions),
         stratagem_context=dict(player_id=B, active_player_id=B, phase="charge", game_id=GAME,
                                trigger_kind="after_dice_roll", trigger_payload=trigger))
    return queue


class ChargePairTests(unittest.TestCase):
    def setUp(self):
        self.players = {p: fixture(p, n) for p, n in ((A, 180), (B, 193))}
        self.queue = steps(self.players[B].before)
        self.after = False
        self.output = self.enterContext(patch.object(ch, "print", create=True))
        self.enterContext(patch.object(ch, "os", SimpleNamespace(environ={ch.ENV: SESSION})))
        self.enterContext(patch.object(ch, "create", return_value=SESSION))
        self.commands = self.enterContext(patch.object(ch.ow, "command", side_effect=self.command))
        self.projections = self.enterContext(patch.object(ch.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(ch.core, "request", side_effect=self.read))

    def command(self, session, actor, revision, submission, key, *, prefix):
        self.assertTrue(self.queue, "preparation or verification submitted a target or move")
        current, view = self.projection(session, actor)
        req = view["pending_decision"]
        self.assertEqual((actor, revision, key, prefix), (req["actor_id"], current, req["request_id"], ch.PREFIX))
        if req["is_parameterized"]:
            body = submission["payload"]
            if req["decision_type"] == ch.ow.REACTION:
                self.assertEqual(body, {"submission_kind": "decline_stratagem_window"})
            elif req["decision_type"] == ch.MOVE:
                unit = view["pending_proposal"]["unit_instance_id"]
                self.assertEqual(body["movement_mode"], "normal")
                self.assertEqual(body["witness"]["model_paths"], [dict(
                    model_id=ch.MODELS[unit], poses=[ch.pose(ch.START[unit]), ch.pose(ch.END[unit])])])
            else:
                self.assertEqual(body["model_placements"][0]["pose"], ch.pose(ch.START[body["unit_instance_id"]]))
        else:
            self.assertEqual(submission, dict(submission_kind="finite_option", option_id=req["options"][0]["option_id"]))
        self.queue.pop(0)

    def projection(self, session, viewer):
        self.assertEqual(session, SESSION)
        p = self.players[viewer]
        if self.queue:
            return p.revision - len(self.queue), dict(self.queue[0], viewer_player_id=viewer)
        return (p.revision + len(p.events), p.after) if self.after else (p.revision, p.before)

    def read(self, viewer, path):
        n, view = self.projection(SESSION, viewer)
        p = self.players[viewer]
        req = view["pending_decision"]
        if path == f"/sessions/{SESSION}":
            status = dict(stage=view["stage"], status_kind="waiting_for_decision", actor_id=req["actor_id"],
                          decision_type=req["decision_type"], pending_request_id=req["request_id"])
            return dict(schema_version="session-metadata-v47-contract", session_id=SESSION, game_id=GAME,
                        server_contract_version="49.4.0", engine_build_id=ch.ow.BUILD, session_state="active",
                        visibility=dict(role="player", player_id=viewer), lifecycle_status=status,
                        session_revision=n, event_cursor=f"{viewer}-{n}", projection_state_hash=view["projection_state_hash"])
        self.assertTrue(self.after)
        cursor = f"{viewer}-{p.revision}"
        self.assertEqual(path, f"/sessions/{SESSION}/events?" + urlencode(dict(cursor=cursor, limit=500)))
        return dict(schema_version="event-delta-v6-viewer-identities", visibility_role="player",
                    session_id=SESSION, game_id=GAME, supplied_cursor=cursor, from_revision=p.revision,
                    to_revision=n, events=p.events, has_more=False, resync_required=False,
                    projection_state_hash=view["projection_state_hash"])

    def ready(self):
        saved = json.loads(json.dumps(ch.prepare()))
        self.assertFalse(self.queue)
        self.after = True
        self.reads.reset_mock()
        self.projections.reset_mock()
        self.commands.reset_mock()
        return saved

    def test_full_setup_stops_before_targets_and_verify_only_reads_both_histories(self):
        count = len(self.queue)
        saved = ch.prepare()
        self.assertEqual(self.commands.call_count, count)
        self.assertNotIn("charge_roll", json.dumps(saved))
        self.assertLess(len(json.dumps(saved)), 8192)
        self.assertNotEqual(saved["baseline"][A]["request"], saved["baseline"][B]["request"])
        self.assertEqual([saved["baseline"][v]["revision"] for v in (A, B)], [180, 193])
        self.after = True
        self.reads.reset_mock()
        ch.verify(json.loads(json.dumps(saved)))
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.assertEqual(self.commands.call_count, count)

    def test_public_summary_excludes_private_ids_and_allows_viewer_ledger_aliases(self):
        for viewer, player in self.players.items():
            for view in (player.before, player.after):
                view["public_command_point_ledgers"][0]["transactions"].append(dict(event_id="scoped-" + viewer))
                view["public_victory_point_ledgers"][1]["transactions"].append(dict(request_id="local-" + viewer))
        saved = self.ready()
        self.output.assert_called_once_with(
            "B's Charge roll 9 (3 + 6), movement limit 9.00 in. "
            "A's Khârn the Betrayer 3.96 in, A's Khorne Lord of Skulls 3.75 in. "
            "A has 2 CP and 0 VP. B has 2 CP and 0 VP.")
        ch.verify(saved)
        self.commands.assert_not_called()

    def test_disagreeing_public_vp_blocks_summary(self):
        self.players[A].before["public_victory_point_ledgers"][1]["victory_points"] = 3
        with self.assertRaisesRegex(SystemExit, "public offers disagree"):
            ch.prepare()
        self.output.assert_not_called()

    def test_natural_miss_stops_before_decline(self):
        self.queue = steps(fixture(B, 193, (1, 2)).before)
        with self.assertRaisesRegex(SystemExit, "UNTESTED"):
            ch.prepare()
        self.assertEqual(len(self.queue), 1)
        self.output.assert_not_called()

    def test_only_optional_overwatch_is_declined(self):
        view = next(v for v in self.queue if v["pending_decision"]["decision_type"] == ch.ow.REACTION)
        view["pending_decision"]["payload"]["declinable"] = False
        with self.assertRaisesRegex(SystemExit, "Fire Overwatch"):
            ch.prepare()
        self.assertIs(self.queue[0], view)

    def test_aliased_roll_request_cannot_replace_charge_action(self):
        req = self.players[B].before["pending_decision"]
        trigger = self.queue[-1]["pending_decision"]["payload"]["stratagem_context"]["trigger_payload"]
        trigger["charge_action_id"] = req["payload"]["charge_roll"]["request"]["request_id"]
        with self.assertRaisesRegex(SystemExit, "stale target request"):
            ch.prepare()

    def test_pair_survives_reordering_but_cannot_borrow_another_id(self):
        req = deepcopy(self.players[A].before["pending_decision"])
        req["options"].reverse()
        self.assertEqual(ch.choice(req, GAME)["option_id"], "charge-targets:0002")
        req["options"][1]["option_id"] = "charge-targets:0003"
        with self.assertRaises(SystemExit):
            ch.choice(req, GAME)

    def test_offer_rejects_wrong_context_duplicate_target_and_invented_decline(self):
        req = self.players[A].before["pending_decision"]
        opts = req["options"]
        for obj, key, value in ((opts[2]["payload"], "target_ids", [HERO, HERO]),
                                (opts[2]["payload"], "target_ids", [LORD, HERO]),
                                (opts[1]["payload"]["context"], "game_id", "wrong-game"),
                                (opts[1], "option_id", opts[2]["option_id"]),
                                (opts[2], "label", LORD),
                                (opts[3]["payload"], "target_ids", []),
                                (req, "options", opts[:-1]), (req, "actor_id", A)):
            with self.subTest(key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                ch.choice(req, GAME)

    def test_tampered_receipts_fail_before_reading(self):
        saved = self.ready()
        for obj, key, value in ((saved, "build", "old"), (saved, "version", "49.3.0"),
                                (saved, "session_id", "session-p5co494-" + "e" * 32),
                                (saved["baseline"][A], "viewer", B), (saved["baseline"][B], "revision", True),
                                (saved["baseline"][B], "option", ch.DECLINE)):
            with self.subTest(key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                ch.verify(saved)
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_reject_changed_player_board_cp_vp_and_wounds(self):
        saved = self.ready()
        view = self.players[B].after
        row = view["battlefield_view"]["authoritative"]["models_by_id"][ch.MODELS[HERO]]
        for obj, key, value in ((view, "viewer_player_id", A), (row, "owner_player_id", B),
                                (row["pose"]["position"], "x_inches", 13.15),
                                (view["public_command_point_ledgers"][0], "command_points", 1),
                                (view["public_victory_point_ledgers"][1], "victory_points", 1),
                                (view["model_display_by_id"][ch.MODELS[HERO]], "wounds_remaining", 4)):
            with self.subTest(key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                ch.verify(saved)
        self.commands.assert_not_called()

    def test_reject_wrong_selection_and_extra_history(self):
        saved = self.ready()
        events = self.players[A].events
        record, selected, _, notice = (e["payload"] for e in events)
        for obj, key, value in ((events[3], "event_id", events[0]["event_id"]), (events[2], "sequence_number", 3),
                                (record["result"], "selected_option_id", "charge-targets:0000"),
                                (record["result"]["payload"], "target_ids", [HERO]),
                                (selected, "request_id", saved["baseline"][B]["request"]),
                                (selected, "result_id", "another-result"), (notice, REQUIRED, [HERO]),
                                (notice, "source_decision_request_id", selected["request_id"])):
            with self.subTest(key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                ch.verify(saved)
        events.append(dict(sequence_number=185, event_id="extra", event_type="charge_move_completed", payload={}))
        with self.assertRaises(SystemExit):
            ch.verify(saved)

    def test_reject_consistent_but_misbound_movement_copies(self):
        saved = self.ready()
        p = self.players[B]
        proposal = p.after["pending_proposal"]
        ctx = proposal["context"]
        req = p.after["pending_decision"]
        for obj, key, value in ((proposal, "source_decision_request_id", req["request_id"]),
                                (proposal, "source_decision_result_id", "wrong-source"),
                                (ctx, "reachable_target_unit_instance_ids", [HERO]),
                                (ctx, REQUIRED, [HERO]), (ctx, "maximum_distance_inches", 42),
                                (ctx["target_selection"], "target_ids", [LORD]),
                                (ctx["target_selection"], "result_id", "other-result")):
            with self.subTest(key=key), patch.dict(obj, {key: value}), \
                    patch.dict(req["payload"], proposal_request=deepcopy(proposal)), \
                    patch.dict(p.events[2], payload=deepcopy(ch.co.decision(req))), self.assertRaises(SystemExit):
                ch.verify(saved)
        self.commands.assert_not_called()


if __name__ == "__main__":
    unittest.main()
