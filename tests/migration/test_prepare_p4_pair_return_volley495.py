"""Synthetic 49.5.0 two-view histories for all of B's return rifle groups."""

import io
import json
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from functools import cache
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

declared = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("return_fire495_fixtures.py"))))
first, end, probe = declared.first, declared.end, declared.probe
A, B, loop = declared.A, declared.B, declared.loop
round_two = declared.prior.prior
SHOOTER, SCOUTS, READS, MEMBERS = declared.SHOOTER, declared.SCOUTS, declared.READS, declared.MEMBERS
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-return-volley-scout-first", "--verify-pair-return-volley-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
GROUP, HIT, REPLACEMENT = declared.GROUP, declared.HIT, declared.REPLACEMENT
EMPTY, INJURY, LOSS, PASS, HANDOFF = loop.EMPTY, loop.INJURY, loop.LOSS, loop.PASS, loop.HANDOFF
DEFAULT = INJURY, HANDOFF, PASS, LOSS
DEPARTURE = end.last.DEPARTURE


def mirrored_rifle(template, issued, viewer, deep, catalog, revision):
    # Adapt the existing synthetic five-rifle history to B's declaration.
    # B's displayed order reverses each time and A sees the opposite order.
    old = template[0]["payload"]["result"]
    option = issued["options"][-1 if deep == (viewer == B) else 0]
    before, after = declared.contribution(old), declared.contribution(option)
    origin, sequence = old["payload"]["sequence_id"], issued["payload"]["sequence_id"]
    pool = after["pool_index"]
    paid, = [o for o in template[3]["payload"]["options"] if o["option_id"] != probe.DECLINE]
    names = {A: B, B: A, "army-beta": "army-alpha", origin: sequence,
             paid["payload"]["catalog_record"]["record_id"]: catalog,
             before["attacker_model_instance_id"]: after["attacker_model_instance_id"],
             before["weapon_instance_id"]: after["weapon_instance_id"]}
    shift = revision + 1 - template[0]["sequence_number"]

    def bind(value, field=None):
        if isinstance(value, list):
            return [bind(item) for item in value]
        if isinstance(value, dict):
            return {key: bind(item, key) for key, item in value.items()}
        if field == "sequence_number":
            return value + shift
        if field == "pool_index":
            return pool
        if value in names:
            return names[value]
        if isinstance(value, str):
            if value.startswith("view-"):
                return value[:-64] + probe.digest(["return", viewer, value])
            if field in ("state_hash", "legal_action_fingerprint"):
                return probe.digest(["return", viewer, value])
            value = value.replace(f"{origin}:pool-{before['pool_index'] + 1:03d}", f"{sequence}:pool-{pool + 1:03d}")
            if SHOOTER in value:
                return value.replace(SHOOTER, SCOUTS)
            return value.replace(SCOUTS, SHOOTER)
        return value

    events = bind(template)
    answer = events[0]["payload"]
    answer.update(request=deepcopy(issued))
    answer["result"].update(request_id=issued["request_id"], selected_option_id=option["option_id"],
                            payload=deepcopy(option["payload"]))
    return events


def update_cards(view, events):
    for event in events:
        body = event["payload"]
        if body.get("step") == "damage":
            damage = body["payload"]["damage_application"]
            if damage:
                card = view["model_display_by_id"][damage["model_instance_id"]]
                card["wounds_remaining"] = damage["final_wounds_remaining"]
        if event["event_type"] == "model_destroyed":
            model = view["battlefield_view"]["authoritative"]["models_by_id"][body["model_instance_id"]]
            pose = model["pose"]
            point = {axis: pose["position"][axis + "_inches"] for axis in "xyz"}
            facing = dict(degrees=pose["facing_degrees"])
            body["destroyed_model_placement"]["pose"] = dict(position=point, facing=facing)
            model.update(state="destroyed", pose=None)
        if event["event_type"] == DEPARTURE:
            edge = body["primary_battlefield_departure_state"]
            edge["departure_id"] = "primary-battlefield-departure:" + probe.digest(edge["removed_model_instance_ids"])


def wipeout(history, view, events, add):
    # The destroyed unit's source is B's turn-start snapshot, after A moved.
    edge = events[-1]["payload"]["primary_battlefield_departure_state"]
    edge["departed_component_unit_instance_ids"] = [SCOUTS]
    destroyed, = [e for e in events if e["event_type"] == "model_destroyed"]
    origin = destroyed["payload"]
    witness = dict(rules_unit_instance_id=SHOOTER, component_unit_instance_ids=[SHOOTER], objective_marker_witnesses=[])
    origin.update(source_rules_unit_objective_proximity_witness=witness)
    members = view["primary_rules_unit_turn_start_snapshots"][1]["rules_unit_memberships"]
    component, = next(r["component_memberships"] for r in members if r["rules_unit_instance_id"] == SCOUTS)
    ids = [e["payload"]["primary_battlefield_departure_state"]["departure_id"] for page in history[15:]
           for e in page[2]["events"] if e["event_type"] == DEPARTURE]
    source = {k: origin[k] for k in ("destroying_player_id", "attacking_unit_instance_id",
              "attacking_model_instance_id", "destruction_provenance", "source_rules_unit_instance_id",
              "source_model_instance_id")}
    turn = dict(game_id=first.GAME, active_player_id=B, battle_round=1, phase="shooting",
                source_model_destroyed_event_id=destroyed["event_id"])
    markers = [w["objective_marker_id"] for w in component["objective_marker_witnesses"]]
    info = dict(turn, destruction_id="primary-unit-destruction:" + "5" * 64,
                destroying_player_id=B, destroyed_player_id=A,
                source_id=edge["source_id"], destroyed_unit_instance_id=SCOUTS, destruction_attribution=source,
                source_rules_unit_objective_proximity_witness=witness, unattributed_cause=None, source_mutation_id=None,
                source_battlefield_departure_ids=sorted([*ids, edge["departure_id"]]),
                started_turn_terrain_feature_ids=component["logical_terrain_area_ids"],
                started_turn_objective_marker_ids=markers)
    add("primary_unit_destruction_recorded", dict(turn, primary_unit_destruction_state=info))


def coherency(view, pending, alive, alias):
    cleanup = dict(cleanup_id=f"end-turn-cleanup:{first.GAME}:round-01:{B}", phase="fight")
    violation = dict(model_instance_id=alive[0], violation_code="unit_coherency_not_single_group",
                     related_model_instance_ids=alive[:1])
    result = dict(unit_instance_id=SCOUTS, status="broken", ruleset_descriptor_hash=probe.CLEANUP_POLICY_HASH,
                  model_instance_ids=alive, offending_model_instance_ids=alive[:1], violations=[violation],
                  coherency_policy=dict(policy_kind="neighbor_count"))
    models = [dict(model_instance_id=m, model_profile_id="core-intercessor-like", starting_wounds=2,
                   wounds_remaining=view["model_display_by_id"][m]["wounds_remaining"]) for m in MEMBERS]
    owner = dict(player_id=A, unit_instance_id=SCOUTS, army_id="army-alpha")
    placed = [dict(owner, model_instance_id=m, pose=dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=0)))
              for m, (x, y) in zip(MEMBERS, probe.RANGE_END, strict=True) if m in alive]
    group = dict(cleanup, components=[SCOUTS], coherency=result, models=models,
                 placements=[dict(owner, model_placements=placed)])
    options = [dict(option_id=m, label=f"Remove {m}", payload=dict(model_instance_id=m)) for m in alive]
    pending.update(actor_id=A, decision_type=end.CASUALTY, request_id=alias("request", 3),
                   payload=dict(cleanup, rules_units=[group]), options=options)
    pending["interaction"]["constraints"].update(entity_kinds=["model"])
    return pending


def final_offer(view, events, viewer, deep, opening, alive, broken, alias):
    # Use the existing round-two page, dropping the explicit End Shooting
    # record and declaration. Only a complete, unskipped Shooting phase remains.
    _, data, delta = deepcopy(round_two.pages(viewer, deep, opening)[-1])
    tail = delta["events"][2:-1]
    tail[0]["payload"].update(skipped_unit_ids=[], phase_body_status="shooting_phase_complete")
    pending = data["projection"]["pending_decision"]
    if broken:
        before = next(i for i, e in enumerate(tail) if e["event_type"] == "timing_window_opened"
                      and e["payload"]["timing_window"]["descriptor"]["trigger_kind"] == "end_turn")
        events.extend(tail[:before + 1])
        view["current_battle_phase"] = "fight"
        return coherency(view, pending, alive, alias)
    evidence, = [e["payload"] for e in tail if e["event_type"] == end.EVIDENCE]
    snapshot = evidence["primary_rules_unit_turn_start_snapshot"]
    unit, = [u for u in snapshot["rules_unit_memberships"] if u["rules_unit_instance_id"] == SCOUTS]
    if len(alive) < 5:
        unit["component_memberships"][0].update(evaluated_model_instance_ids=alive, objective_marker_witnesses=[],
                                                logical_terrain_area_ids=[])
    view["primary_rules_unit_turn_start_snapshots"].append(deepcopy(snapshot))
    view.update(active_player_id=A, battle_round=2, current_battle_phase="movement",
                public_command_point_ledgers=data["projection"]["public_command_point_ledgers"])
    at = next(i for i, e in enumerate(tail) if e["event_type"] == "battle_shock_step_snapshot_created")
    if len(alive) in (1, 2):
        events.extend(tail[:at])
        pending, proposal = end.bravery(viewer, alias)
        proposal["context"].update(active_player_id=A, player_id=A, battle_round=2)
        proposal["actor_id"] = A
        pending.update(actor_id=A, payload=dict(proposal_request=deepcopy(proposal), declinable=True))
        view.update(pending_proposal=proposal, current_battle_phase="command")
    else:
        inventory = tail[at]["payload"]["battle_shock_candidate_inventory"]
        row, = [u for u in inventory if u["unit_instance_id"] == SCOUTS]
        choice, = [o for o in pending["options"] if o["option_id"] == SCOUTS]
        if alive:
            row["below_half_strength_context"].update(current_model_count=len(alive),
                                                       is_below_starting_strength=len(alive) < 5)
            choice["payload"]["model_instance_ids"] = alive
        else:
            inventory.remove(row)
            pending["options"].remove(choice)
        events.extend(tail)
    return pending


def checkpoint(page, pending):
    meta, data, delta = page
    view = data["projection"]
    ids = [o["option_id"] for o in pending["options"]]
    pending["interaction"]["constraints"]["candidate_option_ids"] = ids
    key, kind = pending["request_id"], pending["decision_type"]
    meta["lifecycle_status"].update(pending_request_id=key, decision_type=kind, actor_id=pending["actor_id"])
    refs = [] if kind in (GROUP, HIT, REPLACEMENT) else [dict(reference_kind="decision_option", reference_id=i)
                                                       for i in ids]
    view["pending_decision"] = pending
    view["battlefield_view"]["interaction"].update(request_id=key, legal_candidate_refs=refs,
                                                  selected_or_acting_entity_ids=[SCOUTS] if kind == GROUP else [])
    return end.finish(meta, data, delta)


@cache
def pages(viewer, deep, specs, opening, broken=False, replace=None, wrong_choice=None, *,
          eligible=None, selected=None, alternatives=None):
    # Start with the same verified declaration and independent viewer orders.
    if eligible is None:
        eligible = tuple(range(len(specs)))
    if alternatives is None:
        alternatives = deep
    history = declared.pages(viewer, deep, opening, eligible, alternatives=alternatives, selected=selected)
    seed = declared.group_page(history, viewer, deep)[1]["projection"]["pending_decision"]
    use, = [o for o in seed["options"] if o["option_id"] != probe.DECLINE]
    catalog = use["payload"]["catalog_record"]["record_id"]
    mirror = loop.pages(A if viewer == B else B, deep, specs, wrong_choice=wrong_choice)
    for number in range(1, len(specs) + 1):
        meta, data, delta = deepcopy(history[-1])
        view = data["projection"]
        pending = view["pending_decision"]
        final = number == len(specs)
        revision = delta["to_revision"]
        issued = probe.fresh.decision(pending)
        events = mirrored_rifle(mirror[number][2]["events"], issued, viewer, deep, catalog, revision + int(final))
        deferred = [events.pop()] if events[-1]["event_type"] == DEPARTURE else []
        events.pop()  # Replace the original fixture's next group.
        result = events[0]["payload"]["result"]

        def alias(family, i=0):
            return f"view-{family}-{first.BASE[viewer] + 900000 + 1000 * number + i:064x}"

        def add(kind, payload):
            events.append(dict(event_type=kind, event_id=alias("event", len(events)), payload=deepcopy(payload)))

        if number == 1 or final:
            # The first rifle has a separate selection checkpoint. For the
            # last, insert the automatic receipt and both hits into the
            # previous page before its unanswered first Command Re-roll.
            record, one, two, asked = events[:4]
            events = events[4:]
            offer = dict(deepcopy(seed), **deepcopy(asked["payload"]))
            if final:
                head = delta["events"]
                late = [head.pop()] if head[-1]["event_type"] == DEPARTURE else []
                evidence = {k: result[k] for k in ("request_id", "result_id", "decision_type", "selected_option_id")}
                auto = dict(event_type="attack_sequence_auto_selection_recorded", event_id=alias("event", 500),
                            payload=evidence)
                head.extend([record, auto, one, two, *late, asked])
                history[-1] = checkpoint((meta, data, delta), offer)
            else:
                delta.update(from_revision=revision, supplied_cursor=delta["next_cursor"],
                             events=[record, one, two, asked])
                history.append(checkpoint((meta, data, delta), offer))
            meta, data, delta = deepcopy(history[-1])
            view = data["projection"]
        update_cards(view, events + deferred)
        alive = [m for m in MEMBERS if view["model_display_by_id"][m]["wounds_remaining"]]
        if final:
            add("attack_sequence_completed", dict(sequence_id=result["payload"]["sequence_id"],
                                                 attacker_player_id=B, attacking_unit_instance_id=SHOOTER))
            events.extend(deferred)
            if not alive:
                wipeout(history, view, events, add)
            pending = final_offer(view, events, viewer, deep, opening, alive, broken, alias)
        else:
            used = result["selected_option_id"]
            pending = deepcopy(pending)
            pending.update(request_id=alias("request"), options=[o for o in reversed(pending["options"])
                                                                if o["option_id"] != used])
            pending["payload"]["group_ids"].remove(used)
            if replace and number == replace[0]:
                pool = declared.contribution(pending["options"][0 if viewer == B else -1])["pool_index"]
                pending = declared.replacement(history, pool, alias("request"), replace[1])
        add("decision_requested", probe.fresh.decision(pending))
        if not final:
            events.extend(deferred)
        delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=events)
        history.append(checkpoint((meta, data, delta), pending))
        if pending["decision_type"] == REPLACEMENT:
            break
    return history


class PairReturnVolley495(unittest.TestCase):
    setUp = declared.prior.PairReturn495.setUp
    get = declared.prior.PairReturn495.get

    def stage(self, deep=False, specs=DEFAULT, opening=None, **kwargs):
        if opening is None:
            opening = end.volley(0) if len(specs) == 5 else end.last.DEFAULT
        loop.stage_history(self, pages, deep, specs, opening, **kwargs)

    def advance(self):
        self.index += 1
        self.assertLess(self.index, len(self.pages[A]))
        self.assertEqual(self.calls, READS * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_return_volley(self.saved, mode)
        self.assertEqual(len(shots), 5)
        self.assertEqual((self.index, self.calls), (len(self.pages[A]) - 1, READS * len(self.pages[A])))
        return stop

    def test_compact_return_pools_and_automatic_final_group(self):
        # Cover compacted pools, both owner orders and the automatic transition
        # without replaying every count and casualty pattern in both orders.
        for deep, specs, eligible in (
            (False, (EMPTY, PASS), (0, 2)),
            (True, (LOSS, PASS, INJURY), (0, 2, 3)),
            (False, DEFAULT, (0, 1, 2, 3)),
            (True, (EMPTY,) * 5, tuple(range(5))),
        ):
            with self.subTest(deep=deep, count=len(specs)):
                self.stage(deep, specs, eligible=eligible)
                before = loop.clone_history((self.saved, self.pages))
                stop = self.verify(DEEP_FIRST if deep else SCOUT_FIRST)
                self.assertEqual(stop["scout_assignments"], len(eligible))
                self.assertEqual(stop["deep_assignments"], 2 if deep else 0)
                self.assertEqual((self.saved, self.pages), before)
                self.assertEqual((stop["kind"], stop["actor"], stop["owner"], stop["battle_round"], stop["cp"]),
                                 (end.UNIT, A, A, 2, 3))
                self.assertEqual(len(stop["volley"]), len(specs))
                self.assertEqual(self.index, 14 + len(specs))
                self.assertEqual(sorted(s["pool"] for s in stop["volley"]), list(range(len(specs))))
                self.assertEqual(stop["volley"][-2]["automatic"]["faces"], stop["volley"][-1]["faces"])

    def test_prior_wound_forces_loss_before_an_explicit_choice_then_order_restarts(self):
        for deep, mode in ORDERS:
            self.stage(deep)
            stop = self.verify(mode)
            first, next_group, third, fourth = [shot["allocations"] for shot in stop["volley"]]
            self.assertEqual([item["chosen"] for item in next_group], [False, True])
            self.assertEqual(next_group[0]["model"], first[0]["model"])
            self.assertEqual([item["remaining"] for item in next_group], [0, 2])
            self.assertEqual([item["outcome"][0] for item in next_group], [2, 1])
            self.assertEqual([item["chosen"] for item in third], [True, True])
            self.assertEqual(next_group[1]["model"], third[0]["model"])
            self.assertEqual([item["chosen"] for item in fourth], [True, False])
            self.assertEqual(stop["a_survivors"], 3)
            self.assertEqual(stop["survivors"], 4)
            for wrong in ((2, 0), (3, 0), (3, 1), (4, 0)):
                self.stage(deep, wrong_choice=wrong)
                with self.assertRaisesRegex(SystemExit, "unexpected finite answer"):
                    self.verify(mode)

    def test_insane_bravery_lone_survivor_and_wipeout(self):
        for deep, mode, specs, kind, alive in (
            (False, SCOUT_FIRST, (LOSS,) * 3, end.BRAVERY, 2),
            (True, DEEP_FIRST, (LOSS,) * 4 + (PASS,), end.BRAVERY, 1),
            (False, SCOUT_FIRST, (LOSS,) * 5, end.UNIT, 0),
        ):
            with self.subTest(deep=deep, alive=alive):
                self.stage(deep, specs)
                stop = self.verify(mode)
                self.assertEqual((stop["kind"], stop["actor"], stop["owner"], stop["cp"], stop["a_survivors"]),
                                 (kind, A, A, 3, alive))
                if len(specs) == 5:
                    last = stop["volley"][-1]["allocations"]
                    self.assertEqual([item["chosen"] for item in last], [False, False])
                    self.assertEqual(last[0]["model"], last[1]["model"])
                if not alive:
                    for viewer in (A, B):
                        pending = self.pages[viewer][-1][1]["projection"]["pending_decision"]
                        self.assertEqual([o["option_id"] for o in pending["options"]], [declared.DEEP, probe.VEHICLE])

    def test_broken_coherency_stops_in_b_fight(self):
        for deep, mode in ORDERS:
            self.stage(deep, (LOSS, LOSS, INJURY), broken=True)
            stop = self.verify(mode)
            self.assertEqual((stop["kind"], stop["actor"], stop["owner"], stop["phase"], stop["battle_round"],
                              stop["cp"], stop["a_survivors"]), (end.CASUALTY, A, B, "fight", 1, 2, 3))

    def test_replacement_interrupts_any_unfinished_volley_even_before_automatic_group(self):
        for deep, mode, number, alternative in (
            (False, SCOUT_FIRST, 1, False), (True, DEEP_FIRST, 2, True), (False, SCOUT_FIRST, 3, False)
        ):
            with self.subTest(deep=deep, number=number):
                specs = {1: (LOSS, EMPTY, EMPTY, EMPTY), 2: (INJURY, INJURY, EMPTY),
                         3: (INJURY, INJURY, LOSS, EMPTY)}[number]
                self.stage(deep, specs, replace=(number, alternative))
                stop = self.verify(mode)
                self.assertEqual((stop["kind"], stop["actor"], stop["cp"], stop["phase"], len(stop["volley"])),
                                 (REPLACEMENT, B, 2, "shooting", number))
                self.assertEqual(bool(stop["outcomes"]["replacement"]["alternative"]), alternative)
                self.assertNotIn("automatic", stop["outcomes"])
                self.assertEqual(self.index, 14 + number)

    def test_replacement_requires_a_new_casualty_from_the_current_rifle(self):
        # Distinguish a wound alone from a casualty on an earlier rifle.
        for deep, mode, number in ((False, SCOUT_FIRST, 1), (True, DEEP_FIRST, 3)):
            with self.subTest(number=number):
                self.stage(deep, DEFAULT, replace=(number, False))
                with self.assertRaisesRegex(SystemExit, "without a new casualty"):
                    self.verify(mode)

    def test_route_mismatch_stops_before_play(self):
        self.stage()
        with self.assertRaisesRegex(SystemExit, "wrong return volley mode"):
            self.verify(declared.prior.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        for page in range(12, 16):
            self.index = 0
            self.calls.clear()
            with self.subTest(page=page), redirect_stdout(io.StringIO()), self.assertRaisesRegex(SystemExit, "empty line"), \
                    patch("builtins.input", side_effect=lambda: self.advance() if self.index < page else "next"):
                probe.verify_pair_return_volley(self.saved, SCOUT_FIRST)
            self.assertEqual((self.index, self.calls), (page, READS * (page + 1)))

    def test_incomplete_return_offer_stops_before_confirmation(self):
        for eligible in ((), (0,), None):
            with self.subTest(eligible=eligible):
                self.pages = {v: declared.pages(v, False, end.last.DEFAULT, eligible) if eligible is not None
                              else declared.prior.pages(v, False, end.last.DEFAULT, empty=True) for v in (A, B)}
                with self.assertRaisesRegex(SystemExit, "P5-RETURN-VOLLEY495 incomplete"):
                    self.verify()
                self.assertEqual(self.index, 12)

    def reject(self, changes):
        for target, edit in changes:
            with self.subTest(edit=list(edit)), patch.dict(target, edit), self.assertRaises(SystemExit):
                self.verify()

    def test_current_b_order_and_original_pool_required_after_first_rifle(self):
        for deep, mode in ORDERS:
            self.stage(deep)
            self.assertEqual([s["pool"] for s in self.verify(mode)["volley"]],
                             [3, 0, 2, 1] if deep else [0, 3, 1, 2])
            for viewer in (A, B):
                _, data, delta = self.pages[viewer][15]
                pending = data["projection"]["pending_decision"]
                pending["options"].reverse()
                pending["interaction"]["constraints"]["candidate_option_ids"].reverse()
                issued = deepcopy(probe.fresh.decision(pending))
                delta["events"][-1]["payload"] = issued
                self.pages[viewer][16][2]["events"][0]["payload"]["request"] = deepcopy(issued)
                if viewer == A:
                    self.verify(mode)  # A's display order cannot change B's choice.
                else:
                    with self.assertRaisesRegex(SystemExit, "unexpected finite answer"):
                        self.verify(mode)
        self.stage()
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][16]
            pending = data["projection"]["pending_decision"]
            group = pending["options"][0]["payload"]["gathered_group"]
            with patch.dict(delta["events"][-1], payload=probe.fresh.decision(pending)):
                self.reject([(group, dict(pool_indices=[0])), (group, dict(target_unit_instance_id=declared.DEEP)),
                             (group["signature"], dict(target_visible_model_ids=[])),
                             (group["contributions"][0], dict(weapon_instance_id="stale"))])

    def test_replacement_cannot_return_to_a_previously_used_pool_or_change_the_plan(self):
        self.stage(replace=(2, False))
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][-1]
            key = data["projection"]["pending_decision"]["request_id"]
            stale = declared.replacement(self.pages[viewer], 0, key, False)
            with patch.dict(data["projection"], pending_decision=stale), \
                    patch.dict(delta["events"][-1], payload=probe.fresh.decision(stale)), \
                    self.assertRaisesRegex(SystemExit, "replacement pool"):
                self.verify()
        self.stage(specs=(INJURY, INJURY, LOSS, EMPTY), replace=(3, True))
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][-1]
            pending = data["projection"]["pending_decision"]
            plan = pending["payload"]["options"][0]["selection_payload"]
            pool = plan["replacement_pools"][0]["attack_pool"]
            with patch.dict(delta["events"][-1], payload=probe.fresh.decision(pending)):
                self.reject([(pool, dict(weapon_instance_id="other")), (plan, dict(forgone_pool_indices=[1])),
                             (pool, dict(target_visible_model_ids=MEMBERS))])

    def test_free_rolls_for_correct_actors_only_and_original_automatic_hit_scope(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            events = self.pages[viewer][16][2]["events"]
            answers = [e["payload"] for e in events if e["event_type"] == "decision_recorded"
                       and e["payload"]["result"]["decision_type"] == HIT]
            self.assertEqual([e["result"]["actor_id"] for e in answers], [B, B, B, B, A, A])
            previous = self.pages[viewer][15][2]["events"][0]["payload"]["result"]
            for answer in answers:
                paid, = [o for o in answer["request"]["options"] if o["option_id"] != probe.DECLINE]
                self.reject([(answer["result"], dict(selected_option_id=paid["option_id"], payload=paid["payload"]))])
            auto = self.pages[viewer][-2][2]["events"]
            one, two, asked = auto[-3:]
            record = self.pages[viewer][-1][2]["events"][0]["payload"]
            foreign = self.pages[other][-2][2]["events"][-1]["payload"]
            self.reject([(answers[0]["result"], dict(result_id=previous["result_id"])),
                         (answers[4]["result"], dict(actor_id=B)), (auto[-4]["payload"], dict(request_id="other")),
                         (one["payload"]["spec"], dict(actor_id=A)),
                         (two["payload"], dict(roll_id=one["payload"]["roll_id"])),
                         (asked["payload"]["payload"]["opportunity_window"], dict(anchor_event_ids=[two["event_id"]])),
                         (record, dict(request=foreign))])

    def test_injury_removal_ledger_and_surviving_movement_membership_are_bound(self):
        self.stage()
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][-1]
            view = data["projection"]
            cards = view["model_display_by_id"]
            models = view["battlefield_view"]["authoritative"]["models_by_id"]
            removed = [m for m in MEMBERS if cards[m]["wounds_remaining"] == 0]
            injured, = [m for m in end.MODELS if cards[m]["wounds_remaining"] == 1]
            reserve, = [m for m in models if models[m]["state"] == "reserves"]
            inventory, = [e["payload"]["battle_shock_candidate_inventory"] for e in delta["events"]
                          if e["event_type"] == "battle_shock_step_snapshot_created"]
            scout, = [r for r in inventory if r["unit_instance_id"] == SCOUTS]
            movement = view["pending_decision"]
            choice, = [o for o in movement["options"] if o["option_id"] == SCOUTS]
            evidence, = [e["payload"] for e in delta["events"] if e["event_type"] == end.EVIDENCE]
            snapshot = evidence["primary_rules_unit_turn_start_snapshot"]
            member, = [u for u in snapshot["rules_unit_memberships"] if u["rules_unit_instance_id"] == SCOUTS]
            with patch.dict(delta["events"][-1], payload=probe.fresh.decision(movement)):
                self.reject([(cards[removed[0]], dict(wounds_remaining=2)), (cards[injured], dict(wounds_remaining=2)),
                             (models[injured]["pose"]["position"], dict(x_inches=99)),
                             (models[reserve], dict(state="placed")),
                             (choice["payload"], dict(model_instance_ids=MEMBERS)),
                             (scout["below_half_strength_context"], dict(current_model_count=5)),
                             (view["public_command_point_ledgers"][0], dict(command_points=2)),
                             (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                             (view["public_secondary_mission_card_states"][0], dict(status="inactive"))])
            with patch.dict(member["component_memberships"][0], evaluated_model_instance_ids=MEMBERS), \
                    patch.dict(view["primary_rules_unit_turn_start_snapshots"][-1], snapshot), \
                    self.assertRaisesRegex(SystemExit, "component evidence"):
                self.verify()

    def test_no_missing_automatic_evidence_skips_end_shooting_or_later_submissions(self):
        self.stage()
        for viewer in (A, B):
            for index, event_type in ((16, "model_destroyed"), (16, DEPARTURE),
                                      (17, "attack_sequence_auto_selection_recorded"),
                                      (18, "attack_sequence_models_attacked"), (18, "attack_sequence_completed"),
                                      (18, "shooting_phase_completed"), (18, "decision_requested")):
                meta, data, delta = self.pages[viewer][index]
                events = delta["events"]
                index_of = next(i for i, e in enumerate(events) if e["event_type"] == event_type)
                with patch.dict(events[index_of], event_type="decision_recorded"), self.assertRaises(SystemExit):
                    self.verify()
            completed, = [e for e in events if e["event_type"] == "shooting_phase_completed"]
            self.reject([(completed["payload"], dict(skipped_unit_ids=[SHOOTER])),
                         (completed["payload"], dict(phase_body_status="complete")),
                         (completed, dict(event_type="shooting_phase_completion_declared"))])
            extra = dict(event_id="view-event-" + "c" * 64, event_type="decision_recorded", payload={})
            later = end.finish(*deepcopy((meta, data, dict(delta, events=events + [extra]))))
            with patch.dict(self.pages, {viewer: [*self.pages[viewer][:-1], later]}), self.assertRaises(SystemExit):
                self.verify()

    def test_unit_destruction_and_interruption_evidence(self):
        self.stage(specs=(LOSS,) * 5)
        for viewer in (A, B):
            completed, = [e["payload"] for e in self.pages[viewer][-1][2]["events"]
                          if e["event_type"] == "primary_unit_destruction_recorded"]
            body = completed["primary_unit_destruction_state"]
            ids = body["source_battlefield_departure_ids"]
            self.assertEqual(len(set(ids)), 5)
            self.reject([(body, dict(source_battlefield_departure_ids=ids[:-1])), (body, dict(destroyed_player_id=B)),
                         (body, dict(destroyed_unit_instance_id=SHOOTER)), (body, dict(destroying_player_id=A)),
                         (body, dict(source_model_destroyed_event_id="wrong"))])
        self.stage(specs=(LOSS,) * 3)
        for viewer in (A, B):
            view = self.pages[viewer][-1][1]["projection"]
            proposal = view["pending_proposal"]
            self.reject([(proposal["context"], dict(player_id=B)), (proposal["context"], dict(battle_round=1)),
                         (proposal["catalog_record"]["definition"], dict(stratagem_id="command-reroll"))])
        self.stage(broken=True)
        for viewer in (A, B):
            pending = self.pages[viewer][-1][1]["projection"]["pending_decision"]
            group, = pending["payload"]["rules_units"]
            self.reject([(group, dict(components=[SHOOTER])), (group["coherency"], dict(status="coherent")),
                         (group["placements"][0], dict(player_id=B)), (group["models"][0], dict(wounds_remaining=7))])

    def test_compatible_individual_histories_must_agree_on_rolls(self):
        self.stage()
        alternate = (INJURY, HANDOFF, (PASS[0], (5, 6), PASS[2]), LOSS)
        self.pages[B] = loop.clone_history(pages(B, False, alternate, end.last.DEFAULT))
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            self.verify()
        self.assertEqual(self.index, 17)

    def test_cli_reports_final_or_interrupted_stop_without_private_data_or_writes(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root, player_credentials=lambda: None))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        original = receipt.read_bytes()
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, specs, options, prompt, points in (
            (False, DEFAULT, {}, "A's round-two Movement choice", 3),
            (True, (LOSS,) * 3, {}, "A's Insane Bravery in round-two Command", 3),
            (False, DEFAULT, dict(broken=True), "A's coherency choice in B's Fight phase", 2),
            (True, DEFAULT, dict(replace=(2, True)), "B's read-only target replacement", 2),
            (False, (INJURY, INJURY, LOSS, EMPTY), dict(replace=(3, False)), "B's read-only target replacement", 2),
        ):
            self.stage(deep, specs, **options)
            with redirect_stdout(io.StringIO()) as output:
                probe.run([DEEP_FIRST if deep else SCOUT_FIRST, str(receipt)])
            self.assertEqual((self.index, self.calls), (len(self.pages[A]) - 1, READS * len(self.pages[A])))
            report = output.getvalue()
            self.assertEqual(report.count("PASS - both histories"), 1)
            self.assertIn(prompt + " unanswered.", report)
            self.assertIn(f"As B select all {len(specs)} eligible rifles against A's Scouts only. "
                          "Review and confirm once. Press Enter with B's weapon group choice unanswered.", report)
            side = "last" if deep else "first"
            self.assertIn(f"As B choose the {side} displayed rifle group. "
                          "Press Enter with B's first hit Command Re-roll unanswered.", report)
            self.assertIn(f"B chose the {side} displayed group. Core rolled two hit dice.", report)
            self.assertIn(f"{points} CP and 0 VP each.", report)
            self.assertIn(f"B resolved {self.index - 14} of {len(specs)} rifles", report)
            if "replace" in options:
                self.assertNotIn("completed Shooting automatically", report)
                self.assertIn("Core offered Deep Strike" if deep else "Core offered only a decline", report)
            else:
                self.assertIn("Core selected the final rifle and completed Shooting automatically", report)
            self.assertEqual(receipt.read_bytes(), original)
            for private in ("view-", first.SESSION, SCOUTS, SHOOTER, str(root), "weapon-instance:", "los:",
                            f"{A}-return", f"{B}-return"):
                self.assertNotIn(private, report)
