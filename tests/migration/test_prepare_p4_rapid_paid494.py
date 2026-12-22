"""Offline paid Rapid Ingress tests. All players, receipts and histories are synthetic."""

import io
import os
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

import prepare_p4_rapid_paid494 as setup
import test_prepare_p4_rapid494 as free

check = setup.paid
A, B = free.A, free.B
SESSION, UNIT = free.SESSION, free.match.VEHICLE
MODEL = UNIT + "-0"
KIND, PROPOSAL = "strategic_reserves", "strategic_reserves_placement"
PLACE = "submit_placement_proposal"
SCOPE = dict(free.MOVE, unit_instance_id=UNIT, player_id=A)
SUBMIT = free.ow.SUBMIT


def offer(viewer):
    data = free.fixture(viewer, False)
    for ledger in data.view["public_command_point_ledgers"]:
        ledger["transactions"] = [dict(transaction_id=ledger["player_id"] + "-grant-" + str(i), amount=1)
                                  for i in range(4)]
    data.old["cp"] = free.digest(data.view["public_command_point_ledgers"])
    for request in (data.events[-1]["payload"], data.view["pending_decision"]):
        handler = request["payload"]
        for copy in (handler, handler["handler_payload"]):
            copy["proposal_request"]["catalog_record"]["definition"]["effect_payload"] = None
    data.view["pending_proposal"] = deepcopy(data.view["pending_decision"]["payload"]["proposal_request"])
    return data


def fixture(viewer, mode):
    data = offer(viewer)
    if mode == "offer":
        return data
    rows = []
    issued = data.events[-1]["payload"]
    parent = {k: v for k, v in data.events[-2]["payload"].items() if k != "request_id"}
    p = issued["payload"]["proposal_request"]
    binding = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=UNIT)
    proposal = dict(proposal_kind="stratagem_target_binding", context=p["context"], catalog_record=p["catalog_record"],
                    effect_selection=None, target_binding=binding)
    record = free.recorded(issued, issued["options"][0], dict(proposal=proposal))
    ids = dict(request_id=issued["request_id"], result_id=record["result"]["result_id"])
    tx = dict(player_id=A, battle_round=2, source_kind="stratagem_spend", source_id="use-" + viewer)
    transaction = dict(tx, transaction_id="spend-" + viewer, amount=-1, cap_exempt=False)
    spend = dict(tx, requested_amount=1, applied_amount=1, transaction=transaction, insufficient_reason=None, status="applied")
    use = dict(ids, active_player_id=B, battle_round=2, player_id=A, phase="movement", use_id=tx["source_id"],
               selected_option_id=SUBMIT, stratagem_id="rapid-ingress", source_id=free.check.RAPID,
               handler_id="core:rapid-ingress", timing_window_id=p["context"]["timing_window_id"],
               target_binding=binding, targeted_unit_instance_ids=[UNIT], affected_unit_instance_ids=[UNIT],
               command_point_cost=1, command_point_modifier_ids=[], command_point_modifier_source_ids=[],
               command_point_transaction_id=transaction["transaction_id"], effects_resolved=True, unresolved_reason=None,
               effect_payload=None, effect_selection=None)
    rows.extend([("decision_recorded", record), ("stratagem_target_proposal_accepted", dict(ids, proposal=proposal)),
                 ("command_points_spent", spend), ("stratagem_used", use)])
    view = data.view
    view["public_command_point_ledgers"][0]["transactions"].append(deepcopy(transaction))
    view["public_command_point_ledgers"][0]["command_points"] = 3
    view["public_stratagem_use_records"] = [deepcopy(use)]
    reserve = dict(unit_instance_id=UNIT, player_id=A, status="in_reserves", reserve_origin="declare_battle_formations",
                   declared_during_step="declare_battle_formations", source_rule_ids=[KIND], reserve_kind=KIND,
                   arrived_phase=None, arrived_battle_round=None, destroyed_at_end_of_battle=False,
                   large_model_exception_used=False, embarked_unit_instance_ids=[], post_arrival_restrictions=[],
                   required_arrival_placement_kind=None, required_arrival_battle_round=None, required_arrival_phase=None,
                   required_arrival_source_rule_id=None)
    context = dict(stratagem_handler_id="core:rapid-ingress", stratagem_use=use, reserve_state=reserve,
                   component_unit_instance_ids=[UNIT], model_instance_ids=[MODEL])

    def placement(previous, *, retry=False):
        key = ("retry-" if retry else "place-") + viewer
        source = dict(request_id=key, source_decision_request_id=ids["request_id"], source_decision_result_id=ids["result_id"],
                      proposal_kind=PROPOSAL, spatial_context_hash="3" * 64, placement_kinds=[KIND])
        proposal = dict(source, game_id=free.GAME, battle_round=2, phase="movement", actor_id=A, decision_type=PLACE,
                        movement_phase_action=None, context=context, unit_instance_id=UNIT)
        request = dict(request_id=key, actor_id=A, decision_type=PLACE, options=issued["options"],
                       payload=dict(proposal_request=proposal))
        links = (dict(previous_proposal_request_id=previous["request"]["request_id"],
                      rejected_result_id=previous["result"]["result_id"]) if retry else dict(stratagem_use_id=use["use_id"]))
        notice = dict(SCOPE, **source, **links, phase_body_status="rapid_ingress_placement_proposal_required")
        rows.extend([("decision_requested", request), ("placement_proposal_requested", notice),
                     ("reaction_window_continued", dict(parent, decision_record=previous, next_request_id=key))])
        return request

    def attempt(request, y):
        pose = dict(position=dict(x=7.0, y=float(y), z=0.0), facing=dict(degrees=0.0))
        owner = dict(player_id=A, army_id="army-alpha", unit_instance_id=UNIT)
        placed = dict(owner, model_placements=[dict(owner, model_instance_id=MODEL, pose=pose)])
        payload = dict(proposal_request_id=request["request_id"], proposal_kind=PROPOSAL, unit_instance_id=UNIT,
                       attempted_placement=placed, placement_kind=KIND)
        answer = free.recorded(request, request["options"][0], payload)
        rows.append(("decision_recorded", answer))
        return answer, dict(SCOPE, request_id=request["request_id"], result_id=answer["result"]["result_id"],
                            placement_kind=KIND), placed, pose

    pending = placement(record)
    if mode in ("retry", "verify"):
        answer, identity, _, _ = attempt(pending, 55)
        invalid = dict(identity, proposal_kind=PROPOSAL, phase_body_status="rapid_ingress_placement_invalid",
                       violations=[dict(violation_code="strategic_reserves_edge_distance", model_instance_id=MODEL)],
                       coherency_result=dict(status="coherent", unit_instance_id=UNIT, model_instance_ids=[MODEL],
                                             offending_model_instance_ids=[], violations=[]))
        rows.append(("rapid_ingress_placement_invalid", invalid))
        pending = placement(answer, retry=True)

    final = mode in ("direct", "verify")
    if final:
        answer, identity, placed, pose = attempt(pending, 57)
        transition = dict(model_instance_id=MODEL, placement_kind=KIND, source_phase="movement", source_step="move_units",
                          source_rule_id=KIND, source_event_id=None, pose=pose)
        arrived = dict(identity, step="rapid_ingress", component_unit_instance_ids=[UNIT], stratagem_use=use,
                       phase_body_status="rapid_ingress_unit_arrived", post_arrival_restrictions=[],
                       large_model_exception_used=False, rules_unit_placement=dict(rules_unit_instance_id=UNIT,
                       component_unit_placements=[placed]), transition_batch=dict(placements=[transition],
                       displacements=[], removals=[]))
        rows.extend([("reinforcement_unit_arrived", arrived), ("rapid_ingress_resolved", arrived),
                     ("reaction_window_resolved", dict(parent, decision_record=answer)),
                     ("reaction_parent_resumed", dict(parent, decision_record=answer))])
        rows.extend((e["event_type"], e["payload"]) for e in free.fixture(viewer, True).events[-5:])
        pending = rows[-1][1]
        pose = dict(position=dict(x_inches=7.0, y_inches=57.0, z_inches=0.0), facing_degrees=0.0)
        view["battlefield_view"]["authoritative"]["models_by_id"][MODEL].update(state="placed", pose=pose)
        view["current_battle_phase"] = "shooting"

    request = dict(deepcopy(pending), schema_version="decision-request-view-v6-viewer-identities", is_parameterized=not final)
    if not final:
        schema = "proposal-payload.schema.json#/$defs/generic_placement"
        spec = dict(interaction_kind="multi_model_placement", required_inputs=["model_poses"])
        limits = dict(candidate_option_ids=[SUBMIT], entity_kinds=["unit", "model"], exact_model_count=None,
                      minimum_selections=None, maximum_selections=None, placement_kinds=[KIND], must_preserve_coherency=True,
                      proposal_schema_ref=schema, submission_schema_ref="parameterized-submission.schema.json")
        request["interaction"] = dict(spec, schema_version="interaction-descriptor-v2-variants", selected_entity_ids=[UNIT],
                                      constraints=limits, proposal_kind=PROPOSAL, submission_kind="parameterized",
                                      submission_variants=[dict(spec, variant_id=PROPOSAL, proposal_schema_ref=schema)])
    view.update(pending_decision=request, pending_proposal=deepcopy(pending["payload"].get("proposal_request")))
    for kind, payload in rows:
        n = data.old["revision"] + len(data.events) + 1
        data.events.append(dict(event_type=kind, event_id=viewer + "-event-" + str(n), sequence_number=n, payload=deepcopy(payload)))
    key = pending["request_id"]
    status = data.meta["lifecycle_status"]
    if mode == "retry":
        status.update(status_kind="invalid", actor_id=None, decision_type=None, pending_request_id=None,
                      payload=dict(deepcopy(invalid), next_request_id=key))
    else:
        status.update(actor_id=pending["actor_id"], decision_type=pending["decision_type"], pending_request_id=key)
    cursor, projection = viewer + "-" + mode, free.digest([viewer, mode])
    for obj in (data.meta, data.projection):
        obj.update(event_cursor=cursor, session_revision=n, projection_state_hash=projection)
    data.delta.update(next_cursor=cursor, to_revision=n, projection_state_hash=projection)
    view.update(projection_state_hash=projection)
    return data


def payload(data, kind, index=0):
    return [event["payload"] for event in data.events if event["event_type"] == kind][index]


class PaidRapidTests(unittest.TestCase):
    def setUp(self):
        self.http = self.enterContext(patch.object(check.http.client, "HTTPConnection", side_effect=AssertionError))
        self.output = self.enterContext(redirect_stdout(io.StringIO()))
        folder = self.enterContext(TemporaryDirectory())
        self.path = Path(folder).resolve() / ("p4match494-" + "e" * 32 + ".json")
        self.enterContext(patch.dict(check.rapid.files.__globals__, LOCAL=self.path.parent))
        self.enterContext(patch.dict(os.environ, {v: "synthetic-" + k for k, v in check.match.TOKENS.items()}, clear=True))
        self.enterContext(patch.object(check.rapid, "checkpoint", return_value=(SESSION, {"stage": "a2"})))
        self.pages = {p: offer(p) for p in (A, B)}
        self.read = self.enterContext(patch.object(check.fresh, "get", side_effect=self.get))
        # Generate exactly the free observer's decision-38 receipt.
        b2 = dict(stage="rapid-b2", previous=free.digest({"stage": "a2"}), pages={p: self.pages[p].old for p in (A, B)})
        saved = check.rapid.observe(SESSION, b2, False)
        files = check.rapid.files(self.path)
        check.opening.save(files["rapid-b2"], b2)
        check.opening.save(files["rapid"], saved)
        self.original = {path: path.read_bytes() for path in self.path.parent.iterdir()}
        self.read.reset_mock()

    def tearDown(self):
        self.http.assert_not_called()
        self.assertNotIn(SESSION, self.output.getvalue())
        self.assertNotIn("synthetic-", self.output.getvalue())

    def get(self, player, url):
        data = self.pages[player]
        return {f"/sessions/{SESSION}": data.meta, f"/sessions/{SESSION}/projection": data.projection,
                f"/sessions/{SESSION}/events?cursor={player}-b2&limit=500": data.delta}[url]

    def load(self, mode):
        self.pages = {p: fixture(p, mode) for p in (A, B)}

    def verify(self, mode):
        check.run(["--" + mode, str(self.path)])

    def reject(self, mode, edits):
        for index, edit in enumerate(edits):
            with self.subTest(index=index):
                self.load(mode)
                edit(self.pages[B])
                with self.assertRaises(SystemExit):
                    self.verify(mode)

    def test_read_only_modes_follow_both_routes_and_keep_receipts(self):
        for mode in ("offer", "paid", "retry", "verify", "direct"):
            with self.subTest(mode=mode):
                self.load(mode)
                self.verify(mode)
                self.assertNotEqual(self.pages[A].meta["session_revision"], self.pages[B].meta["session_revision"])
                self.assertIn(f"{check.COUNTS[mode]} recorded decisions", self.output.getvalue())
        self.assertEqual(self.read.call_count, 30)
        self.assertEqual({p: p.read_bytes() for p in self.path.parent.iterdir()}, self.original)

    def test_offer_remains_bound_to_each_viewer(self):
        self.reject("offer", [
            lambda d: d.view.update(viewer_player_id=A),
            lambda d: d.meta.update(server_contract_version="49.3.0"),
            lambda d: d.delta.update(has_more=True),
            lambda d: d.events[2].update(event_id="altered-prefix"),
            lambda d: d.view["pending_proposal"].update(request_id="other"),
            lambda d: d.view["pending_decision"]["interaction"]["constraints"].update(maximum_selections=2),
            lambda d: d.view["public_command_point_ledgers"][0].update(command_points=3),
        ])
        self.load("offer")
        for obj in (self.pages[B].meta, self.pages[B].projection, self.pages[B].view, self.pages[B].delta):
            obj.update(projection_state_hash="d" * 64)
        with self.assertRaisesRegex(SystemExit, "changed offer"):
            self.verify("offer")

    def test_wrong_stage_or_skipped_retry_cannot_pass(self):
        for actual, mode in (("offer", "paid"), ("paid", "offer"), ("paid", "retry"), ("retry", "paid"),
                             ("verify", "direct"), ("direct", "verify"), ("direct", "retry")):
            with self.subTest(actual=actual, mode=mode), self.assertRaises(SystemExit):
                self.load(actual)
                self.verify(mode)

    def test_spend_matches_one_accepted_vehicle_target_and_original_ledger(self):
        self.reject("paid", [
            lambda d: payload(d, "decision_recorded", -1)["result"]["payload"]["proposal"].update(effect_selection={}),
            lambda d: payload(d, "decision_recorded", -1)["result"]["payload"]["proposal"]["target_binding"].update(
                target_unit_instance_id=free.match.DEEP),
            lambda d: payload(d, "stratagem_target_proposal_accepted").update(result_id="other-viewer"),
            lambda d: payload(d, "command_points_spent")["transaction"].update(amount=-2),
            lambda d: payload(d, "stratagem_used").update(command_point_cost=True),
            lambda d: d.view["public_command_point_ledgers"][0]["transactions"].append({}),
            lambda d: d.view["public_command_point_ledgers"][0]["transactions"][-1].update(source_id="other"),
            lambda d: d.view["public_command_point_ledgers"][1]["transactions"][0].update(amount=0),
            lambda d: d.view["public_command_point_ledgers"][1].update(command_points=3),
            lambda d: d.view["public_victory_point_ledgers"][0].update(victory_points=1),
            lambda d: d.view["public_stratagem_use_records"].append({}),
            lambda d: d.view["battlefield_view"]["authoritative"]["models_by_id"][MODEL].update(state="placed", pose={}),
        ])

    def test_pending_placement_and_reaction_are_bound_to_this_player(self):
        self.reject("paid", [
            lambda d: payload(d, "decision_requested", -1)["payload"]["proposal_request"]["context"].update(
                model_instance_ids=[MODEL, MODEL]),
            lambda d: payload(d, "decision_requested", -1)["payload"]["proposal_request"]["context"]["reserve_state"].update(
                status="arrived"),
            lambda d: payload(d, "decision_requested", -1)["payload"]["proposal_request"].update(
                source_decision_request_id=fixture(A, "paid").view["pending_proposal"]["source_decision_request_id"]),
            lambda d: payload(d, "placement_proposal_requested").update(stratagem_use_id="stale"),
            lambda d: payload(d, "reaction_window_continued").update(next_request_id="stale"),
            lambda d: d.view["pending_decision"]["interaction"]["constraints"].update(placement_kinds=["deep_strike"]),
            lambda d: d.view["pending_proposal"]["context"]["stratagem_use"].update(command_point_cost=0),
        ])

    def test_retry_requires_recorded_invalid_and_fresh_request_under_original_use(self):
        self.reject("retry", [
            lambda d: d.meta["lifecycle_status"].update(status_kind="waiting_for_decision"),
            lambda d: d.meta["lifecycle_status"]["payload"].update(next_request_id="place-" + B),
            lambda d: payload(d, "decision_recorded", -1)["result"]["payload"]["attempted_placement"]["model_placements"][0]
                ["pose"]["position"].update(y=57),
            lambda d: payload(d, check.INVALID)["violations"][0].update(model_instance_id="other"),
            lambda d: payload(d, check.INVALID).update(phase_body_status="invalid"),
            lambda d: payload(d, "placement_proposal_requested", -1).update(rejected_result_id="stale"),
            lambda d: payload(d, "placement_proposal_requested", -1).update(previous_proposal_request_id="stale"),
            lambda d: payload(d, "decision_requested", -1)["payload"]["proposal_request"].update(
                source_decision_request_id="place-" + B),
            lambda d: d.events[-1].update(event_type="reaction_parent_resumed"),
            lambda d: d.view["pending_decision"].update(request_id="place-" + B),
            lambda d: d.view["public_command_point_ledgers"][0].update(command_points=2),
        ])

    def test_final_confirms_only_this_vehicle_and_waits_for_b(self):
        for mode in ("verify", "direct"):
            self.reject(mode, [
                lambda d: payload(d, "decision_recorded", -1)["result"]["payload"].update(proposal_request_id="other"),
                lambda d: payload(d, "decision_recorded", -1)["result"]["payload"]["attempted_placement"]["model_placements"][0]
                    ["pose"]["facing"].update(degrees=False),
                lambda d: payload(d, "reinforcement_unit_arrived")["transition_batch"]["placements"][0].update(
                    source_step="rapid_ingress"),
                lambda d: payload(d, "rapid_ingress_resolved")["stratagem_use"].update(use_id="other"),
                lambda d: payload(d, "reaction_parent_resumed", -1).update(parent_phase="shooting"),
                lambda d: payload(d, "timing_window_resolved", -2)["timing_window"].update(window_id="other"),
                lambda d: d.view["battlefield_view"]["authoritative"]["models_by_id"][MODEL]["pose"]["position"].update(
                    y_inches=55),
                lambda d: d.view["battlefield_view"]["authoritative"]["models_by_id"][free.match.DEEP + "-0"].update(
                    pose={}),
                lambda d: d.view["model_display_by_id"][MODEL].update(wounds_remaining=11),
                lambda d: d.events[-1]["payload"].update(actor_id=A),
                lambda d: d.view["pending_decision"].update(actor_id=A),
            ])

    def test_setup_submits_only_issued_a_target_after_both_offer_checks(self):
        def command(session, actor, revision, submission, key, *, prefix):
            self.assertEqual((session, actor, revision), (SESSION, A, self.pages[A].meta["session_revision"]))
            self.assertEqual(self.read.call_count, 6)
            self.load("paid")
            result = payload(self.pages[A], "decision_recorded", -1)["result"]
            self.assertEqual(key, result["request_id"])
            self.assertEqual(submission, dict(submission_kind="parameterized_payload", payload=result["payload"]))

        args = ["--prepare-paid", str(self.path)]
        with patch.object(setup.setup, "run") as base, patch.object(check.ow, "command", side_effect=command) as post:
            setup.run(args)
        base.assert_called_once_with(["--prepare", str(self.path)])
        post.assert_called_once()
        self.assertEqual(self.read.call_count, 12)

    def test_timeout_never_repeats_payment(self):
        with patch.object(setup.setup, "run"), patch.object(check.ow, "command", side_effect=TimeoutError) as post:
            with self.assertRaisesRegex(SystemExit, "TimeoutError"):
                setup.run(["--prepare-paid", str(self.path)])
            post.assert_called_once()
        self.assertEqual(self.read.call_count, 6)

    def test_no_payment_on_changed_offer_or_failed_fresh_setup(self):
        self.pages[B].events[-1].update(event_id="other")
        with patch.object(check.ow, "command", side_effect=AssertionError) as post:
            with patch.object(setup.setup, "run"), self.assertRaises(SystemExit):
                setup.run(["--prepare-paid", str(self.path)])
            with self.assertRaises(SystemExit):
                setup.run(["--prepare-paid", str(self.path)])
            post.assert_not_called()

    def test_invalid_arguments_and_duplicate_tokens_fail_before_get(self):
        path = str(self.path)
        for args in ([], ["--off", path], ["--paid", path, "--paid", path], ["--retry", path, "--verify", path],
                     ["--offer", self.path.name], ["--prepare-paid", path]):
            with self.assertRaises(SystemExit):
                check.run(args)
        with patch.dict(os.environ, {check.match.TOKENS[B]: "synthetic-" + A}), self.assertRaises(SystemExit):
            self.verify("offer")
        self.read.assert_not_called()

    def test_receipt_chain_and_each_viewers_offer_prefix_must_match(self):
        self.load("paid")
        read = check.opening.read
        path = check.rapid.files(self.path)["rapid"]
        valid = check.opening.read(path, 8192)
        swapped = dict(valid, pages={A: valid["pages"][B], B: valid["pages"][A]})
        for edited in (dict(valid, previous="a" * 64), swapped, dict(valid, pages={B: valid["pages"][B]})):
            with patch.object(check.opening, "read", side_effect=lambda p, n: edited if p == path else read(p, n)):
                with self.assertRaises(SystemExit):
                    self.verify("paid")

    def test_setup_rejects_repeated_or_malformed_prepare_arguments(self):
        args = ["--prepare-paid", str(self.path)]
        with patch.object(setup.setup, "run", side_effect=AssertionError) as prepare:
            for argv in ([], args * 2, ["--prep", str(self.path)], ["--prepare", str(self.path)]):
                with self.assertRaises(SystemExit):
                    setup.run(argv)
            prepare.assert_not_called()


if __name__ == "__main__":
    unittest.main()
