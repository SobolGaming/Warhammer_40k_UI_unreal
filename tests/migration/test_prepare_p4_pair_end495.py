"""Synthetic GETs for two Fixed players through ten declined reactions and game completion."""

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

prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_arrival495.py"))))
pair, first, probe, A, B = prior.pair, prior.first, prior.probe, prior.A, prior.B
VEHICLE, GAME, MODEL = prior.VEHICLE, first.GAME, prior.MODEL
payloads = prior.payloads
SCOUT_FIRST = "--verify-pair-end-scout-first"
DEEP_FIRST = "--verify-pair-end-deep-first"
REACTION, SHOOT = "submit_stratagem_target_proposal", "select_shooting_unit"
CHECKPOINT = "primary_scoring_commit_checkpoint_recorded"
EVIDENCE = "primary_turn_start_evidence_recorded"


def final_score(mission, alias):
    source = "gw-11e-warhammer-event-companion-v1-1-2026-07:scoring"
    windows = [dict(game_id=GAME, window_id=alias("window"), window_kind=kind, window=name, battle_round=5,
                    source_id=source + ":window:" + kind + ":" + name)
               for kind, name in (("end_of_game", "end_of_battle"), ("end_of_game", "turn_end_round_five_going_second"),
                                  ("end_of_round", "battle_round_end"))]
    scores = [dict(player_id=p, victory_points=0) for p in (A, B)]
    audit = dict(primary_vp_cap=45, secondary_vp_cap=45, battle_ready_vp_cap=10, total_vp_cap=100,
                 policy_source_id=source, scoring_windows=windows, player_scores=[
                     dict(score, raw_victory_points=0, raw_primary_vp=0, raw_secondary_vp=0, raw_battle_ready_vp=0,
                          raw_other_vp=0, capped_primary_vp=0, capped_secondary_vp=0, capped_battle_ready_vp=0,
                          capped_other_vp=0, cap_adjustment=0) for score in scores])
    return dict(result_id=alias("result"), game_id=GAME, battle_round=5, mission_pack_id=mission["mission_pack_id"],
                primary_mission_assignments=mission["primary_mission_assignments"], game_length_battle_rounds=5,
                final_scores=scores, winner_player_ids=[A, B], is_draw=True, scoring_audit=audit)


class Game:
    """Reissue the full first-round turn templates using fresh aliases for each later turn."""

    def __init__(self, viewer, deep):
        self.viewer = viewer
        self.base = first.BASE[viewer]
        self.serial = self.base * 10000
        self.meta, self.data, stream = prior.replies(viewer, deep)
        self.header = {k: v for k, v in stream.items() if k != "events"}
        self.header.update(retention_limit=4096, revision_retention_limit=128)
        self.events = stream["events"]
        self.index = 0
        self.pages = []
        self.aliases = {}
        self.view = self.data["projection"]
        starts = [i for i, e in enumerate(self.events) if e["event_type"] == "movement_phase_entered"]
        windows = [i for i, e in enumerate(self.events) if e["event_type"] == "move_units_completed"]
        self.opening = {p: self.events[i + 1]["payload"] for p, i in zip((A, B), starts)}
        self.turns = {p: self.events[i:j + 1] for p, i, j in zip((A, B), windows, starts[1:])}
        self.catalog = self.events[-1]["payload"]["payload"]["proposal_request"]["catalog_record"]["record_id"]
        self.result = final_score(self.view["mission_setup"], self.alias)
        self.memberships = deepcopy(self.view["primary_rules_unit_turn_start_snapshots"][-1]["rules_unit_memberships"])
        vehicle, = [row for row in self.memberships if row["rules_unit_instance_id"] == VEHICLE]
        vehicle["component_memberships"][0].update(evaluated_model_instance_ids=[MODEL])
        for number, owner, end in ((1, A, windows[0]), (1, B, windows[1]), (2, A, windows[2])):
            self.stop(number, owner, REACTION, end + 5)
        for number in range(2, 6):
            for owner in (A, B):
                self.turn(number, owner)
        self.stop(5, B, "terminal", len(self.events))

    def alias(self, kind):
        self.serial += 1
        return f"view-{kind}-{self.serial:064x}"

    def append(self, name, body):
        self.events.append(dict(event_id=self.alias("event"), event_type=name, payload=deepcopy(body)))

    def movement(self, number, owner):
        move = dict(game_id=GAME, battle_round=number, active_player_id=owner, phase="movement")
        select = deepcopy(self.opening[owner])
        select["payload"].update(move)
        for option in select["options"]:
            option["payload"]["unit_location"] = "battlefield"
        units = [first.SCOUT, first.DEEP, VEHICLE] if owner == A else [probe.SCOUT[B]]
        for unit in units:
            select["request_id"] = self.alias("request")
            action = pair.holds.action_offer(self.alias("request"), first.SCOUT)
            action.update(actor_id=owner)
            action["payload"].update(move, unit_instance_id=unit)
            for option in action["options"]:
                option["payload"].update(unit_instance_id=unit)
            for request, chosen in ((select, unit), (action, "remain_stationary")):
                self.append("decision_requested", request)
                selected, = [o["payload"] for o in request["options"] if o["option_id"] == chosen]
                ids = dict(request_id=request["request_id"], result_id=self.alias("result"))
                result = dict(ids, selected_option_id=chosen, actor_id=owner, payload=selected,
                              decision_type=request["decision_type"])
                self.append("decision_recorded", dict(request=request, result=result, record_id=self.alias("record")))
                if chosen == unit:
                    self.append("movement_unit_selected", dict(move, **ids, phase_body_status="unit_selected",
                                unit_instance_id=unit, unit_location="battlefield", source_rule_id=first.RULE))
                else:
                    self.append("movement_activation_completed", dict(move, **ids, **selected,
                                                                       phase_body_status="activation_complete"))
            select["options"] = [o for o in select["options"] if o["option_id"] != unit]

    def reissue(self, body, offset):
        if isinstance(body, list):
            return [self.reissue(row, offset) for row in body]
        if isinstance(body, str):
            if body.startswith("view-") and body != self.catalog:
                if body not in self.aliases:
                    self.aliases[body] = self.alias(body.split("-")[1])
                return self.aliases[body]
            for r in (1, 2):
                if f"round-{r:02d}" in body:
                    return body.replace(f"round-{r:02d}", f"round-{r + offset:02d}")
            return body
        if not isinstance(body, dict):
            return body
        row = {key: self.reissue(value, offset) for key, value in body.items()}
        if "battle_round" in row:
            row["battle_round"] += offset
        if "transaction_id" in row:
            prefix, n = row["transaction_id"].rsplit(":", 1)
            row["transaction_id"] = f"{prefix}:{int(n) + offset * 2:06d}"
        if "rules_unit_memberships" in row:
            row.update(snapshot_id=self.alias("snapshot"), rules_unit_memberships=deepcopy(self.memberships))
        if "unarrived_reserve_count" in row:
            row.update(unarrived_reserve_count=0)
        if row.get("decision_type") == SHOOT and row["actor_id"] == A and "options" in row:
            row["options"].insert(-1, dict(option_id=VEHICLE, label="CORE Vehicle Monster",
                                           payload=dict(unit_instance_id=VEHICLE)))
        if "skipped_unit_ids" in row and row["phase"] == "shooting" and row["active_player_id"] == A:
            row["skipped_unit_ids"].append(VEHICLE)
        return row

    def turn(self, number, owner):
        self.aliases = {}
        initial = (number, owner) == (2, A)
        last = (number, owner) == (5, B)
        if not initial:
            self.movement(number, owner)
        else:
            # Continue from the already issued reaction and suspended Movement window.
            template = self.turns[A]
            issued = self.events[-1]["payload"]
            self.aliases[template[4]["payload"]["request_id"]] = issued["request_id"]
            for old, new in ((template[2], self.events[-3]), (template[3], self.events[-2])):
                def window(e):
                    p = e["payload"]
                    return p.get("reaction_window", p)["timing_window"]["window_id"]
                self.aliases[window(old)] = window(new)
        for event in self.turns[owner][5 if initial else 0:]:
            name = event["event_type"]
            body = self.reissue(event["payload"], number - 1)
            if last and name == EVIDENCE:
                self.append("battle_phase_completed", dict(game_id=GAME, battle_round=5, active_player_id=None,
                            completed_phase="fight", next_phase=None, phase_body_status="fight_phase_complete"))
                self.append("game_completed", self.result)
                break
            if name == "end_boundary_objective_control_determined":
                record, = body["record_ids"]
            if (name == "battle_phase_completed" and body["completed_phase"] == "command"
                    and owner == A and self.viewer == B and number < 5):
                checkpoint = dict(game_id=GAME, active_player_id=B, battle_round=number, phase="command",
                                  player_id=B, schema_version="primary-mission-boundary-checkpoint-v1",
                                  boundary_kind="primary_scoring_commit", active_primary_marker_jsons=[],
                                  active_secondary_mission_ids=["assassination", "bring-it-down"])
                self.append(CHECKPOINT, dict(scoring_player_id=B, checkpoint=checkpoint,
                            scoring_boundary_kind="ordinary", objective_control_record_id=record))
            self.append(name, body)
            if name == "decision_requested":
                if body["decision_type"] == REACTION:
                    self.stop(number, owner, REACTION, len(self.events))
                elif last:
                    self.stop(number, owner, SHOOT, len(self.events))
            if (last and self.viewer == B and name == "timing_window_opened"
                    and body["timing_window"]["descriptor"]["trigger_kind"] == "end_battle_round"):
                end = dict(payloads(self.events, CHECKPOINT)[-1], scoring_boundary_kind="end_of_battle")
                self.append(CHECKPOINT, end)

    def stop(self, number, owner, kind, end):
        meta, data = deepcopy((self.meta, self.data))
        meta.update(last_activity_at=None)
        data.update(retention_limit=4096, revision_retention_limit=128)
        view = data["projection"]
        page = self.events[self.index:end]
        delta = dict(self.header, events=page, from_revision=self.index + self.base,
                     supplied_cursor=f"{self.base + self.index:064d}")
        self.index = end
        board = view["battlefield_view"]
        if number == 1:
            board["authoritative"]["models_by_id"][MODEL].update(state="reserves", pose=None)
        view.update(battle_round=number, active_player_id=owner)
        evidence = payloads(self.events[:end], EVIDENCE)
        for row in evidence:
            suffix = f"round-{row['battle_round']:02d}:{row['active_player_id']}"
            row["primary_rules_unit_turn_start_snapshot"].update(
                snapshot_id=f"primary-rules-unit-turn-start:{GAME}:{suffix}",
                source_id=f"{GAME}:primary-rules-unit-turn-start:{suffix}")
        view["primary_rules_unit_turn_start_snapshots"] = deepcopy(
            [row["primary_rules_unit_turn_start_snapshot"] for row in evidence])
        gains = payloads(self.events[:end], "command_points_gained")
        for ledger in view["public_command_point_ledgers"]:
            tx = [r["transaction"] for r in gains if r["player_id"] == ledger["player_id"]]
            ledger.update(command_points=len(tx), transactions=deepcopy(tx))
        if kind == "terminal":
            message = "Game ended after configured battle rounds."
            view.update(stage="complete", current_battle_phase=None, active_player_id=None,
                        pending_decision=None, pending_proposal=None)
            board["interaction"].update(request_id=None, legal_candidate_refs=[])
            meta.update(session_state="terminal", terminal_reason=dict(code="game_complete", message=message))
            meta["lifecycle_status"].update(stage="complete", status_kind="terminal", message=message,
                payload=deepcopy(self.result), actor_id=None, pending_request_id=None, decision_type=None)
        else:
            pending = view["pending_decision"]
            if kind == SHOOT:
                pending = pair.skip.ow.replies(self.viewer)[1]["projection"]["pending_decision"]
                view.update(current_battle_phase="shooting", pending_decision=pending, pending_proposal=None)
            pending.update(deepcopy(page[-1]["payload"]))
            if kind == REACTION:
                view.update(pending_proposal=deepcopy(pending["payload"]["proposal_request"]))
            ids = [o["option_id"] for o in pending["options"]]
            pending["interaction"]["constraints"].update(candidate_option_ids=ids)
            board["interaction"].update(request_id=pending["request_id"], legal_candidate_refs=[
                dict(reference_kind="decision_option", reference_id=i) for i in ids])
            meta["lifecycle_status"].update(actor_id=pending["actor_id"], decision_type=kind,
                                            pending_request_id=pending["request_id"])
        self.pages.append(pair.skip.finish(meta, data, delta))


class PairEnd495(unittest.TestCase):
    def setUp(self):
        self.calls = []
        self.queries = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=first.SESSION))
        self.stage(False)

    def stage(self, deep):
        self.start = {p: pair.replies(p, deep_first=deep) for p in (A, B)}
        self.responses = self.start
        self.saved = probe.prepare(pair=True)
        self.pages = {p: Game(p, deep).pages for p in (A, B)}

    def get(self, viewer, path):
        root = "/sessions/" + first.SESSION
        meta, data, delta = self.responses[viewer]
        self.calls.append(viewer)
        if path.startswith(root + "/events?"):
            self.queries.append((viewer, path))
            return delta
        return {root: meta, root + "/projection": data}[path]

    def verify(self, mode=SCOUT_FIRST):
        stops = [(n, p, REACTION) for n in range(1, 6) for p in (A, B)] + [(5, B, SHOOT), (5, B, "terminal")]
        checkpoints = iter(enumerate(stops))

        def advance(number, owner, kind):
            index, expected = next(checkpoints)
            self.assertEqual((number, owner, kind), expected)
            self.responses = {p: self.pages[p][index] for p in (A, B)}

        self.calls.clear()
        self.queries.clear()
        probe.verify_pair_end(self.saved, mode, advance=advance)
        self.assertEqual(list(checkpoints), [])
        self.assertEqual(self.calls, [A, A, A, B, B, B] * len(stops))
        previous = {p: self.saved["baseline"][p]["cursor"] for p in (A, B)}
        expected = []
        for i in range(len(stops)):
            for p in (A, B):
                expected.append((p, f"/sessions/{first.SESSION}/events?cursor={previous[p]}&limit=500"))
                previous[p] = self.pages[p][i][0]["event_cursor"]
        self.assertEqual(self.queries, expected)

    def test_two_complete_paths_keep_both_player_cursors_separate(self):
        for deep, mode, wrong in ((False, SCOUT_FIRST, DEEP_FIRST), (True, DEEP_FIRST, SCOUT_FIRST)):
            if deep:
                self.stage(True)
            for pages in self.pages.values():
                self.assertTrue(all(0 < len(delta["events"]) <= 128 for _, _, delta in pages))
                events = [e for _, _, delta in pages for e in delta["events"]]
                self.assertGreater(len(events), 500)
                self.assertEqual(len(payloads(events, "stratagem_window_declined")), 10)
                self.assertEqual(len(payloads(events, "shooting_phase_completed")), 10)
                self.assertEqual(len(payloads(events, "reinforcement_placement_invalid")), int(deep))
            before = deepcopy((self.saved, self.pages))
            self.verify(mode)
            self.assertEqual((self.saved, self.pages), before)
            with self.assertRaisesRegex(SystemExit, "deployment layout"):
                self.verify(wrong)

    def reject_each(self, viewer, changes):
        for obj, change in changes:
            with self.subTest(viewer=viewer, fields=list(change)), patch.dict(obj, change):
                with self.assertRaises(SystemExit):
                    self.verify()

    def test_exact_holds_skips_declines_and_turns_for_each_viewer(self):
        for p in (A, B):
            opening = self.pages[p][0][2]["events"]
            arrival = self.pages[p][2][2]["events"]
            third = self.pages[p][4][2]["events"]
            fourth = self.pages[p][7][2]["events"]
            decline, finish, select, hold, deep, _, vehicle, stationary = payloads(third, "decision_recorded")
            first_request = payloads(opening, "decision_recorded")[0]["request"]
            self.reject_each(p, (
                (first_request, dict(actor_id=B)),
                (payloads(arrival, "reinforcement_unit_arrived")[0], dict(large_model_exception_used=True)),
                (decline["result"]["payload"], dict(submission_kind="use_stratagem")),
                (decline["result"], dict(actor_id=B)),
                (payloads(third, "reaction_parent_resumed")[0], dict(parent_phase="shooting")),
                (finish["result"], dict(selected_option_id=probe.SCOUT[B])),
                (select["result"], dict(selected_option_id=first.DEEP)),
                (hold["result"]["payload"], dict(movement_inches=1)),
                (deep["request"]["payload"], dict(battle_round=2)),
                (vehicle["request"]["options"][0]["payload"], dict(unit_location="strategic_reserves")),
                (stationary["result"], dict(selected_option_id="ingress")),
                (payloads(third, "movement_activation_completed")[-1], dict(unit_instance_id=first.DEEP)),
                (payloads(fourth, "move_units_completed")[0], dict(unarrived_reserve_count=1)),
                (payloads(fourth, "shooting_phase_completed")[0], dict(skipped_unit_ids=[first.DEEP, first.SCOUT])),
                (payloads(fourth, "charge_phase_completed")[0], dict(skipped_unit_ids=[VEHICLE])),
                (payloads(fourth, "fight_phase_completed")[0]["fight_phase_state"], dict(battle_round=1)),
                (payloads(fourth, "command_points_gained")[1], dict(applied_amount=0)),
                (payloads(fourth, "battle_shock_step_completed")[0], dict(battle_shock_test_count=1)),
                (payloads(fourth, "movement_unit_selected")[0], dict(unit_instance_id=first.SCOUT)),
            ))

    def test_checkpoints_require_both_public_states_and_no_replayed_aliases(self):
        for p in (A, B):
            meta, data, delta = self.pages[p][3]
            view = data["projection"]
            pending = view["pending_decision"]
            turns = view["primary_rules_unit_turn_start_snapshots"]
            vehicle, = [r for r in turns[-1]["rules_unit_memberships"] if r["rules_unit_instance_id"] == VEHICLE]
            first = self.pages[p][0][2]["events"]
            self.reject_each(p, (
                (meta, dict(server_contract_version="49.4.0")),
                (meta["visibility"], dict(player_id=B if p == A else A)),
                (meta["lifecycle_status"], dict(pending_request_id="other")),
                (view, dict(current_battle_phase="shooting")),
                (view["public_secondary_mission_choices"][0], dict(mode="tactical")),
                (view["public_secondary_mission_card_states"][-1], dict(status="scored")),
                (view["battlefield_view"]["authoritative"]["models_by_id"][MODEL], dict(pose=None)),
                (view["battlefield_view"]["interaction"], dict(selected_or_acting_entity_ids=[VEHICLE])),
                (turns[0], dict(snapshot_id="rewritten")),
                (vehicle["component_memberships"][0], dict(evaluated_model_instance_ids=[])),
                (view["public_command_point_ledgers"][0], dict(command_points=3)),
                (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                (view["public_command_point_ledgers"][1]["transactions"][1], dict(amount=0)),
                (pending["interaction"]["constraints"], dict(candidate_option_ids=[])),
                (view["pending_proposal"]["context"], dict(player_id=B)),
                (delta["events"][0], dict(event_id=first[0]["event_id"])),
                (delta["events"][-1], dict(sequence_number=delta["from_revision"])),
                (delta, dict(has_more=True)),
                (delta, dict(revision_retention_limit=127)),
                (delta, dict(resync_required=True, resync_reason="expired")),
                (delta, dict(to_revision=delta["from_revision"])),
                (delta, dict(projection_state_hash="e" * 64)),
            ))

    def test_viewer_cursor_and_event_pages_are_bound_to_each_stop(self):
        for p, other in ((A, B), (B, A)):
            meta, data, delta = self.pages[p][3]
            prior_meta = self.pages[p][0][0]
            self.reject_each(p, (
                (data["projection"], dict(viewer_player_id=other)),
                (delta, dict(visibility_role="administrator")),
                (delta, dict(supplied_cursor=self.pages[other][2][0]["event_cursor"])),
                (delta, dict(next_cursor=self.pages[other][3][0]["event_cursor"])),
                (delta, dict(command_id="unrelated")),
                (delta, dict(from_revision=self.pages[p][0][0]["session_revision"])),
                (delta["events"][0], dict(sequence_number=True)),
            ))
            cursor = prior_meta["event_cursor"]
            with patch.dict(meta, event_cursor=cursor), patch.dict(data, event_cursor=cursor), \
                    patch.dict(delta, next_cursor=cursor), self.assertRaisesRegex(SystemExit, "repeated player"):
                self.verify()
            stale = dict(projection_state_hash=prior_meta["projection_state_hash"])
            with patch.dict(meta, stale), patch.dict(data, stale), patch.dict(data["projection"], stale), \
                    patch.dict(delta, stale), self.assertRaisesRegex(SystemExit, "repeated player"):
                self.verify()

            # An inflated advertised cursor lifetime cannot substitute for the
            # required 128-event checkpoint cadence, even on an aligned page.
            changed = deepcopy((meta, data, delta))
            changed[1].update(revision_retention_limit=500)
            page = changed[2]
            page.update(revision_retention_limit=500)
            page["events"].extend(deepcopy(page["events"][:129 - len(page["events"])]))
            self.assertEqual(len(page["events"]), 129)
            self.pages[p][3] = pair.skip.finish(*changed)
            with self.assertRaisesRegex(SystemExit, "incomplete or stale history"):
                self.verify()
            self.pages[p][3] = (meta, data, delta)

    def test_before_final_submission_and_after_completion_are_distinct_stops(self):
        for p in (A, B):
            offer, last, stream = self.pages[p][-2]
            meta, data, delta = self.pages[p][-1]
            view = data["projection"]
            status = meta["lifecycle_status"]
            result = status["payload"]
            self.reject_each(p, (
                (offer, dict(session_state="terminal")),
                (last["projection"]["pending_decision"], dict(actor_id=A)),
                (stream["events"][-1]["payload"], dict(decision_type=REACTION)),
                (meta, dict(session_state="closed")),
                (meta["terminal_reason"], dict(code="session_closed")),
                (view, dict(active_player_id=B)),
                (view, dict(pending_decision=last["projection"]["pending_decision"])),
                (view["battlefield_view"]["interaction"], dict(request_id="stale")),
                (status, dict(status_kind="waiting_for_decision")),
                (result, dict(game_length_battle_rounds=4)),
                (result, dict(winner_player_ids=[A])),
                (result, dict(is_draw=False)),
                (result["final_scores"][1], dict(victory_points=1)),
                (result["scoring_audit"]["player_scores"][0], dict(raw_victory_points=1)),
                (result["scoring_audit"]["scoring_windows"][0], dict(battle_round=4)),
                (delta["events"][0]["payload"]["result"], dict(selected_option_id=probe.SCOUT[B])),
                (delta["events"][-2]["payload"], dict(next_phase="command")),
                (delta["events"][-1]["payload"], dict(result_id="view-result-" + "f" * 64)),
            ))
            # A self-consistent receipt with an old result alias must fail too.
            old = payloads(self.pages[p][0][2]["events"], "decision_recorded")[0]["result"]["result_id"]
            with patch.dict(result, result_id=old), patch.dict(delta["events"][-1]["payload"], result_id=old):
                with self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                    self.verify()
        last_b = self.pages[B][-1][2]["events"]
        end = payloads(last_b, CHECKPOINT)[-1]
        self.reject_each(B, ((end, dict(scoring_boundary_kind="ordinary")), (end, dict(scoring_player_id=A))))

    def test_missing_or_extra_events_never_complete_the_route(self):
        for p in (A, B):
            reply = self.pages[p][-1]
            for extra in (False, True):
                changed = deepcopy(reply)
                events = changed[2]["events"]
                if extra:
                    events.append(dict(events[-1], event_id="view-event-" + "a" * 64))
                else:
                    events.pop(1)
                self.pages[p][-1] = pair.skip.finish(*changed)
                with self.assertRaises(SystemExit):
                    self.verify()
            self.pages[p][-1] = reply
        self.calls.clear()
        with patch.dict(self.saved, profile="other"), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        with self.assertRaisesRegex(SystemExit, "wrong Fixed pair checkpoint"):
            self.verify(prior.SCOUT_FIRST)
        self.assertEqual(self.calls, [])

    def test_cli_prompts_once_per_stop_and_never_persists_events(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            if deep:
                self.stage(True)
            path = root / ("p4rd495-" + ("b" if deep else "a") * 32 + ".json")
            probe.run(["--prepare-pair", str(path)])
            original = path.read_bytes()
            stages = iter(range(12))

            def enter():
                index = next(stages)
                self.responses = {p: self.pages[p][index] for p in (A, B)}
                return ""

            with patch("builtins.input", side_effect=enter):
                probe.run([mode, str(path)])
            self.assertEqual(path.read_bytes(), original)
            self.assertEqual(list(stages), [])
        result = output.getvalue()
        self.assertEqual(result.count("Press Enter"), 24)
        self.assertEqual(result.count("0-0 draw"), 2)
        self.assertEqual(len(list(root.iterdir())), 2)
        for private in (first.SESSION, "synthetic", "view-", first.SCOUT, VEHICLE, str(root)):
            self.assertNotIn(private, result)


if __name__ == "__main__":
    unittest.main()
