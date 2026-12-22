"""Offline synthetic route and public-history checks. HTTP transport is blocked."""

import io
import os
import runpy
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch

setup = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_rapid494.py"))))
check, reply = setup.observer, setup.reply
prior = SimpleNamespace(**runpy.run_path(str(check.helpers / "test_prepare_p4_match494.py")))
A, B = check.PLAYERS
ow, match, fresh, digest = check.ow, check.match, check.fresh, check.digest
GAME = "unreal-live-" + "a" * 32
SESSION = "session-" + GAME
TURN = dict(game_id=GAME, battle_round=2, active_player_id=B)
MOVE = dict(TURN, phase="movement")
UNIT = match.SCOUT[B]


def window(viewer, phase, trigger):
    key = viewer + "-" + trigger + "-" + phase
    descriptor = dict(descriptor_id="descriptor-" + key, source_rule_id="core-rules-lifecycle-timing",
                      source_step=phase, phase=phase, trigger_kind=trigger, metadata=None)
    return dict(timing_window=dict(TURN, phase=phase, window_id=key, trigger_event_id=None, descriptor=descriptor),
                resolution_order=["non_mission_rules", "mission_rules"] if trigger == "end_phase" else [])


def item(key, payload):
    return dict(option_id=key, label=key, payload=payload)


def recorded(req, option, payload=None):
    key = req["request_id"]
    result = dict(request_id=key, result_id="result-" + key, actor_id=req["actor_id"],
                  decision_type=req["decision_type"], selected_option_id=option["option_id"],
                  payload=option["payload"] if payload is None else payload)
    return dict(request=deepcopy(req), record_id="record-" + key, result=deepcopy(result))


def sequence(viewer, *, reversed_order=False):
    timing = window(viewer, "movement", "end_phase")["timing_window"]
    conflict = dict(game_id=GAME, player_ids=[A, B], active_player_id=B, sequence_exception_source_id=None,
                    conflict_id="conflict", timing_window=timing)
    participants = []
    for source in (check.RAPID, check.FIRE):
        key = viewer + "-" + source
        ctx = dict(MOVE, trigger_kind="end_phase", timing_window_id=key, player_id=A)
        if source == check.FIRE:
            ctx["trigger_payload"] = dict(timing_window_id=key, trigger_window="end_opponent_movement_phase")
        participants.append(dict(player_id=A, participant_id="opaque-" + source, source_rule_id=source,
                                 requirement="optional", origin="player", secret=False,
                                 payload=dict(catalog_record_id="catalog-" + source, context=ctx)))
    if reversed_order:
        participants.reverse()
    ids = [p["participant_id"] for p in participants]
    payload = dict(sequencing_model="select_next_participant", secret=False, eligible_tier=3,
                   sequencing_source_rule_id="gw-11e-core-sequencing:rules-sequencing",
                   previously_selected_participant_ids=[], sequencing_conflict=conflict, participants=participants)
    options = [item("next:" + key, dict(sequencing_conflict_id="conflict", deciding_player_id=A,
                    previously_selected_participant_ids=[], remaining_participant_ids=ids,
                    selected_participant_id=key, timing_window=timing)) for key in ids]
    return dict(actor_id=A, decision_type=check.ORDER, request_id="order-" + viewer, options=options, payload=payload)


def reaction(viewer, participant):
    fire = participant["source_rule_id"] == check.FIRE
    slug = "fire-overwatch" if fire else "rapid-ingress"
    ctx = participant["payload"]["context"]
    desc = dict(descriptor_id="core-fire-overwatch-end-opponent-movement" if fire else "core-rapid-ingress-end-movement",
                source_rule_id="core:" + slug, source_step=ow.STEP if fire else "move_units",
                phase="movement", trigger_kind="end_phase", metadata=ctx.get("trigger_payload"))
    timing = dict(MOVE, descriptor=desc, window_id=ctx["timing_window_id"], trigger_event_id=None)
    interrupt = dict(timing_window=timing, eligible_player_ids=[A], blocks_parent=True)
    parent = dict(parent_step=ow.STEP, parent_phase="movement", reaction_window=interrupt)
    identity = dict(request_id="request-" + viewer + "-" + slug, actor_id=A, decision_type=ow.REACTION)
    rule = dict(stratagem_id=slug, name="Fire Overwatch" if fire else "Rapid Ingress",
                source_id=participant["source_rule_id"], handler_id="core:" + slug, command_point_cost=1,
                timing=dict(phase="movement", trigger_kind="end_phase", timing_window_id=None), category="strategic_ploy",
                target_spec=dict(target_kind="friendly_unit", target_policy_id="reserves_unit", enumerable=False))
    catalog = dict(disabled=False, detachment_id=None, record_id="view-record-" + viewer + "-" + slug,
                   availability_kind="core", definition=rule)
    proposal = dict(identity, proposal_kind=ow.KIND, context=ctx, catalog_record=catalog,
                    target_binding=None, effect_selection=None)
    handler = dict(proposal_request=proposal, declinable=True)
    payload = dict(handler, handler_payload=deepcopy(handler), interrupts_parent=True, reaction_window=interrupt,
                   parent=dict(phase="movement", step=ow.STEP))
    submit = dict(option_id=ow.SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    request = dict(identity, options=[submit], payload=payload)
    answer = recorded(request, submit, check.DECLINE)
    close = dict(parent, decision_record=answer)
    decline = dict(MOVE, player_id=A, trigger_kind="end_phase", timing_window_id=ctx["timing_window_id"],
                   request_id=identity["request_id"], result_id=answer["result"]["result_id"], decision_type=ow.REACTION)
    return [("reaction_window_opened", dict(parent, request_id=identity["request_id"])),
            ("decision_requested", request), ("decision_recorded", answer),
            ("stratagem_window_declined", decline), ("reaction_window_resolved", close),
            ("reaction_parent_resumed", close)]


def fixture(viewer, final, *, until_order=False):
    ids, models, display = {}, {}, {}
    for unit, count in ((UNIT, 5), (match.SCOUT[A], 5), (match.VEHICLE, 1), (match.DEEP, 3)):
        reserve = unit == match.VEHICLE
        ids[unit] = [f"{unit}-{index}" for index in range(count)]
        for index, key in enumerate(ids[unit]):
            models[key] = dict(unit_instance_id=unit, model_instance_id=key, rules_unit_instance_id=unit,
                               owner_player_id=B if unit == UNIT else A, state="reserves" if reserve else "placed",
                               state_context=dict(reserve_kind="strategic_reserves" if reserve else None),
                               pose=None if reserve else dict(position=dict(x_inches=index)))
            wounds = 12 if reserve else 2
            display[key] = dict(unit_instance_id=unit, model_instance_id=key, visible_status="visible",
                                starting_wounds=wounds, wounds_remaining=wounds)
    unit = item(UNIT, dict(unit_instance_id=UNIT, component_unit_instance_ids=[UNIT],
                           model_instance_ids=ids[UNIT], unit_location="battlefield"))
    move = dict(MOVE, source_rule_id=match.first.RULE)
    selection = dict(actor_id=B, request_id="move-" + viewer, decision_type=fresh.UNIT, options=[unit], payload=move)
    ctx = dict(move, unit_instance_id=UNIT)
    hold = item(match.first.HOLD, dict(unit_instance_id=UNIT, movement_phase_action=match.first.HOLD,
                movement_inches=0, model_movements=[], witness=None))
    action = dict(actor_id=B, request_id="hold-" + viewer, decision_type=match.first.ACTION, options=[hold], payload=ctx)
    order = sequence(viewer)
    rapid, fire = order["payload"]["participants"]
    outer = window(viewer, "movement", "end_phase")
    rows = [
        ("decision_recorded", recorded(selection, unit)),
        ("movement_unit_selected", dict(ctx, unit_location="battlefield", request_id="move-" + viewer,
         result_id="result-move-" + viewer, phase_body_status="unit_selected")),
        ("decision_requested", action), ("decision_recorded", recorded(action, hold)),
        ("movement_activation_completed", dict(MOVE, **hold["payload"], request_id="hold-" + viewer,
         result_id="result-hold-" + viewer, phase_body_status="activation_complete")),
        ("move_units_completed", dict(MOVE, step="move_units", unarrived_reserve_count=0,
         phase_body_status="move_units_complete")),
        ("end_boundary_objective_control_determined", dict(MOVE, source_rule_id=check.opening.volley.CONTROL_SOURCE)),
        ("timing_window_opened", outer), ("decision_requested", order),
        ("turn_end_faction_rule_requested", dict(MOVE, request_id=order["request_id"],
                                                 decision_type=check.ORDER, actor_id=A)),
        ("decision_recorded", recorded(order, order["options"][1])), *reaction(viewer, fire),
        *reaction(viewer, rapid)[:6 if final else 2],
    ]
    if until_order:
        rows = rows[:10]
    elif final:
        shooting = dict(TURN, phase="shooting")
        choices = [item(UNIT, dict(unit_instance_id=UNIT)),
                   item(check.opening.COMPLETE, dict(shooting, skipped_unit_ids=[UNIT],
                        submission_kind=check.opening.COMPLETE, phase_body_status="shooting_phase_complete"))]
        start = window(viewer, "shooting", "start_phase")
        rows.extend([("timing_window_resolved", outer), ("battle_phase_completed", dict(TURN,
                     completed_phase="movement", next_phase="shooting", phase_body_status="move_units_complete")),
                     ("timing_window_opened", start), ("timing_window_resolved", start),
                     ("decision_requested", dict(actor_id=B, request_id="shoot-" + viewer,
                      decision_type=check.late.UNIT, payload=shooting, options=choices))])
    pending = dict(deepcopy(order if until_order else rows[-1][1]), schema_version="decision-request-view-v6-viewer-identities",
                   is_parameterized=not final and not until_order)
    if not final and not until_order:
        spec = dict(interaction_kind="entity_selection", required_inputs=["selected_entities"])
        limits = dict(minimum_selections=1, maximum_selections=1, entity_kinds=["target"],
                      proposal_schema_ref=ow.SCHEMA, candidate_option_ids=[ow.SUBMIT],
                      submission_schema_ref="parameterized-submission.schema.json")
        pending["interaction"] = dict(spec, schema_version="interaction-descriptor-v2-variants",
                                      submission_kind="parameterized", selected_entity_ids=[], proposal_kind=ow.KIND,
                                      submission_variants=[dict(spec, variant_id=ow.KIND, proposal_schema_ref=ow.SCHEMA)],
                                      constraints=limits)
    cp = [dict(player_id=p, command_points=4) for p in (A, B)]
    vp = [dict(player_id=p, victory_points=0) for p in (A, B)]
    base = 100 if viewer == A else 96
    old = dict(viewer=viewer, cursor=viewer + "-b2", revision=base, used=[], roster=digest(ids), board=digest(models),
               cp=digest(cp), vp=digest(vp), decision=digest(selection))
    common = dict(session_id=SESSION, game_id=GAME, projection_state_hash=("a" if viewer == A else "b") * 64,
                  event_cursor=viewer + "-" + str(len(rows)), session_revision=base + len(rows))
    status = dict(stage="battle", status_kind="waiting_for_decision", decision_type=pending["decision_type"],
                  actor_id=pending["actor_id"], pending_request_id=pending["request_id"])
    meta = dict(common, schema_version="session-metadata-v47-contract", server_contract_version=ow.VERSION,
                engine_build_id=ow.BUILD, session_state="active", terminal_reason=None, lifecycle_status=status,
                visibility=dict(role="player", player_id=viewer, delay_revisions=0, omniscient=False,
                                may_submit_decision=True, may_mutate_lifecycle=False))
    view = dict(TURN, stage="battle", player_ids=[A, B], viewer_player_id=viewer, viewer_role="player",
                projection_schema="game-view-v14-viewer-identities", projection_state_hash=common["projection_state_hash"],
                current_setup_step=None, current_battle_phase="shooting" if final else "movement",
                nested_interaction_requests=[], pending_decision=pending, public_stratagem_use_records=[],
                pending_proposal=deepcopy(pending["payload"].get("proposal_request")), public_command_point_ledgers=cp,
                public_victory_point_ledgers=vp, model_display_by_id=display,
                battlefield_view=dict(authoritative=dict(models_by_id=models)))
    projection = dict(common, schema_version="session-projection-v10-viewer-identities", visibility_role="player",
                      projection=view)
    events = [dict(event_type=kind, payload=deepcopy(payload), event_id=viewer + "-event-" + str(i), sequence_number=i)
              for i, (kind, payload) in enumerate(rows, base + 1)]
    delta = dict(schema_version="event-delta-v6-viewer-identities", session_id=SESSION, game_id=GAME,
                 visibility_role="player", supplied_cursor=old["cursor"], next_cursor=common["event_cursor"],
                 projection_state_hash=common["projection_state_hash"], from_revision=base, to_revision=base + len(rows),
                 resync_required=False, resync_reason=None, has_more=False, events=events)
    return SimpleNamespace(old=old, meta=meta, projection=projection, view=view, events=events, delta=delta)


class ArrivalJournal(prior.Journal):
    """Keep the Fixed arrival and automatic turn history, replacing only the vehicle and skip."""

    def __init__(self, viewer):
        data = prior.prior.fixture(viewer)
        self.viewer = viewer
        self.current = match.turn(prior.GAME, "a2")
        self.meta, self.envelope = deepcopy(data.final)
        self.view = self.envelope["projection"]
        self.pending = fresh.decision(self.view["pending_decision"])
        self.events, self.pages = [], {}
        self.template, self.delta = data.last["events"], data.last
        vehicle, = prior.MODELS[match.VEHICLE]
        self.view["model_display_by_id"][vehicle] = dict(unit_instance_id=match.VEHICLE, model_instance_id=vehicle,
                                                          visible_status="visible", starting_wounds=12, wounds_remaining=12)
        self.start = dict(viewer=viewer, revision=self.meta["session_revision"], cursor=self.meta["event_cursor"],
                          projection=self.view["projection_state_hash"], decision=digest(self.pending),
                          roster=digest(prior.MODELS), board=check.opening.board(self.view), used=[],
                          cp=digest(self.view["public_command_point_ledgers"]), vp=digest(self.view["public_victory_point_ledgers"]))
        self.move(A, 2)
        self.events[-1]["payload"]["unarrived_reserve_count"] = 1
        self.reaction(A)
        phase = dict(self.current, phase="shooting")
        skipped = [match.SCOUT[A], match.DEEP]
        done = dict(phase, skipped_unit_ids=skipped, phase_body_status="shooting_phase_complete")
        options = {u: dict(unit_instance_id=u) for u in skipped}
        options[prior.SKIP] = dict(done, submission_kind=prior.SKIP)
        self.issue(A, "select_shooting_unit", phase, options)
        self.answer(prior.SKIP)
        self.add("shooting_phase_completion_declared", done)
        self.add("shooting_phase_completed", dict(done, phase_body_status="complete"))
        self.transition(A, 2)

    def arrive(self, ctx, unit):
        if unit == match.DEEP:
            return super().arrive(ctx, unit)
        hold = dict(unit_instance_id=unit, unit_location="strategic_reserves", movement_phase_action="remain_stationary",
                    movement_inches=0, model_movements=[], witness=None)
        self.issue(A, "select_movement_action", ctx, {"remain_stationary": hold, "ingress": {}})
        ids = self.answer("remain_stationary")
        self.add("movement_activation_completed", dict(self.current, phase="movement", **hold, **ids,
                                                      phase_body_status="activation_complete"))


class RapidTests(unittest.TestCase):
    def setUp(self):
        self.http = self.enterContext(patch.object(check.http.client, "HTTPConnection", side_effect=AssertionError))

    def tearDown(self):
        self.http.assert_not_called()

    def private_path(self):
        tmp = self.enterContext(TemporaryDirectory(dir=Path(__file__).resolve().parent))
        local = Path(tmp).resolve()
        self.enterContext(patch.dict(check.files.__globals__, LOCAL=local))
        tokens = {name: "synthetic-" + actor for actor, name in setup.core.TOKENS.items()}
        self.enterContext(patch.dict(os.environ, tokens, clear=True))
        return local / ("p4match494-" + "b" * 32 + ".json")

    def test_a2_hold_vehicle_and_arrive_deep_strike_through_b2_command(self):
        journals = {viewer: ArrivalJournal(viewer) for viewer in (A, B)}
        start = dict(pages={viewer: j.start for viewer, j in journals.items()})

        def get(player, path):
            meta, projection, delta = journals[player].pages["b2"]
            return {f"/sessions/{prior.SESSION}": meta, f"/sessions/{prior.SESSION}/projection": projection,
                    f"/sessions/{prior.SESSION}/events?cursor={delta['supplied_cursor']}&limit=500": delta}[path]

        with patch.object(fresh, "get", side_effect=get), patch.dict(fresh.history.__globals__, get=get):
            result = check.before_b(prior.SESSION, start)
            self.assertEqual(result["previous"], digest(start))
            events = journals[B].pages["b2"][2]["events"]
            for kind, edit in (("move_units_completed", dict(unarrived_reserve_count=0)),
                               ("reinforcement_unit_arrived", dict(unit_instance_id=match.VEHICLE)),
                               ("movement_activation_completed", dict(unit_location="battlefield"))):
                row = next(e for e in events if e["event_type"] == kind)
                with self.subTest(kind=kind), patch.dict(row["payload"], edit), self.assertRaises(SystemExit):
                    check.before_b(prior.SESSION, start)

    def pages(self, final, corrupt=None, *, until_order=False):
        data = {p: fixture(p, final, until_order=until_order) for p in (A, B)}
        if corrupt:
            corrupt(data[B])
        b2 = dict(pages={p: d.old for p, d in data.items()})

        def get(player, path):
            self.assertIn(player, (A, B))
            obj = data[player]
            if path == f"/sessions/{SESSION}/events?cursor={player}-b2&limit=500":
                return obj.delta
            if path == f"/sessions/{SESSION}/projection":
                return obj.projection
            self.assertEqual(path, f"/sessions/{SESSION}")
            return obj.meta

        return b2, get

    def observe(self, final, corrupt=None, **kwargs):
        b2, get = self.pages(final, corrupt, until_order=kwargs.get("until_order", False))
        with patch.object(fresh, "get", side_effect=get) as reads:
            result = check.observe(SESSION, b2, final, **kwargs)
        self.assertEqual(reads.call_count, 6)
        return result

    def test_offer_then_decline_preserves_independent_prefixes(self):
        before = self.observe(False)
        self.assertEqual(before, self.observe(False))
        self.assertNotEqual(before["pages"][A]["revision"], before["pages"][B]["revision"])
        for row in before["pages"].values():
            row.pop("snapshot")
        self.assertEqual(before, self.observe(True))

    def test_order_then_two_gui_decisions_and_no_stale_aliases(self):
        issued = self.observe(False, until_order=True)
        self.assertEqual(self.observe(False), self.observe(False, original_order=issued))
        self.assertNotEqual(issued["pages"][A], issued["pages"][B])
        for edit in (
            lambda d: d.events[-1].update(event_type="decision_requested"),
            lambda d: d.events[-1]["payload"].update(request_id="other"),
            lambda d: d.events[-1]["payload"].update(actor_id=B),
        ):
            with self.subTest(edit=edit), self.assertRaises(SystemExit):
                self.observe(False, edit, until_order=True)
        with self.assertRaises(SystemExit):
            self.observe(False, lambda d: d.events[9].update(event_id="changed-notice"), original_order=issued)
        issued["pages"][B] = issued["pages"][A]
        with self.assertRaises(SystemExit):
            self.observe(False, original_order=issued)
        with self.assertRaises(SystemExit):
            self.observe(False, lambda d: d.view["pending_decision"].update(is_parameterized=True), until_order=True)

    def gui_checkpoint(self):
        path = self.private_path()
        files = check.files(path)
        a2 = {"stage": "a2"}
        self.enterContext(patch.dict(check.main.__globals__, checkpoint=lambda p: (SESSION, a2)))
        b2, get = self.pages(False, until_order=True)
        b2.update(stage="rapid-b2", previous=digest(a2))
        check.opening.save(files["rapid-b2"], b2)
        with patch.object(fresh, "get", side_effect=get):
            order = check.observe(SESSION, b2, False, until_order=True)
        check.opening.save(files["rapid-order"], order)
        self.enterContext(redirect_stdout(io.StringIO()))
        return str(path), files

    def test_record_offer_once_then_recheck_and_verify_with_only_player_reads(self):
        path, files = self.gui_checkpoint()
        _, get = self.pages(False)
        with patch.object(fresh, "get", side_effect=get) as reads:
            check.run(["--record-offer", path])
            self.assertEqual(reads.call_count, 6)
            saved = files["rapid"].read_bytes()
            with self.assertRaisesRegex(SystemExit, "already recorded"):
                check.run(["--record-offer", path])
            self.assertEqual(reads.call_count, 6)
            check.run(["--offer", path])
            self.assertEqual(reads.call_count, 12)
        _, get = self.pages(True)
        with patch.object(fresh, "get", side_effect=get) as reads:
            check.run(["--verify", path])
            self.assertEqual(reads.call_count, 6)
        self.assertEqual(saved, files["rapid"].read_bytes())
        self.assertNotIn(SESSION.encode(), saved)
        self.assertNotIn(b"synthetic-player", saved)

    def test_record_offer_requires_only_the_correct_two_gui_choices(self):
        path, files = self.gui_checkpoint()
        for _, get in (self.pages(False, until_order=True), self.pages(True),
                       self.pages(False, lambda d: d.events[10]["payload"]["result"].update(selected_option_id="other")),
                       self.pages(False, lambda d: d.events[13]["payload"]["result"].update(payload={"spend": True}))):
            with patch.object(fresh, "get", side_effect=get), self.assertRaises(SystemExit):
                check.run(["--record-offer", path])
            self.assertFalse(files["rapid"].exists())

    def test_record_offer_does_not_retry_timeout_or_overwrite_a_racing_writer(self):
        path, files = self.gui_checkpoint()
        args = ["--record-offer", path]
        with patch.object(fresh, "get", side_effect=TimeoutError) as reads, self.assertRaisesRegex(SystemExit, "TimeoutError"):
            check.run(args)
        reads.assert_called_once()
        self.assertFalse(files["rapid"].exists())
        _, get = self.pages(False)

        def racing_get(player, url):
            if player == B and "/events?" in url:
                files["rapid"].write_bytes(b"existing")
            return get(player, url)

        with patch.object(fresh, "get", side_effect=racing_get), self.assertRaisesRegex(SystemExit, "FileExistsError"):
            check.run(args)
        self.assertEqual(files["rapid"].read_bytes(), b"existing")

    def test_wrong_viewer_alias_or_replayed_choice(self):
        for edit in (
            lambda d: d.view.update(viewer_player_id=A),
            lambda d: d.view["pending_proposal"]["context"].update(trigger_payload=None),
            lambda d: d.view["pending_decision"]["interaction"]["constraints"].update(maximum_selections=2),
            lambda d: d.meta.update(server_contract_version="49.3.0"),
            lambda d: d.events[3].update(event_id=d.events[0]["event_id"]),
            lambda d: d.delta.update(has_more=True),
            lambda d: d.events[9]["payload"].update(phase="shooting"),
            lambda d: d.events[8]["payload"]["options"].reverse(),
            lambda d: d.events[8]["payload"]["payload"]["participants"][1].update(player_id=B),
            lambda d: d.events[10]["payload"]["result"].update(selected_option_id="other"),
            lambda d: d.events[-2]["payload"].update(parent_step="move_units"),
            lambda d: d.events[-1]["payload"]["payload"]["proposal_request"]["catalog_record"]["definition"].update(
                command_point_cost=True),
        ):
            with self.subTest(edit=edit), self.assertRaises(SystemExit):
                self.observe(False, edit)

    def test_free_decline_requires_unchanged_board_points_and_b_shooting(self):
        for edit in (
            lambda d: d.view["public_command_point_ledgers"][0].update(command_points=3),
            lambda d: d.view["public_stratagem_use_records"].append({}),
            lambda d: d.view["battlefield_view"]["authoritative"]["models_by_id"][match.VEHICLE + "-0"].update(
                state="placed", pose={}),
            lambda d: d.events[-9]["payload"]["result"].update(payload={"submission_kind": "spend"}),
            lambda d: d.events[-8]["payload"].update(player_id=B),
            lambda d: d.events[-6]["payload"].update(parent_phase="shooting"),
            lambda d: d.events[-5]["payload"]["timing_window"].update(window_id="other"),
            lambda d: d.events[-1]["payload"].update(actor_id=A),
        ):
            with self.subTest(edit=edit), self.assertRaises(SystemExit):
                self.observe(True, edit)

    def test_overwatch_first_uses_issued_option_even_if_order_reversed(self):
        for reverse in (True, False):
            issued = sequence(A, reversed_order=reverse)
            option, _ = check.order(issued, GAME)
            self.assertIs(option, issued["options"][0 if reverse else 1])

    def test_refuse_existing_receipt_resume_and_invalid_arguments_before_creation(self):
        path = self.private_path()
        create = self.enterContext(patch.object(reply, "create", side_effect=AssertionError))
        args = ["--prepare", str(path)]
        order = ["--until-order", str(path)]
        for argv in ([], args * 2, ["--prep", str(path)], ["--prepare", path.name], ["--prepare", str(path.parent)],
                     order * 2, order + args):
            with self.assertRaises(SystemExit):
                setup.run(argv)
        with patch.dict(os.environ, {match.VARIABLE: SESSION}), self.assertRaises(SystemExit):
            setup.run(args)
        check.files(path)["rapid-order"].touch()
        for argv in (args, order):
            with self.assertRaises(SystemExit):
                setup.run(argv)
        create.assert_not_called()

    def exercise_setup(self, *, drift=False, timeout=False, until_order=False):
        calls, checkpoints = [], []
        path = self.private_path()
        order = sequence(A)
        fire = reaction(A, order["payload"]["participants"][1])[1][1]
        issued = dict(pending_decision=order, projection_state_hash="a" * 64, pending_proposal=None)
        skip = fixture(A, True).view["pending_decision"]
        skip["payload"].update(active_player_id=A)
        skip["options"] = [item(u, dict(unit_instance_id=u)) for u in (match.DEEP, match.SCOUT[A])] + [
            item(check.opening.COMPLETE, dict(skip["payload"], submission_kind=check.opening.COMPLETE,
                 skipped_unit_ids=[match.DEEP, match.SCOUT[A]], phase_body_status="shooting_phase_complete"))]
        hold = dict(unit_instance_id=match.VEHICLE, movement_phase_action=match.first.HOLD, movement_inches=0,
                    model_movements=[], witness=None, unit_location="strategic_reserves")

        def current(session, actor, kind, option, last, seen):
            n = len(calls)
            if n == 36:
                return 37 + int(drift), issued, order["request_id"]
            if n == 37:
                view = dict(game_id=GAME, pending_decision=fire, pending_proposal=fire["payload"]["proposal_request"])
                return 38, view, fire["request_id"]
            self.assertEqual((actor, kind, option), setup.STEPS[n])
            pending = skip if n == 33 else dict(options=[item(option, hold)])
            return n + 1, dict(pending_decision=pending, pending_proposal=None), f"key-{n}"

        def command(session, actor, rev, submission, key, *, prefix):
            calls.append((actor, submission, key))
            if timeout and len(calls) == 38:
                raise TimeoutError

        actual = reply.proposal_body

        def body(view, actor, kind, previous, selected):
            if len(calls) == 37:
                return actual(view, actor, kind, previous, selected)
            if len(calls) == 29:
                self.assertEqual(selected, match.DEEP)
            return {"synthetic": kind}

        self.enterContext(patch.object(reply, "current", side_effect=current))
        self.enterContext(patch.object(reply, "proposal_body", side_effect=body))
        projection = self.enterContext(patch.object(setup.core, "projection", return_value=(37, issued)))
        self.enterContext(patch.object(setup.match, "main", side_effect=lambda args: checkpoints.append(args[0])))
        self.enterContext(patch.object(setup.ow, "command", side_effect=command))
        self.enterContext(patch.object(check, "checkpoint", return_value=(SESSION, {})))
        self.enterContext(patch.object(check, "before_b", return_value={"synthetic": "b2"}))
        save = self.enterContext(patch.object(setup.opening, "save"))
        observer = self.enterContext(patch.object(check, "observe", return_value={"synthetic": "offer"}))
        if drift or timeout:
            with self.assertRaises(TimeoutError if timeout else SystemExit):
                setup.play(SESSION, path, float("inf"))
            observer.assert_not_called()
            self.assertEqual(len(calls), 38 if timeout else 36)
            return
        with patch.object(reply, "create", return_value=SESSION), redirect_stdout(io.StringIO()) as output:
            setup.run(["--until-order" if until_order else "--prepare", str(path)])
        self.assertNotIn(match.VARIABLE, os.environ)
        self.assertNotIn(SESSION, output.getvalue())
        self.assertEqual(checkpoints, ["--prepare", "--checkpoint", "--turn", "--a2"])
        self.assertEqual(save.call_count, 2)
        self.assertEqual(len(calls), 36 if until_order else 38)
        self.assertEqual(calls[26][1]["option_id"], match.first.HOLD)
        self.assertEqual(calls[33][1]["option_id"], check.opening.COMPLETE)
        if until_order:
            projection.assert_not_called()
            observer.assert_called_once_with(SESSION, {"synthetic": "b2"}, False, until_order=True)
            self.assertEqual(save.call_args.args[0], check.files(path)["rapid-order"])
            self.assertIn("36 decisions", output.getvalue())
            return
        self.assertEqual(calls[36][1]["option_id"], order["options"][1]["option_id"])
        self.assertEqual(calls[37][1]["payload"], check.DECLINE)
        observer.assert_called_once_with(SESSION, {"synthetic": "b2"}, False)

    def test_setup_stops_before_rapid(self):
        self.exercise_setup()

    def test_until_order_submits_only_the_first_36_decisions(self):
        self.exercise_setup(until_order=True)

    def test_order_change_aborts(self):
        self.exercise_setup(drift=True)

    def test_no_replay_after_uncertain_overwatch_submission(self):
        self.exercise_setup(timeout=True)


if __name__ == "__main__":
    unittest.main()
