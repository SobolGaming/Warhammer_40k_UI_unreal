"""Synthetic 49.5.0 player GETs through B's first Scout damage allocation."""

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

saves = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_saves495.py"))))
prior, first, probe, A, B = saves.prior, saves.first, saves.probe, saves.A, saves.B
MISS, FAIL, WOUND, CRITICAL = saves.MISS, saves.FAIL, saves.WOUND, saves.CRITICAL
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-scout-allocate-scout-first", "--verify-pair-scout-allocate-deep-first"
TARGET, UNIT = prior.TARGET, prior.SCOUT
MODELS = prior.UNITS[TARGET]
STEP = "attack_sequence_step"


def prefix(viewer, deep, attacks, faces):
    # Critical hits and wounds produce a 126/125-event prefix before B acts.
    with patch.object(saves.wounds.hits, "HIT", saves.wounds.hits.CRITICAL):
        meta, data, delta = saves.replies(viewer, deep, attacks=attacks, saves=faces)
    data["revision_retention_limit"] = delta["revision_retention_limit"] = 128
    view = data["projection"]
    view["public_army_rosters"] = [dict(probe.CATALOG, player_id=p, army_id=army, unit_selections=[])
                                  for p, army in ((A, "army-alpha"), (B, "army-beta"))]
    view["unit_display_by_id"] = {}
    for unit, members in prior.UNITS.items():
        roster = view["public_army_rosters"][1 if unit == TARGET else 0]
        selection = dict(unit_selection_id=unit.split(":")[1], model_profile_selections=[
            dict(model_profile_id=members[0].split(":")[2], model_count=len(members))])
        roster["unit_selections"].append(selection)
        health = 12 if unit == probe.VEHICLE else 2
        view["unit_display_by_id"][unit] = dict(unit_instance_id=unit, model_instance_ids=members[:],
                                                visible_status="visible", owner_player_id=B if unit == TARGET else A)
        for model in members:
            view["model_display_by_id"][model] = dict(unit_instance_id=unit, model_instance_id=model,
                visible_status="visible", starting_wounds=health, wounds_remaining=health)
    if faces:
        # B's offer order can differ from A's and from the order of the
        # legal members and die representatives.
        pending = view["pending_decision"]
        order = (1, 3, 0, 4, 2) if viewer == B else (4, 3, 2, 1, 0)
        pending["options"] = [pending["options"][i] for i in order]
        ids = [MODELS[i] for i in order]
        pending["interaction"]["constraints"]["candidate_option_ids"] = ids
        view["battlefield_view"]["interaction"]["legal_candidate_refs"] = [
            dict(reference_kind="decision_option", reference_id=m) for m in ids]
        delta["events"][-1]["payload"] = deepcopy(probe.fresh.decision(pending))
    return meta, data, delta


def tail(viewer, page, deep, attacks, faces, passed, choice, *, damage_only=False):
    meta, data, delta = deepcopy(page)
    view = data["projection"]
    history = delta["events"]
    events = []
    delta.update(events=events, from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"])
    turn = dict(game_id=first.GAME, battle_round=1, active_player_id=A, phase="shooting")
    request = history[-1]["payload"]
    target = request["payload"]
    attack = target["attack_context"]
    group = target["allocation_group"]
    model = MODELS[choice if choice is not None else 2 if deep else 1]
    card = view["model_display_by_id"][model]
    piece = view["battlefield_view"]["authoritative"]["models_by_id"][model]

    def alias(family):
        return f"view-{family}-{first.BASE[viewer] + 1800 + len(events):064x}"

    def add(kind, payload):
        events.append(dict(event_type=kind, event_id=alias("event"), payload=deepcopy(payload)))
        return events[-1]["event_id"]

    result = dict(actor_id=B, request_id=request["request_id"], result_id=alias("result"),
                  decision_type=saves.ALLOCATE, selected_option_id=model,
                  payload=dict(submission_kind=saves.ALLOCATE, selected_model_id=model))
    add("decision_recorded", dict(request=request, result=result, record_id=alias("record")))
    indices = [i for i, item in enumerate(attacks) if item and item[1]]
    states = [e["payload"]["payload"]["stratagem_context"]["trigger_payload"]["dice_roll_state"]
              for e in history if e["event_type"] == "decision_requested"
              and e["payload"]["decision_type"] == "use_stratagem" and e["payload"]["actor_id"] == B]
    pending = view["pending_decision"]
    for n, (face, index, state) in enumerate(sorted(zip(faces, indices, states, strict=True))):
        if n and passed[0]:
            pending["payload"] = saves.allocation(history, state, index, MODELS[:])
            pending["payload"]["allocation_context"]["already_allocated_model_ids"] = MODELS[:]
            break
        wound, = [w for w in saves.wounds.steps(history, "wound") if w["attack_index"] == index]
        step = {key: wound[key] for key in ("pool_index", "sequence_id", "attack_context_id", "attack_index")}
        option = dict(save_kind="armour", target_number=4, characteristic_target_number=3, armor_penetration=-1,
                      cover_applied=False, cover_result=None, source_rule_ids=[])
        rule = "armour_save" if passed[n] else "unmodified_1" if face == 1 else "failed"
        throw = dict(save_kind="armour", target_number=3, roll_state=state, unmodified_roll=face,
                     final_roll=max(1, face - 1), successful=passed[n], resolution_rule=rule, option=option)
        detail = dict(throw, weapon_profile_id=attack["weapon_profile_id"], allocated_model_id=model,
                      allocation_group_id=group["group_id"], save_options=[option])
        add(STEP, dict(step, step="save", payload=detail))
        damage = dict(weapon_profile_id=attack["weapon_profile_id"], saving_throw=throw,
                      damage_application=None, feel_no_pain=None)
        if not passed[n]:
            before = card["wounds_remaining"]
            card["wounds_remaining"] -= 1
            damage["damage_application"] = dict(target_unit_instance_id=TARGET, model_instance_id=model,
                damage_kind="normal", requested_damage=1, wounds_lost=1, excess_damage_lost=0,
                starting_wounds_remaining=before, final_wounds_remaining=before - 1, destroyed=before == 1)
            damage["feel_no_pain"] = dict(source=None, requested_wounds=1, ignored_wounds=0, remaining_wounds=1, rolls=[])
        damage_id = add(STEP, dict(step, step="damage", payload=damage))
        if not card["wounds_remaining"]:
            x, y = prior.START[TARGET][MODELS.index(model)]
            placement = dict(army_id="army-beta", model_instance_id=model, player_id=B, unit_instance_id=TARGET,
                             pose=dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=180)))
            record = dict(model_instance_id=model, removal_kind="destroyed", source_phase="shooting", source_step="damage",
                          source_rule_id="core_rules_damage_allocation", source_event_id=damage_id, destination_id=None)
            origin = dict(destruction_source_kind="attack", attack_kind="ranged", attack_context_id=step["attack_context_id"],
                          source_weapon_profile=dict(profile_id=attack["weapon_profile_id"]))
            add("model_destroyed", dict(turn, sequence_id=step["sequence_id"], model_instance_id=model,
                attack_context_id=step["attack_context_id"], destroying_player_id=A, attacking_unit_instance_id=UNIT,
                source_rules_unit_instance_id=UNIT, source_model_instance_id=attack["attacker_model_instance_id"],
                destruction_provenance=origin,
                attacking_model_instance_id=attack["attacker_model_instance_id"], target_unit_instance_id=TARGET,
                rules_unit_instance_id=TARGET, damage_kind="normal", damage_event_id=damage_id, removal_record=record,
                transition_batch=dict(placements=[], removals=[record], displacements=[]),
                destroyed_model_rules_triggered=True, destroyed_model_placement=placement))
            piece.update(state="destroyed", pose=None)
            edge = dict(turn, owner_player_id=B, rules_unit_instance_id=TARGET, component_unit_instance_ids=[TARGET],
                        affected_component_unit_instance_ids=[TARGET], departed_component_unit_instance_ids=[],
                        removed_model_instance_ids=[model], removal_kind="destroyed",
                        departure_id="primary-battlefield-departure:" + probe.digest(model),
                        occurrence_id=alias("derived"), source_id="view-derived-" + probe.digest([viewer, model]))
            add("primary_battlefield_departure_recorded", dict(turn, primary_battlefield_departure_state=edge))
    else:
        if damage_only:
            # The rifle loop supplies its own completion and next request.
            # Avoid rebuilding the whole game to produce two discarded events.
            return meta, data, delta
        add("attack_sequence_models_attacked", dict(turn, sequence_id=attack["sequence_id"], attack_phase="shooting",
            attacking_unit_instance_id=UNIT, model_instance_ids=[attack["attacker_model_instance_id"]]))
        pending = saves.replies(viewer, deep, attacks=(MISS, MISS))[1]["projection"]["pending_decision"]
        view["battlefield_view"]["interaction"].update(selected_or_acting_entity_ids=[TARGET], legal_candidate_refs=[])
    view["pending_decision"] = pending
    pending["request_id"] = alias("request")
    add("decision_requested", probe.fresh.decision(pending))
    view["battlefield_view"]["interaction"].update(request_id=pending["request_id"])
    meta["lifecycle_status"].update(actor_id=pending["actor_id"], decision_type=pending["decision_type"],
                                    pending_request_id=pending["request_id"])
    return prior.pair.skip.finish(meta, data, delta)


class PairAllocate495(unittest.TestCase):
    setUp = saves.PairSaves495.setUp

    def stage(self, deep=False, attacks=(CRITICAL, CRITICAL), faces=(6, 2), passed=(False, True), choice=None):
        self.prefix = {p: prefix(p, deep, attacks, faces) for p in (A, B)}
        self.tail = {p: tail(p, self.prefix[p], deep, attacks, faces, passed, choice) for p in (A, B)} if faces else {}
        self.responses = self.prefix

    def get(self, viewer, path):
        if path.startswith(f"/sessions/{first.SESSION}/events?"):
            self.calls.append(viewer)
            previous = self.saved["baseline"][viewer]["cursor"] if self.responses is self.prefix else (
                self.prefix[viewer][0]["event_cursor"])
            self.assertEqual(path, f"/sessions/{first.SESSION}/events?cursor={previous}&limit=500")
            return self.responses[viewer][2]
        return saves.PairSaves495.get(self, viewer, path)

    def advance(self):
        self.assertIs(self.responses, self.prefix)
        self.assertTrue(self.tail)
        self.responses = self.tail
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.responses = self.prefix
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance) as entered, redirect_stdout(io.StringIO()):
            shot = probe.verify_pair_allocate(self.saved, mode)
        self.assertEqual(entered.call_count, int(bool(self.tail)))
        self.assertEqual(self.calls, [A, A, A, B, B, B] * (1 + entered.call_count))
        return shot

    def test_both_orders_every_boundary_and_attack_two_alone(self):
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            for attacks, faces, passed, resolved, pending, left in (
                ((MISS, MISS), (), (), [], None, None), ((FAIL, FAIL), (), (), [], None, None),
                ((WOUND, MISS), (6,), (True,), [1], None, 2), ((MISS, WOUND), (1,), (False,), [2], None, 1),
                ((FAIL, CRITICAL), (4,), (True,), [2], None, 2),
                ((CRITICAL, CRITICAL), (6, 5), (True,), [2], 1, 2),
                ((CRITICAL, CRITICAL), (5, 5), (True,), [1], 2, 2),
                ((CRITICAL, CRITICAL), (6, 2), (False, True), [2, 1], None, 1),
                ((CRITICAL, CRITICAL), (1, 1), (False, False), [1, 2], None, 0),
                ((CRITICAL, CRITICAL), (3, 2), (False, False), [2, 1], None, 0),
            ):
                with self.subTest(deep=deep, attacks=attacks, faces=faces):
                    self.stage(deep, attacks, faces, passed)
                    before = deepcopy((self.saved, self.prefix, self.tail))
                    shot = self.verify(mode)
                    self.assertEqual(before, (self.saved, self.prefix, self.tail))
                    self.assertEqual(shot["model"], MODELS[2 if deep else 1] if faces else None)
                    self.assertEqual([r[0] for r in shot["resolved"]], resolved)
                    self.assertEqual([r[1] for r in shot["resolved"]], list(passed))
                    self.assertEqual((shot["pending_attack"], shot["remaining"]), (pending, left))
                    if attacks == (CRITICAL, CRITICAL):
                        for viewer, count in ((A, 126), (B, 125)):
                            self.assertEqual(len(self.prefix[viewer][2]["events"]), count)
                            suffix = self.tail[viewer][2]["events"]
                            self.assertGreater(count + len(suffix), 128)
                            self.assertEqual(len(suffix), 4 if pending else 7 if left else 9)
                            self.assertEqual(sum(e["event_type"] == "decision_recorded" for e in suffix), 1)

    def test_same_range_receipt_and_separate_stop_before_choosing(self):
        probe.verify_pair_saves(self.saved, saves.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "allocation mode"):
            self.verify(saves.SCOUT_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        self.stage(choice=0)
        with self.assertRaisesRegex(SystemExit, "finite answer"):
            self.verify()
        # A sees the same physical answer despite a different offer order.
        self.stage()
        self.tail[A] = tail(A, self.prefix[A], False, (CRITICAL, CRITICAL), (6, 2), (False, True), 4)
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            self.verify()

    def reject(self, cases):
        for row, change in cases:
            with self.subTest(field=next(iter(change))), patch.dict(row, change), self.assertRaises(SystemExit):
                self.verify()

    def test_per_viewer_cursor_retention_alias_and_record_continuity(self):
        for viewer, other in ((A, B), (B, A)):
            _, _, start = self.prefix[viewer]
            _, data, delta = self.tail[viewer]
            events = delta["events"]
            record = events[0]["payload"]
            old = start["events"][-3]["payload"]
            answer = record["result"]
            self.reject((
                (start, dict(has_more=True)), (start, dict(resync_required=True)),
                (delta, dict(has_more=True)), (delta, dict(resync_required=True)),
                (delta, dict(supplied_cursor=self.prefix[other][0]["event_cursor"])),
                (delta, dict(from_revision=start["to_revision"] + 1)), (delta, dict(command_id="unexpected")),
                (delta, dict(projection_state_hash="f" * 64)), (data, dict(revision_retention_limit=129)),
                (events[0], dict(sequence_number=start["to_revision"])),
                (events[2], dict(event_id=start["events"][0]["event_id"])),
                (record, dict(record_id=old["record_id"])), (answer, dict(result_id=old["result"]["result_id"])),
                (record, dict(request=self.prefix[other][2]["events"][-1]["payload"])),
                (answer, dict(request_id=old["request"]["request_id"])), (answer, dict(actor_id=A)),
                (answer, dict(selected_option_id=MODELS[3])), (answer["payload"], dict(selected_model_id=MODELS[2])),
            ))
            for key, value in (("cursor", "event_cursor"), ("projection", "projection_state_hash")):
                previous = self.saved["baseline"][viewer][key]
                meta = self.tail[viewer][0]
                with patch.dict(meta, {value: previous}), patch.dict(data, {value: previous}), \
                        patch.dict(data["projection"], {value: previous}), self.assertRaisesRegex(
                            SystemExit, "repeated or changed player checkpoint"):
                    self.verify()

    def test_no_wound_still_checks_full_rosters_and_the_unanswered_groups(self):
        self.stage(attacks=(FAIL, MISS), faces=(), passed=())
        for viewer in (A, B):
            _, data, delta = self.prefix[viewer]
            view = data["projection"]
            selection = view["public_army_rosters"][1]["unit_selections"][0]
            self.reject((
                (selection["model_profile_selections"][0], dict(model_count=4)),
                (view["model_display_by_id"][MODELS[2]], dict(wounds_remaining=1)),
                (view["unit_display_by_id"][TARGET], dict(owner_player_id=A)),
                (delta["events"][-2]["payload"], dict(model_instance_ids=[])),
                (delta["events"][-1]["payload"], dict(options=[])),
            ))

    def test_second_save_uses_the_same_model_and_its_own_original_die(self):
        for viewer in (A, B):
            _, data, delta = self.tail[viewer]
            view = data["projection"]
            _, one, damage, two, saved, completed, _ = [e["payload"] for e in delta["events"]]
            detail = one["payload"]
            effect = damage["payload"]["damage_application"]
            self.reject((
                (one, dict(attack_index=0)), (one, dict(attack_context_id=two["attack_context_id"])),
                (detail, dict(allocated_model_id=MODELS[0])), (detail, dict(allocation_group_id="wrong")),
                (detail, dict(roll_state=two["payload"]["roll_state"])), (detail, dict(successful=0)),
                (detail, dict(option={})), (detail, dict(save_options=[])), (detail, dict(resolution_rule="armour_save")),
                (damage, dict(pool_index=-1)), (damage["payload"], dict(feel_no_pain=None)),
                (effect, dict(model_instance_id=MODELS[3])), (effect, dict(final_wounds_remaining=0)),
                (effect, dict(destroyed=True)), (effect, dict(requested_damage=True)),
                (two, dict(attack_index=1)), (two["payload"], dict(allocated_model_id=MODELS[2])),
                (two["payload"], dict(roll_state=detail["roll_state"])),
                (saved["payload"]["saving_throw"], dict(successful=False)),
                (saved["payload"], dict(damage_application=effect)), (completed, dict(model_instance_ids=[])),
                (view["model_display_by_id"][MODELS[1]], dict(wounds_remaining=2)),
                (view["model_display_by_id"][MODELS[2]], dict(wounds_remaining=1)),
            ))

    def test_casualty_placement_roster_and_damage_reference(self):
        self.stage(faces=(1, 2), passed=(False, False))
        for viewer in (A, B):
            _, data, delta = self.tail[viewer]
            view = data["projection"]
            rows = view["battlefield_view"]["authoritative"]["models_by_id"]
            removed = delta["events"][-4]["payload"]
            receipt = delta["events"][-3]["payload"]
            edge = receipt["primary_battlefield_departure_state"]
            self.assertEqual(sum(r["state"] == "placed" for r in rows.values()), 12)
            self.assertEqual(len(rows), 14)
            self.reject((
                (receipt, dict(active_player_id=B)), (edge, dict(owner_player_id=A)),
                (edge, dict(removed_model_instance_ids=[])), (edge, dict(departed_component_unit_instance_ids=[TARGET])),
                (edge, dict(occurrence_id=edge["source_id"])), (edge, dict(departure_id="missing")),
                (removed, dict(damage_event_id=delta["events"][2]["event_id"])),
                (removed, dict(attacking_model_instance_id=MODELS[3])), (removed, dict(active_player_id=B)),
                (removed["destruction_provenance"], dict(attack_context_id="other")),
                (removed, dict(model_instance_id=MODELS[2])), (removed["removal_record"], dict(source_event_id="wrong")),
                (removed["transition_batch"], dict(removals=[])),
                (removed["destroyed_model_placement"]["pose"]["position"], dict(x=2.8)),
                (rows[MODELS[1]], dict(state="removed")), (rows[MODELS[1]], dict(pose=rows[MODELS[4]]["pose"])),
                (rows[MODELS[4]], dict(pose=rows[MODELS[2]]["pose"])),
                (view["model_display_by_id"][MODELS[1]], dict(visible_status="hidden")),
                (view["model_display_by_id"][prior.UNITS[UNIT][1]], dict(wounds_remaining=1)),
                (view["unit_display_by_id"][TARGET], dict(model_instance_ids=MODELS[1:])),
                (view["public_army_rosters"][1], dict(unit_selections=[])),
                (view["public_command_point_ledgers"][1], dict(command_points=0)),
                (view, dict(public_stratagem_use_records=[{}])),
            ))
            pending = view["pending_decision"]
            for option in pending["options"]:
                signature = option["payload"]["gathered_group"]["signature"]
                self.assertIn(MODELS[1], signature["target_visible_model_ids"])
                ids = [m for m in signature["target_visible_model_ids"] if m != MODELS[1]]
                with patch.dict(signature, target_visible_model_ids=ids), patch.dict(
                        delta["events"][-1], payload=probe.fresh.decision(pending)), self.assertRaisesRegex(
                            SystemExit, "remaining Scout groups"):
                    self.verify()

    def test_pending_second_allocation_is_fresh_with_original_group_and_new_context(self):
        self.stage(faces=(6, 5), passed=(True,))
        for viewer in (A, B):
            meta, data, delta = self.tail[viewer]
            view = data["projection"]
            pending = view["pending_decision"]
            body = pending["payload"]
            old = self.prefix[viewer][2]["events"][-1]["payload"]
            for row, change in (
                (body["allocation_group"], dict(already_allocated_model_ids=MODELS[:])),
                (body["allocation_context"], dict(already_allocated_model_ids=[MODELS[1]])),
                (body, dict(save_die=old["payload"]["save_die"])), (body["attack_context"], dict(attack_index=1)),
                (body, dict(legal_model_ids=MODELS[:-1])), (pending["options"][1]["payload"], dict(selected_model_id=MODELS[2])),
                (pending["interaction"]["constraints"], dict(candidate_option_ids=[])),
                (view["battlefield_view"]["interaction"], dict(legal_candidate_refs=[])),
            ):
                with patch.dict(row, change), patch.dict(delta["events"][-1], payload=probe.fresh.decision(pending)), \
                        self.assertRaises(SystemExit):
                    self.verify()
            prior_id = old["request_id"]
            with patch.dict(pending, request_id=prior_id), patch.dict(meta["lifecycle_status"], pending_request_id=prior_id), \
                    patch.dict(view["battlefield_view"]["interaction"], request_id=prior_id), patch.dict(
                        delta["events"][-1], payload=probe.fresh.decision(pending)), self.assertRaisesRegex(
                            SystemExit, "repeated viewer alias"):
                self.verify()

    def test_no_extra_answer_replay_roll_or_early_completion(self):
        for faces, passed in (((6, 5), (True,)), ((2, 5), (False, True)), ((1, 2), (False, False))):
            self.stage(faces=faces, passed=passed)
            for viewer in (A, B):
                source = self.tail[viewer]
                for offset, kind in ((-2, None), (-1, "attack_sequence_models_attacked"), (1, "dice_rolled"),
                                     (3, "decision_requested"), (None, "decision_recorded")):
                    reply = self.tail[viewer] = deepcopy(source)
                    events = reply[2]["events"]
                    if kind is None:
                        del events[offset]
                    else:
                        events.insert(offset or len(events), dict(event_type=kind, event_id="view-event-" + "d" * 64,
                                                                 payload={}))
                    prior.pair.skip.finish(*reply)
                    with self.subTest(kind=kind, viewer=viewer, faces=faces), self.assertRaises(SystemExit):
                        self.verify()
                self.tail[viewer] = source

    def test_cli_public_stops_only_and_unmodified_receipt(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        before = receipt.read_bytes()
        output = self.enterContext(redirect_stdout(io.StringIO()))
        entered = self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, mode, attacks, faces, passed in (
            (False, SCOUT_FIRST, (FAIL, MISS), (), ()), (False, SCOUT_FIRST, (MISS, WOUND), (5,), (True,)),
            (True, DEEP_FIRST, (WOUND, WOUND), (6, 5), (True,)), (True, DEEP_FIRST, (WOUND, WOUND), (1, 2), (False, False)),
        ):
            self.stage(deep, attacks, faces, passed)
            probe.run([mode, str(receipt)])
            self.assertEqual(receipt.read_bytes(), before)
        self.assertEqual(entered.call_count, 3)
        self.stage()
        del self.tail[B][2]["events"][-1]["payload"]["request_id"]
        with self.assertRaises(SystemExit) as error:
            probe.run([SCOUT_FIRST, str(receipt)])
        report = output.getvalue()
        self.assertEqual(report.count("PASS - both histories"), 4)
        for text in ("No armour dice rolled", "first displayed Scout for attack 2", "last displayed Scout for attack 2",
                     "B's next five-model allocation for attack 1 unanswered", "Core destroyed that Scout",
                     "A's four remaining groups unanswered", "1 CP and 0 VP each"):
            self.assertIn(text, report)
        for private in ("synthetic", "view-", first.SESSION, TARGET, UNIT, str(root)):
            self.assertNotIn(private, report + str(error.exception))
