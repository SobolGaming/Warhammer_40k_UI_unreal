"""Synthetic player histories only. The HTTP connection never reaches a host."""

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

here = Path(__file__).resolve().parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p4_match494.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_fresh_round494.py")))
A, B = PLAYERS = prior.PLAYERS
GAME, SESSION, MODELS = prior.GAME, prior.SESSION, prior.opening.UNITS
SCOUT, DEEP, VEHICLE = prior.SCOUT, prior.DEEP, prior.STRATEGIC
UNITS = {A: [VEHICLE, DEEP, SCOUT[A]], B: [SCOUT[B]]}
POINTS = {VEHICLE: [(7, 57)], DEEP: [(2, 56), (2, 58), (4, 58)]}
SUBMIT = "submit_parameterized_payload"
SKIP = "complete_shooting_phase"
RULE = "gw-11e-core-rules:movement-phase:move-units-step"


def final_result(viewer):
    windows = []
    for kind, name in (("end_of_round", "battle_round_end"), ("end_of_game", "end_of_battle"),
                       ("end_of_game", "turn_end_round_five_going_second")):
        windows.append(dict(window_id=viewer + name, game_id=GAME, battle_round=5, window_kind=kind, window=name,
                            source_id=f"policy:window:{kind}:{name}"))
    final = [dict(player_id=p, victory_points=0) for p in PLAYERS]
    scores = [dict(row, raw_victory_points=0, raw_primary_vp=0, raw_secondary_vp=0, raw_battle_ready_vp=0,
                   raw_other_vp=0, capped_primary_vp=0, capped_secondary_vp=0, capped_battle_ready_vp=0,
                   capped_other_vp=0, cap_adjustment=0) for row in final]
    audit = dict(policy_source_id="policy", primary_vp_cap=45, secondary_vp_cap=45, battle_ready_vp_cap=10,
                 total_vp_cap=100, scoring_windows=windows, player_scores=scores)
    assignments = [dict(player_id=A, force_disposition_id="take-and-hold", primary_mission_id="primary-immovable-object"),
                   dict(player_id=B, force_disposition_id="purge-the-foe", primary_mission_id="primary-unstoppable-force")]
    return dict(game_id=GAME, result_id="outcome-" + viewer, battle_round=5, game_length_battle_rounds=5,
                final_scores=final, scoring_audit=audit, primary_mission_assignments=assignments,
                mission_pack_id="11e-warhammer-event-companion-2026-07", winner_player_ids=[A, B], is_draw=True)


class Journal:
    def __init__(self, viewer, data, *, reorder_movers=False, reorder_offer=False, reorder_skip=False):
        self.reorder_movers = reorder_movers
        self.reorder_offer = reorder_offer
        self.reorder_skip = reorder_skip
        self.viewer = viewer
        self.meta, self.envelope = deepcopy(data.final)
        self.view = self.envelope["projection"]
        self.pending = check.fresh.decision(self.view["pending_decision"])
        self.events = []
        self.pages = {"a2": (*data.final, data.last)}
        self.delta = data.last
        self.template = data.last["events"]
        for number in range(2, 6):
            for actor in PLAYERS:
                self.current = dict(game_id=GAME, battle_round=number, active_player_id=actor)
                self.move(actor, number)
                self.reaction(actor)
                self.shooting(actor, number)
                self.transition(actor, number)

    def key(self):
        return f"{self.viewer}-{self.meta['session_revision'] + len(self.events) + 1}"

    def add(self, kind, row):
        self.events.append(dict(event_id="event-" + self.key(), event_type=kind, payload=deepcopy(row),
                                sequence_number=self.meta["session_revision"] + len(self.events) + 1))

    def issue(self, actor, kind, payload, options):
        self.pending = dict(request_id="request-" + self.key(), actor_id=actor, decision_type=kind,
                            payload=payload, options=[dict(option_id=k, payload=v) for k, v in options.items()])
        self.add("decision_requested", self.pending)

    def answer(self, choice, payload=None):
        r = self.pending
        if payload is None:
            payload, = (o["payload"] for o in r["options"] if o["option_id"] == choice)
        ids = dict(request_id=r["request_id"], result_id="answer-" + self.key())
        result = dict(ids, actor_id=r["actor_id"], decision_type=r["decision_type"], selected_option_id=choice,
                      payload=payload)
        self.add("decision_recorded", dict(request=r, result=result, record_id="record-" + self.key()))
        return ids

    def save(self, stage):
        old, cursor = self.meta["session_revision"], self.meta["event_cursor"]
        revision = old + len(self.events)
        info = dict(session_revision=revision, event_cursor="cursor-" + self.key(), projection_state_hash=check.digest(self.key()))
        self.meta.update(info)
        self.envelope.update(info)
        self.view.update(projection_state_hash=info["projection_state_hash"])
        if stage != "verify":
            r = self.pending
            self.meta["lifecycle_status"].update(actor_id=r["actor_id"], decision_type=r["decision_type"],
                                                 pending_request_id=r["request_id"])
            self.view.update(battle_round=r["payload"]["battle_round"], active_player_id=r["actor_id"],
                             current_battle_phase=r["payload"]["phase"], pending_decision=dict(r, is_parameterized=False,
                             schema_version="decision-request-view-v6-viewer-identities"))
        page = dict(self.delta, events=self.events, supplied_cursor=cursor, next_cursor=info["event_cursor"],
                    from_revision=old, to_revision=revision, projection_state_hash=info["projection_state_hash"])
        self.pages[stage] = deepcopy((self.meta, self.envelope, page))
        self.events = []

    def select(self, turn, remaining):
        offer = {u: dict(unit_instance_id=u, unit_location="battlefield" if u == SCOUT[A] or u == SCOUT[B]
                         or turn["battle_round"] != 2 else "strategic_reserves",
                         component_unit_instance_ids=[u], model_instance_ids=MODELS[u][::-1]) for u in remaining}
        self.issue(turn["active_player_id"], "select_movement_unit", dict(turn, phase="movement", source_rule_id=RULE), offer)

    def move(self, actor, number):
        remaining = UNITS[actor].copy()
        if number > 2:
            remaining.reverse()
            if self.reorder_movers and actor == A and number == 3:
                remaining[0], remaining[1] = remaining[1], remaining[0]
        move = dict(self.current, phase="movement")
        while remaining:
            unit = remaining.pop(0)
            ids = self.answer(unit)
            reserve = number == 2 and unit in POINTS
            location = "strategic_reserves" if reserve else "battlefield"
            ctx = dict(move, source_rule_id=RULE, unit_instance_id=unit)
            self.add("movement_unit_selected", dict(ctx, **ids, unit_location=location, phase_body_status="unit_selected"))
            if reserve:
                self.arrive(ctx, unit)
            else:
                hold = dict(unit_instance_id=unit, movement_phase_action="remain_stationary", witness=None,
                            movement_inches=0, model_movements=[])
                self.issue(actor, "select_movement_action", ctx, {"remain_stationary": hold, "normal_move": {}})
                ids = self.answer("remain_stationary")
                self.add("movement_activation_completed", dict(move, **hold, **ids, phase_body_status="activation_complete"))
            if remaining:
                self.select(self.current, remaining)
        self.add("move_units_completed", dict(move, step="move_units", unarrived_reserve_count=0,
                                              phase_body_status="move_units_complete"))

    def arrive(self, ctx, unit):
        kind = "deep_strike" if unit == DEEP else "strategic_reserves"
        reserve = dict(unit_instance_id=unit, reserve_kind=kind, reserve_origin="declare_battle_formations")
        action = dict(reserve, movement_phase_action="ingress", unit_location="strategic_reserves")
        self.issue(A, "select_movement_action", ctx, {"remain_stationary": {}, "ingress": action})
        ids = self.answer("ingress")
        scope = dict(self.current, phase="movement", unit_instance_id=unit, step="move_units")
        self.add("reinforcement_unit_selected", dict(scope, **ids, selected_move_type="ingress",
                                                     phase_body_status="reinforcement_unit_selected"))
        source = dict(source_decision_result_id=ids["result_id"], source_decision_request_id=ids["request_id"],
                      spatial_context_hash="f" * 64, request_id="request-" + self.key(),
                      placement_kinds=[kind], proposal_kind=kind + "_placement")
        members = MODELS[unit][::-1]
        state = dict(reserve, player_id=A, status="in_reserves", source_rule_ids=[kind], arrived_battle_round=None,
                     arrived_phase=None, embarked_unit_instance_ids=[], post_arrival_restrictions=[],
                     large_model_exception_used=False, destroyed_at_end_of_battle=False)
        context = dict(model_instance_ids=members, component_unit_instance_ids=[unit], step="move_units",
                       reserve_state=state)
        prop = dict(source, game_id=GAME, battle_round=2, phase="movement", actor_id=A, decision_type="submit_placement_proposal",
                    unit_instance_id=unit, movement_phase_action=None, context=context)
        self.issue(A, prop["decision_type"], dict(proposal_request=prop), {SUBMIT: dict(submission_kind="parameterized")})
        self.add("placement_proposal_requested", dict(scope, **source, phase_body_status="placement_proposal_required"))
        owner = dict(player_id=A, army_id="army-alpha", unit_instance_id=unit)
        rows, transitions = [], []
        for model, (x, y) in zip(members, POINTS[unit], strict=True):
            pose = dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=0))
            rows.append(dict(owner, model_instance_id=model, pose=pose))
            transitions.append(dict(model_instance_id=model, pose=pose, source_phase="movement", source_step="move_units",
                                    source_rule_id=kind, placement_kind=kind, source_event_id=None))
            projected = dict(position=dict(x_inches=x, y_inches=y, z_inches=0), facing_degrees=0)
            self.view["battlefield_view"]["authoritative"]["models_by_id"][model].update(state="placed", pose=projected)
            wounds = 12 if unit == VEHICLE else 2
            self.view["model_display_by_id"][model] = dict(model_instance_id=model, unit_instance_id=unit,
                                                            visible_status="visible", starting_wounds=wounds, wounds_remaining=wounds)
        placement = dict(owner, model_placements=rows)
        ids = self.answer(SUBMIT, dict(unit_instance_id=unit, proposal_kind=kind + "_placement", placement_kind=kind,
                                      proposal_request_id=source["request_id"], attempted_placement=placement))
        batch = dict(displacements=[], removals=[], placements=transitions[::-1])
        rules = dict(rules_unit_instance_id=unit, component_unit_placements=[placement])
        self.add("reinforcement_unit_arrived", dict(scope, **ids, player_id=A, movement_phase_action="set_up",
                 component_unit_instance_ids=[unit], placement_kind=kind, phase_body_status="reinforcement_unit_arrived",
                 large_model_exception_used=False, post_arrival_restrictions=[], rules_unit_placement=rules,
                 transition_batch=batch))

    def reaction(self, actor):
        # Reuse the public B1 decline, relabeling its timing, identities and responder.
        begin = next(i for i, e in enumerate(self.template) if e["event_type"] == "end_boundary_objective_control_determined")
        end = next(i for i, e in enumerate(self.template) if e["event_type"] == "battle_phase_completed")
        segment = json.loads(json.dumps(self.template[begin:end + 3]).replace(self.viewer + "-second-", self.key() + "-"))

        def update(item):
            if isinstance(item, list):
                for value in item:
                    update(value)
            if isinstance(item, dict):
                for key in item.keys() & self.current.keys():
                    item[key] = self.current[key]
                if actor == A:
                    for key in item.keys() & {"actor_id", "player_id"}:
                        item[key] = B
                    if "eligible_player_ids" in item:
                        item["eligible_player_ids"] = [B]
                for value in item.values():
                    update(value)
        update(segment)
        for event in segment:
            self.add(event["event_type"], event["payload"])

    def shooting(self, actor, number):
        phase = dict(self.current, phase="shooting")
        offered = sorted(UNITS[actor])
        if self.reorder_offer and number == 3:
            offered.reverse()
        skipped = offered[::-1] if self.reorder_skip and number == 3 else offered
        done = dict(phase, skipped_unit_ids=skipped, phase_body_status="shooting_phase_complete")
        choices = {u: dict(unit_instance_id=u) for u in offered}
        choices[SKIP] = dict(done, submission_kind=SKIP)
        self.issue(actor, "select_shooting_unit", phase, choices)
        if actor == B and number == 5:
            self.save("shoot")
        self.answer(SKIP)
        self.add("shooting_phase_completion_declared", done)
        self.add("shooting_phase_completed", dict(done, phase_body_status="complete"))

    def transition(self, actor, number):
        # The opening fixture also supplies the automatic empty Charge/Fight and
        # Command sequences. Preserve the two different turn boundaries.
        following = dict(game_id=GAME, active_player_id=B if actor == A else A, battle_round=number + int(actor == B))
        final = number == 5 and actor == B
        seen = False
        for event in self.template:
            kind = event["event_type"]
            if not seen:
                seen = kind == "shooting_phase_completed"
                continue
            payload = deepcopy(event["payload"])
            timing = payload.get("timing_window", {})
            trigger = timing.get("descriptor", {}).get("trigger_kind")
            if trigger in ("start_battle_round", "end_battle_round") and actor == A:
                continue
            if kind == "primary_turn_start_evidence_recorded" and final:
                continue
            if kind == "battle_phase_completed" and payload["completed_phase"] == "fight" and final:
                self.add(kind, dict(payload, battle_round=5, active_player_id=None, next_phase=None))
                self.finish()
                return
            if kind == "decision_requested":
                self.select(following, UNITS[following["active_player_id"]])
                self.save(("b" if actor == A else "a") + str(following["battle_round"]))
                return
            for item in (payload, timing, payload.get("fight_phase_state", {}), payload.get("checkpoint", {})):
                if "battle_round" in item:
                    scope = self.current if item["battle_round"] == 1 else following
                    item["battle_round"] = scope["battle_round"]
                    if "active_player_id" in item:
                        item["active_player_id"] = A if trigger == "end_battle_round" else scope["active_player_id"]
            if kind == "command_points_gained":
                p = payload["player_id"]
                source = f"gw-11e-core-rules:command-phase:gain-core-cp:round-{following['battle_round']:02}:active-{following['active_player_id']}"
                payload.update(source_id=source)
                tx = payload["transaction"]
                tx.update(source_id=source, transaction_id="tx-" + self.key(), battle_round=following["battle_round"])
                ledger, = (r for r in self.view["public_command_point_ledgers"] if r["player_id"] == p)
                ledger["transactions"].append(tx)
                ledger["command_points"] += 1
            if kind == "command_step_started":
                if actor == A:
                    # Ledger order is independent of the order of the CP grants.
                    first, second = self.events[-2:]
                    first["payload"], second["payload"] = second["payload"], first["payload"]
                payload["command_point_gains"] = [event["payload"] for event in self.events[-2:]]
            if kind == "battle_shock_step_snapshot_created":
                payload["battle_shock_candidate_inventory"] = [
                    dict(unit_instance_id=unit) for unit in UNITS[following["active_player_id"]]]
            self.add(kind, payload)

    def finish(self):
        result = final_result(self.viewer)
        self.add("game_completed", result)
        message = "Game ended after configured battle rounds."
        self.meta.update(session_state="terminal", terminal_reason=dict(code="game_complete", message=message))
        self.meta["lifecycle_status"].update(status_kind="terminal", stage="complete", payload=result, message=message,
                                              pending_request_id=None, decision_type=None, actor_id=None)
        self.view.update(stage="complete", pending_decision=None, current_battle_phase=None, active_player_id=None)
        self.save("verify")


class MatchTests(unittest.TestCase):
    split = prior.opening.FreshTurnTests.split

    def setUp(self):
        self.http = self.enterContext(patch.object(check.http.client, "HTTPConnection"))
        self.players = {p: prior.fixture(p) for p in PLAYERS}
        self.pages = {p: Journal(p, data).pages for p, data in self.players.items()}
        root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.path = root / ("p4match494-" + "a" * 32 + ".json")
        self.enterContext(patch.dict(check.main.__globals__, LOCAL=root))
        env = {check.TOKENS[p]: "test-" + p for p in PLAYERS}
        env[check.VARIABLE] = SESSION
        self.enterContext(patch.dict(os.environ, env, clear=True))

    def observe(self, stage):
        expected, replies = [], []
        for p, data in self.players.items():
            meta, page, rest = self.split(p)
            if stage == "prepare":
                parts, paths = data.before, ["", "/projection"]
            elif stage == "checkpoint":
                parts, paths = (meta, page), [""]
            elif stage == "turn":
                parts, paths = (*data.after, rest), ["", "/projection"]
            else:
                parts, paths = self.pages[p][stage], ["", "/projection"]
            if stage != "prepare":
                paths.append("/events?cursor=" + parts[-1]["supplied_cursor"] + "&limit=500")
            replies.extend(parts)
            expected.extend((p, "/sessions/" + SESSION + suffix) for suffix in paths)
        if stage == "a2":
            replies *= 2
            expected *= 2
        self.http.reset_mock()
        client = self.http.return_value
        response = client.getresponse.return_value
        response.status = 200
        response.read.side_effect = [json.dumps(body).encode() for body in replies]
        with redirect_stdout(io.StringIO()) as captured:
            check.run(["--" + stage, str(self.path)])
        for call, (viewer, path) in zip(client.request.call_args_list, expected, strict=True):
            self.assertEqual(call.args, ("GET", path))
            self.assertEqual(call.kwargs["headers"], {"Authorization": "Bearer test-" + viewer})
        self.assertEqual(client.close.call_count, len(expected))
        self.assertNotIn(SESSION, captured.getvalue())
        self.assertNotIn("test-player", captured.getvalue())
        return captured.getvalue()

    def before(self, stage):
        for mode in check.MODES[:check.MODES.index(stage)]:
            self.observe(mode)

    def reject(self, stage, cases):
        for row, field, bad in cases:
            with self.subTest(stage=stage, field=field), patch.dict(row, {field: bad}), self.assertRaises(SystemExit):
                self.observe(stage)
            if stage != "verify":
                self.assertFalse(self.path.with_suffix(f".{stage}.json").exists())

    def test_both_scoped_histories_all_75_decisions_and_terminal_recheck(self):
        self.before("verify")
        files = {p: p.read_bytes() for p in self.path.parent.glob("*.json")}
        self.assertEqual(len(files), 12)
        for data in files.values():
            self.assertNotIn(b"test-player", data)
        self.assertIn("75 decisions", self.observe("verify"))
        self.assertIn("0-0 draw", self.observe("verify"))
        self.assertEqual({p: p.read_bytes() for p in files}, files)

    def test_opening_checks_required_and_bound_to_the_same_session(self):
        self.before("a2")
        self.reject("a2", [(self.players[B].last["events"][0]["payload"]["result"], "selected_option_id", "other")])
        self.observe("a2")
        with self.assertRaisesRegex(SystemExit, "already exists"):
            self.observe("a2")
        self.http.assert_not_called()
        with patch.dict(os.environ, {check.VARIABLE: "unrelated"}), self.assertRaises(SystemExit):
            self.observe("b2")
        self.http.assert_not_called()
        with self.assertRaises(SystemExit):
            self.observe("a3")
        self.http.assert_not_called()
        file = self.path.with_suffix(".a2.json")
        saved = json.loads(file.read_bytes())
        saved["pages"][B]["viewer"] = A
        file.write_text(json.dumps(saved))
        with self.assertRaises(SystemExit):
            self.observe("b2")
        self.http.assert_not_called()

    def test_arrivals_order_positions_and_effects(self):
        self.before("b2")
        _, page, delta = self.pages[B]["b2"]
        view = page["projection"]
        models = view["battlefield_view"]["authoritative"]["models_by_id"]
        def rows(kind):
            return [e["payload"] for e in delta["events"] if e["event_type"] == kind]
        vehicle, deep = rows("reinforcement_unit_arrived")
        records = rows("decision_recorded")
        attempt = records[5]["result"]["payload"]["attempted_placement"]
        self.reject("b2", [(models[MODELS[DEEP][0]]["pose"]["position"], "x_inches", 0),
                           (models[MODELS[VEHICLE][0]]["pose"], "facing_degrees", False),
                           (records[0]["result"], "selected_option_id", DEEP),
                           (records[1]["result"], "selected_option_id", "remain_stationary"),
                           (records[2]["request"]["payload"]["proposal_request"], "source_decision_request_id", "other"),
                           (attempt, "model_placements", attempt["model_placements"][::-1]),
                           (vehicle, "result_id", deep["result_id"]), (deep, "placement_kind", "strategic_reserves"),
                           (deep["transition_batch"]["placements"][0]["pose"]["position"], "y", 0),
                           (rows("placement_proposal_requested")[1], "source_decision_result_id", "old"),
                           (deep["rules_unit_placement"], "component_unit_placements", [])])

    def test_one_view_reorders_third_turn(self):
        self.before("b3")
        # Generate complete alternative histories, keeping the selected options,
        # recorded answers and resulting events consistent within that view.
        for change, reason in (("reorder_movers", "wrong unit order"),
                               ("reorder_skip", "wrong Shooting units"),
                               ("reorder_offer", "players disagree on skipped shooters")):
            self.pages[B] = Journal(B, self.players[B], **{change: True}).pages
            with self.subTest(change=change), self.assertRaisesRegex(SystemExit, reason):
                self.observe("b3")
            self.assertFalse(self.path.with_suffix(".b3.json").exists())

    def test_changed_turn_wrong_viewer_replay_or_attack_fails(self):
        self.before("b4")
        meta, page, delta = self.pages[A]["b4"]
        view = page["projection"]
        events = delta["events"]
        def row(kind):
            return next(e["payload"] for e in events if e["event_type"] == kind)
        earlier = self.pages[A]["a3"][2]["events"][0]
        self.reject("b4", [(meta["visibility"], "player_id", B), (meta, "server_contract_version", "49.3.0"),
                           (view, "battle_round", 3), (view["pending_decision"], "actor_id", A),
                           (delta, "supplied_cursor", "wrong"), (delta, "has_more", True), (delta, "resync_required", True),
                           (events[0], "event_id", earlier["event_id"]), (events[0], "sequence_number", 1),
                           (events[6], "event_type", "attack_sequence_completed"),
                           (row("movement_activation_completed"), "movement_inches", 2),
                           (row("stratagem_window_declined"), "player_id", A),
                           (row("shooting_phase_completed"), "skipped_unit_ids", []),
                           (row("battle_phase_completed"), "next_phase", "charge"),
                           (row("command_points_gained"), "applied_amount", 2),
                           (view["public_command_point_ledgers"][0]["transactions"][0], "amount", 2),
                           (view["public_victory_point_ledgers"][1], "victory_points", 1),
                           (view["model_display_by_id"][MODELS[DEEP][0]], "wounds_remaining", 1)])

    def test_last_skip_checkpoint_required_and_terminal_audit_matches_event(self):
        self.before("shoot")
        with self.assertRaises(SystemExit):
            self.observe("verify")
        self.http.assert_not_called()
        self.observe("shoot")
        meta, page, delta = self.pages[B]["verify"]
        result = meta["lifecycle_status"]["payload"]
        audit = result["scoring_audit"]
        self.reject("verify", [(meta["terminal_reason"], "code", "session_closed"),
                               (page["projection"], "pending_decision", {}), (result, "is_draw", False),
                               (result, "winner_player_ids", [A]), (result["final_scores"][1], "victory_points", False),
                               (audit["player_scores"][0], "raw_primary_vp", 1), (audit, "scoring_windows", []),
                               (delta["events"][0]["payload"]["result"], "selected_option_id", SCOUT[B]),
                               (delta["events"][-2]["payload"], "next_phase", "command"),
                               (delta["events"][-1]["payload"], "result_id", "other")])

    def test_bad_arguments_and_transport_errors_are_private(self):
        with self.assertRaises(SystemExit) as error:
            check.run(["--bad-" + SESSION])
        self.assertNotIn(SESSION, str(error.exception))
        self.http.assert_not_called()
        self.http.return_value.getresponse.side_effect = OSError(SESSION + " test-player")
        with self.assertRaises(SystemExit) as error:
            check.run(["--prepare", str(self.path)])
        self.assertNotIn(SESSION, str(error.exception))
        self.assertNotIn("test-player", str(error.exception))
        self.assertFalse(self.path.exists())


if __name__ == "__main__":
    unittest.main()
