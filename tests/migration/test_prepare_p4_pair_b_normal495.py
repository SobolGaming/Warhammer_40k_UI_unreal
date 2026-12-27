"""Synthetic Core 49.5.0 player GETs after B moves all five Scouts."""

import io
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

stationary = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_round495.py"))))
first, pair, probe = stationary.first, stationary.pair, stationary.probe
A, B, SCOUT = stationary.A, stationary.B, stationary.SCOUT
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-b-normal-scout-first", "--verify-pair-b-normal-deep-first"
UNITS = first.prior.UNITS
STARTS = ((3, 3), (3, 4.8), (3, 6.6), (4.8, 3), (4.8, 4.8))


def baseline(viewer, deep):
    reply = pair.replies(viewer, deep_first=deep)
    models = reply[1]["projection"]["battlefield_view"]["authoritative"]["models_by_id"]
    # Core projects floating-point coordinates, including the first three Xs.
    for key, (x, _) in zip(UNITS[SCOUT], STARTS, strict=True):
        models[key]["pose"]["position"]["x_inches"] = float(x)
    return reply


def proposals(viewer, action, models, deep):
    def alias(kind, n):
        return f"view-{kind}-{first.BASE[viewer] + n:064x}"

    def pose(x, y):
        return dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=180))

    normal = "normal_move"
    selected = action["request"]["options"][1]
    source = action["result"]
    source.update(selected_option_id=normal, payload=deepcopy(selected["payload"]))
    turn = dict(stationary.SECOND, phase="movement", movement_phase_action=normal, unit_instance_id=SCOUT)
    ends = (2, 2, 2, 3.8, 3.8) if deep else (1.5, 1.5, 1.5, 3.3, 3.3)
    paths = []
    for model, (x, y), end in zip(UNITS[SCOUT], STARTS, ends, strict=True):
        paths.append(dict(model_id=model, poses=[pose(x, y), pose(end, y)]))
        models[model]["pose"]["position"]["x_inches"] = end

    events, retry = [], {}

    def add(kind, payload):
        events.append(dict(event_type=kind, payload=deepcopy(payload)))

    for n in ((51,) if deep else (50, 51)):
        bad = n == 50
        key = alias("request", n)
        subject = dict(request_id=key, actor_id=B, decision_type="submit_movement_proposal")
        origin = dict(request_id=key, proposal_kind=normal, source_decision_request_id=source["request_id"],
                      source_decision_result_id=source["result_id"])
        context = dict(movement_mode="normal", source_selected_option_id=normal, selected_movement_action_grants=[],
                       selected_movement_action_grant_hook_ids=[])
        offer = dict(turn, **origin, context=context, placement_kinds=[], spatial_context_hash="a" * 64)
        del offer["active_player_id"]
        offer.update(subject)
        option = dict(option_id="submit_parameterized_payload", label="Submit Parameterized Payload",
                      payload=dict(submission_kind="parameterized"))
        request = dict(subject, options=[option], payload=dict(proposal_request=offer))
        add("decision_requested", request)
        add("movement_proposal_requested", dict(turn, **origin, **retry, phase_body_status="movement_proposal_required"))
        witness = dict(model_paths=deepcopy(paths))
        if bad:
            witness["model_paths"][0]["poses"].insert(1, pose(13, 1))
        payload = dict(source["payload"], proposal_kind=normal, proposal_request_id=key, witness=witness)
        result = dict(subject, result_id=alias("result", n), selected_option_id=option["option_id"], payload=payload)
        add("decision_recorded", dict(record_id=alias("record", n), request=request, result=result))
        moves, shifts, checks = [], [], []
        for i, path in enumerate(paths):
            model = path["model_id"]
            motion = dict(model_instance_id=model, start_pose=path["poses"][0], end_pose=path["poses"][1])
            violation = dict(violation_code="movement_distance_exceeded", model_id=model)
            checks.append(dict(is_valid=not (bad and i == 0), violations=[violation] if bad and i == 0 else []))
            moves.append(dict(motion, movement_mode="normal", path_validation_result=checks[-1]))
            shifts.append(dict(motion, displacement_kind=normal, source_phase="movement", source_step="move_units",
                               path_witness=dict(model_paths=[path])))
        effect = dict(turn, proposal_request_id=key, movement_mode="normal", component_unit_instance_ids=[SCOUT],
                      model_movements=moves, path_validation_results=deepcopy(checks))
        if bad:
            error = dict(violation_code="movement_distance_exceeded", field="witness",
                         message="Normal Move path is invalid.")
            validation = dict(proposal_request_id=key, proposal_kind=normal, status="invalid",
                              is_valid=False, violations=[error])
            add("movement_proposal_invalid", dict(effect, request_id=key, result_id=result["result_id"],
                phase_body_status="movement_action_invalid", violation_code=error["violation_code"],
                proposal_validation=validation))
            retry = dict(previous_proposal_request_id=key, rejected_result_id=result["result_id"])
        else:
            batch = dict(placements=[], removals=[], displacements=shifts)
            add("movement_activation_completed", dict(effect, request_id=source["request_id"],
                result_id=source["result_id"], phase_body_status="activation_complete", displacement_kind=normal,
                transition_batch=batch, witness=witness))
    return events


def replies(viewer, deep=False, reverse=False):
    # Keep the stationary route through B's selection. Replace only the final
    # action, then stop at the first reaction before A can answer.
    meta, data, delta = stationary.replies(viewer, deep=deep, vehicle_second=deep == reverse)
    view, events = data["projection"], delta["events"]
    end = next(i for i, event in enumerate(events) if event["event_type"] == "decision_requested"
               and event["payload"]["decision_type"] == probe.REACTION and event["payload"]["actor_id"] == A)
    del events[end + 1:]
    reaction = deepcopy(events[-1]["payload"])
    at = max(i for i, event in enumerate(events) if event["event_type"] == "movement_activation_completed")
    board = view["battlefield_view"]
    events[at:at + 1] = proposals(viewer, events[at - 1]["payload"], board["authoritative"]["models_by_id"], deep)
    for i, event in enumerate(events, 1):
        event["event_id"] = f"view-event-{first.BASE[viewer] + i:064x}"
    template = pair.replies(viewer, final=True)[1]["projection"]
    pending = template["pending_decision"]
    pending.update(reaction)
    board["interaction"] = dict(template["battlefield_view"]["interaction"], request_id=reaction["request_id"])
    view.update(active_player_id=B, battle_round=1, pending_decision=pending,
                pending_proposal=deepcopy(reaction["payload"]["proposal_request"]))
    meta["lifecycle_status"].update(actor_id=A, decision_type=probe.REACTION, pending_request_id=reaction["request_id"])
    view["primary_rules_unit_turn_start_snapshots"].pop()
    for ledger in view["public_command_point_ledgers"]:
        ledger["transactions"].pop()
        ledger["command_points"] = 2
    cards = view["model_display_by_id"] = {}
    for unit, members in UNITS.items():
        wounds = 12 if unit == first.VEHICLE else 2
        for model in members:
            cards[model] = dict(model_instance_id=model, unit_instance_id=unit, visible_status="visible",
                                starting_wounds=wounds, wounds_remaining=wounds)
    return pair.skip.finish(meta, data, delta)


class PairBNormal495(unittest.TestCase):
    get = pair.Pair495.get

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=first.SESSION))
        self.stage()

    def stage(self, deep=False, reverse=False):
        self.responses = {viewer: baseline(viewer, deep) for viewer in (A, B)}
        self.saved = probe.prepare(pair=True)
        self.responses = {viewer: replies(viewer, deep, reverse) for viewer in (A, B)}

    def verify(self, mode=SCOUT_FIRST):
        probe.verify(self.saved, 14, pair_stop=mode)

    def test_deployment_order_and_both_full_histories(self):
        for deep, mode, wrong, lengths, count in ((False, SCOUT_FIRST, DEEP_FIRST, [144, 142], 16),
                                                 (True, DEEP_FIRST, SCOUT_FIRST, [140, 138], 15)):
            self.stage(deep)
            self.assertEqual([len(r[2]["events"]) for r in self.responses.values()], lengths)
            for _, _, delta in self.responses.values():
                self.assertEqual(len(stationary.payloads(delta["events"], "decision_recorded")), count)
            before = deepcopy(self.responses)
            self.verify(mode)
            self.assertEqual(before, self.responses)
            with self.assertRaisesRegex(SystemExit, "deployment layout"):
                self.verify(wrong)
            self.stage(deep, reverse=True)
            with self.assertRaisesRegex(SystemExit, "Movement order"):
                self.verify(mode)
            self.responses[A] = replies(A, deep)
            with self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify(mode)

    def test_previous_routes_and_receipts_cannot_substitute(self):
        self.calls.clear()
        for count, mode in ((14, stationary.SCOUT_FIRST), (16, SCOUT_FIRST), (6, DEEP_FIRST), (10, SCOUT_FIRST)):
            with self.assertRaisesRegex(SystemExit, "wrong Fixed pair checkpoint"):
                probe.verify(self.saved, count, pair_stop=mode)
        with patch.dict(self.saved, profile=probe.PAIR_RANGE), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        self.assertFalse(self.calls)

    def test_both_viewers_require_the_issued_hold_decline_skip_and_selection(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            records = stationary.payloads(events, "decision_recorded")
            hold, decline, skip, select, action = records[9:14]
            for row, change in (
                (hold["result"], dict(selected_option_id="normal_move")),
                (decline["result"], dict(actor_id=A)),
                (decline["result"], dict(payload=dict(submission_kind="submit_parameterized_payload"))),
                (skip["result"]["payload"], dict(skipped_unit_ids=[first.DEEP])),
                (stationary.payloads(events, "shooting_phase_completed")[0], dict(skipped_unit_ids=[])),
                (select["request"]["options"][0]["payload"], dict(model_instance_ids=UNITS[SCOUT][1:])),
                (select["result"], dict(selected_option_id=first.SCOUT)),
                (action["result"], dict(selected_option_id="remain_stationary")),
                (action["result"]["payload"], dict(unit_instance_id=first.SCOUT)),
                (action["result"], dict(request_id=select["request"]["request_id"])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_rejected_path_and_fresh_authority_are_required_for_each_viewer(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            action, issued, _, attempt, invalid, fresh, retry, corrected, done = [e["payload"] for e in events[-14:-5]]
            waypoint = attempt["result"]["payload"]["witness"]["model_paths"][0]["poses"][1]
            proposal = fresh["payload"]["proposal_request"]
            for row, change in (
                (issued, dict(actor_id=A)), (waypoint["position"], dict(y=3)),
                (waypoint["facing"], dict(degrees=0)), (invalid, dict(transition_batch={})),
                (invalid, dict(result_id=action["result"]["result_id"])),
                (invalid["proposal_validation"], dict(is_valid=True)),
                (invalid["proposal_validation"]["violations"][0], dict(violation_code="other")),
                (invalid["model_movements"][0]["path_validation_result"], dict(is_valid=True)),
                (fresh, dict(request_id=issued["request_id"])),
                (proposal, dict(source_decision_result_id=attempt["result"]["result_id"])),
                (proposal, dict(spatial_context_hash="bad")),
                (retry, dict(previous_proposal_request_id=fresh["request_id"])),
                (retry, dict(rejected_result_id=action["result"]["result_id"])),
                (corrected["result"], dict(result_id=attempt["result"]["result_id"])),
                (corrected["result"]["payload"], dict(proposal_request_id=issued["request_id"])),
                (done, dict(proposal_request_id=issued["request_id"])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_reviewed_paths_accepted_batch_and_unanswered_reaction_must_agree(self):
        self.stage(deep=True)
        for viewer in (A, B):
            meta, data, delta = self.responses[viewer]
            answer, done, completed, _, _, opened, pending = [e["payload"] for e in delta["events"][-7:]]
            paths = answer["result"]["payload"]["witness"]["model_paths"]
            batch = done["transition_batch"]
            moves = done["model_movements"]
            view = data["projection"]
            for row, change in (
                (answer["result"], dict(actor_id=A)), (paths[0]["poses"][0]["position"], dict(x=2)),
                (paths[1], dict(model_id=UNITS[first.SCOUT][1])),
                (paths[2]["poses"][1]["facing"], dict(degrees=0)),
                (paths[3], dict(poses=paths[3]["poses"] * 2)),
                (paths[4]["poses"][1]["position"], dict(x=3.3)),
                (done, dict(component_unit_instance_ids=[first.SCOUT])),
                (done, dict(result_id=answer["result"]["result_id"])),
                (moves[1]["end_pose"]["position"], dict(y=0)), (done, dict(path_validation_results=[])),
                (batch, dict(displacements=batch["displacements"][:-1])), (batch, dict(placements=[{}])),
                (batch["displacements"][4], dict(path_witness={})),
                (completed, dict(unarrived_reserve_count=1)), (opened, dict(parent_phase="shooting")),
                (pending, dict(actor_id=B)), (pending, dict(options=[])),
                (meta["lifecycle_status"], dict(actor_id=B)), (view, dict(active_player_id=A)),
                (view["pending_decision"], dict(actor_id=B)),
                (view["pending_proposal"]["context"], dict(active_player_id=A)),
                (view["battlefield_view"]["interaction"], dict(path_overlays=[{}])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify(DEEP_FIRST)

    def test_both_boards_preserve_intact_members_reserve_missions_and_points(self):
        for viewer in (A, B):
            view = self.responses[viewer][1]["projection"]
            models = view["battlefield_view"]["authoritative"]["models_by_id"]
            cards = view["model_display_by_id"]
            for row, change in (
                (models[UNITS[SCOUT][0]]["pose"]["position"], dict(x_inches=3)),
                (models[UNITS[SCOUT][1]]["pose"], dict(facing_degrees=0)),
                (models[UNITS[SCOUT][4]], dict(geometry={})),
                (models[UNITS[first.SCOUT][0]]["pose"]["position"], dict(x_inches=6)),
                (models[UNITS[first.DEEP][1]]["pose"], dict(facing_degrees=180)),
                (models[UNITS[first.VEHICLE][0]], dict(state="placed")),
                (cards[UNITS[first.VEHICLE][0]], dict(wounds_remaining=11)),
                (cards[UNITS[SCOUT][2]], dict(wounds_remaining=1)),
                (view["public_command_point_ledgers"][1], dict(command_points=1)),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                (view["public_secondary_mission_choices"][0], dict(mode="tactical")),
                (view["public_secondary_mission_card_states"][3], dict(status="discarded")),
                (view, dict(public_stratagem_use_records=[{}])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_no_missing_rejection_extra_answer_or_duplicate_success(self):
        for viewer in (A, B):
            for case in ("omit", "answer", "duplicate"):
                self.stage()
                reply = self.responses[viewer]
                events = reply[2]["events"]
                if case == "omit":
                    del events[-13:-9]
                elif case == "answer":
                    events.append(deepcopy(events[-7]))
                else:
                    events.insert(-5, deepcopy(events[-6]))
                pair.skip.finish(*reply)
                with self.subTest(viewer=viewer, case=case), self.assertRaisesRegex(SystemExit, "history"):
                    self.verify()

    def watch(self):
        pages = {}
        for viewer, (_, _, delta) in self.responses.items():
            events = delta["events"]
            at = next(i + 1 for i, event in enumerate(events) if event["event_type"] == "decision_requested"
                      and event["payload"]["decision_type"] == probe.REACTION)
            self.assertEqual(at, 65 if viewer == A else 64)
            revision = delta["from_revision"] + at
            cursor = f"{revision:064d}"
            pages[viewer, 0] = dict(delta, events=events[:at], to_revision=revision, next_cursor=cursor,
                                    projection_state_hash=f"{revision:064x}", revision_retention_limit=128)
            pages[viewer, 1] = dict(delta, events=events[at:], from_revision=revision, supplied_cursor=cursor,
                                    revision_retention_limit=128)
        enter = self.enterContext(patch("builtins.input", return_value=""))

        def get(viewer, path):
            if "/events?" not in path:
                return self.get(viewer, path)
            page = pages[viewer, enter.call_count]
            expected = self.saved["baseline"][viewer]["cursor"] if not enter.called else pages[viewer, 0]["next_cursor"]
            self.assertEqual(path, f"/sessions/{first.SESSION}/events?cursor={expected}&limit=500")
            return page

        self.enterContext(patch.object(probe.fresh, "get", side_effect=get))
        return pages, enter

    def test_one_prompt_and_two_chained_streams_reject_expired_or_repeated_events(self):
        pages, enter = self.watch()
        for viewer, other in ((A, B), (B, A)):
            first_page, last = pages[viewer, 0], pages[viewer, 1]
            for row, change in (
                (first_page, dict(resync_required=True)), (first_page, dict(revision_retention_limit=40)),
                (first_page["events"][-1]["payload"], dict(actor_id=A)),
                (last, dict(supplied_cursor=pages[other, 0]["next_cursor"])),
                (last, dict(from_revision=0)), (last, dict(has_more=True)),
                (last["events"][0], dict(event_id=first_page["events"][0]["event_id"])),
            ):
                enter.reset_mock()
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    checkpoints = probe.collect_overwatch(self.saved, stop_at_a=True)
                    probe.verify(self.saved, 14, pair_stop=SCOUT_FIRST, checkpoints=checkpoints)

    def test_cli_one_pause_no_identifiers_and_unchanged_receipt(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            path = root / ("p4rd495-" + ("b" if deep else "a") * 32 + ".json")
            self.responses = {p: baseline(p, deep) for p in (A, B)}
            probe.run(["--prepare-pair", str(path)])
            saved = path.read_bytes()
            self.stage(deep)
            _, enter = self.watch()
            offset = output.tell()
            probe.run([mode, str(path)])
            summary = output.getvalue()[offset:]
            self.assertIn("PASS - P4-B-NORMAL495 both histories confirm", summary)
            self.assertIn("1 inch directly" if deep else "1.5 inches after a rejected detour", summary)
            self.assertIn("A's Fire Overwatch is unanswered", summary)
            self.assertEqual(enter.call_count, 1)
            self.assertIn("A's unanswered Fire Overwatch", enter.call_args.args[0])
            self.assertEqual(path.read_bytes(), saved)
        for private in (first.SESSION, "synthetic", "view-", first.SCOUT, SCOUT, str(root)):
            self.assertNotIn(private, output.getvalue())


if __name__ == "__main__":
    unittest.main()
