"""Synthetic Standard 49.5.0 GETs from redeployment through five unanswered Scout groups."""

import io
import json
import marshal
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from functools import cache, lru_cache
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).resolve().parent
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_pair_scout_type495.py")))
full = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_full_order494.py")))
pair, first, probe, A, B = prior.pair, prior.first, prior.probe, prior.A, prior.B
UNITS = first.prior.UNITS
SCOUT, TARGET = probe.SCOUT[A], probe.SCOUT[B]
SCOUT_FIRST = "--verify-pair-declare-scout-first"
DEEP_FIRST = "--verify-pair-declare-deep-first"
START = {SCOUT: [(1, 43), (1, 44.8), (1, 46.6), (2.8, 43), (2.8, 44.8)],
         TARGET: [(1, 17), (1, 15.2), (1, 13.4), (2.8, 17), (2.8, 15.2)],
         first.DEEP: [(2, 50), (2, 51.8), (2, 53.6)]}
END = [(1, 37.2), (1, 39), (1, 40.8), (2.8, 39), (2.8, 40.8)]


def board(reply, moved=False):
    rows = reply[1]["projection"]["battlefield_view"]["authoritative"]["models_by_id"]
    for unit, points in START.items():
        for model, (x, y) in zip(UNITS[unit], END if moved and unit == SCOUT else points, strict=True):
            rows[model]["pose"]["position"].update(x_inches=float(x), y_inches=float(y))
    return reply


def direct_paths(events):
    records = prior.payloads(events, "decision_recorded")
    move, = [r for r in records if r["result"]["decision_type"] == "submit_movement_proposal"]
    effect = prior.payloads(events, "movement_activation_completed")[0]
    shifts = effect["transition_batch"]["displacements"]
    paths = []
    for i, model in enumerate(UNITS[SCOUT]):
        poses = [dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=0)) for x, y in (START[SCOUT][i], END[i])]
        path = dict(model_id=model, poses=poses)
        paths.append(path)
        for row in (effect["model_movements"][i], shifts[i]):
            row.update(start_pose=deepcopy(poses[0]), end_pose=deepcopy(poses[1]))
        shifts[i].update(path_witness=dict(model_paths=[deepcopy(path)]))
    for data in (move["result"]["payload"], effect):
        data.update(witness=dict(model_paths=deepcopy(paths)))


@cache
def group_template(viewer):
    # bind() below builds fresh containers before any per-game changes.
    views, history = full.five_groups(viewer)
    return views[3]["pending_proposal"], views[4]["pending_decision"], history[4]


def build_declaration(viewer, deep):
    # The direct move fixture lets the hold order vary independently of the layout.
    reply = board(prior.replies(viewer, deep=True, reverse=not deep), moved=True)
    meta, data, delta = reply
    view, events = data["projection"], delta["events"]
    direct_paths(events)
    source = events[-2]["payload"]
    del events[-2:]

    def alias(kind, i):
        return f"view-{kind}-{first.BASE[viewer] + 500 + i:064x}"

    # Retain the earlier five-rifle fixture's independent copy, candidate and
    # group permutations. Bind its public bearers to the new board and aliases.
    proposal, decision, declaration = group_template(viewer)
    names = {proposal["game_id"]: first.GAME, proposal["ruleset_descriptor_hash"]: first.prior.RULES,
             viewer + "-next": source["source_decision_request_id"],
             viewer + "-unit-result": source["source_decision_result_id"]}
    for kind, labels in (("request", ("declare", "target", "groups")), ("result", ("answer", "automatic")),
                         ("record", ("record-declaration", "record-target"))):
        names.update({viewer + "-" + name: alias(kind, i) for i, name in enumerate(labels)})
    names.update(zip(full.SCOUTS[A], [UNITS[SCOUT][i] for i in (1, 2, 0, 3, 4)], strict=True))
    names.update(zip(full.SCOUTS[B], UNITS[TARGET], strict=True))

    def bind(item):
        if isinstance(item, list):
            return [bind(x) for x in item]
        if isinstance(item, dict):
            return {key: bind(value) for key, value in item.items()}
        return names.get(item, item)

    pending, suffix = bind(decision), bind(declaration)
    record, accepted, target, auto, evidence, issued = [e["payload"] for e in suffix]
    request = record["request"]
    request["options"][0].update(label="Submit Parameterized Payload")
    for candidate in request["payload"]["proposal_request"]["target_candidates"]:
        candidate.update(message=None)
    for selection in (target, auto["request"]):
        selection["options"][0].update(label=TARGET)
    for selection in (issued, pending):
        selection["payload"]["group_ids"].reverse()
    notice = dict(prior.PHASE, unit_instance_id=SCOUT, request_id=request["request_id"],
                  available_weapon_count=5, target_candidate_count=5, selected_shooting_type="normal",
                  visibility_cache_key="visible", source_decision_request_id=source["source_decision_request_id"],
                  source_decision_result_id=source["source_decision_result_id"])
    for event in (dict(event_type="decision_requested", payload=deepcopy(request)),
                  dict(event_type="shooting_declaration_requested", payload=notice), *suffix):
        events.append(dict(event, event_id=alias("event", len(events))))
    view.update(pending_decision=pending)
    view["battlefield_view"]["interaction"].update(request_id=pending["request_id"],
        selected_or_acting_entity_ids=[TARGET], legal_candidate_refs=[])
    meta["lifecycle_status"].update(pending_request_id=pending["request_id"], decision_type="select_attack_weapon_group")
    return pair.skip.finish(*reply)


@lru_cache(maxsize=8)
def declaration_bytes(viewer, deep, _fixture):
    # Only the deterministic prefix, before any pool, roll or casualty choice.
    return marshal.dumps(build_declaration(viewer, deep))


def replies(viewer, deep=False):
    # Only decode bytes constructed above in this process. Each caller mutates
    # its own page, with tuples and references inside that page preserved.
    # Coherency scenarios patch the layout. Later shots can temporarily
    # advance the alias base in the very same fixture namespace.
    fixture = marshal.dumps((first.BASE, START, END, UNITS))
    return marshal.loads(declaration_bytes(viewer, deep, fixture))


class PairDeclare495(unittest.TestCase):
    get = pair.Pair495.get

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=first.SESSION))
        self.responses = {p: board(pair.replies(p)) for p in (A, B)}
        self.saved = probe.prepare(pair=True, in_range=True)
        self.stage()

    def stage(self, deep=False):
        self.responses = {p: replies(p, deep) for p in (A, B)}

    def verify(self, mode=SCOUT_FIRST):
        probe.verify_pair_declare(self.saved, mode)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_both_direct_moves_and_hold_orders_stop_before_groups(self):
        for deep, mode, other in ((False, SCOUT_FIRST, DEEP_FIRST), (True, DEEP_FIRST, SCOUT_FIRST)):
            self.stage(deep)
            before = deepcopy((self.saved, self.responses))
            self.verify(mode)
            self.assertEqual(before, (self.saved, self.responses))
            self.assertEqual([len(reply[2]["events"]) for reply in self.responses.values()], [91, 90])
            for _, _, delta in self.responses.values():
                self.assertEqual(len(prior.payloads(delta["events"], "decision_recorded")), 16)
            with self.assertRaisesRegex(SystemExit, "Movement order"):
                self.verify(other)
            for viewer, page in self.responses.items():
                with self.subTest(viewer=viewer, deep=deep):
                    fresh = build_declaration(viewer, deep)
                    self.assertEqual(page, fresh)
                    page[1]["projection"]["pending_decision"]["options"].clear()
                    page[2]["events"][-1]["payload"].clear()
                    self.assertNotEqual(page, fresh)
                    self.assertEqual(replies(viewer, deep), fresh)
        original = replies(A)
        for data, key, value in ((first.BASE, A, first.BASE[A] + 2000),
                                 (START, TARGET, START[TARGET][::-1])):
            with self.subTest(input=key), patch.dict(data, {key: value}):
                changed = replies(A)
                self.assertNotEqual(changed, original)
                self.assertEqual(changed, build_declaration(A, False))
            self.assertEqual(replies(A), original)
            self.assertEqual(replies(A), build_declaration(A, False))

    def test_optional_movement_checkpoint_requires_five_direct_paths_and_no_followup(self):
        saved = deepcopy(self.saved)
        with self.assertRaises(SystemExit):
            probe.verify_pair_range_move(self.saved)
        self.responses = {p: board(prior.normal.moved.normal.replies(p, True), moved=True) for p in (A, B)}
        for _, _, delta in self.responses.values():
            direct_paths(delta["events"])
        probe.verify_pair_range_move(self.saved)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])
        for viewer, (_, data, delta) in self.responses.items():
            rows = data["projection"]["battlefield_view"]["authoritative"]["models_by_id"]
            records = prior.payloads(delta["events"], "decision_recorded")
            paths = records[-1]["result"]["payload"]["witness"]["model_paths"]
            for row, change in ((paths[0], dict(poses=[*paths[0]["poses"], paths[0]["poses"][0]])),
                                (paths[4]["poses"][1]["position"], dict(y=39)),
                                (rows[UNITS[SCOUT][0]]["pose"]["position"], dict(y_inches=37)),
                                (rows[UNITS[TARGET][0]]["pose"]["position"], dict(x_inches=2)),
                                (data["projection"]["pending_decision"], dict(actor_id=B))):
                with self.subTest(viewer=viewer, edit=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    probe.verify_pair_range_move(self.saved)
        self.stage()
        self.verify()
        self.assertEqual(saved, self.saved)

    def test_setup_requires_range_board_both_fixed_and_own_receipt(self):
        self.calls.clear()
        with self.assertRaisesRegex(SystemExit, "invalid receipt"):
            probe.verify_pair_scout_type(self.saved, prior.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "invalid receipt"):
            probe.verify(self.saved, 6, pair_stop=prior.normal.moved.normal.DEEP_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        with self.assertRaisesRegex(SystemExit, "wrong Scout declaration mode"):
            self.verify(prior.SCOUT_FIRST)
        self.assertFalse(self.calls)
        self.responses = {p: pair.replies(p) for p in (A, B)}
        with self.assertRaisesRegex(SystemExit, "range position"):
            probe.prepare(pair=True, in_range=True)
        self.responses = {p: board(pair.replies(p)) for p in (A, B)}
        with self.assertRaises(SystemExit):
            probe.prepare(pair=True)
        for viewer, (_, data, _) in self.responses.items():
            view = data["projection"]
            rows = view["battlefield_view"]["authoritative"]["models_by_id"]
            for row, edit in ((rows[UNITS[TARGET][-1]]["pose"], dict(facing_degrees=0)),
                              (rows[UNITS[SCOUT][2]]["pose"]["position"], dict(y_inches=46.4)),
                              (rows[UNITS[first.DEEP][0]], dict(pose=None)),
                              (rows[UNITS[first.VEHICLE][0]], dict(state="placed")),
                              (view["public_secondary_mission_choices"][1], dict(mode="tactical")),
                              (view["public_secondary_mission_card_states"][0], dict(status="discarded"))):
                with self.subTest(viewer=viewer, edit=edit), patch.dict(row, edit), self.assertRaises(SystemExit):
                    probe.prepare(pair=True, in_range=True)

    def test_matching_request_and_record_must_bind_the_issued_unit_and_candidates(self):
        for viewer, other in ((A, B), (B, A)):
            events = self.responses[viewer][2]["events"]
            offer, notice, answer, accepted, target, auto, evidence, pending = [e["payload"] for e in events[-8:]]
            p = offer["payload"]["proposal_request"]
            weapon, candidate = p["available_weapons"][0], p["target_candidates"][0]
            sight = candidate["line_of_sight_witness"]
            for row, edit in (
                (offer, dict(actor_id=B)), (offer["options"][0], dict(option_id="other")),
                (offer["payload"], dict(request_context={})), (offer["payload"], dict(nested_interaction_requests=[{}])),
                (p, dict(ruleset_descriptor_hash="1" * 64)), (p, dict(selected_shooting_type="snap")),
                (p, dict(source_decision_request_id=events[-4]["payload"]["request_id"])),
                (p, dict(source_decision_result_id=events[-9]["payload"]["result_id"])),
                (p, dict(targetless_weapon_candidates=[{}])), (p, dict(firing_deck_value=2)),
                (p, dict(shooting_weapon_selection_limits=[{}])),
                (weapon, dict(weapon_instance_id=p["available_weapons"][1]["weapon_instance_id"])),
                (weapon, dict(model_instance_id=UNITS[TARGET][0])), (weapon, dict(wargear_id="other")),
                (weapon["weapon_profile"]["attack_profile"], dict(fixed_attacks=3)),
                (candidate, dict(is_legal=False)), (candidate, dict(shooting_types=["assault"])),
                (candidate, dict(observer_model_id=UNITS[first.DEEP][0])),
                (candidate, dict(target_unit_instance_id=SCOUT)), (candidate, dict(required_weapon_ability_selections=[{}])),
                (candidate, dict(visibility_cache_key="other")), (candidate, dict(target_in_range_model_ids=[])),
                (candidate["weapon_ability_selection_context"], dict(source_request_id=target["request_id"])),
                (sight, dict(unit_visible=False)), (sight, dict(los_cache_key="other")),
                (sight["model_records"][0], dict(model_visible=False)),
                (notice, dict(available_weapon_count=4)), (notice, dict(target_candidate_count=4)),
                (notice, dict(request_id=self.responses[other][2]["events"][-8]["payload"]["request_id"])),
            ):
                with self.subTest(viewer=viewer, edit=edit), patch.dict(row, edit), patch.dict(answer, request=offer):
                    with self.assertRaises(SystemExit):
                        self.verify()

    def test_issued_five_distinct_shots_acceptance_and_automatic_target_once(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            offer, notice, answer, accepted, target, auto, evidence, pending = [e["payload"] for e in events[-8:]]
            result = answer["result"]
            body = result["payload"]
            shots = body["declarations"]
            pools = accepted["attack_pools"]
            for row, edit in (
                (answer, dict(record_id=events[-10]["payload"]["record_id"])),
                (result, dict(actor_id=B)), (result, dict(request_id=target["request_id"])),
                (result, dict(selected_option_id="hold")), (body, dict(visibility_cache_key="old")),
                (body, dict(declarations=[])), (body, dict(declarations=[*shots[:-1], shots[0]])),
                (body, dict(source_decision_result_id=events[-9]["payload"]["result_id"])),
                (shots[3], dict(target_unit_instance_id=SCOUT)), (shots[4], dict(selected_weapon_ability_ids=["other"])),
                (shots[2], dict(attacker_model_instance_id=shots[0]["attacker_model_instance_id"])),
                (shots[1], dict(weapon_instance_id="foreign")), (shots[0], dict(shooting_type="assault")),
                (accepted, dict(attack_pools=pools[:-1])), (accepted, dict(phase_body_status="invalid")),
                (accepted["ranged_attack_history_record"], dict(request_id=auto["result"]["request_id"])),
                (accepted, dict(one_shot_weapon_use_records=[{}])), (pools[2], dict(attacks=1)),
                (pools[4], dict(weapon_instance_id=shots[1]["weapon_instance_id"])),
                (pools[0], dict(targeting_rule_ids=[])), (pools[1], dict(weapon_selection_context={})),
                (target, dict(actor_id=B)), (target, dict(options=target["options"] * 2)),
                (auto, dict(record_id=answer["record_id"])), (auto["result"], dict(selected_option_id="other")),
                (auto["result"], dict(result_id=result["result_id"])), (evidence, dict(decision_type="other")),
                (evidence, dict(request_id=pending["request_id"])),
            ):
                with self.subTest(viewer=viewer, edit=edit), patch.dict(row, edit), self.assertRaises(SystemExit):
                    self.verify()

    def test_group_ids_may_vary_but_each_issued_contribution_must_match_once(self):
        for viewer in (A, B):
            meta, data, delta = self.responses[viewer]
            view = data["projection"]
            pending = view["pending_decision"]
            issued = delta["events"][-1]
            ids, options = pending["payload"]["group_ids"], pending["options"]
            selection = options[0]["payload"]
            group = selection["gathered_group"]
            contribution, = group["contributions"]
            signature = group["signature"]
            for row, edit in (
                (pending["payload"], dict(group_ids=ids[:-1])), (pending["payload"], dict(group_ids=ids[:-1] + ids[:1])),
                (pending["payload"], dict(group_ids=dict.fromkeys(ids))),
                (options[0], dict(option_id=options[1]["option_id"])), (options[1], dict(label="other")),
                (selection, dict(target_unit_instance_id=SCOUT)), (selection, dict(sequence_id="other")),
                (group, dict(total_attacks=True)), (group, dict(group_id="other")), (group, dict(native_snapshots=[])),
                (group, dict(pool_indices=[False])), (group, dict(pool_indices=[5])), (group, dict(pool_indices=[])),
                (group, dict(pool_indices=[0, 2])), (group, dict(target_has_character=True)),
                (group, dict(contributions=[contribution] * 2)), (contribution, dict(weapon_instance_id="other")),
                (contribution, dict(attacks=1)), (contribution, dict(pool_index=4)),
                (signature, dict(shooting_type="snap")), (signature, dict(target_visible_model_ids=[])),
                (signature, dict(weapon_rule_tokens=[])), (signature, dict(attacker_model_instance_id=UNITS[TARGET][0])),
            ):
                with self.subTest(viewer=viewer, edit=edit), patch.dict(row, edit):
                    with patch.dict(issued, payload=probe.fresh.decision(pending)), self.assertRaises(SystemExit):
                        self.verify()
            # Copy a *valid* contribution and signature from another option,
            # retaining the new key. An index must still appear only once.
            duplicate = dict(options[1]["payload"]["gathered_group"], group_id=group["group_id"])
            with patch.dict(selection, gathered_group=duplicate), patch.dict(issued, payload=probe.fresh.decision(pending)):
                with self.assertRaisesRegex(SystemExit, "repeated rifle pool"):
                    self.verify()

    def test_declaration_order_binds_only_to_the_actor_inventory(self):
        for viewer in (B, A):
            events = self.responses[viewer][2]["events"]
            offer, _, record = [e["payload"] for e in events[-8:-5]]
            for request in (offer, record["request"]):
                request["payload"]["proposal_request"]["available_weapons"].reverse()
            if viewer == B:
                self.verify()
            else:
                with self.assertRaisesRegex(SystemExit, "issued order"):
                    self.verify()

    def test_consistent_foreign_evidence_still_has_to_describe_the_same_contribution(self):
        _, data, delta = self.responses[B]
        issued, notice, record, accepted, *rest = [e["payload"] for e in delta["events"][-8:]]
        # Change the cover rule at index 0 in every copy of B's evidence.
        # B's local record still joins correctly before the public comparison.
        pool = accepted["attack_pools"][0]
        for request in (issued, record["request"]):
            candidates = request["payload"]["proposal_request"]["target_candidates"]
            candidate, = [c for c in candidates if c["weapon_instance_id"] == pool["weapon_instance_id"]]
            candidate.update(targeting_rule_ids=[])
        pool.update(targeting_rule_ids=[])
        for request in (rest[-1], data["projection"]["pending_decision"]):
            groups = [o["payload"]["gathered_group"] for o in request["options"]]
            group, = [g for g in groups if g["pool_indices"] == [0]]
            group["signature"].update(targeting_rule_ids=[])
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            self.verify()

    def test_stale_cursors_wrong_board_points_or_pending_group_controls(self):
        for viewer, other in ((A, B), (B, A)):
            meta, data, delta = self.responses[viewer]
            view = data["projection"]
            rows = view["battlefield_view"]["authoritative"]["models_by_id"]
            pending = view["pending_decision"]
            interaction = pending["interaction"]
            prior_cursor = self.saved["baseline"][other]["cursor"]
            for row, edit in (
                (meta, dict(server_contract_version="49.4.0")), (meta["visibility"], dict(player_id=other)),
                (meta["lifecycle_status"], dict(actor_id=B)), (view, dict(viewer_player_id=other)),
                (view, dict(battle_round=2)), (view, dict(current_battle_phase="movement")),
                (view["public_command_point_ledgers"][1], dict(command_points=0)),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                (view["public_secondary_mission_card_states"][-1], dict(status="discarded")),
                (rows[UNITS[SCOUT][3]]["pose"]["position"], dict(y_inches=40.8)),
                (rows[UNITS[TARGET][1]], dict(state="destroyed")), (rows[UNITS[first.DEEP][0]], dict(extra=1)),
                (rows[UNITS[first.VEHICLE][0]], dict(pose={})), (view, dict(pending_proposal={})),
                (pending, dict(actor_id=B)), (pending, dict(is_parameterized=True)),
                (pending, dict(decision_type="use_stratagem")), (interaction, dict(selected_entity_ids=[SCOUT])),
                (interaction["constraints"], dict(candidate_option_ids=[])),
                (interaction["submission_variants"][0], dict(variant_id="shooting_declaration")),
                (view["battlefield_view"]["interaction"], dict(selected_or_acting_entity_ids=[])),
                (delta, dict(supplied_cursor=prior_cursor)), (delta, dict(has_more=True)),
                (delta, dict(resync_required=True)), (delta, dict(revision_retention_limit=127)),
                (delta["events"][-1]["payload"], dict(request_id=delta["events"][-4]["payload"]["request_id"])),
            ):
                with self.subTest(viewer=viewer, edit=edit), patch.dict(row, edit), self.assertRaises(SystemExit):
                    self.verify()

    def test_no_rejection_extra_automatic_group_dice_or_later_answer(self):
        for viewer in (A, B):
            for kind in ("movement_proposal_invalid", "shooting_without_attacks_completed", "decision_recorded",
                         "attack_sequence_auto_selection_recorded", "dice_rolled", "attack_sequence_step"):
                reply = self.responses[viewer] = replies(viewer)
                events = reply[2]["events"]
                at = -20 if kind == "movement_proposal_invalid" else -8 if kind.startswith("shooting") else len(events)
                events.insert(at, dict(event_type=kind, event_id="view-event-" + "f" * 64, payload={}))
                pair.skip.finish(*reply)
                with self.subTest(viewer=viewer, kind=kind), self.assertRaises(SystemExit):
                    self.verify()
            self.stage()

    def test_cli_keeps_receipt_and_report_private(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            self.responses = {p: board(pair.replies(p)) for p in (A, B)}
            receipt = root / ("p4rd495-" + ("d" if deep else "a") * 32 + ".json")
            probe.run(["--prepare-pair-range", str(receipt)])
            saved = receipt.read_bytes()
            self.assertEqual(json.loads(saved), self.saved)
            with self.assertRaisesRegex(SystemExit, "already exists"):
                probe.run(["--prepare-pair-range", str(receipt)])
            self.stage(deep)
            probe.run([mode, str(receipt)])
            self.responses[B][2]["events"][-2]["payload"].update(request_id="synthetic")
            with self.assertRaises(SystemExit) as error:
                probe.run([mode, str(receipt)])
            self.assertEqual(receipt.read_bytes(), saved)
        report = output.getvalue()
        self.assertEqual(report.count("five unanswered weapon groups"), 2)
        for order in ("vehicle then Deep Strike", "Deep Strike then vehicle"):
            self.assertIn(order, report)
        for private in (first.SESSION, "synthetic", "view-", SCOUT, TARGET, "copy-", "visibility_cache_key", str(root)):
            self.assertNotIn(private, report + str(error.exception))


if __name__ == "__main__":
    unittest.main()
