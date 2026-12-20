"""Synthetic Core 49.4.0 two-target Charge Move. No transport or credentials."""

import importlib.util
import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch
from urllib.parse import urlencode

here = Path(__file__).parent
spec = importlib.util.spec_from_file_location("pair_move", here / "prepare_p4_charge_pair494.py")
ch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ch)
base = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_multi_charge494.py")))
impact = SimpleNamespace(**runpy.run_path(str(ch.pair.root / "tests/migration/test_prepare_p5_crushing_impact.py")))
A, B, GAME, SESSION = base.A, base.B, base.GAME, base.SESSION
HERO, LORD, UNIT = base.HERO, base.LORD, base.B_LORD
PAIR, MODEL = [HERO, LORD], base.ch.MODELS[UNIT]
TURN = dict(game_id=GAME, phase="charge", active_player_id=B, battle_round=1)


def window(viewer):
    req = impact.offer(viewer)
    payload = req["payload"]
    ctx = payload["stratagem_context"]
    ctx["game_id"] = GAME
    use = req["options"][0]
    use["payload"]["context"] = deepcopy(ctx)
    hero = deepcopy(use)
    hero["option_id"] = "use-hero-" + viewer
    hero["payload"]["effect_selection"]["enemy_target_unit_instance_id"] = HERO
    req["options"].insert(0, hero)
    opening = dict(**TURN, player_id=B, request_id=req["request_id"], stratagem_context=deepcopy(ctx),
                   timing_participant_id=payload["timing_participant_id"])
    return req, opening


def completed(viewer, key, result_id):
    poses = [base.ch.pose(p) for p in ((29.5, 57.46, 180), (26.25, 57.46, 180))]
    witness = dict(model_paths=[dict(model_id=MODEL, poses=deepcopy(poses))])
    payload = dict(proposal_kind="charge_move", movement_phase_action="charge_move", movement_mode="charge",
                   proposal_request_id=key, unit_instance_id=UNIT, charge_target_unit_instance_ids=PAIR.copy(),
                   witness=deepcopy(witness))
    valid = dict(is_valid=True, violations=[])
    validation = dict(**deepcopy(valid), proposal_request_id=key, proposal_kind="charge_move", status="valid")
    common = dict(start_pose=poses[0], end_pose=poses[1])
    displacement = dict(**deepcopy(common), source_phase="charge", displacement_kind="charge_move",
                        source_step="charge_move", model_instance_id=MODEL, path_witness=witness)
    batch = dict(placements=[], removals=[], displacements=[displacement])
    segment = dict(**deepcopy(common), segment_index=0, model_id=MODEL, measurement_point="pose_anchor",
                   distance_inches=3.25)
    budget = dict(max_distance_inches=9., straight_line_distance_inches=3.25, total_distance_inches=3.25,
                  remaining_distance_inches=5.75, exceeded_by_inches=0.)
    distance = dict(model_id=MODEL, segments=[segment], rotation_events=[], budget=budget)
    path = dict(**deepcopy(valid), movement_distance_witness=deepcopy(distance))
    terrain = dict(**deepcopy(valid), segments=[])
    movement = dict(**common, model_instance_id=MODEL, movement_mode="charge", maximum_distance_inches=9.,
                    movement_distance_witness=distance, path_validation_result=path, terrain_path_legality_result=terrain)
    coherent = dict(status="coherent", unit_instance_id=UNIT, model_instance_ids=[MODEL],
                    offending_model_instance_ids=[], violations=[])
    gaps = dict(target_distances_before_inches={LORD: 3.75, HERO: 3.9607},
                target_distances_after_inches={LORD: 0.5, HERO: 0.9107}, engaged_target_unit_instance_ids=PAIR.copy(),
                preferred_distance_target_unit_instance_ids=PAIR.copy())
    ok = dict(status="satisfied", distance_lower_bound_inches=None, alternative_witness=None)
    model = dict(**deepcopy(gaps), model_instance_id=MODEL, component_unit_instance_id=UNIT,
                 source_rule_id="gw-11e-core-charge:model-endpoints", engagement_reachability=ok,
                 preferred_reachability=deepcopy(ok))
    endpoint = dict(**gaps, model_endpoints=[model], selected_target_unit_instance_ids=PAIR.copy(),
                    non_target_engaged_unit_instance_ids=[])
    effect = dict(effect_id="effect-" + viewer, source_rule_id="core-rules:charge:fights-first",
                  owner_player_id=B, target_unit_instance_ids=[UNIT], started_battle_round=1, started_phase="charge",
                  expiration=dict(expiration_kind="end_turn", battle_round=1, phase=None, player_id=B),
                  effect_payload=dict(effect_kind="charge_grants_fights_first", proposal_request_id=key,
                                      decision_result_id=result_id))
    done = dict(**TURN, unit_instance_id=UNIT, movement_mode="charge", request_id=key, proposal_request_id=key,
                result_id=result_id, maximum_distance_inches=9., selected_target_unit_instance_ids=PAIR.copy(),
                phase_body_status="charge_move_completed", proposal_validation=validation, transition_batch=batch,
                model_movements=[movement], path_validation_results=[deepcopy(path)],
                terrain_path_legality_results=[deepcopy(terrain)], coherency_result=coherent, endpoint_witness=endpoint,
                fly_charge_policy=dict(take_to_the_skies=False), persisting_effect=effect)
    return payload, done


def fixture(viewer, revision):
    p = base.fixture(viewer, revision)
    for view in (p.before, p.after):
        view["public_command_point_ledgers"][0]["transactions"].append(dict(event_id="private-" + viewer))
        view["public_victory_point_ledgers"][1]["transactions"].append(dict(request_id="local-" + viewer))
    issued = deepcopy(p.events[2]["payload"])
    key, result_id = issued["request_id"], "result-move-" + viewer
    body, done = completed(viewer, key, result_id)
    result = dict(request_id=key, actor_id=B, decision_type=issued["decision_type"], result_id=result_id,
                  selected_option_id="submit_parameterized_payload", payload=body)
    recorded = dict(record_id="record-move-" + viewer, request=issued, result=result)
    asked, opened = window(viewer)
    ui = dict(schema_version=base.INTERACTION, submission_kind="finite", interaction_kind="opportunity_window",
              constraints=dict(candidate_option_ids=[o["option_id"] for o in asked["options"]]))
    request = dict(deepcopy(asked), schema_version=base.SCHEMA, is_parameterized=False, interaction=ui)
    p.final = dict(deepcopy(p.after), pending_proposal=None, pending_decision=request, projection_state_hash="c" * 64)
    p.rows = p.final["battlefield_view"]["authoritative"]["models_by_id"]
    p.rows[MODEL]["pose"]["position"]["x_inches"] = 26.25
    rows = [("decision_recorded", "record", recorded), ("charge_move_completed", "move", done),
            ("decision_requested", "ask", asked), ("move_completed_stratagem_window_opened", "open", opened)]
    p.start = p.revision + len(p.events)
    p.delta = [dict(event_type=kind, event_id=name + "-" + viewer, payload=payload, sequence_number=p.start + i)
               for i, (kind, name, payload) in enumerate(rows, 1)]
    p.issued, p.body, p.done, p.asked, p.opened = issued, body, done, asked, opened
    return p


class PairMoveTests(unittest.TestCase):
    def setUp(self):
        self.players = {p: fixture(p, n) for p, n in ((A, 180), (B, 193))}
        self.step = "targets"
        self.printed = self.enterContext(patch.object(ch, "print", create=True))
        self.enterContext(patch.object(ch, "os", SimpleNamespace(environ={ch.ENV: SESSION})))
        self.commands = self.enterContext(patch.object(ch.ow, "command", side_effect=self.command))
        self.projections = self.enterContext(patch.object(ch.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(ch.core, "request", side_effect=self.read))
        targets = {}
        for viewer in (A, B):
            frame = ch.pair.snapshot(SESSION, viewer, ch.pair.TARGETS)
            frame.row.update(option="charge-targets:0002",
                             summary=ch.digest(ch.pair.public_summary(frame.issued["payload"], frame.points)))
            targets[viewer] = frame.row
        saved = dict(session_id=SESSION, version="49.4.0", build=ch.ow.BUILD, baseline=targets)
        self.enterContext(patch.object(ch.pair, "prepare", return_value=saved))

    def command(self, session, actor, revision, submission, key, *, prefix):
        self.assertEqual(self.step, "targets")
        self.assertEqual((session, actor, revision, key, prefix),
                         (SESSION, B, 193, self.players[B].before["pending_decision"]["request_id"], "p4chargepair494-"))
        self.assertEqual(submission, dict(submission_kind="finite_option", option_id="charge-targets:0002"))
        self.step = "move"

    def projection(self, session, viewer):
        self.assertEqual(session, SESSION)
        p = self.players[viewer]
        if self.step == "targets":
            return p.revision, p.before
        if self.step == "move":
            return p.start, p.after
        return p.start + len(p.delta), p.final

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
        self.assertIn(self.step, ("move", "final"))
        start, events = (p.revision, p.events) if self.step == "move" else (p.start, p.delta)
        cursor = f"{viewer}-{start}"
        self.assertEqual(path, f"/sessions/{SESSION}/events?" + urlencode(dict(cursor=cursor, limit=500)))
        return dict(schema_version="event-delta-v6-viewer-identities", visibility_role="player",
                    session_id=SESSION, game_id=GAME, supplied_cursor=cursor, from_revision=start, to_revision=n,
                    events=events, has_more=False, resync_required=False, projection_state_hash=view["projection_state_hash"])

    def ready(self):
        saved = json.loads(json.dumps(ch.prepare()))
        self.assertEqual(self.step, "move")
        self.commands.assert_called_once()
        self.assertEqual([c.args[0] for c in self.reads.call_args_list if "/events?" in c.args[1]], [A, B])
        self.reads.reset_mock()
        self.projections.reset_mock()
        self.commands.reset_mock()
        self.step = "final"
        return saved

    def test_one_selection_then_read_only_both_views(self):
        saved = self.ready()
        self.assertEqual([saved["baseline"][v]["revision"] for v in (A, B)], [184, 197])
        self.assertNotEqual(saved["baseline"][A]["request"], saved["baseline"][B]["request"])
        self.assertNotIn("private-", json.dumps(saved))
        self.assertLess(len(json.dumps(saved)), 8192)
        ch.verify(saved)
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.commands.assert_not_called()
        self.printed.assert_called_once()
        summary = self.printed.call_args.args[0]
        for text in ("3.25 in", "Khârn", "0.91 in", "0.50 in", "2 CP and 0 VP", "Fights First", "unanswered"):
            self.assertIn(text, summary)
        for text in ("private-", GAME, UNIT, "result-move-"):
            self.assertNotIn(text, summary)

    def test_stale_offer_blocks_command(self):
        self.players[B].before["pending_decision"]["request_id"] = "different-request"
        with self.assertRaises(SystemExit):
            ch.prepare()
        self.commands.assert_not_called()

    def test_failed_command_has_no_retry(self):
        self.commands.side_effect = OSError("interrupted")
        with self.assertRaises(OSError):
            ch.prepare()
        self.commands.assert_called_once()

    def test_wrong_selection_in_other_view_stops_without_resubmission(self):
        self.players[A].events[1]["payload"]["target_ids"] = [HERO]
        with self.assertRaises(SystemExit):
            ch.prepare()
        self.commands.assert_called_once()

    def test_receipt_or_session_mismatch_blocks_all_reads(self):
        saved = self.ready()
        for key, value in (("revision", True), ("viewer", A), ("summary", "f" * 64)):
            with patch.dict(saved["baseline"][B], {key: value}), self.assertRaises(SystemExit):
                ch.verify(saved)
        with patch.dict(ch.os.environ, {ch.ENV: "session-p5chargepair494-" + "1" * 32}), self.assertRaises(SystemExit):
            ch.verify(saved)
        self.projections.assert_not_called()
        self.reads.assert_not_called()
        self.commands.assert_not_called()

    def mutations(self, saved, changes):
        for obj, key, value in changes:
            with self.subTest(key=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                ch.verify(saved)
        self.commands.assert_not_called()
        self.printed.assert_not_called()

    def test_issued_identity_targets_and_path(self):
        saved = self.ready()
        p = self.players[B]
        path, = p.body["witness"]["model_paths"]
        self.mutations(saved, [(p.delta[0], "sequence_number", 700), (p.delta[3], "event_type", "decision_recorded"),
                               (p.issued, "request_id", self.players[A].issued["request_id"]),
                               (p.body, "charge_target_unit_instance_ids", [LORD]),
                               (p.body, "charge_target_unit_instance_ids", list(reversed(PAIR))),
                               (p.body, "proposal_request_id", "unrelated"), (path, "model_id", base.ch.MODELS[HERO]),
                               (path, "poses", path["poses"] * 2), (path["poses"][0]["position"], "z", False),
                               (path["poses"][1]["facing"], "degrees", 170)])

    def test_projection_damage_spend_and_board(self):
        saved = self.ready()
        p = self.players[A]
        self.mutations(saved, [(p.final, "public_stratagem_use_records", [{}]),
                               (p.final["public_command_point_ledgers"][1], "command_points", 1),
                               (p.final["public_victory_point_ledgers"][0], "victory_points", 1),
                               (p.final["model_display_by_id"][MODEL], "wounds_remaining", 23),
                               (p.rows[MODEL]["pose"]["position"], "x_inches", 26.5),
                               (p.rows[base.ch.MODELS[HERO]]["pose"]["position"], "y_inches", 54.25),
                               (p.final["battlefield_view"]["authoritative"], "objectives_by_id", {})])

    def test_resolution_witness_terrain_coherency_effect(self):
        saved = self.ready()
        done = self.players[B].done
        end, effect = done["endpoint_witness"], done["persisting_effect"]
        move, = done["model_movements"]
        self.mutations(saved, [(done["proposal_validation"], "is_valid", False),
                               (done["transition_batch"]["displacements"][0], "path_witness", {}),
                               (move["movement_distance_witness"]["budget"], "total_distance_inches", 3.5),
                               (move["terrain_path_legality_result"], "is_valid", False),
                               (done["coherency_result"], "status", "incoherent"),
                               (end, "engaged_target_unit_instance_ids", [HERO]),
                               (end["model_endpoints"][0]["target_distances_after_inches"], HERO, 1.25),
                               (effect, "owner_player_id", A), (effect["expiration"], "player_id", A),
                               (effect["effect_payload"], "decision_result_id", "other")])

    def test_pending_response_must_bind_both_choices_to_completed_move(self):
        saved = self.ready()
        p = self.players[A]
        req = p.final["pending_decision"]
        self.mutations(saved, [(p.opened, "timing_participant_id", "other"), (req, "actor_id", A),
                               (req["interaction"], "submission_kind", "parameterized")])
        # Keep the projection and decision event in agreement, isolating rule and effect checks.
        for request in (p.asked, req):
            request["options"][0]["payload"]["effect_selection"]["enemy_target_unit_instance_id"] = LORD
        with self.assertRaisesRegex(SystemExit, "Crushing Impact targets"):
            ch.verify(saved)
        self.commands.assert_not_called()


if __name__ == "__main__":
    unittest.main()
