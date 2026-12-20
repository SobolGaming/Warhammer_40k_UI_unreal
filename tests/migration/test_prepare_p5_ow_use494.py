"""Synthetic Fire Overwatch target controls. No host or credentials required."""

import importlib.util
import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch
from urllib.parse import urlencode

spec = importlib.util.spec_from_file_location("prepare_p5_ow_use494", Path(__file__).with_name("prepare_p5_ow_use494.py"))
use = importlib.util.module_from_spec(spec)
spec.loader.exec_module(use)
prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p5_ow494.py"))))
A, B, ADMIN = use.A, use.B, use.core.ADMIN
GAME = "p5owuse494-" + "a" * 32
SESSION = "session-" + GAME
SCOUTS, UNITS = prior.SCOUTS, use.setup.UNITS
TURN = dict(game_id=GAME, phase="movement", battle_round=1)


def metadata(actor, revision, state="active"):
    return dict(prior.metadata(actor, revision, state), game_id=GAME, session_id=SESSION)


def board(moved=True):
    result = prior.board()
    rows = result["authoritative"]["models_by_id"]
    for i in range(4):
        rows[f"reserve-{i}"]["entity_kind"] = "model"
    for actor, y, spacing in ((A, 39 if moved else 43, 1.8), (B, 17, -1.8)):
        for i, key in enumerate(SCOUTS[actor]):
            point = rows[key]["pose"]["position"]
            point.update(x_inches=1 + 1.8 * (i // 3), y_inches=y + spacing * (i % 3))
    return result


def declaration(viewer, source, origin):
    identity = dict(actor_id=B, decision_type="submit_shooting_declaration", request_id=viewer + "-declare")
    option = dict(option_id="submit_parameterized_payload", payload=dict(submission_kind="parameterized"))
    matrix = dict(schema_version="interaction-descriptor-v2-variants", proposal_kind="shooting_declaration",
                  submission_kind="parameterized", selected_entity_ids=[UNITS[B]], interaction_kind="weapon_allocation_matrix",
                  required_inputs=["weapon_allocations", "target_allocations"])
    weapons, candidates = [], []
    for i, model in enumerate(SCOUTS[B]):
        copy = dict(weapon_instance_id=f"copy-{i}", weapon_profile_id="core-bolt-rifle:standard")
        weapons.append(dict(copy, model_instance_id=model))
        candidates.append(dict(copy, attacker_unit_instance_id=UNITS[B], target_unit_instance_id=UNITS[A],
                               required_weapon_ability_selections=[], is_legal=i == 0,
                               shooting_types=["snap"] if not i else [], violation_code="out_of_range" if i else None,
                               observer_model_id=model if not i else None, visibility_cache_key="visible",
                               target_visible_model_ids=SCOUTS[A][:1] if not i else [],
                               target_in_range_model_ids=SCOUTS[A][:1] if not i else []))
    p = dict(TURN, **identity, **origin, unit_instance_id=UNITS[B], active_player_id=B,
             proposal_kind="shooting_declaration", selected_shooting_type=None, visibility_cache_key="visible",
             ruleset_descriptor_hash="b" * 64, available_weapons=weapons, target_candidates=candidates)
    context = dict(request_kind="out_of_phase_shooting", source_rule_id="core:fire-overwatch", source_context=source)
    payload = dict(proposal_request=p, request_context=context, nested_interaction_requests=[])
    return dict(identity, is_parameterized=True, payload=payload, options=[option], interaction=matrix,
                schema_version="decision-request-view-v6-viewer-identities")


def fixture(viewer):
    # Reuse the prior unbound reaction and its viewer-specific aliases.
    start = json.loads(json.dumps(prior.fixture(viewer)[0]).replace(prior.GAME, GAME))
    start.update(battlefield_view=board(), public_victory_point_ledgers=[dict(player_id=p, victory_points=0) for p in (A, B)])
    for ledger in start["public_command_point_ledgers"]:
        ledger.update(transactions=[dict(transaction_id=ledger["player_id"] + "-grant", amount=1)])
    issued = use.ow.decision(start["pending_decision"])
    p = issued["payload"]["proposal_request"]
    p["catalog_record"]["definition"].update(source_id="source", effect_payload=dict(kind="shooting"))
    start["pending_proposal"] = deepcopy(p)
    issued["payload"]["handler_payload"]["proposal_request"] = deepcopy(p)
    binding = dict(target_kind="friendly_unit", target_player_id=B, target_unit_instance_id=UNITS[B])
    proposal = dict(proposal_kind="stratagem_target_binding", catalog_record=p["catalog_record"], context=p["context"],
                    target_binding=binding, effect_selection=None)
    ids = dict(request_id=issued["request_id"], result_id=viewer + "-result")
    result = dict(ids, actor_id=B, decision_type="submit_stratagem_target_proposal",
                  selected_option_id="submit_parameterized_payload", payload=dict(proposal=proposal))
    record = dict(request=issued, record_id=viewer + "-record", result=result)
    accepted = dict(ids, proposal=proposal)
    payment = dict(player_id=B, battle_round=1, source_kind="stratagem_spend", source_id=viewer + "-use")
    tx = dict(payment, transaction_id=viewer + "-transaction", amount=-1, cap_exempt=False)
    spend = dict(payment, transaction=tx, requested_amount=1, applied_amount=1, insufficient_reason=None, status="applied")
    used = dict(ids, use_id=payment["source_id"], player_id=B, active_player_id=A, battle_round=1, phase="movement",
                stratagem_id="fire-overwatch", source_id="source", timing_window_id=p["context"]["timing_window_id"],
                selected_option_id="submit_parameterized_payload", target_binding=binding, targeted_unit_instance_ids=[UNITS[B]],
                affected_unit_instance_ids=[UNITS[B]], command_point_cost=1, command_point_modifier_ids=[],
                command_point_modifier_source_ids=[], command_point_transaction_id=tx["transaction_id"],
                handler_id="core:fire-overwatch", effects_resolved=True, unresolved_reason=None, effect_selection=None,
                effect_payload=dict(kind="shooting"))
    source = dict(source_kind="fire_overwatch", stratagem_use=used, trigger_kind="end_phase",
                  trigger_payload=p["context"]["trigger_payload"])
    origin = dict(source_decision_request_id=ids["request_id"], source_decision_result_id=ids["result_id"])
    started = dict(origin, player_id=B, battle_round=1, parent_phase="movement", source_rule_id="core:fire-overwatch",
                   source_context=source, selected_unit_instance_id=UNITS[B], target_unit_ids=None,
                   grant_effect_ids=[], attack_pools=[], attack_sequence=None, allocated_model_ids=[])
    request = declaration(viewer, source, origin)
    notice = dict(TURN, **origin, active_player_id=B, unit_instance_id=UNITS[B], request_id=request["request_id"],
                  selected_shooting_type=None, available_weapon_count=5, target_candidate_count=5,
                  visibility_cache_key="visible")
    fire = dict(TURN, player_id=B, stratagem_use=used, shooting_unit_instance_id=UNITS[B])
    continued = dict(reaction_window=issued["payload"]["reaction_window"], parent_phase="movement",
                     parent_step="end_movement_phase_reactions", decision_record=record, next_request_id=request["request_id"])
    end = dict(deepcopy(start), pending_decision=deepcopy(request), pending_proposal=deepcopy(request["payload"]["proposal_request"]),
               projection_state_hash="c" * 64, public_stratagem_use_records=[deepcopy(used)])
    end["public_command_point_ledgers"][1].update(command_points=0)
    end["public_command_point_ledgers"][1]["transactions"].append(deepcopy(tx))
    bodies = [record, accepted, spend, used, started, use.ow.decision(request), notice, fire, continued]
    events = [dict(event_id=f"{viewer}-{n}", event_type=kind, payload=deepcopy(body))
              for n, (kind, body) in enumerate(zip(use.EVENTS, bodies, strict=True))]
    return start, end, events


class UseTests(unittest.TestCase):
    def setUp(self):
        self.views = {p: fixture(p) for p in (A, B)}
        self.revisions = {A: 90, B: 61}
        self.after = False
        self.enterContext(patch.dict(use.os.environ, WH_P5OWUSE494_DISPOSABLE_SESSION=SESSION))
        self.enterContext(patch.object(use, "start", return_value=SESSION))
        self.enterContext(patch.object(use.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(use.core, "request", side_effect=self.read))
        self.saved = json.loads(json.dumps(use.prepare()))
        self.reads.reset_mock()
        self.after = True

    def projection(self, session, viewer):
        self.assertEqual(session, SESSION)
        return self.revisions[viewer] + self.after * len(self.views[viewer][2]), self.views[viewer][int(self.after)]

    def read(self, viewer, path):
        revision, view = self.projection(SESSION, viewer)
        if path == "/sessions/" + SESSION:
            request = view["pending_decision"]
            status = dict(status_kind="waiting_for_decision", stage="battle", actor_id=request["actor_id"],
                          pending_request_id=request["request_id"], decision_type=request["decision_type"])
            return dict(metadata(viewer, revision), lifecycle_status=status, projection_state_hash=view["projection_state_hash"])
        old = self.revisions[viewer]
        cursor = f"{viewer}-{old}"
        self.assertEqual(path, f"/sessions/{SESSION}/events?" + urlencode(dict(cursor=cursor, limit=500)))
        events = [dict(e, sequence_number=old + i) for i, e in enumerate(self.views[viewer][2], 1)]
        return dict(schema_version="event-delta-v6-viewer-identities", visibility_role="player", session_id=SESSION,
                    game_id=GAME, supplied_cursor=cursor, from_revision=old, to_revision=revision, events=events,
                    projection_state_hash=view["projection_state_hash"], has_more=False, resync_required=False)

    def test_viewer_scoped_read_only_verification(self):
        use.verify(self.saved)
        self.assertEqual([call.args[0] for call in self.reads.call_args_list], [A, A, B, B])

    def test_reject_foreign_receipts_before_service_reads(self):
        for change in (dict(session_id=prior.SESSION), dict(session_id="session-" + use.PREFIX + "b" * 32),
                       dict(version="49.3.0"), dict(build=use.core.BUILD),
                       dict(baseline={p: self.saved["baseline"][B] for p in (A, B)})):
            with self.subTest(keys=list(change)), self.assertRaises(SystemExit):
                use.verify(dict(self.saved, **change))
        self.reads.assert_not_called()

    def test_bind_only_issued_fields_and_placed_shooter(self):
        self.after = False
        before = self.views[B][0]
        row, proposal = use.before_use(SESSION, B)
        self.assertEqual(row, self.saved["baseline"][B])
        self.assertEqual(set(proposal), {"proposal_kind", "catalog_record", "context", "target_binding", "effect_selection"})
        self.assertEqual(proposal["target_binding"], dict(target_kind="friendly_unit", target_player_id=B,
                                                        target_unit_instance_id=UNITS[B]))
        self.assertIsNone(before["pending_proposal"]["target_binding"])
        model = before["battlefield_view"]["authoritative"]["models_by_id"][SCOUTS[B][0]]
        for obj, change in ((model, dict(owner_player_id=A)), (model, dict(rules_unit_instance_id="other")),
                            (model, dict(state="removed")), (before["pending_proposal"], dict(target_binding={})),
                            (before["pending_decision"]["interaction"]["constraints"], dict(proposal_schema_ref="old"))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                use.before_use(SESSION, B)

    def test_reject_duplicate_or_changed_decision_and_payment(self):
        _, end, events = self.views[B]
        record, accepted, spend, paid = (e["payload"] for e in events[:4])
        result = record["result"]
        proposal = result["payload"]["proposal"]
        ledger = end["public_command_point_ledgers"][1]
        for obj, change in ((record["request"], dict(request_id=A + "-offer")), (result, dict(actor_id=A)),
                            (result, dict(payload=proposal)), (proposal, dict(request_id=B + "-offer")),
                            (proposal, dict(effect_selection={})), (proposal["target_binding"], dict(target_player_id=A)),
                            (proposal["target_binding"], dict(target_unit_instance_id=UNITS[A])),
                            (accepted, dict(proposal={})), (accepted, dict(result_id="wrong")), (spend, dict(status="rejected")),
                            (paid, dict(command_point_cost=True)), (paid, dict(timing_window_id=A + "-window")),
                            (paid, dict(targeted_unit_instance_ids=[UNITS[A]])), (end, dict(public_stratagem_use_records=[])),
                            (ledger, dict(command_points=False)), (ledger["transactions"][0], dict(amount=2)),
                            (ledger["transactions"][-1], dict(amount=1)), (events[2], dict(event_id=events[1]["event_id"]))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                use.verify(self.saved)
        events.append(dict(events[0], event_id="extra"))
        with self.assertRaises(SystemExit):
            use.verify(self.saved)

    def test_reject_wrong_continuation_turn_or_board(self):
        _, end, events = self.views[A]
        started, asked, notice, fire, continued = (e["payload"] for e in events[4:])
        rows = end["battlefield_view"]["authoritative"]["models_by_id"]
        for obj, change in ((started, dict(target_unit_ids=[UNITS[A]])), (started, dict(parent_phase="shooting")),
                            (asked, dict(request_id=B + "-declare")), (notice, dict(selected_shooting_type="snap")),
                            (fire, dict(shooting_unit_instance_id=UNITS[A])), (continued, dict(next_request_id="other")),
                            (events[-1], dict(event_type="reaction_parent_resumed")), (end, dict(active_player_id=B)),
                            (end, dict(current_battle_phase="shooting")), (end["pending_decision"], dict(actor_id=A)),
                            (end["public_victory_point_ledgers"][1], dict(victory_points=1)),
                            (rows[SCOUTS[B][0]], dict(state="removed")), (rows["reserve-0"], dict(state="placed"))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                use.verify(self.saved)

    def test_only_snap_for_this_source_and_shooter(self):
        _, view, events = self.views[B]
        source = events[4]["payload"]["source_context"]
        origin = dict(source_decision_request_id=B + "-offer", source_decision_result_id=B + "-result")
        p = view["pending_proposal"]
        candidate = p["target_candidates"][0]
        use.declaration(view, source, origin)
        for obj, change in ((p, dict(active_player_id=A)), (p, dict(source_decision_result_id="different")),
                            (p, dict(selected_shooting_type="normal")), (candidate, dict(shooting_types=["normal"])),
                            (candidate, dict(is_legal=False, shooting_types=[], violation_code="out_of_range")),
                            (candidate, dict(target_unit_instance_id=UNITS[B])), (candidate, dict(observer_model_id="another")),
                            (p["available_weapons"][1], dict(weapon_instance_id="copy-0"))):
            with self.subTest(keys=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                with patch.dict(view["pending_decision"]["payload"], proposal_request=deepcopy(p)):
                    use.declaration(view, source, origin)


def settled(face):
    unit = UNITS[A]
    spec = dict(expression=dict(quantity=1, sides=6, modifier=0), reason="Advance roll for " + unit,
                roll_type="advance_roll", actor_id=unit, reroll_forbidden_rule_ids=[])
    issued = dict(request_id="advance-issued", game_id=GAME, battle_round=1, player_id=A, unit_instance_id=unit,
                  spec=spec, roll_modifiers=[], reroll_permission=None)
    die = dict(roll_id="die", spec=deepcopy(spec), source="rng", values=[face], total=face)
    state = dict(original_result=die, current_values=[face], current_total=face, rerolls=[], result_override=None)
    raw = dict(roll_id="die", roll_type="advance_roll", component_values=[face], value=face, result_override=None)
    trace = dict(unmodified=raw, modifiers=[], applied_modifier_ids=[], intrinsic_offset=0,
                 modified_value=face, unbounded_value=face, final_value=face)
    return dict(request=issued, roll_state=state, value=face, modified_roll=trace)


def opportunity(face):
    # Reuse the same squad's Command Re-roll pass with a synthetic Advance trigger.
    armour = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p5_snap_armour494.py"))))
    view = prior.fixture(A)[0]
    view.update(game_id=GAME, battlefield_view=board(False), pending_proposal=None)
    request = view["pending_decision"]
    request.update(request_id="reroll", actor_id=A, decision_type="use_stratagem", is_parameterized=False)
    die = settled(face)["roll_state"]["original_result"]
    armour.offer(A, view, [dict(event_id="rolled", payload=die), {}, None], face)
    text = json.dumps(request).replace(armour.ROLL, "advance_roll").replace('"shooting"', '"movement"')
    request = json.loads(text.replace("synthetic save", "Advance roll for " + UNITS[A]))
    request["options"][0]["payload"]["catalog_record"]["definition"]["eligible_roll_types"].append("advance_roll")
    view["pending_decision"] = request
    return view


class SetupTests(unittest.TestCase):
    def replies(self, *, face=None, decline=False):
        replies = []
        for n, (actor, kind, option) in enumerate(use.STEPS):
            if face is not None and option == "normal_move":
                option = "advance"
            key = f"request-{n}"
            who = dict(request_id=key, actor_id=actor, decision_type=kind)
            request = dict(who, schema_version="decision-request-view-v6-viewer-identities",
                           is_parameterized=option is None, options=[dict(option_id=option or use.ow.SUBMIT)])
            if option == "advance":
                request["options"][0]["payload"] = dict(movement_mode="advance", movement_phase_action="advance",
                                                       unit_instance_id=UNITS[A])
            p = None
            if kind == "submit_deployment_placement":
                p = dict(who, game_id=GAME, player_id=actor, unit_instance_id=UNITS[actor],
                         proposal_kind="deployment_placement", model_instance_ids=SCOUTS[actor],
                         ruleset_descriptor_hash="b" * 64, setup_step="deploy_armies", placement_kind="ground", context={})
            elif kind == use.MOVE:
                ctx = dict(movement_mode="normal", source_selected_option_id="normal_move",
                           selected_movement_action_grant_hook_ids=[], selected_movement_action_grants=[])
                p = dict(who, **TURN, unit_instance_id=UNITS[A], movement_phase_action="normal_move",
                         proposal_kind="normal_move", context=ctx, source_decision_request_id=f"request-{n - 1}",
                         source_decision_result_id="chosen", spatial_context_hash="a" * 64)
                if face is not None:
                    ctx.update(movement_mode="advance", source_selected_option_id="advance", advance_roll=settled(face))
                    p.update(movement_phase_action="advance", proposal_kind="advance")
                    if decline:
                        replies.append((70 + len(replies), opportunity(face)))
            if p is not None:
                request["payload"] = dict(proposal_request=p)
            view = dict(game_id=GAME, viewer_player_id=actor, pending_decision=request, pending_proposal=p, battle_round=1,
                        current_battle_phase="movement", active_player_id=A, battlefield_view=board(False))
            replies.append(((70 if actor == A else 19) + len(replies), view))
        return replies

    def run_setup(self, replies, *, advance=False):
        with (
            patch.object(use.secrets, "token_hex", side_effect=["a" * 32, "d" * 64]),
            patch.object(use.core, "request", return_value=metadata(ADMIN, 0, "created")) as create,
            patch.object(use.core, "projection", side_effect=replies),
            patch.object(use.ow, "command") as send,
        ):
            self.sent = send
            self.assertEqual(use.start(advance=advance), SESSION)
        create.assert_called_once()
        self.assertEqual(create.call_args.args[2]["config"]["private_rng_seed"], "d" * 64)
        self.assertEqual(send.call_count, len(replies) + 1)
        self.assertEqual(send.call_args_list[0].args, (SESSION, ADMIN, 0, dict(submission_kind="start_session")))
        for sent, (revision, view) in zip(send.call_args_list[1:], replies, strict=True):
            request = view["pending_decision"]
            actor = request["actor_id"]
            self.assertEqual(sent.kwargs, dict(prefix="p5owuse494-"))
            self.assertEqual(sent.args[:3], (SESSION, actor, revision))
            self.assertEqual(sent.args[4], request["request_id"])
            if request["decision_type"] == use.MOVE:
                body = sent.args[3]["payload"]
                action = "advance" if advance else "normal_move"
                self.assertEqual(set(body), {"proposal_request_id", "movement_phase_action", "movement_mode",
                                             "proposal_kind", "unit_instance_id", "witness"})
                self.assertEqual(body["proposal_request_id"], request["request_id"])
                self.assertEqual(body["unit_instance_id"], UNITS[A])
                self.assertEqual(body["proposal_kind"], action)
                self.assertEqual(body["movement_phase_action"], action)
                self.assertEqual(body["movement_mode"], "advance" if advance else "normal")
                paths = body["witness"]["model_paths"]
                self.assertEqual({path["model_id"] for path in paths}, set(SCOUTS[A]))
                self.assertEqual(len(paths), 5)
                for path in paths:
                    start, finish = path["poses"]
                    self.assertEqual(start["position"]["y"] - finish["position"]["y"], 4)
                    self.assertEqual(start["position"]["x"], finish["position"]["x"])
            elif request["decision_type"] == "use_stratagem":
                self.assertEqual(sent.args[3], dict(submission_kind="finite_option", option_id="decline_stratagem_window"))
            elif request["is_parameterized"]:
                placements = sent.args[3]["payload"]["model_placements"]
                self.assertEqual(len(placements), 5)
                self.assertEqual(placements[0]["pose"]["position"], dict(x=1, y=43 if actor == A else 17, z=0))
            else:
                self.assertEqual(sent.args[3]["option_id"], request["options"][0]["option_id"])

    def test_close_deployments_and_five_direct_paths_stop_at_reaction(self):
        self.run_setup(self.replies())
        self.assertEqual(self.sent.call_count, 20)

    def test_advance_uses_only_original_die_and_optional_free_pass(self):
        for face in range(1, 7):
            for decline in (False, True):
                with self.subTest(face=face, decline=decline):
                    self.run_setup(self.replies(face=face, decline=decline), advance=True)
                    self.assertEqual(self.sent.call_count, 21 if decline else 20)

    def test_reject_unknown_window_and_malformed_pass_before_answering(self):
        replies = self.replies(face=3, decline=True)
        index, = (i for i, (_, v) in enumerate(replies) if v["pending_decision"]["decision_type"] == "use_stratagem")
        request = replies[index][1]["pending_decision"]
        window = request["payload"]["opportunity_window"]
        option = request["options"][1]["payload"]["opportunity_submission"]
        for obj, change in ((request, dict(actor_id=B)), (request, dict(decision_type="reroll_dice")),
                            (window, dict(default_action_id=request["options"][0]["option_id"])),
                            (window, dict(anchor_event_ids=["different"])),
                            (window["timing_window"]["descriptor"], dict(source_step="hit_roll")),
                            (option["action"], dict(cost=[dict(resource="cp", amount=1)]))):
            with self.subTest(keys=list(change)), patch.dict(obj, change):
                with self.assertRaises(SystemExit):
                    self.run_setup(replies, advance=True)
                self.assertEqual(self.sent.call_count, index + 1)

    def test_reject_stale_advance_or_unsettled_die_before_movement(self):
        replies = self.replies(face=4, decline=True)
        index, = (i for i, (_, v) in enumerate(replies) if v["pending_decision"]["decision_type"] == use.MOVE)
        p = replies[index][1]["pending_proposal"]
        roll = p["context"]["advance_roll"]
        for obj, change in ((p, dict(source_decision_request_id="reroll")), (p, dict(proposal_kind="normal_move")),
                            (p["context"], dict(advance_roll=settled(5))), (p["context"], dict(movement_mode="normal")),
                            (roll, dict(value=True)), (roll["request"], dict(player_id=B)),
                            (roll["roll_state"], dict(rerolls=[{}])), (roll["modified_roll"], dict(final_value=6))):
            with self.subTest(keys=list(change)), patch.dict(obj, change):
                with self.assertRaises(SystemExit):
                    self.run_setup(replies, advance=True)
                self.assertEqual(self.sent.call_count, index + 1)
        for face in (0, 7, True):
            with self.subTest(face=face), self.assertRaises(SystemExit):
                self.run_setup(self.replies(face=face), advance=True)


if __name__ == "__main__":
    unittest.main()
