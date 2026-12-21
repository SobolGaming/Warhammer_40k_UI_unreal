"""One synthetic two-player round. HTTP is stubbed, with no Core process."""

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

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_fresh_round494.py"))))
opening = SimpleNamespace(**runpy.run_path(str(check.helpers / "test_prepare_p4_fresh_turn494.py")))
A, B = PLAYERS = opening.PLAYERS
GAME, SESSION = opening.GAME, opening.SESSION
SCOUT, DEEP, STRATEGIC = opening.SCOUT, opening.DEEP, opening.STRATEGIC
TURN = dict(game_id=GAME, active_player_id=B, battle_round=1)
NEXT = dict(game_id=GAME, active_player_id=A, battle_round=2)
MOVE = dict(TURN, phase="movement")
CONTEXT = dict(MOVE, source_rule_id=opening.CONTEXT["source_rule_id"])


def fixture(viewer):
    data = opening.fixture(viewer)
    final = deepcopy(data.after)
    meta, envelope = final
    view = envelope["projection"]
    start = meta["session_revision"]
    events = []

    def add(kind, payload):
        i = start + len(events) + 1
        events.append(dict(event_id=f"{viewer}-event-{i}", sequence_number=i, event_type=kind, payload=deepcopy(payload)))

    def record(request, choice, payload):
        key = request["request_id"]
        answer = dict(actor_id=request["actor_id"], decision_type=request["decision_type"], request_id=key,
                      result_id=key + "-result", selected_option_id=choice, payload=payload)
        item = dict(request=check.fresh.decision(request), result=answer, record_id=key + "-record")
        add("decision_recorded", item)
        return dict(request_id=key, result_id=answer["result_id"])

    def window(turn, trigger, phase=None, body=None):
        key = f"{viewer}-second-{trigger}-{phase}"
        end = trigger.startswith("end_")
        if trigger in ("end_phase", "end_turn"):
            add("end_boundary_objective_control_determined", dict(game_id=GAME, battle_round=turn["battle_round"],
                phase=phase or "fight", record_ids=[key + "-control"], source_rule_id=check.volley.CONTROL_SOURCE))
        step = "battle_round" if "battle_round" in trigger else phase or "player_turn"
        desc = dict(descriptor_id=key + "-desc", source_rule_id="core-rules-lifecycle-timing", phase=phase,
                    trigger_kind=trigger, source_step=step, metadata=None)
        if trigger == "during_phase":
            desc.update(source_rule_id="rule:08:08.04:1", source_step="command_abilities")
        timing = dict(turn, phase=phase, descriptor=desc, trigger_event_id=None, window_id=key)
        row = dict(timing_window=timing, resolution_order=["non_mission_rules", "mission_rules"] if end else [])
        add("timing_window_opened", row)
        if body:
            body()
        if (viewer == B and trigger == "end_turn") or (viewer == A and (trigger, phase) == ("end_phase", "command")):
            add("primary_scoring_commit_checkpoint_recorded", dict(objective_control_record_id=key + "-control",
                scoring_player_id=viewer, checkpoint=dict(turn, phase=phase or "fight", player_id=viewer)))
        add("timing_window_resolved", row)

    def transition(turn, phase, following):
        status = "move_units_complete" if phase == "movement" else phase + "_phase_complete"
        add("battle_phase_completed", dict(turn, completed_phase=phase, next_phase=following, phase_body_status=status))

    def decline():
        # The same public Fire Overwatch descriptor, this time offered to A during B's turn.
        old, _, _ = opening.skip.ow.fixture(viewer)
        proposal = deepcopy(old["pending_proposal"])
        key = viewer + "-second-overwatch"
        trigger = dict(timing_window_id=key + "-window", trigger_window="end_opponent_movement_phase")
        ctx = dict(MOVE, player_id=A, trigger_kind="end_phase", timing_window_id=trigger["timing_window_id"])
        proposal.update(request_id=key, actor_id=A, context=dict(ctx, trigger_payload=trigger))
        reaction = deepcopy(old["pending_decision"]["payload"]["reaction_window"])
        reaction.update(eligible_player_ids=[A])
        reaction["timing_window"].update(MOVE, window_id=trigger["timing_window_id"])
        reaction["timing_window"]["descriptor"].update(metadata=trigger)
        step = "end_movement_phase_reactions"
        parent = dict(parent_phase="movement", parent_step=step, reaction_window=reaction)
        add("reaction_window_opened", dict(parent, request_id=key))
        handler = dict(declinable=True, proposal_request=proposal)
        payload = dict(handler, handler_payload=handler, parent=dict(phase="movement", step=step),
                       reaction_window=reaction, interrupts_parent=True)
        request = dict(request_id=key, actor_id=A, decision_type=proposal["decision_type"], payload=payload,
                       options=old["pending_decision"]["options"])
        add("decision_requested", request)
        ids = record(request, opening.SUBMIT, dict(submission_kind="decline_stratagem_window"))
        resume = dict(parent, decision_record=events[-1]["payload"])
        add("stratagem_window_declined", dict(ctx, **ids, decision_type=request["decision_type"]))
        add("reaction_window_resolved", resume)
        add("reaction_parent_resumed", resume)

    def fight(kind, step):
        done = kind == "fight_phase_completed"
        empty = dict(completed_unit_ids=[])
        order = dict(engaged_at_fight_step_start_unit_ids=[], activation_selections=[], selected_to_fight_unit_ids=[])
        state = dict(active_player_id=B, battle_round=1, current_step=step, phase_complete=done, active_activation=None,
                     attack_sequence=None, fight_order_state=order, pile_in_state=empty, consolidate_state=empty)
        add(kind, dict(TURN, phase="fight", fight_phase_state=state, phase_body_status="fight_phase_complete" if done else kind))

    request = data.view["pending_decision"]
    ids = record(request, SCOUT[B], request["options"][0]["payload"])
    add("movement_unit_selected", dict(CONTEXT, **ids, unit_instance_id=SCOUT[B], unit_location="battlefield",
                                       phase_body_status="unit_selected"))
    hold = dict(movement_phase_action="remain_stationary", unit_instance_id=SCOUT[B], movement_inches=0,
                model_movements=[], witness=None)
    action = dict(actor_id=B, decision_type="select_movement_action", request_id=viewer + "-second-action",
                  payload=dict(CONTEXT, unit_instance_id=SCOUT[B]),
                  options=[dict(option_id="remain_stationary", payload=hold), dict(option_id="normal_move", payload={})])
    add("decision_requested", action)
    ids = record(action, "remain_stationary", hold)
    add("movement_activation_completed", dict(MOVE, **ids, **hold, phase_body_status="activation_complete"))
    add("move_units_completed", dict(MOVE, step="move_units", phase_body_status="move_units_complete", unarrived_reserve_count=0))
    window(TURN, "end_phase", "movement", decline)
    transition(TURN, "movement", "shooting")
    window(TURN, "start_phase", "shooting")
    shooting = dict(TURN, phase="shooting")
    done = dict(shooting, skipped_unit_ids=[SCOUT[B]], phase_body_status="shooting_phase_complete")
    choice = dict(done, submission_kind="complete_shooting_phase")
    select = dict(actor_id=B, decision_type="select_shooting_unit", request_id=viewer + "-second-shoot", payload=shooting,
                  options=[dict(option_id=SCOUT[B], payload=dict(unit_instance_id=SCOUT[B])),
                           dict(option_id="complete_shooting_phase", payload=choice)])
    add("decision_requested", select)
    record(select, "complete_shooting_phase", choice)
    add("shooting_phase_completion_declared", done)
    add("shooting_phase_completed", dict(done, phase_body_status="complete"))
    window(TURN, "end_phase", "shooting")
    transition(TURN, "shooting", "charge")
    window(TURN, "start_phase", "charge")
    add("charge_phase_completed", dict(TURN, phase="charge", skipped_unit_ids=[], phase_body_status="charge_phase_complete"))
    window(TURN, "end_phase", "charge")
    transition(TURN, "charge", "fight")
    window(TURN, "start_phase", "fight")
    fight("fight_phase_started", "pile_in")
    fight("pile_in_step_completed", "fight")
    fight("fight_step_completed", "consolidate")
    fight("consolidate_step_completed", "end")
    window(TURN, "end_phase", "fight", lambda: fight("fight_phase_completed", "end"))
    window(TURN, "end_turn")
    window(dict(TURN, active_player_id=A), "end_battle_round")
    add("primary_turn_start_evidence_recorded", NEXT)
    transition(NEXT, "fight", "command")
    window(NEXT, "start_battle_round")
    window(NEXT, "start_turn")
    window(NEXT, "start_phase", "command")

    command = dict(NEXT, phase="command")
    for kind in ("command_phase_start_synchronous_hooks_completed", "command_phase_start_effect_pass_completed",
                 "command_phase_start_boundary_completed"):
        add(kind, command)
    gains = []
    for ledger in view["public_command_point_ledgers"]:
        p = ledger["player_id"]
        source = dict(player_id=p, source_kind="command_phase_start", battle_round=2,
                      source_id="gw-11e-core-rules:command-phase:gain-core-cp:round-02:active-player-a")
        tx = dict(source, amount=1, transaction_id="new-" + p, cap_exempt=True)
        ledger["command_points"] += 1
        ledger["transactions"].append(tx)
        gain = dict(source, transaction=tx, requested_amount=1, applied_amount=1, status="applied", capped_reason=None)
        gains.append(gain)
        add("command_points_gained", gain)
    add("command_step_started", dict(command, command_point_gains=gains))
    add("command_phase_scoring_hooks_resolved", dict(command, timing="command_step_after_cp_before_battle_shock"))
    candidates, options = [], []
    for unit in sorted((SCOUT[A], STRATEGIC, DEEP)):
        ids = opening.UNITS[unit]
        wounds = 12 if len(ids) == 1 else None
        strength = dict(player_id=A, unit_instance_id=unit, current_model_count=len(ids), starting_model_count=len(ids),
                        single_model_starting_wounds=wounds, single_model_wounds_remaining=wounds,
                        is_below_starting_strength=False, is_at_half_strength=False, is_below_half_strength=False)
        candidates.append(dict(unit_instance_id=unit, component_unit_instance_ids=[unit], is_battle_shocked=False,
                               eligibility_reasons=[], forced_test_applications=[], below_half_strength_context=strength))
        offer = dict(unit_instance_id=unit, component_unit_instance_ids=[unit], model_instance_ids=ids[::-1],
                     unit_location="battlefield" if unit == SCOUT[A] else "strategic_reserves")
        options.append(dict(option_id=unit, payload=offer))
    add("battle_shock_step_snapshot_created", dict(command, battle_shock_phase_start_unit_ids=[],
                                                   battle_shock_candidate_inventory=candidates))
    add("battle_shock_step_completed", dict(command, battle_shock_test_count=0, battle_shock_results=[],
                                           completed_battle_shock_test_request_ids=[]))
    window(NEXT, "during_phase", "command")
    window(NEXT, "end_phase", "command")
    transition(NEXT, "command", "movement")
    window(NEXT, "start_phase", "movement")
    add("movement_phase_entered", dict(NEXT, phase="movement"))
    if viewer == B:
        options.reverse()
    pending = dict(actor_id=A, decision_type="select_movement_unit", request_id=viewer + "-round-two", options=options,
                   payload=dict(NEXT, phase="movement", source_rule_id=CONTEXT["source_rule_id"]))
    add("decision_requested", pending)
    view.update(NEXT, projection_state_hash="e" * 64)
    view["pending_decision"].update(pending)
    meta["lifecycle_status"].update(actor_id=A, pending_request_id=pending["request_id"])
    end = start + len(events)
    for part in final:
        part.update(session_revision=end, projection_state_hash=view["projection_state_hash"], event_cursor=f"cursor-{viewer}-{end}")
    data.last = dict(data.delta, from_revision=start, to_revision=end, events=events, supplied_cursor=data.after[0]["event_cursor"],
                     next_cursor=meta["event_cursor"], projection_state_hash=view["projection_state_hash"])
    data.final, data.end = final, view
    return data


def rows(data, kind):
    return [event["payload"] for event in data.last["events"] if event["event_type"] == kind]


class FreshRoundTests(unittest.TestCase):
    split = opening.FreshTurnTests.split

    def setUp(self):
        self.http = self.enterContext(patch.object(check.http.client, "HTTPConnection"))
        self.players = {p: fixture(p) for p in PLAYERS}
        self.a, self.b = self.players.values()
        root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.path = root / ("p4round494-" + "a" * 32 + ".json")
        self.moved, self.turn = self.path.with_suffix(".moved.json"), self.path.with_suffix(".turn.json")
        self.enterContext(patch.dict(check.main.__globals__, LOCAL=root))
        env = {check.TOKENS[p]: "test-" + p for p in PLAYERS}
        env[check.VARIABLE] = SESSION
        self.enterContext(patch.dict(os.environ, env, clear=True))

    def observe(self, mode):
        replies, expected = [], []
        for p, data in self.players.items():
            meta, page, rest = self.split(p)
            if mode == "--prepare":
                parts, paths = data.before, ["", "/projection"]
            elif mode == "--checkpoint":
                parts, paths = (meta, page), [""]
            elif mode == "--turn":
                parts, paths = (*data.after, rest), ["", "/projection"]
            else:
                parts, paths = (*data.final, data.last), ["", "/projection"]
            if mode != "--prepare":
                paths.append("/events?cursor=" + parts[-1]["supplied_cursor"] + "&limit=500")
            expected.extend((p, "/sessions/" + SESSION + suffix) for suffix in paths)
            replies.extend(parts)
        self.http.reset_mock()
        client = self.http.return_value
        response = client.getresponse.return_value
        response.status = 200
        response.read.side_effect = [json.dumps(body).encode() for body in replies]
        with redirect_stdout(io.StringIO()) as output:
            check.run([mode, str(self.path)])
        self.assertNotIn(SESSION, output.getvalue())
        self.assertNotIn("test-player", output.getvalue())
        self.assertEqual(client.close.call_count, len(expected))
        for call in self.http.call_args_list:
            self.assertEqual(call.args, ("127.0.0.1", 19159))
        for call, (p, path) in zip(client.request.call_args_list, expected, strict=True):
            self.assertEqual(call.args, ("GET", path))
            self.assertEqual(call.kwargs, dict(headers={"Authorization": "Bearer test-" + p}))
        return output.getvalue()

    def start(self):
        self.observe("--prepare")
        self.observe("--checkpoint")
        self.assertIn("21 decisions", self.observe("--turn"))

    def reject(self, cases):
        for row, field, value in cases:
            with self.subTest(field=field), patch.dict(row, {field: value}), self.assertRaises(SystemExit):
                self.observe("--verify")

    def test_one_round_only_player_reads_and_no_overwrite(self):
        self.start()
        files = [self.path, self.moved, self.turn]
        original = [p.read_bytes() for p in files]
        for data in original:
            self.assertNotIn(b"test-player", data)
        for mode in ("--prepare", "--checkpoint", "--turn"):
            with self.assertRaisesRegex(SystemExit, "already exists"):
                self.observe(mode)
            self.http.assert_not_called()
        self.assertIn("25 decisions", self.observe("--verify"))
        self.assertEqual(original, [p.read_bytes() for p in files])

    def test_opening_turn_must_pass_before_the_last_page(self):
        self.observe("--prepare")
        with self.assertRaisesRegex(SystemExit, "missing"):
            self.observe("--turn")
        self.observe("--checkpoint")
        with patch.dict(opening.payloads(self.b, "shooting_phase_completed")[0], skipped_unit_ids=[]):
            with self.assertRaises(SystemExit):
                self.observe("--turn")
        self.assertFalse(self.turn.exists())
        with self.assertRaisesRegex(SystemExit, "missing"):
            self.observe("--verify")

    def test_bad_arguments_and_transport_failures_do_not_disclose_private_inputs(self):
        private = "sensitive-placeholder"
        for args in (["--prepare", private], ["--" + private], ["--verify", str(self.path), private]):
            with self.assertRaises(SystemExit) as error:
                check.run(args)
            self.assertNotIn(private, str(error.exception))
        self.http.assert_not_called()
        self.http.return_value.getresponse.side_effect = OSError(SESSION + " test-player-a")
        with redirect_stdout(io.StringIO()) as output, self.assertRaises(SystemExit) as error:
            check.run(["--prepare", str(self.path)])
        self.assertNotIn(SESSION, str(error.exception) + output.getvalue())
        self.assertNotIn("test-player", str(error.exception) + output.getvalue())
        self.assertFalse(self.path.exists())

    def test_wrong_checkpoint_or_session_rejected(self):
        self.start()
        saved = json.loads(self.turn.read_bytes())
        row = saved["pages"][B]
        for part, key, bad in ((saved, "baseline", "0" * 64), (saved, "movement", "1" * 64), (row, "viewer", A),
                               (row, "cursor", "other"), (row, "used", []), (row, "revision", True)):
            with patch.dict(part, {key: bad}), self.assertRaises(SystemExit):
                self.turn.write_text(json.dumps(saved))
                self.observe("--verify")
        with patch.dict(os.environ, {check.VARIABLE: "unrelated"}), self.assertRaises(SystemExit):
            self.observe("--verify")
        self.http.assert_not_called()

    def test_replay_gaps_and_unrequested_combat(self):
        self.start()
        events = self.b.last["events"]
        self.reject([(events[0], "event_id", self.b.events[0]["event_id"]),
                     (events[0], "sequence_number", events[1]["sequence_number"]),
                     (self.a.last, "resync_required", True), (self.b.last, "has_more", True),
                     (self.a.last, "supplied_cursor", "stale"), (self.b.last, "projection_state_hash", "f" * 64),
                     (events[-2], "event_type", "attack_sequence_completed"),
                     (events[-1], "event_type", "decision_recorded")])
        event = dict(events[-1], event_type="attack_sequence_completed", event_id="extra")
        with patch.dict(self.b.last, events=events + [event]), self.assertRaises(SystemExit):
            self.observe("--verify")

    def test_all_four_answers_bind_to_issued_options(self):
        self.start()
        for data in self.players.values():
            records = rows(data, "decision_recorded")
            self.assertEqual(len(records), 4)
            for item in records:
                self.reject([(item["result"], "request_id", "other"), (item["request"], "options", []),
                             (item["result"], "selected_option_id", "other"), (item["result"], "payload", {}),
                             (item["result"], "actor_id", "other"), (item, "record_id", records[-1]["result"]["result_id"])])

    def test_placed_scout_has_no_reserve_location_or_displacement(self):
        self.start()
        activation = rows(self.b, "movement_activation_completed")[0]
        self.reject([(activation, "unit_location", "strategic_reserves"), (activation, "movement_inches", False),
                     (activation, "witness", {}), (activation, "model_movements", [{}]),
                     (rows(self.a, "movement_unit_selected")[0], "unit_instance_id", SCOUT[A]),
                     (rows(self.b, "move_units_completed")[0], "unarrived_reserve_count", 2)])

    def test_overwatch_and_skipped_shooter_are_bound_to_the_correct_player(self):
        self.start()
        self.reject([(rows(self.a, "reaction_window_opened")[0]["reaction_window"], "eligible_player_ids", [B]),
                     (rows(self.a, "stratagem_window_declined")[0], "player_id", B),
                     (rows(self.b, "reaction_parent_resumed")[0], "parent_phase", "fight"),
                     (rows(self.b, "reaction_window_resolved")[0], "decision_record", {}),
                     (rows(self.b, "shooting_phase_completion_declared")[0], "skipped_unit_ids", [SCOUT[A]]),
                     (rows(self.a, "shooting_phase_completed")[0], "skipped_unit_ids", [])])

    def test_turn_and_round_windows_and_private_checkpoints(self):
        self.start()
        windows = [row["timing_window"] for row in rows(self.b, "timing_window_opened")]
        closing, opening = [w for w in windows if w["descriptor"]["trigger_kind"].endswith("battle_round")]
        self.reject([(closing, "active_player_id", B), (opening, "battle_round", 1),
                     (rows(self.a, "timing_window_resolved")[0], "resolution_order", []),
                     (rows(self.a, "primary_turn_start_evidence_recorded")[0], "battle_round", 1),
                     (rows(self.b, "primary_scoring_commit_checkpoint_recorded")[0], "scoring_player_id", A),
                     (rows(self.a, "primary_scoring_commit_checkpoint_recorded")[0]["checkpoint"], "player_id", B),
                     (rows(self.b, "fight_phase_completed")[0]["fight_phase_state"], "attack_sequence", {}),
                     (rows(self.a, "battle_phase_completed")[-2], "active_player_id", B)])

    def test_both_ledgers_and_command_evidence(self):
        self.start()
        ledgers = self.b.end["public_command_point_ledgers"]
        self.reject([(ledgers[1], "command_points", 2), (ledgers[0]["transactions"][0], "amount", 2),
                     (ledgers[1]["transactions"][2], "battle_round", 1),
                     (self.a.end["public_victory_point_ledgers"][1], "victory_points", False),
                     (self.a.end, "public_stratagem_use_records", [{}]),
                     (rows(self.a, "command_points_gained")[0], "applied_amount", 2),
                     (rows(self.a, "battle_shock_step_snapshot_created")[0], "battle_shock_candidate_inventory", []),
                     (rows(self.b, "battle_shock_step_completed")[0], "battle_shock_test_count", False)])

    def test_final_snapshot_board_privacy_and_unanswered_choices(self):
        self.start()
        rows_by_id = self.b.end["battlefield_view"]["authoritative"]["models_by_id"]
        one, two = opening.UNITS[SCOUT[B]][:2]
        pending = self.a.end["pending_decision"]
        self.reject([(self.b.final[0]["visibility"], "player_id", A), (self.a.final[1], "session_revision", False),
                     (self.b.end, "viewer_player_id", A), (self.a.end, "battle_round", 1),
                     (self.b.end, "pending_proposal", {}), (self.a.end, "nested_interaction_requests", [{}]),
                     (pending, "options", pending["options"][:1]), (pending["options"][0]["payload"], "model_instance_ids", []),
                     (self.b.end["model_display_by_id"][one], "wounds_remaining", 1),
                     (rows_by_id[opening.UNITS[DEEP][0]], "pose", {})])
        with patch.dict(rows_by_id[one], pose=rows_by_id[two]["pose"]), patch.dict(
                rows_by_id[two], pose=deepcopy(self.b.view["battlefield_view"]["authoritative"]["models_by_id"][one]["pose"])):
            with self.assertRaises(SystemExit):
                self.observe("--verify")


if __name__ == "__main__":
    unittest.main()
