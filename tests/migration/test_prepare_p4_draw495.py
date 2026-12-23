"""Synthetic Standard 49.5.0 player GETs for A's first Tactical draw. No Core host."""

import io
import json
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

draw = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_fixed_draw495.py"))))
probe, prior = draw.probe, draw.skip.first.prior
A, B, SESSION = draw.A, draw.B, draw.SESSION
WHEN, TEMPT, ORDERS, GUARD, BEACON = draw.WHEN, draw.TEMPT, draw.ORDERS, draw.GUARD, draw.BEACON


def opening(viewer, deep_first=False):
    meta, data, delta = prior.replies(viewer, 4, deep_first)
    view = data["projection"]
    view["mission_setup"].update(attacker_player_id=A, defender_player_id=B, battlefield_layout_id=probe.LAYOUT,
        mission_pool_entry_id="mission-" + probe.LAYOUT, primary_mission_assignments=[
            dict(player_id=A, force_disposition_id="take-and-hold", primary_mission_id="primary-immovable-object"),
            dict(player_id=B, force_disposition_id="purge-the-foe", primary_mission_id="primary-unstoppable-force")])
    ui = view["pending_decision"]["interaction"]
    ui["display_hints"] = dict(confirm_label="Confirm", decline_label=None)
    ui["constraints"].update(placement_kinds=[], maximum_distance_in=None, minimum_enemy_distance_in=None,
                             may_enter_engagement_range=None, must_preserve_coherency=None, exact_model_count=None)
    view["battlefield_view"]["interaction"].update(path_overlays=[], measurement_overlays=[])
    return meta, data, delta


class OpeningDraw495(unittest.TestCase):
    get = draw.FixedDraw495.get

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=SESSION))
        self.prepare()

    def prepare(self, deep_first=False):
        self.responses = {p: opening(p, deep_first) for p in (A, B)}
        self.cursors = {p: self.responses[p][0]["event_cursor"] for p in (A, B)}
        self.saved = json.loads(json.dumps(probe.prepare(draw=True)))
        self.assertEqual(self.calls[-4:], [A, A, B, B])
        self.assertNotEqual(self.cursors[A], self.cursors[B])
        self.assertEqual((self.saved["draw_player"], self.saved["fixed_player"]), (A, B))

    def stage(self, *args, deep_first=False, **kwargs):
        self.responses = {p: draw.replies(p, *args, before=opening(p, deep_first), **kwargs) for p in (A, B)}

    def verify(self):
        probe.verify_draw(self.saved, fixed=False)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_both_placement_orders_and_all_first_prompt_families(self):
        for deep in (False, True):
            self.prepare(deep)
            for kind, key in ((WHEN, "behind-enemy-lines"), (WHEN, "a-grievous-blow"), (WHEN, "bring-it-down"),
                              (WHEN, "forward-position"), (GUARD, "burden-of-trust"), (BEACON, "beacon"),
                              (TEMPT, "a-tempting-target"), (ORDERS, "no-prisoners")):
                for shuffle in (False, True):
                    with self.subTest(deep=deep, key=key, shuffle=shuffle):
                        self.stage(kind, key, deep_first=deep, shuffle=shuffle)
                        lengths = [len(self.responses[p][2]["events"]) for p in (A, B)]
                        self.assertEqual(lengths, [3 + int(shuffle), 3 if kind in (TEMPT, ORDERS) else 2])
                        self.verify()

    def test_only_the_unanswered_opening_draw_can_start_a_receipt(self):
        for player in (A, B):
            meta, data, _ = self.responses[player]
            view = data["projection"]
            pending = view["pending_decision"]
            for obj, change in ((meta, dict(server_contract_version="49.4.0")), (meta, dict(engine_build_id="other")),
                    (view, dict(active_player_id=B)), (view["mission_setup"], dict(attacker_player_id=B)),
                    (view["primary_rules_unit_turn_start_snapshots"][0], dict(active_player_id=B)),
                    (view["public_command_point_ledgers"][1]["transactions"][0], dict(source_id="wrong-turn")),
                    (view["public_secondary_mission_choices"][0], dict(mode="fixed")),
                    (view["public_secondary_mission_card_states"][1], dict(player_id=A)),
                    (pending, dict(actor_id=B)), (pending["payload"], dict(draw_count=1)),
                    (pending["interaction"]["constraints"], dict(maximum_selections=2)),
                    (pending["options"][0], dict(option_id="skip"))):
                with self.subTest(player=player, change=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                    probe.prepare(draw=True)
        self.stage()
        with self.assertRaises(SystemExit):
            probe.prepare(draw=True)
        self.responses = {p: draw.skip.replies(p) for p in (A, B)}
        with self.assertRaises(SystemExit):
            probe.prepare(draw=True)

    def test_receipts_are_specific_to_the_player_and_stop(self):
        self.calls.clear()
        with self.assertRaises(SystemExit):
            probe.verify_draw(self.saved)
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 4)
        for wrong in (dict(draw_player=B), dict(fixed_player=A), dict(draw_player=B, fixed_player=A),
                      dict(baseline={A: self.saved["baseline"][B], B: self.saved["baseline"][A]})):
            with self.assertRaises(SystemExit):
                probe.verify_draw(dict(self.saved, **wrong), fixed=False)
        self.assertEqual(self.calls, [])

    def test_each_record_and_card_must_bind_to_that_viewers_draw(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            _, data, delta = self.responses[viewer]
            record, effect = [event["payload"] for event in delta["events"][:2]]
            foreign = self.responses[other][2]["events"][0]["payload"]
            cards = data["projection"]["public_secondary_mission_card_states"]
            for obj, change in ((record["request"], dict(request_id=foreign["request"]["request_id"])),
                    (record["result"], dict(actor_id=B)), (record["result"], dict(selected_option_id="pass")),
                    (record["result"]["payload"], dict(draw_count=True)), (effect, dict(player_id=B)),
                    (effect["secondary_mission_card_states"][0], dict(source_result_id=foreign["result"]["result_id"])),
                    (cards[0], dict(player_id=B)), (cards[1], dict(source_result_id=foreign["result"]["result_id"])),
                    (cards[2], dict(mode="tactical")), (cards[3], dict(status="discarded"))):
                with self.subTest(viewer=viewer, change=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify()
            cards[:] = cards[2:] + cards[:2]
            with self.assertRaises(SystemExit):
                self.verify()
            cards[:] = cards[2:] + cards[:2]

    def test_unchanged_board_turn_and_points_with_fresh_player_deltas(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            _, data, delta = self.responses[viewer]
            view = data["projection"]
            models = view["battlefield_view"]["authoritative"]["models_by_id"]
            for obj, change in ((delta, dict(supplied_cursor=self.cursors[other])), (delta, dict(has_more=True)),
                    (delta, dict(resync_required=True)), (view, dict(active_player_id=B)),
                    (view["public_command_point_ledgers"][0], dict(command_points=2)),
                    (view["public_command_point_ledgers"][1]["transactions"][0], dict(amount=2)),
                    (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                    (view["primary_rules_unit_turn_start_snapshots"][0], dict(snapshot_id="replaced")),
                    (models[prior.UNITS[probe.VEHICLE][0]], dict(state="placed"))):
                with self.subTest(viewer=viewer, change=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify()
        self.stage(deep_first=True)
        with self.assertRaises(SystemExit):
            self.verify()

    def test_only_a_can_see_a_private_request_and_mandatory_shuffle(self):
        self.stage(shuffle=True)
        meta, data, delta = self.responses[B]
        view = data["projection"]
        pending = view["pending_decision"]
        owner = self.responses[A][1]["projection"]["pending_decision"]
        events = self.responses[A][2]["events"]
        for obj, change in ((pending, dict(actor_id=A)), (pending, dict(request_id=owner["request_id"])),
                (pending, dict(options=owner["options"])), (pending, dict(interaction=owner["interaction"])),
                (pending["payload"], dict(secondary_mission_id="beacon")), (meta["lifecycle_status"], dict(actor_id=A)),
                (view["battlefield_view"]["interaction"], dict(legal_candidate_refs=[{}])),
                (events[2]["payload"], dict(mandatory=False)), (events[2]["payload"], dict(active_player_id=B))):
            with self.subTest(change=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                self.verify()
        for event in events[2:]:
            delta["events"][2:] = [deepcopy(event)]
            draw.skip.finish(meta, data, delta)
            with self.assertRaises(SystemExit):
                self.verify()

    def test_choice_priority_and_private_automatic_resolution(self):
        self.stage(WHEN, "behind-enemy-lines", "defend-stronghold")
        self.verify()
        self.stage(WHEN, "cleanse", "plunder")
        self.verify()
        self.stage(WHEN, "plunder", "cleanse", shuffle=True, resolved=True)
        self.verify()
        a, b = [self.responses[p][1]["projection"]["public_secondary_mission_card_states"][0] for p in (A, B)]
        b["selection_payload"] = a["selection_payload"]
        with self.assertRaises(SystemExit):
            self.verify()
        for kind, key, other in ((ORDERS, "outflank", "defend-stronghold"), (BEACON, "beacon", "a-tempting-target"),
                                 (TEMPT, "a-tempting-target", "bring-it-down"), (ORDERS, "outflank", "beacon")):
            self.stage(kind, key, other)
            with self.subTest(kind=kind, other=other), self.assertRaises(SystemExit):
                self.verify()

    def test_auto_keep_must_match_draw_order_and_reported_replacement(self):
        for key, other, shuffle, resolved in (("behind-enemy-lines", "cleanse", False, False),
                                             ("forward-position", "cleanse", False, True),
                                             ("forward-position", "plunder", False, False),
                                             ("a-grievous-blow", "cleanse", True, True)):
            with self.subTest(key=key, other=other, shuffle=shuffle):
                self.stage(WHEN, key, other, shuffle=shuffle, resolved=resolved)
                self.verify()
                self.stage(WHEN, key, other, shuffle=shuffle, resolved=not resolved)
                with self.assertRaises(SystemExit):
                    self.verify()
        self.stage(WHEN, "plunder", "cleanse", resolved=True)
        with self.assertRaises(SystemExit):
            self.verify()
        self.stage(WHEN, "cleanse", "plunder", shuffle=True)
        self.verify()

    def test_beacon_and_guard_offer_both_deployed_units_only(self):
        for kind, key in ((BEACON, "beacon"), (GUARD, "burden-of-trust")):
            self.stage(kind, key)
            _, data, delta = self.responses[A]
            view = data["projection"]
            pending = view["pending_decision"]
            self.assertEqual([o["payload"]["unit_instance_id"] for o in pending["options"][:2]],
                             [probe.DEEP, probe.SCOUT[A]])
            for obj in (pending, delta["events"][-1]["payload"]):
                obj["options"][1]["payload"]["unit_instance_id"] = probe.VEHICLE
            with self.assertRaises(SystemExit):
                self.verify()
        self.stage()
        view = self.responses[A][1]["projection"]
        view["battlefield_view"]["interaction"]["legal_candidate_refs"].pop()
        with self.assertRaises(SystemExit):
            self.verify()

    def test_reject_swapped_units_even_with_matching_candidates_and_history(self):
        for kind, key in ((BEACON, "beacon"), (GUARD, "burden-of-trust")):
            self.stage(kind, key)
            _, data, delta = self.responses[A]
            view = data["projection"]
            pending = view["pending_decision"]
            candidates = pending["interaction"]["constraints"]["candidate_option_ids"]
            for rows in (pending["options"], delta["events"][-1]["payload"]["options"], candidates):
                rows[0], rows[1] = rows[1], rows[0]
            if kind == BEACON:
                view["battlefield_view"]["interaction"]["legal_candidate_refs"].reverse()
            with self.subTest(kind=kind), self.assertRaises(SystemExit):
                self.verify()

    def test_b_chooses_tempting_target_and_a_owns_new_orders(self):
        for viewer in (A, B):
            for kind, key in ((TEMPT, "a-tempting-target"), (ORDERS, "outflank")):
                self.stage(kind, key, "no-prisoners")
                meta, data, delta = self.responses[viewer]
                pending = data["projection"]["pending_decision"]
                self.assertEqual(pending["actor_id"], B if kind == TEMPT else A)
                for row in (pending, delta["events"][-1]["payload"]):
                    if kind == TEMPT:
                        row["actor_id"] = meta["lifecycle_status"]["actor_id"] = A
                    else:
                        row["options"][1]["payload"]["target_binding"]["target_player_id"] = B
                with self.subTest(viewer=viewer, kind=kind), self.assertRaises(SystemExit):
                    self.verify()

    def test_no_missing_request_extra_answer_or_disagreement_between_players(self):
        for viewer in (A, B):
            for extra in (True, False):
                self.stage(TEMPT, "a-tempting-target")
                events = self.responses[viewer][2]["events"]
                if extra:
                    events.append(dict(events[0], event_id="view-event-" + "e" * 64))
                else:
                    events.pop()
                draw.skip.finish(*self.responses[viewer])
                with self.subTest(viewer=viewer, extra=extra), self.assertRaises(SystemExit):
                    self.verify()
        self.stage()
        self.responses[B] = draw.replies(B, other="assassination", before=opening(B))
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            self.verify()

    def test_cli_requires_a_new_receipt_and_reports_only_public_summary(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        path = root / ("p4rd495-" + "b" * 32 + ".json")
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        probe.run(["--prepare-draw", str(path)])
        saved = path.read_bytes()
        self.assertEqual(json.loads(saved), self.saved)
        for mode in ("--prepare-draw", "--verify-prebattle", "--verify-fixed-draw"):
            with self.assertRaises(SystemExit):
                probe.run([mode, str(path)])
        self.stage(shuffle=True)
        probe.run(["--verify-draw", str(path)])
        self.assertEqual(path.read_bytes(), saved)
        self.assertIn("one draw for A", output.getvalue())
        self.assertIn("1 CP and 0 VP each", output.getvalue())
        self.assertNotIn(SESSION, output.getvalue())
        for private in ("synthetic", "view-", "beacon", "outflank", "defend-stronghold", "selection_payload",
                        "transactions", "hidden-request", "shuffle", probe.DEEP):
            self.assertNotIn(private, output.getvalue() + saved.decode())


if __name__ == "__main__":
    unittest.main()
