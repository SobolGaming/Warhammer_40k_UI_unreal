"""Synthetic player histories for the first return rifle on Standard 49.5.0."""

import io
import json
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_return_group495.py"))))
first, end, probe, A, B = prior.first, prior.end, prior.probe, prior.A, prior.B
SHOOTER, SCOUTS, READS, DEEP = prior.SHOOTER, prior.SCOUTS, prior.READS, prior.prior.DEEP
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-return-rifle-scout-first", "--verify-pair-return-rifle-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
GROUP, HIT, REPLACEMENT = prior.prior.GROUP, prior.HIT, "select_target_replacement"
loop = end.loop
MEMBERS = loop.declare.UNITS[SCOUTS]
MISS, FAIL, WOUND = loop.MISS, loop.FAIL, loop.WOUND


def contribution(answer):
    shot, = answer["payload"]["gathered_group"]["contributions"]
    return shot


def mirrored_batch(history, viewer, deep, spec, wrong_choice):
    # Reverse the earlier rifle fixture's roles, including its two
    # independently ordered allocation menus. Bind B's actual issued copy,
    # both original hits and the precise window at the previous checkpoint.
    other = B if viewer == A else A
    template = loop.rifle(loop.opening(other, deep), other, deep, 1, spec, False, None, wrong_choice)[2]["events"]
    current = history[14][2]["events"]
    old = template[0]["payload"]["result"]
    selected = current[0]["payload"]["result"]
    before, after = contribution(old), contribution(selected)
    origin, sequence = old["payload"]["sequence_id"], selected["payload"]["sequence_id"]
    pool = after["pool_index"]
    prefix = f"{sequence}:pool-{pool + 1:03d}"
    names = {A: B, B: A, "army-beta": "army-alpha", origin: sequence,
             before["attacker_model_instance_id"]: after["attacker_model_instance_id"],
             before["weapon_instance_id"]: after["weapon_instance_id"]}
    offset = current[3]["sequence_number"] - template[3]["sequence_number"]

    def catalog(offer):
        use, = [o for o in offer["options"] if o["option_id"] != probe.DECLINE]
        return use["payload"]["catalog_record"]["record_id"]

    names[catalog(template[3]["payload"])] = catalog(current[3]["payload"])
    for source, actual in zip(template[1:3], current[1:3], strict=True):
        names[source["event_id"]] = actual["event_id"]
        names[source["payload"]["roll_id"]] = actual["payload"]["roll_id"]

    def bind(value, field=None):
        if isinstance(value, list):
            return [bind(item) for item in value]
        if isinstance(value, dict):
            return {k: bind(v, k) for k, v in value.items()}
        if field == "sequence_number":
            return value + offset
        if field == "pool_index":
            return pool
        if value in names:
            return names[value]
        if isinstance(value, str):
            if value.startswith("view-"):
                return value.rsplit("-", 1)[0] + "-" + probe.digest(["return", viewer, value])
            if field in ("state_hash", "legal_action_fingerprint"):
                return probe.digest(["return", viewer, value])
            value = value.replace(f"{origin}:pool-{before['pool_index'] + 1:03d}", prefix)
            if SHOOTER in value:
                return value.replace(SHOOTER, SCOUTS)
            return value.replace(SCOUTS, SHOOTER)
        return value

    events = bind(template[4:-1])
    asked = current[3]["payload"]
    skip, = [o for o in asked["options"] if o["option_id"] == probe.DECLINE]
    first_answer = events[0]["payload"]
    first_answer.update(request=deepcopy(asked))
    first_answer["result"].update(request_id=asked["request_id"], payload=deepcopy(skip["payload"]))
    events[1]["payload"].update(request_id=asked["request_id"],
                                timing_window_id=asked["payload"]["opportunity_window_id"])
    return events


def replacement(history, index, key, alternative):
    group = history[13][1]["projection"]["pending_decision"]
    options, rows = [], []
    body = dict(source_rule_id="gw-11e-core-target-replacement:target-no-longer-eligible-or-viable",
                action_id=group["payload"]["sequence_id"], selection_id=f"weapons:{index}", actor_id=B,
                source_unit_instance_id=SHOOTER, original_target_ids=[SCOUTS], invalid_target_ids=[SCOUTS],
                options=rows)
    if alternative:
        source = history[13][2]["events"][1]["payload"]["attack_pools"][index]
        pool = dict(source, target_unit_instance_id=DEEP, target_visible_model_ids=loop.declare.UNITS[DEEP][:2],
                    target_in_range_model_ids=loop.declare.UNITS[DEEP][-1:], targeting_rule_ids=[])
        plan = dict(pool_indices=[index], replacement_pools=[dict(pool_index=index, attack_pool=pool)],
                    forgone_pool_indices=[])
        choice = dict(option_id="target:" + DEEP, label="Deep Strike")
        rows.append(dict(choice, selection_payload=plan, target_ids=[DEEP]))
        options.append(dict(choice, payload=dict(context=body, target_ids=[DEEP], selection_payload=plan)))
    options.insert(0, dict(option_id="decline_target_replacement", label="Decline replacement",
                           payload=dict(context=body, target_ids=None)))
    ui = deepcopy(history[11][1]["projection"]["pending_decision"]["interaction"])
    ui["selected_entity_ids"] = []
    ui["constraints"]["candidate_option_ids"] = [o["option_id"] for o in options]
    return dict(group, request_id=key, decision_type=REPLACEMENT, payload=body, options=options, interaction=ui)


def rifle_page(history, viewer, deep, spec, *, replace=None, wrong_choice=None):
    meta, data, delta = deepcopy(history[14])
    view = data["projection"]
    models = view["battlefield_view"]["authoritative"]["models_by_id"]
    result = delta["events"][0]["payload"]["result"]
    events = mirrored_batch(history, viewer, deep, spec, wrong_choice)
    for event in events:
        payload = event["payload"]
        if payload.get("step") == "damage":
            application = payload["payload"]["damage_application"]
            if application:
                card = view["model_display_by_id"][application["model_instance_id"]]
                card["wounds_remaining"] = application["final_wounds_remaining"]
        if event["event_type"] == "model_destroyed":
            model = models[payload["model_instance_id"]]
            point = model["pose"]["position"]
            position = {axis: point[axis + "_inches"] for axis in "xyz"}
            payload["destroyed_model_placement"]["pose"] = dict(position=position, facing=dict(degrees=0))
            model.update(state="destroyed", pose=None)
        if event["event_type"] == end.last.DEPARTURE:
            edge = payload["primary_battlefield_departure_state"]
            edge["departure_id"] = "primary-battlefield-departure:" + probe.digest(edge["removed_model_instance_ids"])

    def alias(family, i=0):
        return f"view-{family}-{first.BASE[viewer] + 890000 + i:064x}"

    def add(kind, payload):
        events.append(dict(event_type=kind, event_id=alias("event", len(events)), payload=deepcopy(payload)))

    pending = deepcopy(history[13][1]["projection"]["pending_decision"])
    used = result["selected_option_id"]
    pending["request_id"] = alias("request")
    pending["options"] = [o for o in reversed(pending["options"]) if o["option_id"] != used]
    pending["payload"]["group_ids"].remove(used)
    pending["interaction"]["constraints"]["candidate_option_ids"] = [o["option_id"] for o in pending["options"]]
    if replace is not None:
        index = 0 if deep else 1
        pending = replacement(history, index, alias("request"), replace)
    elif len(pending["options"]) == 1:
        request = probe.fresh.decision(pending)
        option, = pending["options"]
        add("decision_requested", request)
        evidence = dict(request_id=request["request_id"], result_id=alias("result"), decision_type=GROUP,
                        selected_option_id=option["option_id"])
        answer = dict(evidence, actor_id=B, payload=option["payload"])
        add("decision_recorded", dict(record_id=alias("record"), request=request, result=answer))
        add("attack_sequence_auto_selection_recorded", evidence)
        pool = contribution(answer)["pool_index"]
        for i, face in enumerate((4, 4), 1):
            die = deepcopy(delta["events"][i]["payload"])
            die.update(total=face, values=[face], roll_id=alias("roll", i))
            attack = f"{viewer}-return-sequence:pool-{pool + 1:03d}:attack-{i:03d}"
            die["spec"]["reason"] = "Hit roll for core-bolt-rifle:standard attack " + attack
            add("dice_rolled", die)
        pending = loop.prior.saves.wounds.hits.offer(view["pending_decision"], events[-2], alias, 201,
                                                      delta["to_revision"] + len(events))
    add("decision_requested", probe.fresh.decision(pending))
    key, kind = pending["request_id"], pending["decision_type"]
    meta["lifecycle_status"].update(pending_request_id=key, decision_type=kind)
    view["pending_decision"] = pending
    view["battlefield_view"]["interaction"].update(request_id=key,
                                                  selected_or_acting_entity_ids=[SCOUTS] if kind == GROUP else [])
    delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=events)
    return end.finish(meta, data, delta)


class PairReturnRifle495(unittest.TestCase):
    get = prior.PairReturnGroup495.get
    setUp = prior.PairReturnGroup495.setUp

    def stage(self, deep=False, spec=loop.LOSS, eligible=(0, 2, 3), specs=end.last.DEFAULT, **kwargs):
        faces = tuple(6 if hit else 2 for hit in spec[0])
        prior.PairReturnGroup495.stage(self, deep, specs, eligible, faces=faces)
        for viewer, history in self.pages.items():
            if len(history) == 15:
                history.append(rifle_page(history, viewer, deep, spec, **kwargs))

    def advance(self):
        self.index += 1
        self.assertLessEqual(self.index, 15)
        self.assertEqual(self.calls, READS * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_return_rifle(self.saved, mode)
        self.assertEqual((self.index, self.calls), (15, READS * 16))
        self.assertEqual(len(shots), 5)
        return stop

    def test_group_automatic_or_replacement_after_one_rifle(self):
        for deep, mode in ORDERS:
            for specs, count, eligible, replace, kind in (
                (end.volley(2), 3, (0, 2), None, HIT), (end.last.DEFAULT, 4, (0, 2, 3), None, GROUP),
                (end.volley(0), 5, (0, 1, 2, 4), None, GROUP), (end.volley(0), 5, tuple(range(5)), None, GROUP),
                (end.last.DEFAULT, 4, (0, 2), False, REPLACEMENT),
                (end.last.DEFAULT, 4, (0, 2, 3), True, REPLACEMENT),
            ):
                with self.subTest(deep=deep, eligible=eligible, replace=replace):
                    self.stage(deep, eligible=eligible, specs=specs, replace=replace)
                    before = deepcopy((self.saved, self.pages))
                    stop = self.verify(mode)
                    self.assertEqual((stop["kind"], stop["actor"], stop["survivors"], stop["scout_assignments"],
                                      stop["cp"], stop["a_survivors"]), (kind, B, count, len(eligible), 2, 4))
                    self.assertEqual((self.saved, self.pages), before)
                    if kind == HIT:
                        self.assertEqual(stop["outcomes"]["automatic"]["pool"], 0 if deep else 1)
                    if replace is not None:
                        self.assertEqual(bool(stop["outcomes"]["replacement"]["alternative"]), replace)

    def test_issued_results_attack_ordinals_and_allocations(self):
        for deep, mode in ORDERS:
            for spec, saves, order, choices in (
                (loop.EMPTY, [], [], []), (((FAIL, FAIL), (), ()), [], [], []),
                (((MISS, WOUND), (2,), (False,)), [(2, 2)], [2], [True]),
                (((FAIL, WOUND), (4,), (True,)), [(2, 4)], [2], [True]),
                (loop.HANDOFF, [(1, 5), (2, 2)], [2, 1], [True, False]),
                (loop.PASS, [(1, 6), (2, 5)], [2, 1], [True, True]),
                (((WOUND, WOUND), (3, 3), (True, False)), [(1, 3), (2, 3)], [1, 2], [True, True]),
                (loop.LOSS, [(1, 1), (2, 2)], [1, 2], [True, False]),
            ):
                with self.subTest(deep=deep, spec=spec):
                    self.stage(deep, spec)
                    results = self.verify(mode)["outcomes"]
                    self.assertEqual(results["saves"], saves)
                    allocations = results["allocations"]
                    self.assertEqual([item["outcome"][0] for item in allocations], order)
                    self.assertEqual([item["chosen"] for item in allocations], choices)
                    if len(choices) == 2 and not choices[1]:
                        self.assertEqual(allocations[0]["model"], allocations[1]["model"])

    def test_prior_mode_still_stops_at_fourteen_and_new_prompt_requires_both_first_offers(self):
        self.stage()
        self.assertEqual(prior.PairReturnGroup495.verify(self)["kind"], HIT)
        with self.assertRaisesRegex(SystemExit, "wrong return rifle mode"):
            self.verify(prior.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "wrong return group mode"):
            probe.verify_pair_return_group(self.saved, SCOUT_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        for viewer in (A, B):
            earlier = self.pages[viewer][13][2]["events"][-1]["payload"]
            asked = self.pages[viewer][14][2]["events"][-1]["payload"]
            with patch.dict(asked, request_id=earlier["request_id"]), self.assertRaisesRegex(SystemExit, "repeated viewer"):
                self.verify()
            self.assertEqual(self.index, 14)
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=lambda: self.advance() if self.index < 14 else "next"), \
                redirect_stdout(io.StringIO()), self.assertRaisesRegex(SystemExit, "empty line"):
            probe.verify_pair_return_rifle(self.saved, SCOUT_FIRST)
        self.assertEqual((self.index, self.calls), (14, READS * 15))
        self.stage(eligible=(0,))
        with self.assertRaisesRegex(SystemExit, "P5-RETURN-DECLARE495 incomplete"):
            self.verify()
        self.assertEqual(self.index, 12)

    def reject_edits(self, changes):
        for row, edit in changes:
            with self.subTest(field=list(edit)), patch.dict(row, edit), self.assertRaises(SystemExit):
                self.verify()

    def test_free_declines_only_for_each_exact_local_die_anchor_catalog_and_window_boundary(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            events = self.pages[viewer][15][2]["events"]
            declines = [e["payload"] for e in events if e["event_type"] == "decision_recorded"
                        and e["payload"]["result"]["decision_type"] == HIT]
            self.assertEqual([d["result"]["actor_id"] for d in declines], [B, B, B, B, A, A])
            original = self.pages[viewer][14][2]["events"]
            foreign = self.pages[other][14][2]["events"][-1]["payload"]
            self.reject_edits([
                (declines[0], dict(request=foreign)),
                (declines[0]["result"], dict(request_id=foreign["request_id"])),
                (declines[0]["result"], dict(result_id=original[0]["payload"]["result"]["result_id"])),
                (events[1]["payload"], dict(timing_window_id=foreign["payload"]["opportunity_window_id"])),
                (declines[0], dict(record_id=original[0]["payload"]["record_id"])),
            ])
            for record in declines:
                paid, = [o for o in record["request"]["options"] if o["option_id"] != probe.DECLINE]
                self.reject_edits([(record["result"], dict(selected_option_id=paid["option_id"],
                                                          payload=paid["payload"]))])
            windows = [e["payload"] for e in events if e["event_type"] == "decision_requested"
                       and e["payload"]["decision_type"] == HIT]
            for i in (0, 1, 3):
                request = windows[i]
                body = request["payload"]
                window = body["opportunity_window"]
                trigger = body["stratagem_context"]["trigger_payload"]
                paid, = [o for o in request["options"] if o["option_id"] != probe.DECLINE]
                self.reject_edits([
                    (request, dict(actor_id=A if i < 3 else B)),
                    (window, dict(anchor_event_ids=[original[1]["event_id"]])),
                    (window, dict(sequence_number=window["sequence_number"] - 1)),
                    (window, dict(state_hash=original[3]["payload"]["payload"]["opportunity_window"]["state_hash"])),
                    (window["timing_window"], dict(active_player_id=A)),
                    (trigger, dict(affected_unit_instance_id=SCOUTS if i < 3 else SHOOTER)),
                    (paid["payload"]["catalog_record"], dict(record_id="view-record-" + "f" * 64)),
                ])

    def test_no_skipped_reordered_repeated_or_extra_events(self):
        self.stage()
        for viewer in (A, B):
            meta, data, delta = self.pages[viewer][15]
            events = delta["events"]
            dice = [i for i, e in enumerate(events) if e["event_type"] == "dice_rolled"]
            changes = [events[1:], events[:-1], [*events, dict(event_type="decision_recorded", payload={},
                       event_id="view-event-" + "e" * 64)]]
            for index in (dice[1], dice[3]):
                # Move the second original die past the first opportunity.
                changes.append(events[:index] + [events[index + 1], events[index]] + events[index + 2:])
            for i, event in enumerate(events):
                if event["event_type"] in ("model_destroyed", end.last.DEPARTURE, "attack_sequence_models_attacked") \
                        or event["payload"].get("step") in ("critical_hit", "save", "damage"):
                    changes.append(events[:i] + events[i + 1:])
            for edited in changes:
                page = end.finish(*deepcopy((meta, data, dict(delta, events=edited))))
                with patch.dict(self.pages, {viewer: [*self.pages[viewer][:15], page]}), self.assertRaises(SystemExit):
                    self.verify()
            self.reject_edits([(events[dice[0]]["payload"], dict(roll_id=events[dice[-1]]["payload"]["roll_id"])),
                               (events[dice[1]]["payload"]["spec"], dict(actor_id=A)),
                               (events[dice[2]]["payload"]["spec"], dict(actor_id=B)),
                               (events[dice[3]]["payload"]["spec"], dict(reason="other"))])

    def test_only_a_display_order_and_forced_second_after_injury(self):
        for deep, mode in ORDERS:
            for n in (0, 1):
                self.stage(deep, loop.PASS, wrong_choice=(1, n))
                with self.assertRaisesRegex(SystemExit, "unexpected finite answer"):
                    self.verify(mode)
        self.stage()
        for viewer in (A, B):
            events = self.pages[viewer][15][2]["events"]
            request, = [e["payload"] for e in events if e["event_type"] == "decision_requested"
                        and e["payload"]["decision_type"] == probe.ALLOCATE_MODEL]
            body = request["payload"]
            save1, save2 = loop.prior.saves.wounds.steps(events, "save")
            self.reject_edits([
                (request, dict(actor_id=B)), (body, dict(legal_model_ids=MEMBERS[:-1])),
                (body["attack_context"], dict(attacker_player_id=A)),
                (body["save_die"], dict(roll_state=save2["payload"]["roll_state"])),
                (body["allocation_context"], dict(wounded_model_ids=[MEMBERS[0]])),
                (body["allocation_group"], dict(role="character")),
                (save1, dict(attack_index=1)), (save2, dict(attack_index=0)),
                (save2["payload"], dict(allocated_model_id=MEMBERS[-1])),
            ])

    def test_armour_uses_issued_cover_and_success_even_for_the_same_face(self):
        self.stage(spec=((MISS, WOUND), (3,), (True,)))
        for viewer in (A, B):
            events = self.pages[viewer][15][2]["events"]
            save = loop.prior.saves.wounds.steps(events, "save")[0]["payload"]
            damage = loop.prior.saves.wounds.steps(events, "damage")[0]["payload"]
            cover = dict(has_benefit=True, cover_effect="save_bonus")
            save["option"].update(target_number=3, cover_applied=True, cover_result=cover,
                                  source_rule_ids=["benefit_of_cover"])
            save.update(final_roll=3, save_options=[deepcopy(save["option"])])
            damage["saving_throw"].update(final_roll=3, option=deepcopy(save["option"]))
        allocation, = self.verify()["outcomes"]["allocations"]
        self.assertEqual(allocation["outcome"], (2, True, "armour_save", 3, 3, True))
        for viewer in (A, B):
            events = self.pages[viewer][15][2]["events"]
            save = loop.prior.saves.wounds.steps(events, "save")[0]["payload"]
            damage = loop.prior.saves.wounds.steps(events, "damage")[0]["payload"]
            for option in (save["option"], save["save_options"][0], damage["saving_throw"]["option"]):
                option.update(cover_result=None)
            with self.assertRaisesRegex(SystemExit, "armour evidence"):
                self.verify()

    def test_core_damage_removal_and_primary_departure_must_match_a_and_the_original_bearer(self):
        self.stage()
        for viewer in (A, B):
            events = self.pages[viewer][15][2]["events"]
            save = loop.prior.saves.wounds.steps(events, "save")[1]["payload"]
            damage = loop.prior.saves.wounds.steps(events, "damage")[1]["payload"]
            removal, = [e["payload"] for e in events if e["event_type"] == "model_destroyed"]
            departure, = [e["payload"]["primary_battlefield_departure_state"] for e in events
                          if e["event_type"] == end.last.DEPARTURE]
            self.reject_edits([
                (save, dict(successful=True)), (save["option"], dict(cover_applied=True)),
                (damage, dict(saving_throw=None)), (damage["damage_application"], dict(target_unit_instance_id=SHOOTER)),
                (damage["damage_application"], dict(starting_wounds_remaining=2)),
                (damage["damage_application"], dict(destroyed=False)),
                (removal, dict(damage_event_id=events[0]["event_id"])), (removal, dict(destroying_player_id=A)),
                (removal, dict(attacking_model_instance_id=end.MODELS[-1])),
                (removal["destroyed_model_placement"], dict(player_id=B)),
                (removal["destroyed_model_placement"]["pose"]["position"], dict(x=99)),
                (removal["removal_record"], dict(source_event_id=events[0]["event_id"])),
                (departure, dict(removed_model_instance_ids=[end.MODELS[-1]])),
                (departure, dict(owner_player_id=B)), (departure, dict(departed_component_unit_instance_ids=[SCOUTS])),
                (departure, dict(source_id=departure["occurrence_id"])),
                (events[-2]["payload"], dict(model_instance_ids=[end.MODELS[-1]])),
            ])

    def test_projection_preserves_b_damage_other_units_reserve_fixed_cards_points_and_viewer(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            meta, data, delta = self.pages[viewer][15]
            view = data["projection"]
            cards = view["model_display_by_id"]
            models = view["battlefield_view"]["authoritative"]["models_by_id"]
            reserve, = [m for m in models if models[m]["state"] == "reserves"]
            removed, = [m for m in MEMBERS if not cards[m]["wounds_remaining"]]
            wounded, = [m for m in end.MODELS if cards[m]["wounds_remaining"] == 1]
            self.reject_edits([
                (meta["visibility"], dict(player_id=other)), (delta, dict(has_more=True)),
                (delta, dict(supplied_cursor=self.pages[other][14][0]["event_cursor"])),
                (view, dict(active_player_id=A)), (view["pending_decision"], dict(actor_id=A)),
                (view, dict(pending_proposal={})), (view, dict(public_stratagem_use_records=[{}])),
                (cards[removed], dict(wounds_remaining=1)), (models[removed], dict(pose=models[wounded]["pose"])),
                (cards[wounded], dict(wounds_remaining=2)), (cards[MEMBERS[0]], dict(wounds_remaining=1)),
                (models[wounded]["pose"]["position"], dict(x_inches=99)), (models[reserve], dict(state="placed")),
                (cards[loop.declare.UNITS[DEEP][0]], dict(wounds_remaining=1)),
                (view["public_secondary_mission_card_states"][0], dict(status="discarded")),
                (view["public_command_point_ledgers"][1], dict(command_points=1)),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
            ])

    def test_remaining_groups_are_original_and_only_a_sole_rifle_is_automatic(self):
        self.stage()
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][15]
            pending = data["projection"]["pending_decision"]
            group = pending["options"][0]["payload"]["gathered_group"]
            selected = self.pages[viewer][14][2]["events"][0]["payload"]["result"]
            with patch.dict(delta["events"][-1], payload=probe.fresh.decision(pending)):
                self.reject_edits([
                    (group, dict(pool_indices=[0])), (group, dict(target_unit_instance_id=DEEP)),
                    (group["signature"], dict(target_visible_model_ids=[])),
                    (group["contributions"][0], dict(weapon_instance_id=contribution(selected)["weapon_instance_id"])),
                    (pending["payload"], dict(sequence_id="other")),
                    (pending, dict(request_id=self.pages[viewer][14][0]["lifecycle_status"]["pending_request_id"])),
                ])
        self.stage(eligible=(0, 2))
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][15]
            pending = data["projection"]["pending_decision"]
            asked, recorded, automatic, one, two, following = delta["events"][-6:]
            self.reject_edits([
                (asked["payload"]["payload"], dict(group_ids=[])),
                (recorded["payload"]["result"], dict(actor_id=A)),
                (automatic["payload"], dict(request_id=following["payload"]["request_id"])),
                (one["payload"]["spec"], dict(actor_id=A)), (two["payload"]["spec"], dict(reason="other")),
                (following["payload"]["payload"]["opportunity_window"], dict(anchor_event_ids=[two["event_id"]])),
                (pending["interaction"]["constraints"], dict(candidate_option_ids=[])),
            ])

    def test_replacement_requires_unresolved_weapon_and_redacted_matching_deep_strike_plan(self):
        self.stage(replace=True)
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][15]
            pending = data["projection"]["pending_decision"]
            body = pending["payload"]
            plan = body["options"][0]["selection_payload"]
            pool = plan["replacement_pools"][0]["attack_pool"]
            with patch.dict(delta["events"][-1], payload=probe.fresh.decision(pending)):
                self.reject_edits([
                    (body, dict(action_id="other")), (body, dict(selection_id="weapons:0")),
                    (body, dict(invalid_target_ids=[DEEP])), (body, dict(target_replacement_authority_sha256="a" * 64)),
                    (body, dict(actor_id=A)), (plan, dict(pool_indices=[0])), (pool, dict(weapon_instance_id="other")),
                    (pool, dict(target_unit_instance_id=SCOUTS)), (pool, dict(target_visible_model_ids=MEMBERS)),
                    (pending["options"][0]["payload"], dict(target_ids=[DEEP])),
                    (pending, dict(options=pending["options"][1:])),
                    (pending["interaction"], dict(selected_entity_ids=[SHOOTER])),
                ])

    def test_two_individually_coherent_histories_still_need_the_same_public_outcomes(self):
        self.stage()
        for other in (dict(spec=loop.PASS), dict(spec=loop.LOSS, replace=False)):
            page = rifle_page(self.pages[B], B, False, **other)
            with patch.dict(self.pages, {B: [*self.pages[B][:15], page]}), self.assertRaisesRegex(
                    SystemExit, "players disagree"):
                self.verify()

    def test_cli_reports_both_orders_and_all_stops_without_ids_or_writes(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root, player_credentials=lambda: None))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        original = receipt.read_bytes()
        output = self.enterContext(redirect_stdout(io.StringIO()))
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, mode, eligible, replace in (
            (False, SCOUT_FIRST, (0, 2, 3), None), (True, DEEP_FIRST, (0, 2), None),
            (True, DEEP_FIRST, (0, 2, 3), True),
        ):
            self.stage(deep, eligible=eligible, replace=replace)
            probe.run([mode, str(receipt)])
            self.assertEqual((self.index, self.calls), (15, READS * 16))
        self.assertEqual(receipt.read_bytes(), original)
        report = output.getvalue()
        self.assertEqual(report.count("PASS - both histories"), 3)
        self.assertEqual(report.count("B kept both hits"), 3)
        self.assertEqual(report.count("2 CP and 0 VP each."), 3)
        self.assertIn("B's 2 remaining rifle groups unanswered.", report)
        self.assertIn("B's first hit Command Re-roll for the automatic last rifle unanswered.", report)
        self.assertIn("B's read-only target replacement unanswered.", report)
        for private in ("view-", first.SESSION, SCOUTS, SHOOTER, str(root), "weapon-instance:", "los:"):
            self.assertNotIn(private, report)
