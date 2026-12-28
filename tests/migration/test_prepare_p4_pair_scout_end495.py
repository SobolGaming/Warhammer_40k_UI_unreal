"""Synthetic Standard 49.5.0 player histories through End Shooting after five rifles."""

import io
import json
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from functools import cache
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

last = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_scout_last495.py"))))
first, probe, A, B, loop = last.first, last.probe, last.A, last.B, last.loop
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-scout-end-scout-first", "--verify-pair-scout-end-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
UNIT, BRAVERY, CASUALTY = "select_movement_unit", "submit_stratagem_target_proposal", "select_coherency_casualty"
EVIDENCE = "primary_turn_start_evidence_recorded"
TARGET, MODELS = last.TARGET, loop.MODELS
finish = last.auto.finish


def volley(losses):
    return (last.LOSS,) * losses + (last.EMPTY,) * (5 - losses)


def bravery(viewer, alias):
    view = loop.declare.pair.replies(viewer, final=True)[1]["projection"]
    pending = view["pending_decision"]
    key = alias("request", 1)
    proposal = view["pending_proposal"]
    catalog = proposal["catalog_record"]
    catalog["record_id"] = alias("record", 1)
    rule = catalog["definition"]
    rule.update(stratagem_id="insane-bravery", name="Insane Bravery", category="epic_deed",
                source_id="gw-11e-core-stratagems:core:insane-bravery", handler_id="core:insane-bravery",
                when_descriptor="before a battle-shock test",
                target_descriptor="one unit from the player's army about to take the test",
                effect_descriptor="the battle-shock test is automatically passed",
                restrictions_descriptor="once per battle; No, as a unit's controlling player cannot target "
                                        "that unit with stratagems (01.07).")
    rule["restriction_policy"].update(once_per_battle=True)
    rule["timing"].update(phase="command", trigger_kind="start_phase")
    rule["target_spec"].update(target_policy_id="battle_shock_test_unit")
    proposal.update(request_id=key, context=dict(game_id=first.GAME, active_player_id=B, player_id=B,
                    battle_round=1, phase="command", trigger_kind="start_phase", timing_window_id=alias("window", 1)))
    pending.update(request_id=key, payload=dict(proposal_request=deepcopy(proposal), declinable=True))
    return pending, proposal


def casualty(view, alive, alias):
    cleanup = dict(cleanup_id=f"end-turn-cleanup:{first.GAME}:round-01:{A}", phase="fight")
    violation = dict(model_instance_id=alive[0], violation_code="unit_coherency_not_single_group",
                     related_model_instance_ids=alive[:1])
    result = dict(unit_instance_id=TARGET, status="broken", ruleset_descriptor_hash=probe.CLEANUP_POLICY_HASH,
                  model_instance_ids=alive, offending_model_instance_ids=alive[:1], violations=[violation],
                  coherency_policy=dict(policy_kind="neighbor_count", required_neighbors_small_unit=1,
                                        required_neighbors_large_unit=None, large_unit_model_count_threshold=None,
                                        max_horizontal_inches=2, max_vertical_inches=5,
                                        max_all_models_distance_inches=None, max_unit_span_inches=9))
    models = [dict(model_instance_id=m, model_profile_id="core-intercessor-like", starting_wounds=2,
                   wounds_remaining=view["model_display_by_id"][m]["wounds_remaining"]) for m in MODELS]
    owner = dict(player_id=B, unit_instance_id=TARGET, army_id="army-beta")
    placed = [dict(owner, model_instance_id=m, pose=dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=180)))
              for m, (x, y) in zip(MODELS, loop.declare.START[TARGET], strict=True) if m in alive]
    group = dict(cleanup, components=[TARGET], coherency=result, models=models,
                 placements=[dict(owner, model_placements=placed)])
    options = [dict(option_id=m, label=f"Remove {m}", payload=dict(model_instance_id=m)) for m in alive]
    pending = view["pending_decision"]
    pending.update(actor_id=B, decision_type=CASUALTY, request_id=alias("request", 1),
                   payload=dict(cleanup, rules_units=[group]), options=options)
    pending["interaction"]["constraints"].update(entity_kinds=["model"])
    return pending


@cache
def turn_template(viewer):
    # Start with the existing round's automatic boundaries, giving all its
    # aliases a fresh scope except for the Shooting request on the previous page.
    _, data, delta = loop.declare.prior.normal.replies(viewer, deep=True)
    history = delta["events"]
    head = next(i for i, e in enumerate(history) if e["event_type"] == "shooting_phase_completion_declared") - 1

    def reissue(value):
        if isinstance(value, dict):
            return {k: reissue(v) for k, v in value.items()}
        if isinstance(value, list):
            return [reissue(v) for v in value]
        if isinstance(value, str) and value.startswith("view-"):
            return f"{value[:-64]}{int(value[-64:], 16) + 300000:064x}"
        return value

    return reissue(history[head:]), data["projection"]


def suffix(viewer, pending):
    events, projection = loop.clone_history(turn_template(viewer))
    request = probe.fresh.decision(pending)
    record = events[0]["payload"]
    record.update(request=deepcopy(request))
    record["result"].update(request_id=request["request_id"], payload=deepcopy(pending["options"][-1]["payload"]))
    for event in events[1:3]:
        event["payload"].update(skipped_unit_ids=[first.DEEP])
    return events, projection


def empty_turn(events):
    # No activated units, Overwatch or skipped Shooting choices on B's empty turn.
    first_move = next(i for i, e in enumerate(events) if e["event_type"] == "decision_requested")
    completed = next(i for i, e in enumerate(events) if e["event_type"] == "move_units_completed")
    reaction = next(i for i, e in enumerate(events) if e["event_type"] == "reaction_window_opened")
    resolved = next(i for i, e in enumerate(events[reaction:], reaction) if e["event_type"] == "timing_window_resolved")
    shoot = next(i for i, e in enumerate(events[resolved:], resolved) if e["event_type"] == "decision_requested")
    done = next(i for i, e in enumerate(events[shoot:], shoot) if e["event_type"] == "shooting_phase_completed")
    events[done]["payload"].update(skipped_unit_ids=[], phase_body_status="shooting_phase_complete")
    return events[:first_move] + events[completed:reaction] + events[resolved:shoot] + events[done:]


@cache
def pages(viewer, deep, specs, broken=False):
    history = last.pages(viewer, deep, specs)
    meta, data, delta = deepcopy(history[-1])
    view = data["projection"]
    events, template = suffix(viewer, view["pending_decision"])
    alive = [m for m in MODELS if view["model_display_by_id"][m]["wounds_remaining"]]

    def alias(family, index):
        return f"view-{family}-{first.BASE[viewer] + 500000 + index:064x}"

    proposal = None
    if broken:
        end = next(i for i, e in enumerate(events) if e["event_type"] == "timing_window_opened"
                   and e["payload"]["timing_window"]["descriptor"]["trigger_kind"] == "end_turn")
        events = events[:end + 1]
        pending = casualty(view, alive, alias)
        phase, owner, number = "fight", A, 1
    else:
        at = next(i for i, e in enumerate(events) if e["event_type"] == "battle_shock_step_snapshot_created")
        inventory = events[at]["payload"]["battle_shock_candidate_inventory"]
        if not alive:
            inventory.clear()
            events = empty_turn(events)
            pending = template["pending_decision"]
            pending.update(events.pop()["payload"])
            phase, owner, number = "movement", A, 2
        elif len(alive) < 3:
            pending, proposal = bravery(viewer, alias)
            events = events[:at]
            phase, owner, number = "command", B, 1
        else:
            inventory[0]["below_half_strength_context"].update(current_model_count=len(alive),
                                                               is_below_starting_strength=len(alive) < 5)
            at = next(i for i, e in enumerate(events) if e["event_type"] == "decision_requested")
            pending = template["pending_decision"]
            pending.update(events[at]["payload"])
            pending["options"][0]["payload"]["model_instance_ids"] = alive
            events = events[:at]
            phase, owner, number = "movement", B, 1
    for event in events:
        body = event["payload"]
        if event["event_type"] == EVIDENCE:
            snapshot = body["primary_rules_unit_turn_start_snapshot"]
            key = f"round-{body['battle_round']:02d}:{body['active_player_id']}"
            snapshot.update(snapshot_id=f"primary-rules-unit-turn-start:{first.GAME}:{key}",
                            source_id=f"{first.GAME}:primary-rules-unit-turn-start:{key}")
            member, = [r for r in snapshot["rules_unit_memberships"] if r["rules_unit_instance_id"] == TARGET]
            member["component_memberships"][0].update(evaluated_model_instance_ids=alive)
            view["primary_rules_unit_turn_start_snapshots"].append(deepcopy(snapshot))
        elif event["event_type"] == "command_points_gained":
            ledger, = [r for r in view["public_command_point_ledgers"] if r["player_id"] == body["player_id"]]
            ledger["command_points"] += 1
            ledger["transactions"].append(deepcopy(body["transaction"]))
    key = pending["request_id"]
    ids = [o["option_id"] for o in pending["options"]]
    pending["interaction"]["constraints"].update(candidate_option_ids=ids)
    refs = [dict(reference_kind="decision_option", reference_id=i) for i in ids]
    view["battlefield_view"]["interaction"].update(request_id=key, legal_candidate_refs=refs)
    view.update(current_battle_phase=phase, active_player_id=owner, battle_round=number, pending_decision=pending,
                pending_proposal=proposal)
    meta["lifecycle_status"].update(pending_request_id=key, decision_type=pending["decision_type"],
                                    actor_id=pending["actor_id"])
    events.append(dict(event_type="decision_requested", event_id=alias("event", 2),
                       payload=deepcopy(probe.fresh.decision(pending))))
    delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=events)
    return [*history, finish(meta, data, delta)]


class PairScoutEnd495(unittest.TestCase):
    get = loop.PairScoutLoop495.get
    setUp = loop.PairScoutLoop495.setUp

    def stage(self, deep=False, specs=last.DEFAULT, *, broken=False):
        loop.stage_history(self, pages, deep, specs, broken)

    def advance(self):
        self.index += 1
        self.assertLessEqual(self.index, 6)
        self.assertEqual(self.calls, [A, A, A, B, B, B] * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_scout_end(self.saved, mode)
        self.assertEqual((self.index, self.calls), (6, [A, A, A, B, B, B] * 7))
        self.assertEqual(len(shots), 5)
        return stop

    def test_both_orders_stop_at_the_first_issued_decision(self):
        for deep, mode in ORDERS:
            for losses, broken, actor, owner, kind, phase, cp in (
                (0, False, B, B, UNIT, "movement", 2), (1, False, B, B, UNIT, "movement", 2),
                (2, False, B, B, UNIT, "movement", 2), (2, True, B, A, CASUALTY, "fight", 1),
                (3, False, B, B, BRAVERY, "command", 2), (3, True, B, A, CASUALTY, "fight", 1),
                (4, False, B, B, BRAVERY, "command", 2), (5, False, A, A, UNIT, "movement", 3),
            ):
                with self.subTest(deep=deep, losses=losses, broken=broken):
                    self.stage(deep, volley(losses), broken=broken)
                    before = loop.clone_history((self.saved, self.pages))
                    self.assertEqual(self.verify(mode), dict(actor=actor, owner=owner, kind=kind, phase=phase,
                                     battle_round=2 if cp == 3 else 1, cp=cp, survivors=5 - losses))
                    self.assertEqual((self.saved, self.pages), before)
                    for history in self.pages.values():
                        events = history[-1][2]["events"]
                        self.assertLessEqual(len(events), 128)
                        self.assertEqual([e["event_type"] for e in events if e["event_type"].startswith("decision_")],
                                         ["decision_recorded", "decision_requested"])
                        self.assertEqual(events[1]["payload"]["skipped_unit_ids"], [first.DEEP])

    def test_only_the_original_single_skip_can_end_shooting(self):
        self.stage()
        for viewer in (A, B):
            *_, fifth, end = self.pages[viewer]
            events = end[2]["events"]
            answer = events[0]["payload"]
            request, result = answer["request"], answer["result"]
            self.assertEqual(request, fifth[2]["events"][-1]["payload"])
            self.assertEqual(result["payload"], request["options"][-1]["payload"])
            for row, change in (
                (request, dict(actor_id=B)), (request, dict(request_id=events[-1]["payload"]["request_id"])),
                (result, dict(selected_option_id=first.DEEP)), (result, dict(actor_id=B)),
                (result, dict(request_id=fifth[2]["events"][0]["payload"]["request"]["request_id"])),
                (answer, dict(record_id=fifth[2]["events"][0]["payload"]["record_id"])),
                (result, dict(result_id=fifth[2]["events"][0]["payload"]["result"]["result_id"])),
                (result["payload"], dict(skipped_unit_ids=[])),
                (events[1]["payload"], dict(skipped_unit_ids=[first.DEEP, first.SCOUT])),
                (events[2]["payload"], dict(skipped_unit_ids=[first.SCOUT])),
                (events[3]["payload"], dict(phase="fight")),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_rejects_reuse_of_the_final_shooting_alias_or_any_extra_decision(self):
        self.stage()
        for viewer in (A, B):
            *_, fifth, (meta, data, delta) = self.pages[viewer]
            view, events = data["projection"], delta["events"]
            key = fifth[0]["lifecycle_status"]["pending_request_id"]
            with patch.dict(meta["lifecycle_status"], pending_request_id=key), \
                    patch.dict(view["pending_decision"], request_id=key), \
                    patch.dict(view["battlefield_view"]["interaction"], request_id=key), \
                    patch.dict(events[-1]["payload"], request_id=key), self.assertRaisesRegex(SystemExit, "repeated"):
                self.verify()
            for index in (1, len(events)):
                extra = deepcopy((meta, data, delta))
                extra[2]["events"].insert(index, dict(events[0], event_id="view-event-" + "a" * 64))
                with patch.dict(self.pages, {viewer: [*self.pages[viewer][:-1], finish(*extra)]}), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_retains_each_history_and_all_public_board_mission_and_point_checks(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            *_, fourth, fifth, (meta, data, delta) = self.pages[viewer]
            view, events = data["projection"], delta["events"]
            wounded, = [m for m in MODELS if view["model_display_by_id"][m]["wounds_remaining"] == 1]
            for row, change in (
                (meta["visibility"], dict(player_id=other)), (meta["lifecycle_status"], dict(actor_id=A)),
                (delta, dict(supplied_cursor=self.pages[other][-2][0]["event_cursor"])),
                (delta, dict(from_revision=delta["from_revision"] + 1)), (delta, dict(has_more=True)),
                (delta, dict(resync_required=True)), (data, dict(revision_retention_limit=99)),
                (view, dict(current_battle_phase="command")), (view, dict(active_player_id=A)),
                (view, dict(pending_proposal={})), (view, dict(public_stratagem_use_records=[{}])),
                (view["public_secondary_mission_card_states"][0], dict(status="discarded")),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                (view["public_command_point_ledgers"][1], dict(command_points=1)),
                (view["public_command_point_ledgers"][1]["transactions"][0], dict(amount=2)),
                (view["model_display_by_id"][wounded], dict(wounds_remaining=2)),
                (view["battlefield_view"]["authoritative"]["models_by_id"][wounded], dict(pose=None)),
                (events[0], dict(event_id=fifth[2]["events"][-1]["event_id"])),
                (events[-1], dict(sequence_number=events[0]["sequence_number"])),
                (events[-1]["payload"], dict(actor_id=A)),
                (view["battlefield_view"]["interaction"], dict(legal_candidate_refs=[])),
                (view["pending_decision"]["interaction"]["constraints"], dict(entity_kinds=["model"])),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()
            for field, name in (("event_cursor", "next_cursor"), ("projection_state_hash", "projection_state_hash")):
                retired = fourth[0][field]
                with patch.dict(meta, {field: retired}), patch.dict(data, {field: retired}), \
                        patch.dict(delta, {name: retired}), \
                        patch.dict(view, projection_state_hash=meta["projection_state_hash"]), \
                        self.assertRaisesRegex(SystemExit, "repeated or changed"):
                    self.verify()

    def test_b_movement_membership_matches_casualties_and_battle_shock_inventory(self):
        self.stage(specs=volley(2))
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][-1]
            view, events = data["projection"], delta["events"]
            option = view["pending_decision"]["options"][0]
            alive = option["payload"]["model_instance_ids"]
            self.assertEqual(len(alive), 3)
            shock, = [e["payload"] for e in events if e["event_type"] == "battle_shock_step_snapshot_created"]
            strength = shock["battle_shock_candidate_inventory"][0]["below_half_strength_context"]
            for change in (dict(current_model_count=5), dict(is_below_starting_strength=False),
                           dict(is_below_half_strength=True)):
                with patch.dict(strength, change), self.assertRaisesRegex(SystemExit, "Battle-shock"):
                    self.verify()
            with patch.dict(option["payload"], model_instance_ids=MODELS), \
                    patch.dict(events[-1]["payload"]["options"][0]["payload"], model_instance_ids=MODELS), \
                    self.assertRaisesRegex(SystemExit, "Movement offer"):
                self.verify()
            snapshot = view["primary_rules_unit_turn_start_snapshots"][-1]
            event, = [e["payload"]["primary_rules_unit_turn_start_snapshot"]
                      for e in events if e["event_type"] == EVIDENCE]

            def component(turn, unit):
                member, = [m for m in turn["rules_unit_memberships"] if m["rules_unit_instance_id"] == unit]
                return member["component_memberships"][0]

            for unit, change, message in (
                (TARGET, dict(evaluated_model_instance_ids=MODELS), "component evidence"),
                (first.DEEP, dict(logical_terrain_area_ids=[probe.LAYOUT + "-terrain-area-01"]), "stationary units"),
                (first.SCOUT, dict(logical_terrain_area_ids=[probe.LAYOUT + "-terrain-area-01"]), "players disagree"),
            ):
                with patch.dict(component(event, unit), change), patch.dict(component(snapshot, unit), change), \
                        self.assertRaisesRegex(SystemExit, message):
                    self.verify()

    def test_bravery_uses_the_direct_command_proposal_and_its_own_window(self):
        self.stage(specs=volley(3))
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][-1]
            view, events = data["projection"], delta["events"]
            pending = view["pending_decision"]["payload"]
            issued = events[-1]["payload"]["payload"]
            self.assertFalse(any(e["event_type"] == "battle_shock_step_snapshot_created" for e in events))
            old = next(e["payload"]["timing_window"]["window_id"] for e in events
                       if e["event_type"] == "timing_window_opened")
            for change in (dict(declinable=False), dict(reaction_window={})):
                with patch.dict(pending, change), patch.dict(issued, change), \
                        self.assertRaisesRegex(SystemExit, "Bravery"):
                    self.verify()
            for change, message in ((dict(phase="movement"), "Bravery"), (dict(player_id=A), "Bravery"),
                                    (dict(timing_window_id=old), "repeated")):
                with patch.dict(view["pending_proposal"]["context"], change), \
                        patch.dict(pending["proposal_request"]["context"], change), \
                        patch.dict(issued["proposal_request"]["context"], change), \
                        self.assertRaisesRegex(SystemExit, message):
                    self.verify()
            rule = view["pending_proposal"]["catalog_record"]["definition"]
            with patch.dict(rule, command_point_cost=0), self.assertRaisesRegex(SystemExit, "Bravery"):
                self.verify()

    def test_distinct_but_individually_valid_stops_disagree(self):
        self.stage(specs=volley(2))
        self.pages[B] = pages(B, False, volley(2), broken=True)
        with self.assertRaisesRegex(SystemExit, "players disagree after Scout End Shooting"):
            self.verify()

    def test_coherency_is_a_public_b_offer_during_an_unresolved_end_turn_window(self):
        self.stage(specs=volley(2), broken=True)
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][-1]
            view, events = data["projection"], delta["events"]
            pending = view["pending_decision"]
            group, = pending["payload"]["rules_units"]
            self.assertEqual(events[-2]["payload"]["timing_window"]["descriptor"]["trigger_kind"], "end_turn")
            for row, change in (
                (view, dict(active_player_id=B)), (pending, dict(actor_id=A)),
                (pending, dict(options=pending["options"][:-1])), (group, dict(components=[first.SCOUT])),
                (group, dict(cleanup_id="other")), (group["coherency"], dict(status="coherent")),
                (group["coherency"], dict(ruleset_descriptor_hash=first.prior.RULES)),
                (group["coherency"], dict(ruleset_descriptor_hash="f" * 64)),
                (group["coherency"], dict(model_instance_ids=MODELS)),
                (group["coherency"], dict(violations=[])), (group["models"][0], dict(wounds_remaining=1)),
                (group["placements"][0]["model_placements"][0]["pose"]["position"], dict(y=100)),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        patch.dict(events[-1]["payload"], deepcopy(probe.fresh.decision(pending))), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_wipeout_still_requires_both_turn_boundaries_and_empty_b_phases(self):
        self.stage(specs=volley(5))
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][-1]
            view, events = data["projection"], delta["events"]
            empty, = [e["payload"] for e in events if e["event_type"] == "move_units_completed"]
            sweep, = [e["payload"] for e in events if e["event_type"] == "shooting_phase_completed"
                      and e["payload"]["active_player_id"] == B]
            for row, change in (
                (view, dict(battle_round=1)), (view["pending_decision"], dict(actor_id=B)),
                (view["pending_decision"]["options"][-1]["payload"], dict(unit_location="battlefield")),
                (empty, dict(unarrived_reserve_count=1)), (sweep, dict(skipped_unit_ids=[TARGET])),
                (sweep, dict(phase_body_status="complete")),
            ):
                with patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()
            for kind in ("battle_shock_step_completed", "command_points_gained", EVIDENCE, "fight_phase_completed"):
                skipped = deepcopy(self.pages[viewer][-1])
                records = skipped[2]["events"]
                del records[next(i for i, e in enumerate(records) if e["event_type"] == kind)]
                with patch.dict(self.pages, {viewer: [*self.pages[viewer][:-1], finish(*skipped)]}), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_the_sixth_prompt_is_separate_from_the_fifth_rifle_stop(self):
        self.stage()
        with self.assertRaisesRegex(SystemExit, "End Shooting mode"):
            self.verify(last.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "last Scout rifle mode"):
            probe.verify_pair_scout_last(self.saved, SCOUT_FIRST)
        with patch("builtins.input", side_effect=lambda: self.advance() if self.index < 5 else "skip"), \
                redirect_stdout(io.StringIO()), self.assertRaisesRegex(SystemExit, "empty line"):
            probe.verify_pair_scout_end(self.saved, SCOUT_FIRST)
        self.assertEqual(self.index, 5)

    def test_cli_reports_the_actual_stop_without_viewer_identifiers(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        before = receipt.read_bytes()
        output = self.enterContext(redirect_stdout(io.StringIO()))
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, losses, broken, phrase in (
            (False, 1, False, "2 CP and 0 VP each"), (True, 3, False, "B's Insane Bravery offer in Command"),
            (False, 2, True, "B's coherency casualty choice"), (True, 5, False, "A's first round-two Movement choice"),
        ):
            self.stage(deep, volley(losses), broken=broken)
            probe.run([DEEP_FIRST if deep else SCOUT_FIRST, str(receipt)])
            self.assertIn(phrase, output.getvalue())
        self.stage()
        del self.pages[B][-1][2]["events"][-1]["payload"]["request_id"]
        with self.assertRaises(SystemExit) as error:
            probe.run([SCOUT_FIRST, str(receipt)])
        self.assertEqual(receipt.read_bytes(), before)
        report = output.getvalue()
        self.assertEqual(report.count("PASS - both histories"), 4)
        self.assertEqual(report.count("skipping only Deep Strike"), 4)
        for phrase in ("1 CP and 0 VP each", "3 CP and 0 VP each", "B's first Movement choice unanswered"):
            self.assertIn(phrase, report)
        for private in ("synthetic", "view-", first.SESSION, first.SCOUT, TARGET, str(root)):
            self.assertNotIn(private, report + str(error.exception))
