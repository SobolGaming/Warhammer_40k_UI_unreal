"""Synthetic Fixed-game histories. No live host, real session or credentials."""

import io
import json
import os
import runpy
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_latehold494.py"))))
prior = SimpleNamespace(**runpy.run_path(str(check.root / "tests/migration/test_prepare_p4_match494.py")))
A, B = PLAYERS = prior.PLAYERS
SCOUT, TARGET = prior.SCOUT[A], prior.SCOUT[B]
VEHICLE, DEEP, SUBMIT = prior.VEHICLE, prior.DEEP, prior.SUBMIT
TURN = dict(game_id=prior.GAME, battle_round=2, active_player_id=A)
PHASE = dict(TURN, phase="shooting")
UNIT = dict(PHASE, unit_instance_id=SCOUT)


class Journal(prior.Journal):
    def __init__(self, viewer, data):
        self.viewer = viewer
        self.current = TURN
        self.meta, self.envelope = deepcopy(data.final)
        self.view = self.envelope["projection"]
        self.pending = prior.check.fresh.decision(self.view["pending_decision"])
        self.events = []
        self.pages = {"a2": (*data.final, data.last)}
        self.delta = data.last
        self.template = data.last["events"]
        self.move(A, 2)
        self.reaction(A)
        self.view["unit_display_by_id"] = {}
        for unit, models in prior.MODELS.items():
            sheet = {VEHICLE: "core-vehicle-monster", DEEP: "core-deep-strike-unit"}.get(
                unit, "core-intercessor-like-infantry")
            self.view["unit_display_by_id"][unit] = dict(datasheet_id=sheet)
            for model in models:
                self.view["model_display_by_id"][model]["datasheet_id"] = sheet
        self.offer("shoot", [DEEP, SCOUT, VEHICLE])
        self.select_normal()
        self.hold()
        self.offer("verify", [DEEP, VEHICLE])

    def save(self, stage, interaction, proposal=None):
        old, cursor = self.meta["session_revision"], self.meta["event_cursor"]
        revision = old + len(self.events)
        info = dict(session_revision=revision, event_cursor="cursor-" + self.key(),
                    projection_state_hash=prior.check.digest(self.key()))
        self.meta.update(info)
        self.envelope.update(info)
        r = self.pending
        self.meta["lifecycle_status"].update(actor_id=A, decision_type=r["decision_type"], pending_request_id=r["request_id"])
        request = dict(r, schema_version="decision-request-view-v6-viewer-identities", interaction=interaction,
                       is_parameterized=proposal is not None)
        self.view.update(projection_state_hash=info["projection_state_hash"], current_battle_phase="shooting",
                         pending_decision=request, pending_proposal=proposal)
        page = dict(self.delta, events=self.events, supplied_cursor=cursor, next_cursor=info["event_cursor"],
                    from_revision=old, to_revision=revision, projection_state_hash=info["projection_state_hash"])
        self.pages[stage] = deepcopy((self.meta, self.envelope, page))
        self.events = []

    def offer(self, stage, units):
        choices = {u: dict(unit_instance_id=u) for u in units}
        choices[prior.SKIP] = dict(PHASE, submission_kind=prior.SKIP, phase_body_status="shooting_phase_complete",
                                   skipped_unit_ids=units)
        self.issue(A, "select_shooting_unit", PHASE, choices)
        ui = dict(schema_version="interaction-descriptor-v2-variants", interaction_kind="entity_selection",
                  submission_kind="finite", proposal_kind=None, selected_entity_ids=[],
                  constraints=dict(candidate_option_ids=list(choices), entity_kinds=["unit"]))
        self.save(stage, ui)

    def select_normal(self):
        chosen = self.answer(SCOUT)
        self.add("shooting_unit_selected", dict(UNIT, **chosen, phase_body_status="unit_selected"))
        source = dict(UNIT, source_decision_request_id=chosen["request_id"], source_decision_result_id=chosen["result_id"])
        context = dict(source, legal_shooting_types=["normal"])
        choice = dict(source, shooting_type="normal", submission_kind="select_shooting_type")
        self.issue(A, "select_shooting_type", context, {"normal": choice})
        self.add("shooting_type_selection_requested", dict(context, request_id=self.pending["request_id"]))
        ids = self.answer("normal")
        self.add("shooting_type_selected", dict(UNIT, **ids, shooting_type="normal", phase_body_status="shooting_type_selected"))
        # Reuse the closer Scout fixture. Each player sees independent copy IDs and weapon order.
        views, _ = prior.prior.opening.skip.volley.squad.setup_views(self.viewer)
        request = views[-1]["pending_decision"]
        self.pending = prior.check.fresh.decision(request)
        proposal = self.pending["payload"]["proposal_request"]
        proposal.update(source)
        self.add("decision_requested", self.pending)
        self.add("shooting_declaration_requested", dict(source, request_id=self.pending["request_id"],
                 selected_shooting_type="normal", available_weapon_count=5, target_candidate_count=5,
                 visibility_cache_key=proposal["visibility_cache_key"]))
        self.save("declaration", request["interaction"], deepcopy(proposal))

    def hold(self):
        proposal = self.pending["payload"]["proposal_request"]
        body = dict(proposal_kind="shooting_declaration", player_id=A, battle_round=2, unit_instance_id=SCOUT,
                    proposal_request_id=self.pending["request_id"], visibility_cache_key=proposal["visibility_cache_key"],
                    source_decision_request_id=proposal["source_decision_request_id"],
                    source_decision_result_id=proposal["source_decision_result_id"], firing_deck_selection=None, declarations=[])
        ids = self.answer(SUBMIT, body)
        self.add("shooting_declaration_accepted", dict(UNIT, **ids, proposal_request_id=ids["request_id"],
                 visibility_cache_key=body["visibility_cache_key"], attack_pools=[], weapons_without_attacks=[],
                 one_shot_weapon_use_records=[], ranged_attack_history_record=None, ineligible_unit_instance_ids=[],
                 phase_body_status="declaration_accepted"))
        sequence = dict(sequence_id=self.viewer + "-empty-sequence", attacking_unit_instance_id=SCOUT)
        self.add("attack_sequence_models_attacked", dict(PHASE, **sequence, attack_phase="shooting", model_instance_ids=[]))
        self.add("attack_sequence_completed", dict(sequence, attacker_player_id=A))


class HoldTests(unittest.TestCase):
    split = prior.MatchTests.split

    def setUp(self):
        self.http = self.enterContext(patch.object(check.http.client, "HTTPConnection"))
        self.players = {p: prior.prior.fixture(p) for p in PLAYERS}
        self.pages = {p: Journal(p, data).pages for p, data in self.players.items()}
        root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.path = root / ("p4match494-" + "a" * 32 + ".json")
        for reader in (prior.check, check):
            self.enterContext(patch.dict(reader.main.__globals__, LOCAL=root))
        env = {prior.check.TOKENS[p]: "test-" + p for p in PLAYERS}
        env[prior.check.VARIABLE] = prior.SESSION
        self.enterContext(patch.dict(os.environ, env, clear=True))

    def observe(self, stage):
        # Keep the opening test's exact GET, viewer, cursor, close and redaction assertions.
        reader = check.run if stage in ("shoot", "declaration", "verify") else prior.check.run
        with patch.object(prior.check, "run", reader):
            result = prior.MatchTests.observe(self, stage)
        for call in self.http.call_args_list:
            self.assertEqual(call.args, ("127.0.0.1", 19159))
            self.assertEqual(call.kwargs, {"timeout": 30})
        return result

    def before(self, stage):
        for name in ("prepare", "checkpoint", "turn", "a2", "shoot", "declaration"):
            if name == stage:
                break
            self.observe(name)

    def reject(self, stage, cases):
        for row, field, bad in cases:
            with self.subTest(stage=stage, field=field), patch.dict(row, {field: bad}), self.assertRaises(SystemExit):
                self.observe(stage)
            self.assertFalse(self.path.with_suffix(f".late-{stage}.json").exists())

    def test_opening_then_two_player_reads_through_hold_and_rechecks(self):
        self.before("shoot")
        self.assertIn("34 decisions", self.observe("shoot"))
        self.assertIn("36 decisions", self.observe("declaration"))
        files = {p: p.read_bytes() for p in self.path.parent.glob("*.json")}
        self.assertEqual(len(files), 6)
        for p, data in files.items():
            self.assertNotIn(b"test-player", data)
            if ".late-" in p.name:
                self.assertNotIn(prior.SESSION.encode(), data)
                self.assertNotIn(b"weapon_instance_id", data)
        self.assertIn("36 decisions", self.observe("declaration"))
        self.assertIn("37 decisions", self.observe("verify"))
        self.assertIn("no attacks", self.observe("verify"))
        self.assertEqual({p: p.read_bytes() for p in self.path.parent.glob("*.json")}, files)

    def test_arrivals_decline_and_unanswered_shooters(self):
        self.before("shoot")
        _, page, delta = self.pages[B]["shoot"]
        view = page["projection"]
        events = delta["events"]
        arrived = [e["payload"] for e in events if e["event_type"] == "reinforcement_unit_arrived"]
        decline = next(e["payload"] for e in events if e["event_type"] == "stratagem_window_declined")
        models = view["battlefield_view"]["authoritative"]["models_by_id"]
        self.reject("shoot", [(arrived[1], "placement_kind", "strategic_reserves"),
                              (events[0]["payload"]["result"], "selected_option_id", DEEP),
                              (models[prior.MODELS[VEHICLE][0]]["pose"]["position"], "x_inches", 2),
                              (decline, "player_id", A),
                              (view["pending_decision"]["options"][-1]["payload"], "skipped_unit_ids", [SCOUT]),
                              (view["pending_decision"], "options", []),
                              (view["model_display_by_id"][prior.MODELS[DEEP][0]], "wounds_remaining", 1)])

    def test_scout_selection_normal_source_and_exact_declaration(self):
        self.before("declaration")
        _, page, delta = self.pages[A]["declaration"]
        view = page["projection"]
        proposal, request = view["pending_proposal"], view["pending_decision"]
        rows = [e["payload"] for e in delta["events"]]
        self.reject("declaration", [(rows[0]["result"], "selected_option_id", DEEP),
                                    (rows[1], "unit_instance_id", VEHICLE),
                                    (rows[2]["payload"], "source_decision_request_id", "old"),
                                    (rows[3], "legal_shooting_types", ["snap"]),
                                    (rows[4]["result"], "selected_option_id", "assault"),
                                    (rows[5], "shooting_type", "assault"),
                                    (rows[6], "request_id", "replaced"), (rows[7], "available_weapon_count", 4),
                                    (request["interaction"], "selected_entity_ids", [TARGET]),
                                    (request["interaction"]["submission_variants"][0], "variant_id", "other"),
                                    (proposal, "selected_shooting_type", "snap"),
                                    (proposal, "visibility_cache_key", "stale")])

    def test_inconsistent_rifle_inventory_even_when_request_and_projection_agree(self):
        self.before("declaration")
        _, page, delta = self.pages[B]["declaration"]
        view = page["projection"]
        # Keep both copies and the issued event consistent to exercise inventory checks.
        p = view["pending_proposal"]
        view["pending_decision"]["payload"]["proposal_request"] = p
        delta["events"][6]["payload"]["payload"]["proposal_request"] = p
        weapons = p["available_weapons"]
        candidate = next(c for c in p["target_candidates"] if c["is_legal"])
        self.reject("declaration", [(weapons[0], "weapon_instance_id", weapons[1]["weapon_instance_id"]),
                                    (weapons[2], "model_instance_id", weapons[3]["model_instance_id"]),
                                    (candidate, "target_unit_instance_id", SCOUT), (candidate, "shooting_types", ["snap"]),
                                    (candidate, "target_visible_model_ids", []), (candidate, "is_legal", False),
                                    (candidate["weapon_ability_selection_context"], "source_request_id", "other")])

    def test_read_only_declaration_repeat_rejects_changed_view(self):
        self.before("verify")
        old = self.path.with_suffix(".late-declaration.json")
        original = old.read_bytes()
        meta, page, delta = self.pages[B]["declaration"]
        for item in (meta, page, page["projection"], delta):
            item.update(projection_state_hash="e" * 64)
        with self.assertRaisesRegex(SystemExit, "changed during review"):
            self.observe("declaration")
        self.assertEqual(old.read_bytes(), original)

    def test_one_empty_answer_no_attacks_or_extra_events(self):
        self.before("verify")
        _, _, delta = self.pages[B]["verify"]
        events = delta["events"]
        record, accepted, participants, completed, issued = [e["payload"] for e in events]
        answer = record["result"]
        self.reject("verify", [(record["request"], "actor_id", B), (answer, "selected_option_id", "skip"),
                               (answer, "request_id", "other"), (answer["payload"], "declarations", [{}]),
                               (answer["payload"], "firing_deck_selection", {}),
                               (answer["payload"], "source_decision_result_id", "old"),
                               (accepted, "attack_pools", [{}]), (accepted, "weapons_without_attacks", [{}]),
                               (accepted, "one_shot_weapon_use_records", [{}]), (accepted, "ranged_attack_history_record", {}),
                               (accepted, "ineligible_unit_instance_ids", [VEHICLE]), (accepted, "result_id", "other"),
                               (participants, "model_instance_ids", [prior.MODELS[SCOUT][0]]),
                               (completed, "attacker_player_id", B), (completed, "sequence_id", "other"),
                               (issued, "request_id", answer["request_id"]), (events[2], "event_type", "dice_rolled"),
                               (delta, "events", events + [events[0]]), (delta, "events", events[:-1])])

    def test_only_vehicle_deep_strike_and_matching_completion_option_remain(self):
        self.before("verify")
        _, page, delta = self.pages[A]["verify"]
        request = page["projection"]["pending_decision"]
        delta["events"][-1]["payload"]["options"] = request["options"]
        first, vehicle, skip = request["options"]
        self.reject("verify", [(request["interaction"]["constraints"], "candidate_option_ids", [DEEP, SCOUT, prior.SKIP]),
                               (first, "payload", dict(unit_instance_id=SCOUT)), (vehicle, "option_id", DEEP),
                               (skip["payload"], "skipped_unit_ids", [VEHICLE, DEEP]),
                               (skip["payload"], "skipped_unit_ids", [DEEP, VEHICLE, SCOUT])])

    def test_independent_cursors_and_unchanged_public_state(self):
        self.before("verify")
        meta, page, delta = self.pages[B]["verify"]
        view = page["projection"]
        old = self.pages[B]["declaration"][2]["events"][0]
        events = delta["events"]
        models = view["battlefield_view"]["authoritative"]["models_by_id"]
        self.reject("verify", [(meta, "server_contract_version", "49.3.0"), (meta["visibility"], "player_id", A),
                               (page, "event_cursor", "stale"), (delta, "has_more", True), (delta, "resync_required", True),
                               (delta, "supplied_cursor", self.pages[A]["verify"][2]["supplied_cursor"]),
                               (delta, "next_cursor", self.pages[A]["verify"][2]["next_cursor"]),
                               (events[1], "event_id", old["event_id"]), (events[0], "sequence_number", 0),
                               (events[0]["payload"]["result"], "result_id", old["payload"]["result"]["result_id"]),
                               (view, "viewer_player_id", A), (view, "active_player_id", B), (view, "battle_round", 1),
                               (view["public_command_point_ledgers"][0], "command_points", 2),
                               (view["public_command_point_ledgers"][1]["transactions"][1], "amount", 0),
                               (view["public_victory_point_ledgers"][0], "victory_points", False),
                               (view, "public_stratagem_use_records", [{}]),
                               (view["model_display_by_id"][prior.MODELS[SCOUT][0]], "wounds_remaining", 1),
                               (models[prior.MODELS[TARGET][0]]["pose"]["position"], "x_inches", 2)])

    def test_consistent_but_different_public_shooter_order_is_detected(self):
        self.before("verify")
        _, page, delta = self.pages[B]["verify"]
        request = page["projection"]["pending_decision"]
        first, second, skip = request["options"]
        skip["payload"]["skipped_unit_ids"] = [VEHICLE, DEEP]
        request["options"] = [second, first, skip]
        request["interaction"]["constraints"]["candidate_option_ids"] = [VEHICLE, DEEP, prior.SKIP]
        delta["events"][-1]["payload"]["options"] = request["options"]
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            self.observe("verify")

    def test_missing_mixed_or_reused_checkpoints_block_before_http(self):
        self.before("a2")
        with self.assertRaises(SystemExit):
            self.observe("shoot")
        self.http.assert_not_called()
        self.observe("a2")
        with self.assertRaises(SystemExit):
            self.observe("declaration")
        self.http.assert_not_called()
        self.observe("shoot")
        with self.assertRaises(SystemExit):
            self.observe("verify")
        self.http.assert_not_called()
        with self.assertRaisesRegex(SystemExit, "already exists"):
            self.observe("shoot")
        self.http.assert_not_called()
        with patch.dict(os.environ, {prior.check.VARIABLE: "unrelated"}), self.assertRaises(SystemExit):
            self.observe("declaration")
        self.http.assert_not_called()
        file = self.path.with_suffix(".late-shoot.json")
        saved = json.loads(file.read_bytes())
        saved["pages"][B]["viewer"] = A
        file.write_text(json.dumps(saved))
        with self.assertRaises(SystemExit):
            self.observe("declaration")
        self.http.assert_not_called()

    def test_invalid_inputs_and_transport_errors_are_private(self):
        for args in (["--bad-" + prior.SESSION], ["--verify", "private"], ["--shoot", str(self.path), prior.SESSION]):
            with self.assertRaises(SystemExit) as caught:
                check.run(args)
            self.assertNotIn(prior.SESSION, str(caught.exception))
            self.assertNotIn("private.json", str(caught.exception))
        self.http.assert_not_called()
        self.before("shoot")
        with patch.dict(os.environ, {prior.check.TOKENS[B]: "test-" + A}), self.assertRaises(SystemExit):
            self.observe("shoot")
        self.http.assert_not_called()
        self.http.return_value.getresponse.side_effect = OSError(prior.SESSION + " test-player-a")
        with redirect_stdout(io.StringIO()) as output, self.assertRaises(SystemExit) as caught:
            check.run(["--shoot", str(self.path)])
        self.assertNotIn(prior.SESSION, str(caught.exception) + output.getvalue())
        self.assertNotIn("test-player", str(caught.exception) + output.getvalue())


if __name__ == "__main__":
    unittest.main()
