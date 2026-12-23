"""Synthetic Standard 49.5.0 mixed missions through B's unanswered Fire Overwatch."""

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

keep = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p5_keep495.py"))))
normal = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_normal_round495.py"))))
probe, first, A, B = keep.probe, keep.first, keep.A, keep.B
payloads = normal.moved.payloads
FIXED = ("--verify-fixed-normal-holds-scout-first", "--verify-fixed-normal-holds-deep-first")
TACTICAL = ("--verify-tactical-normal-holds-scout-first", "--verify-tactical-normal-holds-deep-first")
UNIT, ACTION, MOVE = "select_movement_unit", "select_movement_action", "submit_movement_proposal"
SNAPSHOTS = "primary_rules_unit_turn_start_snapshots"
CARDS = "public_secondary_mission_card_states"


def first_turn(view):
    # Supply the full public turn identities in the shorter mixed opening fixtures.
    turn, = view[SNAPSHOTS]
    suffix = f"round-01:{A}"
    turn.update(snapshot_id=f"primary-rules-unit-turn-start:{first.GAME}:{suffix}",
                source_id=f"{first.GAME}:primary-rules-unit-turn-start:{suffix}")
    memberships = []
    for unit, models in first.prior.UNITS.items():
        component = dict(unit_instance_id=unit, evaluated_model_instance_ids=[] if unit == first.VEHICLE else models[:],
                         logical_terrain_area_ids=[], objective_marker_witnesses=[])
        memberships.append(dict(rules_unit_instance_id=unit, component_memberships=[component]))
    turn["rules_unit_memberships"] = memberships
    for ledger in view["public_command_point_ledgers"]:
        ledger["transactions"][0]["transaction_id"] = f"command-point:{ledger['player_id']}:round-01:000001"


def before(viewer, fixed, deep):
    if fixed:
        return first.replies(viewer, 0, deep)
    reply = keep.before(viewer, A, deep)
    first_turn(reply[1]["projection"])
    return reply


def replies(viewer, fixed, deep=False, *, reverse=False, **choices):
    meta, data, delta = normal.moved.replies(viewer, deep, reverse=reverse)
    view = data["projection"]
    if fixed:
        # Use the full Command evidence through the end of this Movement only.
        opening = normal.replies(viewer, deep, reverse=reverse)[2]["events"]
        delta["events"] = opening[:len(delta["events"])]
        start = before(viewer, True, deep)[1]["projection"]
        for name in ("public_secondary_mission_choices", CARDS):
            view[name] = start[name]
        first_turn(view)
        evidence, = payloads(delta["events"], "primary_turn_start_evidence_recorded")
        evidence["primary_rules_unit_turn_start_snapshot"] = deepcopy(view[SNAPSHOTS][0])
    else:
        # Join the Scout selection to this Tactical player's actual first Movement offer.
        command, opening, draw = keep.replies(viewer, A, deep=deep, **choices)
        events = delta["events"]
        index = next(i for i, e in enumerate(events) if e["event_type"] == "decision_recorded"
                     and e["payload"]["request"]["decision_type"] == UNIT)
        suffix = events[index:]
        key = draw["events"][-1]["payload"]["request_id"]
        suffix[0]["payload"]["request"]["request_id"] = key
        suffix[0]["payload"]["result"]["request_id"] = key
        suffix[1]["payload"]["request_id"] = key
        draw["events"].extend(suffix)
        command["lifecycle_status"] = meta["lifecycle_status"]
        for name in ("pending_decision", "pending_proposal", "battlefield_view"):
            opening["projection"][name] = view[name]
        meta, data, delta = command, opening, draw
        first_turn(data["projection"])
    meta.update(last_activity_at=None)
    for item in (data, delta):
        item.update(retention_limit=4096, revision_retention_limit=128)
    return keep.draw.skip.finish(meta, data, delta)


class MixedMove495(unittest.TestCase):
    get = keep.Keep495.get

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=keep.SESSION))

    def prepare(self, fixed, deep):
        self.responses = {p: before(p, fixed, deep) for p in (A, B)}
        self.cursors = {p: reply[0]["event_cursor"] for p, reply in self.responses.items()}
        self.saved = probe.prepare(fixed=fixed, draw=not fixed)
        self.assertEqual(self.calls[-4:], [A, A, B, B])
        self.mode = (FIXED if fixed else TACTICAL)[deep]

    def stage(self, fixed, deep=False, **choices):
        self.prepare(fixed, deep)
        self.responses = {p: replies(p, fixed, deep, **choices) for p in (A, B)}

    def verify(self):
        probe.verify_mixed_move(self.saved, self.mode)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def reject_each(self, viewer, changes):
        for obj, change in changes:
            with self.subTest(mode=self.mode, viewer=viewer, fields=list(change)), patch.dict(obj, change):
                with self.assertRaises(SystemExit):
                    self.verify()

    def test_both_orders_after_each_opening(self):
        for fixed in (True, False):
            for deep in (False, True):
                with self.subTest(fixed=fixed, deep=deep):
                    self.stage(fixed, deep)
                    original = deepcopy((self.saved, self.responses))
                    self.verify()
                    self.assertEqual((self.saved, self.responses), original)
                    for _, _, page in self.responses.values():
                        self.assertLessEqual(len(page["events"]), 128)
                        self.assertEqual(len(payloads(page["events"], "movement_proposal_invalid")), int(not deep))
                    with self.assertRaisesRegex(SystemExit, "deployment layout"):
                        probe.verify_mixed_move(self.saved, (FIXED if fixed else TACTICAL)[not deep])
                    with self.assertRaisesRegex(SystemExit, "invalid receipt"):
                        probe.verify_mixed_move(self.saved, (TACTICAL if fixed else FIXED)[deep])
                    self.responses[B] = replies(B, fixed, deep, reverse=True)
                    with self.assertRaisesRegex(SystemExit, "Movement order"):
                        self.verify()

    def test_receipts_and_histories_cannot_be_swapped_or_replayed(self):
        for fixed in (False, True):
            self.stage(fixed)
            for viewer, other in keep.PAIRS:
                old = self.saved["baseline"][viewer]
                foreign = self.saved["baseline"][other]
                self.reject_each(viewer, (
                    (old, dict(viewer=other)), (old, dict(decision=foreign["decision"])),
                    (old, dict(projection=self.responses[viewer][0]["projection_state_hash"])),
                    (old, dict(revision=foreign["revision"])), (old, dict(source="f" * 64)),
                ))
                with patch.dict(self.responses, {viewer: self.responses[other]}), self.assertRaises(SystemExit):
                    self.verify()
            with self.assertRaisesRegex(SystemExit, "wrong mixed Movement mode"):
                probe.verify_mixed_move(self.saved, "--verify-pair-normal-holds-scout-first")

    def test_tactical_private_choices_and_public_target(self):
        for deep in (False, True):
            for choices in (
                dict(key="no-prisoners", other="outflank"),
                dict(key="cleanse", other="plunder", keeps=("cleanse", "plunder")),
                dict(key="a-grievous-blow", other="behind-enemy-lines", shuffle=True, late=True,
                     keeps=("behind-enemy-lines", "a-grievous-blow")),
                dict(key="beacon", other="burden-of-trust", guards=(0, 1, 1), shuffle=True),
                dict(key="a-tempting-target", other="beacon", target=0),
            ):
                with self.subTest(deep=deep, choices=choices):
                    self.stage(False, deep, **choices)
                    self.verify()
            for changes in (dict(target=3), dict(other="outflank"), dict(key="beacon", other="a-tempting-target")):
                altered = dict(key="a-tempting-target", other="beacon", target=0)
                altered.update(changes)
                self.responses[B] = replies(B, False, deep, **altered)
                with self.assertRaisesRegex(SystemExit, "players disagree"):
                    self.verify()

    def test_tactical_keeps_and_both_free_declines_must_survive_movement(self):
        self.stage(False, guards=(2,))
        for viewer, other in keep.PAIRS:
            reply = self.responses[viewer]
            card, foreign = (keep.hand(self.responses[p])["beacon"] for p in (viewer, other))
            for kind in (keep.draw.ORDERS, keep.REPLACE):
                record, = keep.records(reply, kind)
                paid = record["request"]["options"][1]
                self.reject_each(viewer, (
                    (record["result"], dict(selected_option_id=paid["option_id"], payload=paid["payload"])),
                    (keep.records(reply, UNIT)[0], dict(record_id=record["record_id"])),
                ))
            self.reject_each(viewer, (
                (card, dict(selection_payload=foreign["selection_payload"])),
                (card, dict(source_result_id=foreign["source_result_id"])),
                (card, dict(status="discarded")),
                (reply[1]["projection"][SNAPSHOTS][0], dict(rules_unit_memberships=[])),
            ))
        self.stage(False, key="bring-it-down", other="outflank", keeps=("bring-it-down",))
        record, = keep.records(self.responses[A], keep.WHEN)
        discard = next(o for o in record["request"]["options"] if o["payload"]["action"] == "discard")
        self.reject_each(A, ((record["result"], dict(selected_option_id=discard["option_id"],
                                                       payload=discard["payload"])),))

    def test_fixed_must_bind_all_four_passes_and_turn_evidence(self):
        self.stage(True)
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            records = payloads(events, "decision_recorded")
            for record in records[:4]:
                self.reject_each(viewer, ((record["result"], dict(selected_option_id="move")),))
            self.reject_each(viewer, (
                (payloads(events, "battle_started")[0], dict(turn_order=[B, A])),
                (payloads(events, "primary_turn_start_evidence_recorded")[0], dict(active_player_id=B)),
                (payloads(events, "command_points_gained")[1], dict(applied_amount=0)),
                (keep.records(self.responses[viewer], MOVE)[0], dict(record_id=records[0]["record_id"])),
            ))
            projected = self.responses[viewer][1]["projection"][SNAPSHOTS][0]
            evidence, = payloads(events, "primary_turn_start_evidence_recorded")
            source = evidence["primary_rules_unit_turn_start_snapshot"]
            for turn in (projected, source):
                turn["rules_unit_memberships"][0]["component_memberships"][0]["objective_marker_witnesses"] = [
                    dict(objective_marker_id=normal.HOME, model_instance_ids=["wrong-model"])]
            with self.assertRaisesRegex(SystemExit, "objective witnesses"):
                self.verify()
            self.stage(True)

    def test_detour_correction_and_direct_path_are_bound_to_both_holds(self):
        for fixed in (False, True):
            for deep in (False, True):
                self.stage(fixed, deep)
                for viewer, other in keep.PAIRS:
                    reply = self.responses[viewer]
                    events = reply[2]["events"]
                    accepted = keep.records(reply, MOVE)[-1]
                    moved, second, last = payloads(events, "movement_activation_completed")
                    if not deep:
                        rejected = keep.records(reply, MOVE)[0]
                        detour = rejected["result"]["payload"]["witness"]["model_paths"][0]
                        invalid, = payloads(events, "movement_proposal_invalid")
                        retry = payloads(events, "movement_proposal_requested")[1]
                        self.reject_each(viewer, (
                            (detour["poses"][1]["position"], dict(x=11)),
                            (invalid, dict(violation_code="other")), (invalid, dict(transition_batch={})),
                            (retry, dict(previous_proposal_request_id=accepted["request"]["request_id"])),
                            (retry, dict(rejected_result_id=accepted["result"]["result_id"])),
                        ))
                    paths = accepted["result"]["payload"]["witness"]["model_paths"]
                    foreign = keep.records(self.responses[other], MOVE)[-1]
                    self.reject_each(viewer, (
                        (paths[4]["poses"][-1]["position"], dict(x=4)),
                        (accepted["result"]["payload"]["witness"], dict(model_paths=paths[:-1])),
                        (moved, dict(proposal_request_id=foreign["request"]["request_id"])),
                        (moved["transition_batch"], dict(displacements=[])),
                        (keep.records(reply, UNIT)[-1]["result"], dict(selected_option_id=first.SCOUT)),
                        (keep.records(reply, ACTION)[1]["result"], dict(selected_option_id="ingress")),
                        (second, dict(movement_inches=1)), (last, dict(result_id=second["result_id"])),
                        (last if deep else second, dict(unit_location="battlefield")),
                    ))

    def test_missing_detour_selection_or_extra_reaction_answer(self):
        for fixed in (False, True):
            for viewer in (A, B):
                for case in ("detour", "selection", "answer"):
                    self.stage(fixed)
                    reply = self.responses[viewer]
                    events = reply[2]["events"]
                    if case == "detour":
                        at = next(i for i, e in enumerate(events) if e["event_type"] == "movement_proposal_invalid")
                        del events[at - 3:at + 1]
                    elif case == "selection":
                        at = max(i for i, e in enumerate(events) if e["event_type"] == "movement_unit_selected")
                        del events[at - 2:at + 1]
                    else:
                        later = keep.draw.skip.ow.replies(viewer, vehicle_first=True)[2]["events"]
                        events.append(next(e for e in reversed(later) if e["event_type"] == "decision_recorded"))
                    keep.draw.skip.finish(*reply)
                    with self.subTest(fixed=fixed, viewer=viewer, case=case), self.assertRaises(SystemExit):
                        self.verify()

    def test_viewer_history_and_overwatch_boundary(self):
        for fixed in (False, True):
            self.stage(fixed, True)
            for viewer, other in keep.PAIRS:
                meta, data, page = self.responses[viewer]
                view = data["projection"]
                events = page["events"]
                self.reject_each(viewer, (
                    (meta["visibility"], dict(player_id=other)), (view, dict(viewer_player_id=other)),
                    (page, dict(supplied_cursor=self.cursors[other])), (page, dict(has_more=True)),
                    (page, dict(resync_required=True)), (page, dict(revision_retention_limit=127)),
                    (page, dict(next_cursor=self.responses[other][0]["event_cursor"])),
                    (events[-1], dict(sequence_number=events[-2]["sequence_number"])),
                    (events[-1], dict(event_id=events[0]["event_id"])),
                    (events[-2]["payload"], dict(parent_step="move_units")),
                    (events[-1]["payload"], dict(actor_id=A)),
                    (meta["lifecycle_status"], dict(actor_id=A)),
                    (view["pending_proposal"], dict(target_binding={})),
                    (view["pending_decision"]["payload"]["handler_payload"], dict(declinable=False)),
                    (view["battlefield_view"]["interaction"], dict(path_overlays=[{}])),
                ))

    def test_other_poses_reserve_fixed_cards_and_ledgers(self):
        for fixed in (False, True):
            self.stage(fixed, True)
            for viewer in (A, B):
                view = self.responses[viewer][1]["projection"]
                rows = view["battlefield_view"]["authoritative"]["models_by_id"]
                scout, deep, enemy, vehicle = (rows[first.prior.UNITS[u][-1]] for u in
                                               (first.SCOUT, first.DEEP, probe.SCOUT[B], first.VEHICLE))
                self.reject_each(viewer, (
                    (scout["pose"]["position"], dict(x_inches=3.8)), (scout, dict(extra="geometry")),
                    (enemy["pose"], dict(facing_degrees=0)), (deep["pose"]["position"], dict(y_inches=3)),
                    (vehicle, dict(state="placed")), (vehicle["state_context"], dict(reserve_kind=None)),
                    (view["public_secondary_mission_choices"][0], dict(hidden=True)),
                    (view[CARDS][0 if fixed else -1], dict(status="discarded")),
                    (view["public_command_point_ledgers"][0], dict(command_points=0)),
                    (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                    (view, dict(public_stratagem_use_records=[{}])),
                ))

    def test_cli_reuses_only_the_original_mixed_receipt_without_disclosure(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        for fixed in (False, True):
            for deep in (False, True):
                self.prepare(fixed, deep)
                path = root / ("p4rd495-" + ("abcd"[fixed * 2 + deep] * 32) + ".json")
                probe.run(["--prepare-fixed" if fixed else "--prepare-draw", str(path)])
                saved = path.read_bytes()
                self.responses = {p: replies(p, fixed, deep) for p in (A, B)}
                probe.run([self.mode, str(path)])
                self.assertEqual(path.read_bytes(), saved)
                with self.assertRaises(SystemExit):
                    probe.run(["--verify-fixed-holds" if fixed else "--verify-tactical-holds", str(path)])
        result = output.getvalue()
        self.assertEqual(result.count("B's unanswered Fire Overwatch"), 4)
        for order in ("vehicle then Deep Strike", "Deep Strike then vehicle"):
            self.assertEqual(result.count(order), 2)
        for private in (keep.SESSION, "synthetic", "view-", "beacon", first.SCOUT, str(root)):
            self.assertNotIn(private, result)


if __name__ == "__main__":
    unittest.main()
