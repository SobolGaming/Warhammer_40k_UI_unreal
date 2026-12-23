"""Synthetic Standard 49.5.0 player GETs for one mandatory B Tactical draw. No Core host."""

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

skip = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_fixed_skip495.py"))))
probe, A, B, SESSION = skip.probe, skip.A, skip.B, skip.first.SESSION
WHEN, TEMPT, ORDERS = "resolve_tactical_secondary_when_drawn", "select_tempting_target_objective", "use_stratagem"
BEACON, GUARD, HIDDEN = "select_beacon_unit", "select_burden_of_trust_guard", "hidden_decision"
LAYOUT = "take-and-hold-vs-purge-the-foe-layout-3-"
SCOUT = "army-beta:scout-redeploy-unit"


def card(key, source, owner):
    return dict(player_id=owner, mode="tactical", secondary_mission_id=key, battle_round=1, status="active",
                source_result_id=source, selection_payload=None, discarded_result_id=None, scored_transaction_id=None)


def orders(alias, active, turn):
    owner = turn["player_id"]
    context = dict(turn, active_player_id=owner, trigger_kind="start_phase", timing_window_id=alias("window", 1))
    policy = dict(same_stratagem_per_phase=True, same_unit_target_per_phase=True, once_per_turn=False,
                  once_per_battle=True, once_per_target_per_phase=False, allow_battle_shocked_targets=False)
    target = dict(target_kind="tactical_secondary_card", enumerable=True, target_policy_id="active_tactical_secondary_card",
                  required_keywords=[], required_keywords_any=[], required_faction_keywords=[], excluded_keywords=[],
                  excluded_faction_keywords=[])
    definition = dict(name="New Orders", stratagem_id="new-orders", handler_id="core:new-orders", command_point_cost=1,
        source_id="gw-11e-core-stratagems:core:new-orders", category="strategic_ploy", effect_payload=None,
        eligible_roll_types=[], when_descriptor="command phase tactical secondary mission step",
        target_descriptor="one active tactical secondary mission card",
        effect_descriptor="discard the card and draw a replacement",
        restrictions_descriptor="chapter approved tactical mission support", restriction_policy=policy, target_spec=target,
        timing=dict(phase="command", trigger_kind="start_phase", timing_window_id=None))
    record = dict(record_id=alias("record", 2), availability_kind="core", detachment_id=None, disabled=False,
                  definition=definition)
    options = []
    for key in active:
        binding = dict(target_kind="tactical_secondary_card", target_player_id=owner, target_unit_instance_id=None,
                       target_secondary_mission_id=key)
        payload = dict(submission_kind=ORDERS, effect_selection=None, context=deepcopy(context),
                       catalog_record=deepcopy(record), target_binding=binding)
        options.append(dict(option_id="use-stratagem:new-orders:target:" + key, label="New Orders", payload=payload))
    options.append(dict(option_id="decline_stratagem_window", label="Decline Stratagem Window",
                        payload=dict(submission_kind="decline_stratagem_window")))
    return dict(finite=True, stratagem_context=context), sorted(options, key=lambda row: row["option_id"])


def mission(kind, key, turn):
    owner = turn["player_id"]
    units = ("army-alpha:deep-strike-unit", "army-alpha:scout-redeploy-unit") if owner == A else (SCOUT,)
    payload = dict(turn, secondary_mission_id=key, secret=kind != TEMPT)
    if kind == TEMPT:
        payload["actor_player_id"] = B if owner == A else A
        targets = [LAYOUT + suffix for suffix in ("central-01", "central-02", "expansion-01", "expansion-02")]
        choices = [(f"tempting:{obj}", f"Select {obj}", dict(objective_id=obj)) for obj in targets]
    elif kind == BEACON:
        choices = [(f"beacon:{unit}", f"Beacon {unit}", dict(unit_instance_id=unit)) for unit in units]
    elif kind == GUARD:
        obj = LAYOUT + "attacker-home-01"
        payload["objective_id"] = obj
        choices = [(f"skip:{obj}", f"Skip {obj}", dict(skip=True))]
        for unit in units:
            choices.append((f"guard:{obj}:{unit}", f"Guard {obj} with {unit}", dict(skip=False, unit_instance_id=unit)))
    else:
        payload["active_player_id"] = owner
        action = "discard" if key in ("bring-it-down", "a-grievous-blow") else "shuffle"
        choices = [(f"keep:{key}", f"Keep {key}", dict(action="keep")),
                   (f"{action}:{key}", f"{action.title()} {key}", dict(action=action))]
    payload["legal_option_ids"] = [row[0] for row in choices]
    # The issued rows put Guard before Skip and Discard before Keep. The payload keeps the declaration order.
    if kind == GUARD or (kind == WHEN and key in ("bring-it-down", "a-grievous-blow")):
        choices.append(choices.pop(0))
    return payload, [dict(option_id=k, label=name, payload=dict(deepcopy(payload), **extra)) for k, name, extra in choices]


def replies(viewer, kind=BEACON, key="beacon", other="outflank", *, shuffle=False, deep_first=False,
            resolved=False, before=None):
    meta, data, delta = before if before is not None else skip.replies(viewer, deep_first=deep_first)
    view, revision = data["projection"], meta["session_revision"]
    request = delta["events"][-1]["payload"]
    owner = request["actor_id"]
    turn = dict(game_id=skip.GAME, player_id=owner, battle_round=1, phase="command")
    delta.update(from_revision=revision, supplied_cursor=meta["event_cursor"], events=[])

    def alias(family, index):
        return f"view-{family}-{revision + index:064x}"

    def add(event, payload):
        n = len(delta["events"]) + 1
        delta["events"].append(dict(event_type=event, payload=deepcopy(payload), event_id=alias("event", n)))

    result = dict(request_id=request["request_id"], decision_type=skip.DRAW, actor_id=owner, result_id=alias("result", 1),
                  selected_option_id="draw", payload=dict(draw_count=2, battle_round=1))
    add("decision_recorded", dict(record_id=alias("record", 1), request=request, result=result))
    cards = [card(other, alias("result", 1), owner), card("defend-stronghold" if shuffle else key, alias("result", 1), owner)]
    add("tactical_secondary_missions_drawn", dict(turn, draw_count=2, secondary_mission_card_states=cards))
    if shuffle:
        removed, cards[1] = cards[1], card(key, alias("result", 2), owner)
        if viewer == owner:
            add("tactical_secondary_when_drawn_shuffled", dict(turn, active_player_id=owner,
                secondary_mission_id="defend-stronghold",
                result_id=alias("result", 2), action="shuffle", mandatory=True, hidden=True,
                secondary_mission_card_state=removed, drawn_secondary_mission_card_states=[cards[1]]))
    if viewer == owner and resolved:
        cards[0]["selection_payload"] = dict(when_drawn_resolved=True, tempting_objective_id=None,
            beacon_unit_instance_id=None, guarded_objective_unit_ids=[], resolved_guard_objective_ids=[],
            guard_selection_battle_round=None, resolved_objective_control_record_ids=[])
    active = sorted((other, key))
    public = view["public_secondary_mission_card_states"]
    public.extend(dict(state, hidden=False) for state in cards)
    public.sort(key=lambda item: (item["player_id"], item["secondary_mission_id"]))
    pending = view["pending_decision"]
    refs = []
    if viewer != owner and kind not in (ORDERS, TEMPT):
        pending.update(request_id="hidden-request", actor_id=None, decision_type=HIDDEN,
                       payload=dict(hidden=True, secret=True), options=[], interaction=None)
        meta["lifecycle_status"].update(actor_id=None, pending_request_id=None, decision_type=HIDDEN)
    else:
        actor = (B if owner == A else A) if kind == TEMPT else owner
        alias_id = alias("request", 1)
        payload, options = orders(alias, active, turn) if kind == ORDERS else mission(kind, key, turn)
        asked = dict(request_id=alias_id, decision_type=kind, actor_id=actor, payload=payload, options=options)
        add("decision_requested", asked)
        pending.update(asked)
        meta["lifecycle_status"].update(pending_request_id=alias_id, actor_id=actor, decision_type=kind)
        ui = pending["interaction"]
        label, role = "Confirm Option", "finite_option_list"
        if kind == BEACON:
            label, role = "Confirm Selection", "entity_selection"
            refs = [dict(reference_kind="decision_option", reference_id=o["option_id"]) for o in options]
            ui["constraints"]["entity_kinds"] = ["unit"]
        elif kind == ORDERS:
            label, role = "Resolve Opportunity", "opportunity_window"
            ui["display_hints"]["decline_label"] = "Decline"
        ui["display_hints"]["confirm_label"] = label
        ui["constraints"]["candidate_option_ids"] = [o["option_id"] for o in options]
        ui["submission_variants"][0]["display_label"] = label
        for part in (ui, ui["submission_variants"][0]):
            part.update(interaction_kind=role, required_inputs=["selected_entities" if kind == BEACON else "selected_option"])
    view["battlefield_view"]["interaction"].update(request_id=pending["request_id"], legal_candidate_refs=refs,
                                                  path_overlays=[], measurement_overlays=[])
    return skip.finish(meta, data, delta)


class FixedDraw495(unittest.TestCase):
    def get(self, viewer, path):
        self.calls.append(viewer)
        meta, data, delta = self.responses[viewer]
        root = f"/sessions/{SESSION}"
        return {root: meta, root + "/projection": data,
                root + f"/events?cursor={self.cursors[viewer]}&limit=500": delta}[path]

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=SESSION))
        self.prepare()

    def prepare(self, deep_first=False):
        self.responses = {p: skip.replies(p, deep_first=deep_first) for p in (A, B)}
        self.cursors = {p: self.responses[p][0]["event_cursor"] for p in (A, B)}
        self.saved = json.loads(json.dumps(probe.prepare(fixed=True, draw=True)))
        self.assertEqual(self.calls[-4:], [A, A, B, B])
        self.assertNotEqual(self.cursors[A], self.cursors[B])

    def stage(self, *args, **kwargs):
        self.responses = {p: replies(p, *args, **kwargs) for p in (A, B)}

    def verify(self):
        probe.verify_draw(self.saved)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_unanswered_followups_and_separate_player_cursors(self):
        for deep in (False, True):
            self.prepare(deep)
            for kind, key in ((TEMPT, "a-tempting-target"), (BEACON, "beacon"), (GUARD, "burden-of-trust"),
                              (WHEN, "a-grievous-blow"), (WHEN, "behind-enemy-lines"), (WHEN, "bring-it-down"),
                              (WHEN, "forward-position"), (ORDERS, "no-prisoners")):
                for shuffle in (False, True):
                    with self.subTest(kind=kind, key=key, shuffle=shuffle, deep=deep):
                        self.stage(kind, key, shuffle=shuffle, deep_first=deep)
                        sizes = [len(self.responses[p][2]["events"]) for p in (A, B)]
                        self.assertEqual(sizes, [3 if kind in (TEMPT, ORDERS) else 2, 3 + int(shuffle)])
                        self.verify()

    def test_reject_reordered_followup_even_when_history_and_candidates_agree(self):
        for kind, key in ((ORDERS, "no-prisoners"), (GUARD, "burden-of-trust"), (TEMPT, "a-tempting-target"),
                          (WHEN, "a-grievous-blow"), (WHEN, "bring-it-down"), (WHEN, "forward-position")):
            cases = ["history", "candidates", "pending", "all"]
            if kind == ORDERS:
                cases.append("targets")
            for viewer in ((A, B) if kind in (ORDERS, TEMPT) else (B,)):
                for case in cases:
                    self.stage(kind, key)
                    _, data, delta = self.responses[viewer]
                    pending = data["projection"]["pending_decision"]
                    asked = delta["events"][-1]["payload"]
                    candidates = pending["interaction"]["constraints"]["candidate_option_ids"]
                    for name, rows in (("pending", pending["options"]), ("history", asked["options"]),
                                       ("candidates", candidates)):
                        if case == "targets":
                            rows[1], rows[2] = rows[2], rows[1]
                        elif case in (name, "all"):
                            rows.append(rows.pop(0))
                    with self.subTest(kind=kind, key=key, viewer=viewer, case=case), self.assertRaises(SystemExit):
                        self.verify()

    def test_reject_reordered_payload_ids_even_with_correct_issued_rows(self):
        for kind, key in ((GUARD, "burden-of-trust"), (WHEN, "bring-it-down"), (WHEN, "behind-enemy-lines")):
            for case in ("request", "option", "both"):
                self.stage(kind, key)
                _, data, delta = self.responses[B]
                for row in (data["projection"]["pending_decision"], delta["events"][-1]["payload"]):
                    if case != "option":
                        row["payload"]["legal_option_ids"].reverse()
                    if case != "request":
                        for option in row["options"]:
                            option["payload"]["legal_option_ids"].reverse()
                with self.subTest(key=key, case=case), self.assertRaises(SystemExit):
                    self.verify()

    def test_mandatory_shuffle_can_wait_for_an_earlier_optional_choice(self):
        self.stage(WHEN, "behind-enemy-lines", "defend-stronghold")
        self.verify()
        self.stage(ORDERS, "outflank", "defend-stronghold")
        with self.assertRaises(SystemExit):
            self.verify()
        self.stage(WHEN, "forward-position", "behind-enemy-lines", shuffle=True)
        with self.assertRaises(SystemExit):
            self.verify()

    def test_public_window_cannot_replace_a_private_or_opponent_offer(self):
        for key in ("a-tempting-target", "beacon", "behind-enemy-lines", "burden-of-trust"):
            self.stage(ORDERS, "outflank", key)
            with self.subTest(key=key), self.assertRaises(SystemExit):
                self.verify()
        self.stage(WHEN, "behind-enemy-lines", "a-tempting-target")
        self.verify()
        self.stage(TEMPT, "a-tempting-target", "beacon")
        self.verify()
        self.stage(BEACON, "beacon", "a-tempting-target")
        with self.assertRaises(SystemExit):
            self.verify()

    def test_private_auto_resolution_is_never_copied_to_the_other_view(self):
        self.stage(ORDERS, "no-prisoners", "cleanse", resolved=True)
        self.verify()
        self.stage(WHEN, "cleanse", "plunder")
        self.verify()
        self.stage(WHEN, "plunder", "cleanse", shuffle=True, resolved=True)
        self.verify()
        a, b = [self.responses[p][1]["projection"]["public_secondary_mission_card_states"][-2] for p in (A, B)]
        a["selection_payload"] = b["selection_payload"]
        with self.assertRaises(SystemExit):
            self.verify()
        a["selection_payload"] = None
        b["selection_payload"]["beacon_unit_instance_id"] = SCOUT
        with self.assertRaises(SystemExit):
            self.verify()

    def test_redaction_in_both_surfaces_and_history(self):
        self.stage()
        meta, data, delta = self.responses[A]
        view, status = data["projection"], meta["lifecycle_status"]
        pending, board = view["pending_decision"], view["battlefield_view"]["interaction"]
        private = self.responses[B][1]["projection"]["pending_decision"]
        for obj, change in (
                (pending, dict(actor_id=B)), (pending, dict(request_id=private["request_id"])),
                (pending, dict(options=private["options"])), (pending, dict(interaction=private["interaction"])),
                (pending["payload"], dict(secret=False)), (pending["payload"], dict(secondary_mission_id="beacon")),
                (board, dict(request_id=None)), (board, dict(selected_or_acting_entity_ids=[SCOUT])),
                (board, dict(legal_candidate_refs=[{}])), (board, dict(path_overlays=[{}])),
                (status, dict(actor_id=B)), (status, dict(pending_request_id="hidden-request")),
                (status, dict(payload={})), (status, dict(message=SCOUT)), (status, dict(decision_type=BEACON)),
                (view, dict(nested_interaction_requests=[{}])), (view, dict(pending_proposal={}))):
            with self.subTest(change=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                self.verify()
        delta["events"].append(self.responses[B][2]["events"][-1])
        skip.finish(*self.responses[A])
        with self.assertRaises(SystemExit):
            self.verify()

    def test_only_b_can_receive_a_private_decision_and_it_must_match_the_event(self):
        for kind, key in ((BEACON, "beacon"), (WHEN, "forward-position"), (GUARD, "burden-of-trust")):
            self.stage(kind, key)
            meta, data, delta = self.responses[B]
            pending = data["projection"]["pending_decision"]
            for target, change in ((pending["payload"], dict(secret=False)), (pending["payload"], dict(player_id=A)),
                                   (pending["options"][0]["payload"], dict(secret=False)),
                                   (pending["interaction"]["constraints"], dict(candidate_option_ids=[])),
                                   (meta["lifecycle_status"], dict(actor_id=A)), (pending, dict(is_parameterized=True)),
                                   (delta["events"][-1]["payload"], dict(request_id="hidden-request"))):
                with self.subTest(kind=kind, change=list(change)), patch.dict(target, change), self.assertRaises(SystemExit):
                    self.verify()
            a_meta, a_data, _ = self.responses[A]
            a_meta["lifecycle_status"] = meta["lifecycle_status"]
            a_data["projection"]["pending_decision"] = pending
            a_data["projection"]["battlefield_view"]["interaction"] = data["projection"]["battlefield_view"]["interaction"]
            with self.assertRaises(SystemExit):
                self.verify()

    def test_offer_checkpoint_excludes_any_other_stop_or_actor(self):
        for viewer in (A, B):
            meta, data, _ = self.responses[viewer]
            view = data["projection"]
            pending = view["pending_decision"]
            for obj, change in ((meta, dict(server_contract_version="49.4.0")), (meta, dict(engine_build_id="other")),
                                (pending, dict(actor_id=A)), (pending, dict(is_parameterized=True)),
                                (pending["payload"], dict(draw_count=1)), (pending["options"][0], dict(option_id="other")),
                                (pending["interaction"]["constraints"], dict(minimum_selections=True)),
                                (view, dict(active_player_id=A)), (view, dict(current_battle_phase="shooting")),
                                (view["public_command_point_ledgers"][1]["transactions"][0], dict(cap_exempt=False)),
                                (view["primary_rules_unit_turn_start_snapshots"][1], dict(active_player_id=A)),
                                (view["public_secondary_mission_choices"][0], dict(fixed_mission_ids=[])),
                                (view["public_secondary_mission_card_states"][1], dict(hidden=True))):
                with self.subTest(viewer=viewer, change=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                    probe.prepare(fixed=True, draw=True)
        self.stage()
        with self.assertRaises(SystemExit):
            probe.prepare(fixed=True, draw=True)
        self.responses = {p: skip.ow.replies(p) for p in (A, B)}
        with self.assertRaises(SystemExit):
            probe.prepare(fixed=True, draw=True)

    def test_draw_receipt_cannot_be_used_at_previous_stops_or_swapped(self):
        self.calls.clear()
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 12, fixed=True)
        baseline = self.saved["baseline"]
        for change in (dict(session_id="other"), dict(draw_player=A), dict(fixed_player=B), dict(extra=True),
                       dict(baseline={A: baseline[B], B: baseline[A]}),
                       dict(baseline={A: dict(baseline[A], unchanged=None), B: baseline[B]})):
            with self.subTest(change=list(change)), self.assertRaises(SystemExit):
                probe.verify_draw(dict(self.saved, **change))
        old = dict(self.saved)
        del old["draw_player"]
        with self.assertRaises(SystemExit):
            probe.verify_draw(old)
        self.assertEqual(self.calls, [])
        with self.assertRaises(SystemExit):
            self.verify()

    def test_command_result_and_source_bindings_on_each_view(self):
        self.stage()
        for viewer in (A, B):
            meta, data, delta = self.responses[viewer]
            entries = delta["events"]
            record, drawn = [e["payload"] for e in entries[:2]]
            result = record["result"]
            view = data["projection"]
            cards = view["public_secondary_mission_card_states"]
            foreign = self.responses[B if viewer == A else A][2]["events"][0]["payload"]
            for obj, change in (
                    (entries[0], dict(event_id=entries[1]["event_id"])), (entries[1], dict(sequence_number=1)),
                    (record, dict(extra={})), (record["request"], dict(actor_id=A)),
                    (record["request"], dict(request_id=foreign["request"]["request_id"])),
                    (record["request"]["options"][0], dict(option_id="invented")),
                    (result, dict(actor_id=A)), (result, dict(request_id=foreign["result"]["request_id"])),
                    (result, dict(result_id=foreign["result"]["result_id"])), (result, dict(selected_option_id="pass")),
                    (result["payload"], dict(draw_count=1)), (result["payload"], dict(battle_round=True)),
                    (drawn, dict(player_id=A)), (drawn, dict(phase="movement")), (drawn, dict(draw_count=2.0)),
                    (drawn["secondary_mission_card_states"][1], dict(selection_payload={})),
                    (drawn["secondary_mission_card_states"][1], dict(source_result_id=foreign["result"]["result_id"])),
                    (cards[0], dict(secondary_mission_id="cleanse")), (cards[1], dict(status="discarded")),
                    (cards[2], dict(player_id=A)), (cards[2], dict(secondary_mission_id="unissued")),
                    (cards[2], dict(source_result_id=foreign["result"]["result_id"])), (cards[2], dict(battle_round=True)),
                    (cards[3], dict(hidden=True)), (cards[3], dict(secondary_mission_id="beacon")),
                    (cards[3], dict(scored_transaction_id="other")), (cards[3], dict(mode="fixed"))):
                with self.subTest(viewer=viewer, change=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_stale_or_cross_viewer_delta_balance_or_board_change(self):
        self.stage()
        for viewer in (A, B):
            meta, data, delta = self.responses[viewer]
            view = data["projection"]
            other = B if viewer == A else A
            models = view["battlefield_view"]["authoritative"]["models_by_id"]
            scout = models[skip.UNITS[SCOUT][0]]
            reserve = models[skip.UNITS[skip.VEHICLE][0]]
            for obj, change in (
                    (meta["visibility"], dict(player_id=other)), (meta, dict(ruleset_descriptor_hash="8" * 64)),
                    (delta, dict(supplied_cursor=self.cursors[other])), (delta, dict(next_cursor=self.cursors[viewer])),
                    (delta, dict(has_more=True)), (delta, dict(resync_required=True)), (delta, dict(to_revision=1)),
                    (delta, dict(visibility_role="administrator")), (delta, dict(projection_state_hash="f" * 64)),
                    (view["public_command_point_ledgers"][0], dict(command_points=1)),
                    (view["public_command_point_ledgers"][1]["transactions"][1], dict(amount=0)),
                    (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                    (view, dict(public_stratagem_use_records=[{}])), (view, dict(active_player_id=A)),
                    (view["primary_rules_unit_turn_start_snapshots"][1], dict(snapshot_id="changed")),
                    (reserve, dict(pose=scout["pose"])), (scout["pose"], dict(facing_degrees=0))):
                with self.subTest(viewer=viewer, change=list(change)), patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify()
        self.stage(deep_first=True)
        with self.assertRaises(SystemExit):
            self.verify()

    def test_shuffle_is_mandatory_owner_only_and_bound_to_replacement(self):
        self.stage(TEMPT, "a-tempting-target", shuffle=True)
        _, data, delta = self.responses[B]
        change = delta["events"][2]["payload"]
        fresh = change["drawn_secondary_mission_card_states"][0]
        active = data["projection"]["public_secondary_mission_card_states"][2]
        for obj, wrong in ((change, dict(player_id=A)), (change, dict(hidden=False)), (change, dict(mandatory=False)),
                           (change, dict(secondary_mission_id="outflank")), (change, dict(action="discard")),
                           (change["secondary_mission_card_state"], dict(selection_payload={})),
                           (fresh, dict(secondary_mission_id="beacon")), (fresh, dict(source_result_id="other")),
                           (active, dict(source_result_id=change["secondary_mission_card_state"]["source_result_id"]))):
            with self.subTest(change=list(wrong)), patch.dict(obj, wrong), self.assertRaises(SystemExit):
                self.verify()
        for viewer in (A, B):
            self.stage(TEMPT, "a-tempting-target", shuffle=True)
            events = self.responses[viewer][2]["events"]
            if viewer == A:
                events.insert(2, deepcopy(self.responses[B][2]["events"][2]))
            else:
                events.pop(2)
            skip.finish(*self.responses[viewer])
            with self.assertRaises(SystemExit):
                self.verify()

    def test_reject_even_consistently_rewritten_public_followups(self):
        for viewer in (A, B):
            for case in range(12):
                if case < 4:
                    self.stage(TEMPT, "a-tempting-target")
                else:
                    self.stage(ORDERS, "no-prisoners")
                meta, data, delta = self.responses[viewer]
                pending = data["projection"]["pending_decision"]
                asked = delta["events"][-1]["payload"]
                for row in (pending, asked):
                    option = row["options"][0 if case < 4 else 1]
                    payload = option["payload"]
                    if case == 0:
                        row["actor_id"] = meta["lifecycle_status"]["actor_id"] = B
                    elif case == 1:
                        row["payload"]["secret"] = True
                    elif case == 2:
                        payload["objective_id"] = LAYOUT + "attacker-home-01"
                    elif case == 3:
                        option["label"] = "unissued"
                    elif case == 4:
                        row["actor_id"] = meta["lifecycle_status"]["actor_id"] = A
                    elif case == 5:
                        payload["catalog_record"]["definition"]["command_point_cost"] = 0
                    elif case == 6:
                        payload["target_binding"]["target_secondary_mission_id"] = "cleanse"
                    elif case == 7:
                        payload["context"]["active_player_id"] = A
                    elif case == 8:
                        row["options"][0]["payload"]["payment"] = 1
                    elif case == 9:
                        row["options"][2]["payload"]["catalog_record"]["record_id"] = "view-record-" + "c" * 64
                    elif case == 10:
                        for target in row["options"][1:]:
                            target["payload"]["catalog_record"]["record_id"] = delta["events"][0]["payload"]["record_id"]
                    else:
                        alias = delta["events"][0]["payload"]["request"]["request_id"]
                        row["request_id"] = meta["lifecycle_status"]["pending_request_id"] = alias
                        data["projection"]["battlefield_view"]["interaction"]["request_id"] = alias
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.verify()

    def test_disagreement_between_otherwise_valid_public_histories(self):
        self.stage()
        self.responses[B] = replies(B, BEACON, "beacon", "assassination")
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            self.verify()
        self.stage()
        self.responses[B] = replies(B, BEACON, "beacon", shuffle=True)
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            self.verify()
        self.stage(shuffle=True)
        self.responses[B] = replies(B, WHEN, "bring-it-down", shuffle=True)
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            self.verify()

    def test_missing_or_extra_answer_at_fresh_cursor_is_rejected(self):
        for viewer in (A, B):
            for extra in (True, False):
                self.stage(ORDERS, "no-prisoners")
                events = self.responses[viewer][2]["events"]
                if extra:
                    events.append(dict(events[0], event_id="view-event-" + "f" * 64))
                else:
                    events.pop()
                skip.finish(*self.responses[viewer])
                with self.subTest(viewer=viewer, extra=extra), self.assertRaises(SystemExit):
                    self.verify()

    def test_cli_is_read_only_and_reports_no_ids_or_private_details(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        path = root / ("p4rd495-" + "c" * 32 + ".json")
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        probe.run(["--prepare-fixed-draw", str(path)])
        saved = path.read_bytes()
        self.assertEqual(json.loads(saved), self.saved)
        with self.assertRaisesRegex(SystemExit, "receipt already exists"):
            probe.run(["--prepare-fixed-draw", str(path)])
        with self.assertRaisesRegex(SystemExit, "invalid receipt"):
            probe.run(["--verify-fixed-skip", str(path)])
        self.stage(shuffle=True)
        probe.run(["--verify-fixed-draw", str(path)])
        self.assertEqual(saved, path.read_bytes())
        self.assertIn("one draw for B", output.getvalue())
        self.responses[B][1]["projection"]["pending_decision"]["payload"]["private"] = SCOUT
        with self.assertRaises(SystemExit) as error:
            probe.run(["--verify-fixed-draw", str(path)])
        for private in ("synthetic", "view-", "beacon", "outflank", "defend-stronghold", "selection_payload",
                        "secondary_mission", "transactions", SCOUT, "hidden-request", "shuffle"):
            self.assertNotIn(private, saved.decode() + output.getvalue() + str(error.exception))
        self.assertNotIn(SESSION, output.getvalue() + str(error.exception))


if __name__ == "__main__":
    unittest.main()
