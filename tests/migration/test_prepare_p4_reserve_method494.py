"""Synthetic 49.4.0 Ingress checks. No live credentials, sessions or network."""

import importlib.util
import json
import unittest
from copy import deepcopy
from pathlib import Path
from unittest.mock import patch
from urllib.parse import urlencode

spec = importlib.util.spec_from_file_location("prepare_p4_reserve_method494",
                                             Path(__file__).with_name("prepare_p4_reserve_method494.py"))
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)
A, B, ADMIN = check.A, check.B, check.core.ADMIN
GAME = "dual494-" + "a" * 32
SQUAD_GAME = "squad494-" + "a" * 32
SESSION = "session-" + GAME
TURN = dict(game_id=GAME, battle_round=2, phase="movement", active_player_id=A)
UNIT = "army-alpha:strategic-reserve-unit"
KINDS = ["deep_strike", "strategic_reserves"]
MEMBERS = [f"{UNIT}:{i}" for i in range(3)]
SQUAD_MEMBERS = [f"{UNIT}:{i}" for i in range(5)]
PROPOSAL = "strategic_reserves_placement"
PLACEMENT = "submit_placement_proposal"
SCHEMA = "proposal-payload.schema.json#/$defs/generic_placement"
SUBMIT = "submit_parameterized_payload"
REQUEST = "decision-request-view-v6-viewer-identities"
REVISIONS = {A: 163, B: 127}


def board(reserve_count=3):
    rows = {}
    for actor, unit, count, kind in ((A, "army-alpha:scout-redeploy-unit", 5, None),
                                     (A, UNIT, reserve_count, "strategic_reserves"),
                                     (A, "army-alpha:deep-strike-unit", 3, "deep_strike"),
                                     (B, "army-beta:deep-strike-unit", 3, "deep_strike")):
        for i in range(count):
            key = f"{unit}:{i}"
            pose = None if kind else dict(position=dict(x_inches=2, y_inches=50 + i, z_inches=0), facing_degrees=0)
            rows[key] = dict(entity_kind="model", model_instance_id=key, owner_player_id=actor,
                             unit_instance_id=unit, rules_unit_instance_id=unit, pose=pose,
                             state="reserves" if kind else "placed", geometry=dict(support_shape=dict(kind="circle")),
                             state_context=dict(reserve_kind=kind, transport_unit_instance_id=None))
    return dict(authoritative=dict(models_by_id=rows))


def fixture(viewer, *, squad=False):
    game = SQUAD_GAME if squad else GAME
    turn = dict(TURN, game_id=game)
    members = SQUAD_MEMBERS if squad else MEMBERS
    kinds = ["strategic_reserves"] if squad else KINDS
    action = dict(unit_instance_id=UNIT, movement_phase_action="ingress", unit_location="strategic_reserves",
                  reserve_kind="strategic_reserves", reserve_origin="declare_battle_formations")
    before = dict(actor_id=A, request_id=viewer + "-action", decision_type="select_movement_action")
    options = [dict(option_id="remain_stationary", label="Remain Stationary", payload={}),
               dict(option_id="ingress", label="Ingress", payload=action)]
    source = dict(turn, unit_instance_id=UNIT, source_rule_id="gw-11e-core-rules:movement-phase:move-units-step")
    movement = dict(before, is_parameterized=False, schema_version=REQUEST, payload=source, options=options)
    start = dict(game_id=game, active_player_id=A, battle_round=2, current_battle_phase="movement", stage="battle",
                 current_setup_step=None, viewer_role="player", viewer_player_id=viewer, pending_decision=movement,
                 nested_interaction_requests=[], projection_state_hash="b" * 64, battlefield_view=board(len(members)),
                 pending_proposal=None, public_stratagem_use_records=[],
                 public_command_point_ledgers=[dict(player_id=p, command_points=3) for p in (A, B)],
                 public_victory_point_ledgers=[dict(player_id=p, victory_points=0) for p in (A, B)])
    reserve = dict(player_id=A, unit_instance_id=UNIT, reserve_kind="strategic_reserves", status="in_reserves",
                   reserve_origin="declare_battle_formations", declared_during_step="declare_battle_formations",
                   source_rule_ids=["strategic_reserves"], required_arrival_placement_kind=None,
                   required_arrival_battle_round=None, required_arrival_phase=None, required_arrival_source_rule_id=None,
                   arrived_battle_round=None, arrived_phase=None, embarked_unit_instance_ids=[], large_model_exception_used=False)
    context = dict(step="move_units", model_instance_ids=members.copy(), component_unit_instance_ids=[UNIT],
                   reserve_state=reserve)
    who = dict(actor_id=A, request_id=viewer + "-place", decision_type=PLACEMENT)
    identity = dict(source_decision_request_id=before["request_id"], source_decision_result_id=viewer + "-result",
                    spatial_context_hash="e" * 64, placement_kinds=kinds.copy(), proposal_kind=PROPOSAL)
    proposal = dict(who, **identity, game_id=game, phase="movement", battle_round=2, unit_instance_id=UNIT,
                    movement_phase_action=None, context=context)
    fields = dict(interaction_kind="multi_model_placement", required_inputs=["model_poses"])
    variant = dict(fields, proposal_schema_ref=SCHEMA, variant_id=PROPOSAL)
    limits = dict(candidate_option_ids=[SUBMIT], placement_kinds=kinds.copy(), entity_kinds=["unit", "model"],
                  exact_model_count=None, minimum_selections=None, maximum_selections=None, must_preserve_coherency=True,
                  submission_schema_ref="parameterized-submission.schema.json", proposal_schema_ref=SCHEMA)
    ui = dict(fields, schema_version="interaction-descriptor-v2-variants", constraints=limits, selected_entity_ids=[UNIT],
              proposal_kind=PROPOSAL, submission_kind="parameterized", submission_variants=[deepcopy(variant)])
    option = dict(option_id=SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    request = dict(who, schema_version=REQUEST, is_parameterized=True, interaction=ui, options=[option],
                   payload=dict(proposal_request=deepcopy(proposal)))
    end = dict(deepcopy(start), pending_proposal=proposal, pending_decision=request, projection_state_hash="d" * 64)
    result = dict(before, selected_option_id="ingress", result_id=viewer + "-result", payload=action)
    record = dict(record_id=viewer + "-record", request=check.ow.decision(movement), result=result)
    selected = dict(turn, step="move_units", unit_instance_id=UNIT, request_id=before["request_id"],
                    result_id=result["result_id"], selected_move_type="ingress", phase_body_status="reinforcement_unit_selected")
    placed = dict(turn, step="move_units", unit_instance_id=UNIT, request_id=who["request_id"], **identity,
                  phase_body_status="placement_proposal_required")
    bodies = [("decision_recorded", record), ("reinforcement_unit_selected", selected),
              ("decision_requested", check.ow.decision(request)), ("placement_proposal_requested", placed)]
    events = [dict(event_id=f"{viewer}-event-{n}", sequence_number=REVISIONS[viewer] + n,
                   event_type=kind, payload=deepcopy(payload)) for n, (kind, payload) in enumerate(bodies, 1)]
    return start, end, events


def metadata(actor, revision, view=None, *, game=GAME):
    meta = dict(schema_version="session-metadata-v47-contract", session_id="session-" + game, game_id=game,
                server_contract_version="49.4.0", engine_build_id=check.ow.BUILD, session_revision=revision,
                projection_state_hash="b" * 64, session_state="created" if actor == ADMIN else "active",
                visibility=dict(role=ADMIN if actor == ADMIN else "player", player_id=None if actor == ADMIN else actor),
                event_cursor=f"{actor}-{revision}")
    if view:
        request = view["pending_decision"]
        meta["projection_state_hash"] = view["projection_state_hash"]
        meta["lifecycle_status"] = dict(stage=view["stage"], status_kind="waiting_for_decision", actor_id=request["actor_id"],
                                        decision_type=request["decision_type"], pending_request_id=request["request_id"])
    return meta


class ReserveMethodTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch.object(check.os, "environ", {check.VARIABLE: SESSION}))
        self.enterContext(patch.object(check.http.client, "HTTPConnection", side_effect=AssertionError("unexpected HTTP")))
        self.start = self.enterContext(patch.object(check, "start"))
        self.commands = self.enterContext(patch.object(check.ow, "command", side_effect=self.command))
        self.projections = self.enterContext(patch.object(check.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(check.core, "request", side_effect=self.read))
        self.configure(check.DUAL)

    def configure(self, mode):
        self.game = SQUAD_GAME if mode == check.SQUAD else GAME
        self.session = self.start.return_value = "session-" + self.game
        self.views = {p: fixture(p, squad=mode == check.SQUAD) for p in (A, B)}
        self.index = 0
        self.verifying = False
        self.delta_changes = {}
        self.saved = json.loads(json.dumps(check.prepare(mode)))
        self.commands.assert_called_once()
        self.assertEqual(self.commands.call_args.kwargs["prefix"], mode.prefix)
        self.commands.reset_mock()
        self.projections.reset_mock()
        self.reads.reset_mock()
        self.verifying = True

    def command(self, session, actor, revision, submission, key, *, prefix):
        self.assertFalse(self.verifying)
        self.assertEqual((session, actor, revision, key), (self.session, A, REVISIONS[A], A + "-action"))
        self.assertEqual(submission, dict(submission_kind="finite_option", option_id="ingress"))
        self.index = 1

    def projection(self, session, actor):
        self.assertEqual(session, self.session)
        return REVISIONS[actor] + 4 * self.index, self.views[actor][self.index]

    def read(self, actor, path):
        revision, view = self.projection(self.session, actor)
        meta = metadata(actor, revision, view, game=self.game)
        if path == f"/sessions/{self.session}":
            return meta
        previous = revision if self.verifying else REVISIONS[actor]
        cursor = f"{actor}-{previous}"
        self.assertEqual(path, f"/sessions/{self.session}/events?" + urlencode(dict(cursor=cursor, limit=4)))
        page = dict(schema_version="event-delta-v6-viewer-identities", game_id=self.game, session_id=self.session,
                    supplied_cursor=cursor, next_cursor=meta["event_cursor"], visibility_role="player",
                    projection_state_hash=view["projection_state_hash"], from_revision=previous, to_revision=revision,
                    command_id=None, has_more=False, resync_required=False, resync_reason=None,
                    events=[] if self.verifying else self.views[actor][2])
        if actor == B:
            page.update(self.delta_changes)
        return page

    def test_independent_unchanged_histories_with_no_new_command(self):
        check.verify(self.saved)
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.assertEqual([c.args[1] for c in self.projections.call_args_list], [A, B])
        self.commands.assert_not_called()
        for key in ("private_rng_seed", "options", "models_by_id", "proposal_request"):
            self.assertNotIn(key, json.dumps(self.saved))

    def test_squad_stops_after_uncommitted_ingress_and_checks_both_offers(self):
        self.configure(check.SQUAD)
        self.start.assert_called_with(check.SQUAD)
        self.assertEqual(self.saved["session_id"], "session-" + SQUAD_GAME)
        self.assertEqual(set(self.saved["baseline"]), {A, B})
        for viewer in (A, B):
            start, end, events = self.views[viewer]
            rows = start["battlefield_view"]["authoritative"]["models_by_id"]
            self.assertEqual(sum(row["state"] == "placed" for row in rows.values()), 5)
            self.assertEqual(sum(row["state"] == "reserves" for row in rows.values()), 11)
            self.assertEqual(self.saved["baseline"][viewer]["request"], end["pending_decision"]["request_id"])
            self.assertEqual(events[-1]["payload"]["placement_kinds"], ["strategic_reserves"])

    def test_squad_requires_five_unplaced_circles_and_plain_ingress_before_command(self):
        self.configure(check.SQUAD)
        self.verifying = False
        self.index = 0
        view = self.views[B][0]
        rows = view["battlefield_view"]["authoritative"]["models_by_id"]
        fifth = rows[SQUAD_MEMBERS[-1]]
        ingress = view["pending_decision"]["options"][1]
        for target, change in ((fifth["geometry"]["support_shape"], dict(kind="ellipse")),
                               (fifth, dict(state="placed", pose={})), (fifth, dict(unit_instance_id="wrong")),
                               (ingress["payload"], dict(ingress_placement_kind="strategic_reserves")),
                               (ingress, dict(option_id="ingress:strategic_reserves"))):
            with self.subTest(change=change), patch.dict(target, change), self.assertRaises(SystemExit):
                check.prepare(check.SQUAD)
        self.commands.assert_not_called()

    def test_squad_rejects_other_methods_changed_members_or_bound_ingress(self):
        self.configure(check.SQUAD)
        self.verifying = False
        _, end, events = self.views[B]
        proposal = end["pending_proposal"]
        request = end["pending_decision"]
        limits = request["interaction"]["constraints"]
        for target, change in ((proposal, dict(placement_kinds=KINDS)), (proposal, dict(placement_kinds=["deep_strike"])),
                               (proposal["context"], dict(model_instance_ids=MEMBERS)),
                               (proposal["context"], dict(model_instance_ids=SQUAD_MEMBERS[::-1])),
                               (proposal["context"], dict(ingress_placement_kind="strategic_reserves")),
                               (limits, dict(placement_kinds=KINDS)), (limits, dict(exact_model_count=5)),
                               (events[3]["payload"], dict(placement_kinds=KINDS))):
            self.index = 0
            with self.subTest(change=change), patch.dict(target, change), patch.dict(
                    request["payload"], proposal_request=deepcopy(proposal)), self.assertRaises(SystemExit):
                check.prepare(check.SQUAD)

    def test_no_command_if_either_ingress_is_already_bound_or_wrong(self):
        self.verifying = False
        self.index = 0
        request = self.views[B][0]["pending_decision"]
        ingress = request["options"][1]
        for target, change in ((request["payload"], dict(unit_instance_id="wrong")),
                               (ingress, dict(option_id="ingress:deep_strike")),
                               (ingress["payload"], dict(ingress_placement_kind="deep_strike")),
                               (ingress["payload"], dict(reserve_kind="deep_strike"))):
            with self.subTest(change=change), patch.dict(target, change), self.assertRaises(SystemExit):
                check.prepare()
        self.commands.assert_not_called()

    def test_unrelated_actions_events_or_replaced_placements_fail_preparation(self):
        self.verifying = False
        events = self.views[B][2]
        record, selected, asked, placed = (e["payload"] for e in events)
        for target, change in ((record["result"], dict(selected_option_id="remain_stationary")),
                               (record["request"], dict(actor_id=B)), (selected, dict(result_id=A + "-result")),
                               (selected, dict(ingress_placement_kind="strategic_reserves")),
                               (asked, dict(request_id=A + "-place")), (placed, dict(placement_kinds=KINDS[::-1])),
                               (placed, dict(spatial_context_hash="a" * 64)), (events[2], dict(event_id=events[1]["event_id"])),
                               (events[3], dict(sequence_number=4)), (events[3], dict(event_type="decision_recorded"))):
            self.index = 0
            with self.subTest(change=change), patch.dict(target, change), self.assertRaises(SystemExit):
                check.prepare()

    def test_new_events_incomplete_delta_or_wrong_player_cursor(self):
        for change in (dict(events=[self.views[B][2][0]]), dict(command_id="other"), dict(has_more=True),
                       dict(resync_required=True), dict(resync_reason="expired"), dict(next_cursor="other"),
                       dict(supplied_cursor=self.saved["baseline"][A]["cursor"]), dict(projection_state_hash="e" * 64),
                       dict(from_revision=0), dict(to_revision=1), dict(visibility_role="administrator")):
            with self.subTest(change=change), patch.dict(self.delta_changes, change), self.assertRaises(SystemExit):
                check.verify(self.saved)
        self.commands.assert_not_called()

    def test_foreign_session_build_or_receipt_rejected_before_reads(self):
        rows = self.saved["baseline"]
        for change in (dict(session_id="session-dual494-" + "f" * 32), dict(session_id="session-p5ow494-" + "a" * 32),
                       dict(build=check.core.BUILD), dict(version="49.3.0"), dict(baseline={A: rows[B], B: rows[A]}),
                       dict(baseline={A: rows[A]}), dict(baseline={A: rows[A], B: dict(rows[B], revision=True)}),
                       dict(baseline={A: rows[A], B: dict(rows[B], cursor=" ")}), dict(extra="unexpected")):
            with self.subTest(keys=list(change)), self.assertRaises(SystemExit):
                check.verify(dict(self.saved, **change))
        self.reads.assert_not_called()
        self.projections.assert_not_called()
        self.commands.assert_not_called()

    def test_changed_revision_hash_offer_points_or_model(self):
        row = self.saved["baseline"][A]
        view = self.views[B][1]
        rows = view["battlefield_view"]["authoritative"]["models_by_id"]
        for target, change in ((row, dict(revision=row["revision"] + 1)), (row, dict(cursor="other")),
                               (view, dict(projection_state_hash="e" * 64)), (view, dict(viewer_player_id=A)),
                               (view, dict(battle_round=3)), (view, dict(active_player_id=B)),
                               (view["pending_decision"], dict(actor_id=B)),
                               (view["public_command_point_ledgers"][0], dict(command_points=1)),
                               (rows["army-alpha:scout-redeploy-unit:1"]["pose"], dict(facing_degrees=10)),
                               (rows[MEMBERS[0]], dict(pose={})), (rows[MEMBERS[1]], dict(owner_player_id=B)),
                               (rows[MEMBERS[2]]["state_context"], dict(transport_unit_instance_id="transport"))):
            with self.subTest(change=change), patch.dict(target, change), self.assertRaises(SystemExit):
                check.verify(self.saved)
        self.commands.assert_not_called()

    def test_mixed_methods_duplicate_models_or_committed_method(self):
        view = self.views[A][1]
        proposal, payload = view["pending_proposal"], view["pending_decision"]["payload"]
        ctx = proposal["context"]
        for target, change in ((proposal, dict(placement_kinds=KINDS[:1])), (proposal, dict(placement_kinds=KINDS[::-1])),
                               (proposal, dict(proposal_kind="deep_strike_placement")),
                               (ctx, dict(model_instance_ids=[MEMBERS[0]] * 3)), (ctx, dict(ingress_placement_kind=None)),
                               (ctx["reserve_state"], dict(required_arrival_placement_kind="deep_strike")),
                               (ctx["reserve_state"], dict(reserve_kind="deep_strike")),
                               (ctx["reserve_state"], dict(large_model_exception_used=True))):
            with self.subTest(change=change), patch.dict(target, change), patch.dict(
                    payload, proposal_request=deepcopy(proposal)), self.assertRaises(SystemExit):
                check.offer(view, MEMBERS)
        with patch.dict(payload["proposal_request"], source_decision_request_id="other"), self.assertRaises(SystemExit):
            check.offer(view, MEMBERS)

    def test_wrong_descriptor_or_option(self):
        view = self.views[B][1]
        request = view["pending_decision"]
        ui = request["interaction"]
        limits, variant = ui["constraints"], ui["submission_variants"][0]
        for target, change in ((request["options"][0], dict(option_id="other")), (ui, dict(selected_entity_ids=[])),
                               (ui, dict(submission_variants=[variant, variant])), (variant, dict(variant_id="other")),
                               (variant, dict(proposal_schema_ref="other")), (limits, dict(exact_model_count=3)),
                               (limits, dict(placement_kinds=KINDS[:1])), (limits, dict(must_preserve_coherency=False))):
            with self.subTest(change=change), patch.dict(target, change), self.assertRaises(SystemExit):
                check.offer(view, MEMBERS)


class SetupTests(unittest.TestCase):
    def test_squad_retains_scout_infantry_and_copies_deep_strike_to_b(self):
        with patch.object(check.secrets, "token_hex", side_effect=["e" * 32, "b" * 64, "a" * 32]) as random:
            config = check.creation_payload(check.SQUAD)["config"]
        self.assertEqual([call.args[0] for call in random.call_args_list], [16, 32, 16])
        self.assertEqual((config["game_id"], config["private_rng_seed"]), (SQUAD_GAME, "b" * 64))
        a, b = config["army_muster_requests"]
        scouts, reserve, deep = a["unit_selections"]
        self.assertEqual(a["army_id"] + ":" + reserve["unit_selection_id"], UNIT)
        self.assertEqual(reserve, dict(scouts, unit_selection_id="strategic-reserve-unit"))
        self.assertEqual(reserve["datasheet_id"], "core-intercessor-like-infantry")
        self.assertEqual(reserve["model_profile_selections"][0]["model_count"], 5)
        self.assertEqual(b["unit_selections"], [deep])
        self.assertIsNot(b["unit_selections"][0], deep)

    def test_setup_commands_use_the_issued_actor_and_stop_at_unit_selection(self):
        for mode, game in ((check.DUAL, GAME), (check.SQUAD, SQUAD_GAME)):
            with self.subTest(mode=mode.prefix):
                self.check_setup(mode, game)

    def check_setup(self, mode, game):
        session = "session-" + game
        scouts = "army-alpha:scout-redeploy-unit"
        steps = [(A, "select_secondary_missions", check.core.FIXED),
                 (B, "select_secondary_missions", check.core.FIXED),
                 (A, "select_reserve_declaration", "declare_strategic_reserves:" + UNIT),
                 (A, "select_reserve_declaration", "declare_deep_strike:army-alpha:deep-strike-unit"),
                 (B, "select_reserve_declaration", "declare_deep_strike:army-beta:deep-strike-unit"),
                 (A, "select_deployment_unit", "deploy:" + scouts),
                 (A, "submit_deployment_placement", None),
                 (A, "select_movement_unit", scouts),
                 (A, "select_movement_action", "remain_stationary"),
                 (B, "select_movement_unit", "army-beta:deep-strike-unit"),
                 (B, "select_movement_action", "remain_stationary"),
                 (A, "select_movement_unit", UNIT)]
        replies, metadata_reads = [], [metadata(ADMIN, 0, game=game)]
        for index, (actor, kind, option) in enumerate(steps):
            key, revision = f"{actor}-request-{index}", (50 if actor == A else 10) + 2 * index
            choice = dict(option_id=option, payload=dict(unit_instance_id=option, unit_location="strategic_reserves"))
            request = dict(request_id=key, decision_type=kind, actor_id=actor, schema_version=REQUEST,
                           is_parameterized=option is None, options=[choice])
            proposal = None
            if option is None:
                proposal = dict(game_id=game, request_id=key, proposal_kind="deployment_placement",
                                player_id=A, unit_instance_id=scouts, model_instance_ids=[f"scout-{i}" for i in range(5)],
                                ruleset_descriptor_hash="e" * 64, setup_step="deploy_armies", placement_kind="deployment",
                                context={})
                request["payload"] = dict(proposal_request=deepcopy(proposal))
            view = dict(viewer_role="player", viewer_player_id=actor, game_id=game, stage="setup",
                        projection_state_hash="c" * 64, pending_decision=request, pending_proposal=proposal)
            if kind.startswith("select_movement_"):
                view.update(stage="battle", active_player_id=actor, current_battle_phase="movement",
                            battle_round=2 if option == UNIT else 1)
            replies.append((actor, revision, view, request))
            metadata_reads.append(metadata(actor, revision, view, game=game))
        with (
            patch.object(check.secrets, "token_hex", side_effect=["e" * 32, "b" * 64, "a" * 32]),
            patch.object(check.core, "request", side_effect=metadata_reads),
            patch.object(check.old, "current", side_effect=replies),
            patch.object(check.ow, "command") as send,
        ):
            self.assertEqual(check.start(mode), session)
        self.assertEqual(send.call_args_list[0].args, (session, ADMIN, 0, dict(submission_kind="start_session")))
        self.assertTrue(all(sent.kwargs["prefix"] == mode.prefix for sent in send.call_args_list))
        for sent, (actor, revision, _, request) in zip(send.call_args_list[1:], replies, strict=True):
            self.assertEqual(sent.args[:3], (session, actor, revision))
            self.assertEqual(sent.args[4], request["request_id"])
            if request["is_parameterized"]:
                self.assertEqual(sent.args[3]["payload"]["proposal_kind"], "deployment_placement")
            else:
                self.assertEqual(sent.args[3], dict(submission_kind="finite_option",
                                                    option_id=request["options"][0]["option_id"]))

    def test_checked_fixture_and_fresh_seed(self):
        with patch.object(check.secrets, "token_hex", side_effect=["e" * 32, "b" * 64, "a" * 32,
                                                                  "d" * 32, "c" * 64, "f" * 32]) as random:
            first, second = check.creation_payload()["config"], check.creation_payload()["config"]
        self.assertEqual([c.args[0] for c in random.call_args_list], [16, 32, 16] * 2)
        self.assertEqual((first["game_id"], second["game_id"]), (GAME, "dual494-" + "f" * 32))
        self.assertEqual((first["private_rng_seed"], second["private_rng_seed"]), ("b" * 64, "c" * 64))
        a, b = first["army_muster_requests"]
        reserve = a["unit_selections"][1]
        self.assertEqual(a["army_id"] + ":" + reserve["unit_selection_id"], UNIT)
        self.assertEqual(reserve["datasheet_id"], "core-deep-strike-unit")
        self.assertEqual(b["unit_selections"], [a["unit_selections"][2]])

    def test_rng_or_creation_failure_prevents_start(self):
        with patch.object(check.secrets, "token_hex", side_effect=OSError), \
                patch.object(check.core, "request") as network, self.assertRaises(OSError):
            check.start()
        network.assert_not_called()
        bad = dict(metadata(ADMIN, 0), server_contract_version="49.3.0")
        with patch.object(check.secrets, "token_hex", side_effect=["e" * 32, "b" * 64, "a" * 32]), \
                patch.object(check.core, "request", return_value=bad) as create, \
                patch.object(check.ow, "command") as send, self.assertRaises(SystemExit):
            check.start()
        create.assert_called_once()
        send.assert_not_called()

    def test_only_an_exclusive_private_receipt_can_trigger_preparation(self):
        path = check.core.LOCAL / ("p4method494-" + "a" * 32 + ".json")
        tokens = {key: f"fake-{actor}" for actor, key in check.core.TOKENS.items()}
        with patch.object(check.os, "environ", tokens), patch.object(check, "prepare") as prepare:
            for invalid in (path.parent.parent / path.name, path.with_name("wrong.json"), Path(path.name)):
                with self.subTest(invalid=invalid.name), self.assertRaises(SystemExit):
                    check.main(["--prepare", str(invalid)])
            with patch.object(Path, "open", side_effect=FileExistsError) as opening, self.assertRaises(FileExistsError):
                check.main(["--prepare", str(path)])
            opening.assert_called_once_with("x", encoding="utf-8")
            prepare.assert_not_called()


if __name__ == "__main__":
    unittest.main()
