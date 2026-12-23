"""Synthetic 49.5.0 player GETs through Scout Normal Shooting without attacks."""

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

normal = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_normal_round495.py"))))
pair, first, probe, A, B = normal.pair, normal.first, normal.probe, normal.A, normal.B
payloads = normal.moved.payloads
SCOUT_FIRST = "--verify-pair-scout-type-scout-first"
DEEP_FIRST = "--verify-pair-scout-type-deep-first"
UNIT, TYPE, COMPLETE = "select_shooting_unit", "select_shooting_type", "complete_shooting_phase"
SCOUT, DEEP = first.SCOUT, first.DEEP
PHASE = dict(first.TURN, phase="shooting")


def project(reply, request):
    meta, data, _ = reply
    key = request["request_id"]
    view = data["projection"]
    pending = view["pending_decision"]
    pending.update(deepcopy(request))
    ids = [o["option_id"] for o in request["options"]]
    pending["interaction"]["constraints"].update(candidate_option_ids=ids)
    refs = [dict(reference_kind="decision_option", reference_id=i) for i in ids]
    view["battlefield_view"]["interaction"].update(request_id=key, legal_candidate_refs=refs)
    meta["lifecycle_status"].update(pending_request_id=key, decision_type=UNIT)
    return pair.skip.finish(*reply)


def replies(viewer, deep=False, *, reverse=False):
    # Keep the full setup, movement and decline through A's first Shooting request.
    reply = normal.replies(viewer, deep, reverse=reverse)
    meta, data, delta = reply
    view, events = data["projection"], delta["events"]
    at = next(i for i, event in enumerate(events) if event["event_type"] == "decision_requested"
              and event["payload"]["decision_type"] == UNIT)
    del events[at + 1:]
    view.update(battle_round=1, current_battle_phase="shooting")
    for ledger in view["public_command_point_ledgers"]:
        ledger.update(command_points=1, transactions=ledger["transactions"][:1])
    evidence, = payloads(events, "primary_turn_start_evidence_recorded")
    snapshot = evidence["primary_rules_unit_turn_start_snapshot"]
    snapshot.update(snapshot_id=f"primary-rules-unit-turn-start:{first.GAME}:round-01:{A}",
                    source_id=f"{first.GAME}:primary-rules-unit-turn-start:round-01:{A}")
    view["primary_rules_unit_turn_start_snapshots"] = [deepcopy(snapshot)]
    meta.update(last_activity_at=None)
    for part in (data, delta):
        part.update(retention_limit=4096, revision_retention_limit=128)

    def alias(family, n):
        return f"view-{family}-{first.BASE[viewer] + 300 + n:064x}"

    def add(kind, payload):
        events.append(dict(event_id=alias("event", len(events)), event_type=kind, payload=deepcopy(payload)))

    def answer(request, option, n):
        ids = dict(request_id=request["request_id"], result_id=alias("result", n))
        result = dict(ids, actor_id=A, decision_type=request["decision_type"],
                      selected_option_id=option["option_id"], payload=option["payload"])
        add("decision_recorded", dict(request=request, record_id=alias("record", n), result=result))
        return ids

    opening = events[-1]["payload"]
    deep_option, scouts, end = opening["options"]
    unit_ids = answer(opening, scouts, 1)
    unit = dict(PHASE, unit_instance_id=SCOUT)
    add("shooting_unit_selected", dict(unit, **unit_ids, phase_body_status="unit_selected"))
    source = dict(unit, source_decision_request_id=unit_ids["request_id"], source_decision_result_id=unit_ids["result_id"])
    option = dict(option_id="normal", label="Normal Shooting",
                  payload=dict(source, submission_kind=TYPE, shooting_type="normal"))
    payload = dict(source, legal_shooting_types=["normal"])
    request = dict(request_id=alias("request", 2), actor_id=A, decision_type=TYPE, options=[option], payload=payload)
    add("decision_requested", request)
    add("shooting_type_selection_requested", dict(payload, request_id=request["request_id"]))
    type_ids = answer(request, option, 2)
    add("shooting_type_selected", dict(unit, **type_ids, phase_body_status="shooting_type_selected",
                                       shooting_type="normal"))
    add("shooting_without_attacks_completed", dict(source, player_id=A, shooting_type="normal",
        type_request_id=type_ids["request_id"], type_result_id=type_ids["result_id"], out_of_phase=False,
        firing_deck_embarked_unit_instance_ids=[]))
    end = dict(end, payload=dict(end["payload"], skipped_unit_ids=[DEEP]))
    following = dict(opening, request_id=alias("request", 3), options=[deep_option, end])
    add("decision_requested", following)
    return project(reply, following)


class PairScoutType495(unittest.TestCase):
    get = pair.Pair495.get
    prepare = normal.moved.PairNormalHolds495.prepare

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=first.SESSION))
        self.prepare()
        self.stage()

    def stage(self, deep=False, *, reverse=False):
        self.responses = {p: replies(p, deep, reverse=reverse) for p in (A, B)}

    def verify(self, mode=SCOUT_FIRST):
        probe.verify_pair_scout_type(self.saved, mode)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_two_layouts_one_move_two_holds_one_decline_two_shooting_answers(self):
        for deep, mode, other, sizes, answers in ((False, SCOUT_FIRST, DEEP_FIRST, [89, 88], 15),
                                                  (True, DEEP_FIRST, SCOUT_FIRST, [85, 84], 14)):
            self.prepare(deep)
            self.stage(deep)
            self.assertEqual([len(r[2]["events"]) for r in self.responses.values()], sizes)
            for reply in self.responses.values():
                self.assertEqual(len(payloads(reply[2]["events"], "decision_recorded")), answers)
            before = deepcopy((self.saved, self.responses))
            self.verify(mode)
            self.assertEqual((self.saved, self.responses), before)
            with self.assertRaisesRegex(SystemExit, "deployment layout"):
                self.verify(other)
            self.stage(deep, reverse=True)
            with self.assertRaisesRegex(SystemExit, "Movement order"):
                self.verify(mode)

    def test_older_modes_receipts_and_stops_stay_separate(self):
        self.calls.clear()
        for mode in (normal.SCOUT_FIRST, normal.moved.DEEP_FIRST, "--verify-fixed-ow", pair.SCOUT_FIRST):
            with self.assertRaisesRegex(SystemExit, "wrong Scout Shooting mode"):
                self.verify(mode)
        for edit in (dict(profile="other"), dict(fixed_player=A)):
            with patch.dict(self.saved, edit), self.assertRaisesRegex(SystemExit, "invalid receipt"):
                self.verify()
        self.assertFalse(self.calls)
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 10, pair_stop=normal.moved.SCOUT_FIRST)
        for fixture in (normal.replies, normal.moved.replies, pair.skip.ow.replies):
            self.responses = {p: fixture(p) for p in (A, B)}
            for meta, _, _ in self.responses.values():
                meta.update(last_activity_at=None)
            with self.assertRaises(SystemExit):
                self.verify()

    def test_issued_unit_and_type_and_all_four_source_aliases(self):
        for viewer, other in ((A, B), (B, A)):
            events = self.responses[viewer][2]["events"]
            foreign = self.responses[other][2]["events"]
            opening, record, chosen, types, notice, answer, selected, completed, _ = [
                e["payload"] for e in events[-9:]]
            for row, edit in (
                (opening["options"][-1]["payload"], dict(skipped_unit_ids=[DEEP])),
                (record["result"], dict(actor_id=B)), (record["result"]["payload"], dict(unit_instance_id=DEEP)),
                (chosen, dict(unit_instance_id=DEEP)), (chosen, dict(phase_body_status="shooting_type_selected")),
                (types, dict(actor_id=B)), (types, dict(decision_type="submit_shooting_declaration")),
                (types["payload"], dict(legal_shooting_types=["normal", "assault"])),
                (types["payload"], dict(source_decision_request_id=foreign[-9]["payload"]["request_id"])),
                (types["payload"], dict(firing_deck_embarked_unit_instance_ids=[DEEP])),
                (types["options"][0], dict(label="Assault Shooting")),
                (types["options"][0]["payload"], dict(source_decision_result_id=selected["result_id"])),
                (notice, dict(request_id=opening["request_id"])), (notice, dict(phase="movement")),
                (answer["result"], dict(request_id=opening["request_id"])),
                (answer["result"]["payload"], dict(shooting_type="snap")),
                (answer["result"], dict(selected_option_id="assault")),
                (selected, dict(shooting_type="indirect")), (selected, dict(result_id=chosen["result_id"])),
                (completed, dict(source_decision_result_id=foreign[-7]["payload"]["result_id"])),
                (completed, dict(source_decision_request_id=types["request_id"])),
                (completed, dict(type_request_id=None)), (completed, dict(type_result_id=chosen["result_id"])),
                (completed, dict(out_of_phase=True)), (completed, dict(out_of_phase=0)),
                (completed, dict(player_id=B)), (completed, dict(active_player_id=B)),
                (completed, dict(battle_round=True)), (completed, dict(game_id="other")),
                (completed, dict(unit_instance_id=DEEP)), (completed, dict(shooting_type=None)),
                (completed, dict(firing_deck_embarked_unit_instance_ids=[DEEP])),
                (completed, dict(attack_pools=[])),
            ):
                with self.subTest(viewer=viewer, edit=edit), patch.dict(row, edit), self.assertRaises(SystemExit):
                    self.verify()

    def test_other_issued_choices_and_consistently_reused_aliases_fail(self):
        for viewer in (A, B):
            for case in ("deep", "skip", "request", "record", "result", "event", "final"):
                reply = self.responses[viewer] = replies(viewer)
                events = reply[2]["events"]
                opening, record, chosen, types, notice, answer, selected, completed, pending = [
                    e["payload"] for e in events[-9:]]
                if case in ("deep", "skip"):
                    wrong = opening["options"][0 if case == "deep" else -1]
                    record["result"].update(selected_option_id=wrong["option_id"], payload=wrong["payload"])
                elif case == "request":
                    key = opening["request_id"]
                    for row in (types, notice, answer["request"], answer["result"], selected):
                        row.update(request_id=key)
                    completed.update(type_request_id=key)
                elif case == "record":
                    answer.update(record_id=record["record_id"])
                elif case == "result":
                    key = chosen["result_id"]
                    answer["result"].update(result_id=key)
                    selected.update(result_id=key)
                    completed.update(type_result_id=key)
                elif case == "event":
                    events[-1].update(event_id=events[0]["event_id"])
                else:
                    pending.update(request_id=types["request_id"])
                    project(reply, pending)
                message = "unexpected finite answer" if case in ("deep", "skip") else "repeated viewer alias"
                with self.subTest(viewer=viewer, case=case), self.assertRaisesRegex(SystemExit, message):
                    self.verify()
            self.stage()

    def test_consistent_type_and_completion_cannot_rebind_the_unit_selection(self):
        for viewer in (A, B):
            for case in ("source", "options", "actor", "extra"):
                reply = self.responses[viewer] = replies(viewer)
                events = reply[2]["events"]
                types, notice, record, _, completed = [e["payload"] for e in events[-6:-1]]
                if case == "source":
                    decline = payloads(events, "decision_recorded")[-3]["result"]
                    for row in (types["payload"], types["options"][0]["payload"], notice, completed):
                        row.update(source_decision_request_id=decline["request_id"],
                                   source_decision_result_id=decline["result_id"])
                elif case == "options":
                    for row in (types["payload"], notice):
                        row.update(legal_shooting_types=["normal", "indirect"])
                    types["options"].append(dict(option_id="indirect", label="Indirect Shooting",
                        payload=dict(types["options"][0]["payload"], shooting_type="indirect")))
                elif case == "actor":
                    types.update(actor_id=B)
                    record["result"].update(actor_id=B)
                else:
                    types["options"][0]["payload"].update(target_unit_instance_id=probe.SCOUT[B])
                record["request"] = deepcopy(types)
                record["result"]["payload"] = deepcopy(types["options"][0]["payload"])
                with self.subTest(viewer=viewer, case=case), self.assertRaisesRegex(SystemExit, "Normal Shooting request"):
                    self.verify()
            self.stage()

    def test_no_declaration_skip_grant_attack_or_further_answer(self):
        for viewer in (A, B):
            for case in ("omission", "reorder", "declaration", "grant", "attack", "skip", "answer"):
                reply = self.responses[viewer] = replies(viewer)
                events = reply[2]["events"]
                if case == "omission":
                    del events[-2]
                elif case == "reorder":
                    events[-5], events[-6] = events[-6], events[-5]
                elif case == "answer":
                    events.append(deepcopy(events[-8]))
                else:
                    kind = dict(declaration="shooting_declaration_requested", grant="shooting_unit_selected_grant",
                                attack="shooting_attack_sequence_completed", skip="shooting_phase_completed")[case]
                    events[-2].update(event_type=kind)
                pair.skip.finish(*reply)
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.verify()
            self.stage()

    def test_only_deep_strike_and_completion_skipping_it_may_be_pending(self):
        for viewer, other in ((A, B), (B, A)):
            reply = self.responses[viewer]
            meta, data, delta = reply
            view, events = data["projection"], delta["events"]
            pending = view["pending_decision"]
            board = view["battlefield_view"]["interaction"]
            for row, change in (
                (meta["lifecycle_status"], dict(actor_id=B)),
                (meta["lifecycle_status"], dict(pending_request_id=events[-9]["payload"]["request_id"])),
                (view, dict(pending_proposal={"proposal_kind": "shooting_declaration"})),
                (view, dict(nested_interaction_requests=[{}])), (pending, dict(is_parameterized=True)),
                (board, dict(selected_or_acting_entity_ids=[SCOUT])), (board, dict(path_overlays=[{}])),
                (pending["interaction"]["constraints"], dict(candidate_option_ids=[SCOUT, DEEP, COMPLETE])),
                (events[-1]["payload"], dict(request_id=self.responses[other][2]["events"][-1]["payload"]["request_id"])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()
            for case in ("scouts", "reverse", "wrong_unit", "wrong_skip", "wrong_actor", "no_completion"):
                reply = self.responses[viewer] = replies(viewer)
                events = reply[2]["events"]
                following = events[-1]["payload"]
                options = following["options"]
                if case == "scouts":
                    following["options"] = events[-9]["payload"]["options"]
                elif case == "reverse":
                    options.reverse()
                elif case == "wrong_unit":
                    options[0]["payload"].update(unit_instance_id=SCOUT)
                elif case == "wrong_skip":
                    options[1]["payload"].update(skipped_unit_ids=[SCOUT])
                elif case == "wrong_actor":
                    following.update(actor_id=B)
                    reply[0]["lifecycle_status"].update(actor_id=B)
                else:
                    options.pop()
                project(reply, following)
                with self.subTest(viewer=viewer, case=case), self.assertRaisesRegex(SystemExit, "wrong Shooting"):
                    self.verify()
            self.stage()

    def test_projection_board_receipt_and_movement_must_still_match_each_viewer(self):
        for viewer, other in ((A, B), (B, A)):
            meta, data, delta = self.responses[viewer]
            view, events = data["projection"], delta["events"]
            baseline = self.saved["baseline"]
            rows = view["battlefield_view"]["authoritative"]["models_by_id"]
            scout, deep, vehicle = (rows[first.prior.UNITS[u][0]] for u in (SCOUT, DEEP, first.VEHICLE))
            decline = payloads(events, "decision_recorded")[-3]
            for row, change in (
                (baseline[viewer], dict(viewer=other)), (baseline[viewer], dict(decision=baseline[other]["decision"])),
                (meta["visibility"], dict(player_id=other)), (meta, dict(server_contract_version="49.3.0")),
                (data, dict(session_revision=baseline[viewer]["revision"])),
                (view, dict(viewer_player_id=other)), (view, dict(active_player_id=B)),
                (delta, dict(supplied_cursor=baseline[other]["cursor"])), (delta, dict(has_more=True)),
                (delta, dict(resync_required=True)), (delta, dict(revision_retention_limit=127)),
                (delta, dict(projection_state_hash=baseline[viewer]["projection"])),
                (events[-1], dict(sequence_number=events[-2]["sequence_number"])),
                (scout["pose"]["position"], dict(x_inches=2)), (scout, dict(extra="board change")),
                (deep["pose"], dict(facing_degrees=90)), (vehicle, dict(state="placed")),
                (view["public_secondary_mission_choices"][1], dict(mode="tactical")),
                (view["public_secondary_mission_card_states"][1], dict(status="discarded")),
                (view["public_command_point_ledgers"][0], dict(command_points=0)),
                (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                (view, dict(public_stratagem_use_records=[{}])),
                (payloads(events, "movement_activation_completed")[-1], dict(movement_inches=1)),
                (payloads(events, "movement_proposal_requested")[1], dict(rejected_result_id=None)),
                (decline["result"]["payload"], dict(submission_kind="use_stratagem")),
                (decline["result"], dict(actor_id=A)),
            ):
                with self.subTest(viewer=viewer, edit=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_cli_reads_the_same_receipt_and_reports_no_private_identifiers(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        for deep, holds, mode in ((False, normal.moved.SCOUT_FIRST, SCOUT_FIRST),
                                  (True, normal.moved.DEEP_FIRST, DEEP_FIRST)):
            path = root / ("p4rd495-" + ("b" if deep else "a") * 32 + ".json")
            self.responses = {p: pair.replies(p, deep_first=deep) for p in (A, B)}
            probe.run(["--prepare-pair", str(path)])
            saved = path.read_bytes()
            self.responses = {p: normal.moved.replies(p, deep) for p in (A, B)}
            probe.run([holds, str(path)])
            self.stage(deep)
            probe.run([mode, str(path)])
            self.responses[B][2]["events"][-2]["payload"]["type_result_id"] = "synthetic"
            with self.assertRaises(SystemExit) as error:
                probe.run([mode, str(path)])
            self.assertEqual(path.read_bytes(), saved)
        report = output.getvalue()
        self.assertEqual(report.count("Normal Shooting completed without attacks"), 2)
        self.assertEqual(report.count("completion skipping Deep Strike remains unanswered"), 2)
        for order in ("vehicle then Deep Strike", "Deep Strike then vehicle"):
            self.assertIn(order, report)
        for private in (first.SESSION, "synthetic", "view-", SCOUT, DEEP, str(root)):
            self.assertNotIn(private, report + str(error.exception))


if __name__ == "__main__":
    unittest.main()
