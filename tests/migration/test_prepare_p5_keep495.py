'''Synthetic 49.5.0 player GETs from the first Tactical draw to Movement. No Core host.'''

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

opening = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_draw495.py"))))
draw, probe = opening.draw, opening.probe
first = draw.skip.first
A, B, SESSION = draw.A, draw.B, draw.SESSION
WHEN, BEACON, GUARD, TEMPT = draw.WHEN, draw.BEACON, draw.GUARD, draw.TEMPT
REPLACE = "replace_tactical_secondary_mission"
SOURCE = "gw-11e-warhammer-event-companion-v1-1-2026-07:secondary:tactical-procedure"
PAIRS = ((A, B), (B, A))


def before(viewer, owner, deep=False):
    return opening.opening(viewer, deep) if owner == A else draw.skip.replies(viewer, deep_first=deep)


def replies(viewer, owner, key="beacon", other="burden-of-trust", *, keeps=(), shuffle=False, late=False,
            deep=False, guards=(), target=2, beacon=-1):
    meta, data, delta = draw.replies(viewer, draw.ORDERS, key, other, shuffle=shuffle,
                                     before=before(viewer, owner, deep))
    events, view = delta["events"], data["projection"]
    events.pop()  # Supply the full history, including any decisions before New Orders.
    delayed = events.pop() if late and viewer == owner else None
    cards = {c["secondary_mission_id"]: c for c in view["public_secondary_mission_card_states"] if c["mode"] == "tactical"}
    turn = dict(game_id=first.GAME, player_id=owner, phase="command", battle_round=1)
    scope = dict(game_id=first.GAME, active_player_id=owner, battle_round=1)
    phase = dict(scope, phase="command")
    opponent = B if owner == A else A

    def alias(kind, n):
        return f"view-{kind}-{(1000 if viewer == A else 5000) + n:064x}"

    def add(kind, payload):
        events.append(dict(event_type=kind, event_id=alias("event", len(events) + 100), payload=deepcopy(payload)))

    def record(kind, payload, options, option_id):
        n = len(events) + 50
        actor = opponent if kind == TEMPT else owner
        identity = dict(request_id=alias("request", n), decision_type=kind, actor_id=actor)
        request = dict(identity, payload=payload, options=options)
        choice = next(row for row in options if row["option_id"] == option_id)
        result = dict(identity, result_id=alias("result", n), selected_option_id=choice["option_id"],
                      payload=choice["payload"])
        add("decision_requested", request)
        add("decision_recorded", dict(record_id=alias("record", n), request=request, result=result))
        return result

    def resolved():
        return dict(guard_selection_battle_round=None, guarded_objective_unit_ids=[], resolved_guard_objective_ids=[],
                    resolved_objective_control_record_ids=[], tempting_objective_id=None, beacon_unit_instance_id=None,
                    when_drawn_resolved=True)

    def choose(kind, mission, event, index, marker=None):
        payload, options = draw.mission(kind, mission, turn)
        card = cards[mission]
        selection = card["selection_payload"] or resolved()
        if kind == GUARD:
            assigned = [unit for _, unit in selection["guarded_objective_unit_ids"]]
            payload, options = json.loads(json.dumps([payload, options]).replace("attacker-home-01", marker))
            options = [o for o in options if o["payload"].get("unit_instance_id") not in assigned]
            allowed = {o["option_id"] for o in options}
            for part in [payload, *(o["payload"] for o in options)]:
                part["legal_option_ids"] = [key for key in part["legal_option_ids"] if key in allowed]
        # Fixture indices refer to the payload order (Skip or Keep first), independent of issued option order.
        result = record(kind, payload, options, payload["legal_option_ids"][index])
        choice = result["payload"]
        current = draw.card(mission, card["source_result_id"], owner)
        effect = dict(turn, active_player_id=owner, secondary_mission_id=mission, result_id=result["result_id"],
                      hidden=kind != TEMPT, secondary_mission_card_state=current)
        if kind == WHEN:
            effect["action"] = "keep"
        else:
            current["selection_payload"] = selection
            if kind == BEACON:
                selection["beacon_unit_instance_id"] = choice["unit_instance_id"]
            if kind == TEMPT:
                selection["tempting_objective_id"] = choice["objective_id"]
            if kind == GUARD:
                selection["guard_selection_battle_round"] = 1
                selection["resolved_guard_objective_ids"].append(choice["objective_id"])
                if not choice["skip"]:
                    selection["guarded_objective_unit_ids"].append([choice["objective_id"], choice["unit_instance_id"]])
        add(event, effect)
        if viewer == owner:
            card["selection_payload"] = selection

    if viewer == owner:
        for i, mission in enumerate(keeps):
            choose(WHEN, mission, "tactical_secondary_when_drawn_kept", 0)
            if not i and delayed:
                events.append(delayed)
        for mission in {"cleanse", "plunder"} & cards.keys():
            cards[mission]["selection_payload"] = resolved()
    if "a-tempting-target" in cards:
        choose(TEMPT, "a-tempting-target", "tempting_target_objective_selected", target)
    if viewer == owner and "beacon" in cards:
        choose(BEACON, "beacon", "beacon_unit_selected", beacon)
    if viewer == owner and "burden-of-trust" in cards:
        markers = ("attacker-home-01", "central-01", "central-02", "defender-home-01", "expansion-01", "expansion-02")
        for n, suffix in enumerate(markers):
            choose(GUARD, "burden-of-trust", "burden_of_trust_guard_selected", guards[n] if n < len(guards) else 0, suffix)

    payload, options = draw.orders(alias, cards, turn)
    result = record(draw.ORDERS, payload, options, "decline_stratagem_window")
    add("stratagem_window_declined", dict(payload["stratagem_context"], request_id=result["request_id"],
                                         result_id=result["result_id"], decision_type=draw.ORDERS))
    units = (first.DEEP, first.SCOUT, first.VEHICLE) if owner == A else (draw.SCOUT,)
    inventory = []
    for unit in units:
        count = len(first.prior.UNITS[unit])
        wounds = 12 if unit == first.VEHICLE else None
        strength = dict(player_id=owner, unit_instance_id=unit, current_model_count=count, starting_model_count=count,
                        single_model_starting_wounds=wounds, single_model_wounds_remaining=wounds,
                        is_at_half_strength=False, is_below_half_strength=False, is_below_starting_strength=False)
        inventory.append(dict(unit_instance_id=unit, component_unit_instance_ids=[unit], is_battle_shocked=False,
                              eligibility_reasons=[], forced_test_applications=[], below_half_strength_context=strength))
    add("battle_shock_step_snapshot_created", dict(phase, battle_shock_phase_start_unit_ids=[],
                                                  battle_shock_candidate_inventory=inventory))
    add("battle_shock_step_completed", dict(phase, battle_shock_test_count=0, battle_shock_results=[],
                                           completed_battle_shock_test_request_ids=[]))

    def window(n, trigger, step, name):
        prefix = f"timing-window:{first.GAME}:round-01:turn:{owner}:phase:{name}"
        mode = "abilities" if n == 2 else trigger.split("_")[0]
        descriptor = dict(descriptor_id=f"{prefix}:{mode}:descriptor", phase=name, trigger_kind=trigger, metadata=None,
                          source_rule_id="rule:08:08.04:1" if n == 2 else "core-rules-lifecycle-timing", source_step=step)
        timing = dict(scope, phase=name, descriptor=descriptor, window_id=alias("window", n), trigger_event_id=None)
        order = ["non_mission_rules", "mission_rules"] if n == 3 else []
        for event in ("timing_window_opened", "timing_window_resolved"):
            add(event, dict(timing_window=timing, resolution_order=order))

    window(2, "during_phase", "command_abilities", "command")
    common = dict(turn, active_player_id=owner, timing="end_of_command_phase")
    base = dict(common, replacement_source_id=SOURCE, replacement_cost_cp=1, replacement_draw_count=1,
                replacement_discard_count=1)
    options = [dict(option_id=f"replace:{m}", label=f"Replace {m}", payload=dict(base, secondary_mission_id=m))
               for m in sorted(cards)]
    options.append(dict(option_id="decline_tactical_secondary_replacement", label="Decline tactical secondary replacement",
                        payload=base))
    options.sort(key=lambda row: row["option_id"])
    record(REPLACE, dict(base, legal_secondary_mission_ids=sorted(cards), replacement_used=False),
           options, "decline_tactical_secondary_replacement")
    add("tactical_secondary_replacement_declined", dict(common, source_id=SOURCE))
    control = alias("record", 4)
    source = "gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first"
    add("end_boundary_objective_control_determined", dict(game_id=first.GAME, battle_round=1, phase="command",
                                                        record_ids=[control], source_rule_id=source))
    window(3, "end_phase", "command", "command")
    if viewer == owner == A:
        checkpoint = dict(phase, schema_version="primary-mission-boundary-checkpoint-v1", player_id=A,
                          active_primary_marker_jsons=[], boundary_kind="primary_scoring_commit",
                          active_secondary_mission_ids=sorted(cards))
        add("primary_scoring_commit_checkpoint_recorded", dict(scoring_player_id=A, scoring_boundary_kind="ordinary",
            objective_control_record_id=control, checkpoint=checkpoint))
    add("battle_phase_completed", dict(scope, completed_phase="command", next_phase="movement",
                                       phase_body_status="command_phase_complete"))
    window(4, "start_phase", "movement", "movement")
    add("movement_phase_entered", dict(scope, phase="movement"))
    request = first.movement(viewer, 4, lambda *_: None)
    request.update(actor_id=owner, request_id=alias("request", 300))
    request["payload"]["active_player_id"] = owner
    if owner == B:
        request["options"] = [dict(option_id=draw.SCOUT, label="CORE Intercessor-like Infantry", payload=dict(
            unit_instance_id=draw.SCOUT, model_instance_ids=first.prior.UNITS[draw.SCOUT][:],
            component_unit_instance_ids=[draw.SCOUT], unit_location="battlefield"))]
    add("decision_requested", request)
    pending = view["pending_decision"]
    pending.update(request)
    view["current_battle_phase"] = "movement"
    meta["lifecycle_status"].update(actor_id=owner, decision_type="select_movement_unit",
                                    pending_request_id=request["request_id"])
    ui = pending["interaction"]
    ui["display_hints"].update(confirm_label="Confirm Selection", decline_label=None)
    ui["constraints"].update(entity_kinds=["unit"], candidate_option_ids=list(units))
    ui["submission_variants"][0].update(display_label="Confirm Selection")
    for part in (ui, ui["submission_variants"][0]):
        part.update(interaction_kind="entity_selection", required_inputs=["selected_entities"])
    refs = [dict(reference_kind="decision_option", reference_id=u) for u in units]
    view["battlefield_view"]["interaction"].update(request_id=request["request_id"], legal_candidate_refs=refs)
    return draw.skip.finish(meta, data, delta)


def records(reply, kind):
    return [e["payload"] for e in reply[2]["events"] if e["event_type"] == "decision_recorded"
            and e["payload"]["request"]["decision_type"] == kind]


def hand(reply):
    return {c["secondary_mission_id"]: c for c in reply[1]["projection"]["public_secondary_mission_card_states"]
            if c["mode"] == "tactical"}


class Keep495(unittest.TestCase):
    get = draw.FixedDraw495.get

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=SESSION))

    def prepare(self, owner, deep=False):
        self.owner = owner
        self.responses = {p: before(p, owner, deep) for p in (A, B)}
        self.cursors = {p: self.responses[p][0]["event_cursor"] for p in (A, B)}
        self.saved = json.loads(json.dumps(probe.prepare(fixed=owner == B, draw=True)))

    def stage(self, *args, **kwargs):
        self.responses = {p: replies(p, self.owner, *args, **kwargs) for p in (A, B)}

    def verify(self):
        probe.verify_draw(self.saved, fixed=self.owner == B, keep=True)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_both_owners_and_public_and_private_choices(self):
        for owner, other in PAIRS:
            for deep in (False, True):
                self.prepare(owner, deep)
                for key, second, choices in (
                    ("outflank", "no-prisoners", {}),
                    ("beacon", "a-tempting-target", dict(target=0, beacon=0)),
                    ("a-tempting-target", "burden-of-trust", dict(target=3)),
                    ("beacon", "burden-of-trust", dict(guards=(0, 1, 1) if owner == A else (1,))),
                    ("a-grievous-blow", "bring-it-down", dict(keeps=("a-grievous-blow", "bring-it-down"))),
                    ("behind-enemy-lines", "forward-position", dict(keeps=("behind-enemy-lines", "forward-position"))),
                    ("cleanse", "plunder", dict(keeps=("cleanse", "plunder"))),
                    ("cleanse", "beacon", {}), ("plunder", "no-prisoners", {})):
                    with self.subTest(owner=owner, key=key, deep=deep):
                        self.stage(key, second, deep=deep, **choices)
                        self.assertFalse(records(self.responses[other], BEACON))
                        self.assertFalse(records(self.responses[other], GUARD))
                        self.assertFalse(records(self.responses[other], WHEN))
                        self.verify()

    def test_mandatory_shuffle_can_follow_an_earlier_keep_or_auto_resolution(self):
        for owner, _ in PAIRS:
            self.prepare(owner)
            for key, second, keeps, late in (
                    ("beacon", "burden-of-trust", (), False),
                    ("a-tempting-target", "outflank", (), False),
                    ("plunder", "cleanse", ("plunder",), False),
                    ("cleanse", "plunder", ("cleanse", "plunder"), False),
                    ("a-grievous-blow", "behind-enemy-lines", ("behind-enemy-lines", "a-grievous-blow"), True),
                    ("forward-position", "bring-it-down", ("bring-it-down", "forward-position"), True)):
                with self.subTest(owner=owner, key=key):
                    self.stage(key, second, keeps=keeps, shuffle=True, late=late)
                    self.verify()
            for key, second, keeps in (("beacon", "behind-enemy-lines", ("behind-enemy-lines",)),
                                       ("plunder", "cleanse", ("cleanse", "plunder"))):
                self.stage(key, second, keeps=keeps, shuffle=True)
                with self.assertRaises(SystemExit):
                    self.verify()

    def test_explicit_keep_cannot_be_missing_discard_or_shuffle(self):
        self.prepare(A)
        for key in ("a-grievous-blow", "forward-position"):
            self.stage(key, "outflank")
            with self.assertRaises(SystemExit):
                self.verify()
            self.stage(key, "outflank", keeps=(key,))
            row = records(self.responses[A], WHEN)[0]
            wrong = next(o for o in row["request"]["options"] if o["payload"]["action"] != "keep")
            row["result"].update(selected_option_id=wrong["option_id"], payload=wrong["payload"])
            with self.assertRaises(SystemExit):
                self.verify()

    def test_reject_reordered_requests_even_if_record_and_result_agree(self):
        self.prepare(A)
        for kind in (WHEN, BEACON, GUARD, draw.ORDERS, REPLACE):
            for viewer in ((A, B) if kind in (draw.ORDERS, REPLACE) else (A,)):
                if kind == WHEN:
                    self.stage("bring-it-down", "outflank", keeps=("bring-it-down",))
                else:
                    self.stage()
                reply = self.responses[viewer]
                recorded = records(reply, kind)[0]
                asked = next(e["payload"] for e in reply[2]["events"] if e["event_type"] == "decision_requested"
                             and e["payload"]["request_id"] == recorded["request"]["request_id"])
                for request in (asked, recorded["request"]):
                    options = request["options"]
                    options.append(options.pop(0))
                with self.subTest(kind=kind, viewer=viewer), self.assertRaises(SystemExit):
                    self.verify()

    def test_guard_menu_shrinks_after_binding_and_skip_is_still_required(self):
        for owner, _ in PAIRS:
            self.prepare(owner)
            self.stage(guards=(1, 0, 1) if owner == A else (1,))
            own = self.responses[owner]
            guards = records(own, GUARD)
            self.assertEqual([len(r["request"]["options"]) for r in guards],
                             [3, 2, 2, 1, 1, 1] if owner == A else [2, 1, 1, 1, 1, 1])
            self.verify()
            events = own[2]["events"]
            last = next(i for i, e in enumerate(events) if e["payload"] is guards[-1])
            with patch.dict(guards[-1]["result"]["payload"], skip=False), self.assertRaises(SystemExit):
                self.verify()
            menu = guards[-1]["request"]
            with patch.dict(menu, options=guards[0]["request"]["options"]), self.assertRaises(SystemExit):
                self.verify()
            del events[last-1:last+2]
            draw.skip.finish(*own)
            with self.assertRaises(SystemExit):
                self.verify()

    def test_secret_decisions_are_absent_and_opponent_card_selections_are_masked(self):
        for owner, opponent in PAIRS:
            self.prepare(owner)
            for key, second, keeps in (("beacon", "burden-of-trust", ()),
                                       ("a-tempting-target", "behind-enemy-lines", ("behind-enemy-lines",))):
                self.stage(key, second, keeps=keeps)
                own, waiting = self.responses[owner], self.responses[opponent]
                for card, projected in hand(waiting).items():
                    self.assertIsNone(projected["selection_payload"])
                    with patch.dict(projected, selection_payload=hand(own)[card]["selection_payload"]):
                        with self.assertRaises(SystemExit):
                            self.verify()
                leaked = next(i for i, e in enumerate(own[2]["events"]) if e["event_type"] == "decision_requested"
                              and e["payload"]["decision_type"] in (WHEN, BEACON, GUARD))
                waiting[2]["events"][2:2] = deepcopy(own[2]["events"][leaked:leaked + 3])
                draw.skip.finish(*waiting)
                with self.assertRaises(SystemExit):
                    self.verify()

    def test_tempting_target_is_the_opponents_public_choice(self):
        for owner, opponent in PAIRS:
            self.prepare(owner)
            self.stage("a-tempting-target", "beacon")
            for viewer in (A, B):
                row = records(self.responses[viewer], TEMPT)[0]
                self.assertEqual(row["request"]["actor_id"], opponent)
                with patch.dict(row["result"], actor_id=owner), self.assertRaises(SystemExit):
                    self.verify()
            self.responses[opponent] = replies(opponent, owner, "a-tempting-target", "beacon", target=1)
            with self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify()

    def test_owner_effects_and_final_selections_match_the_chosen_option(self):
        self.prepare(A)
        self.stage(guards=(2,))
        own = self.responses[A]
        for name in ("beacon_unit_selected", "burden_of_trust_guard_selected"):
            event = next(e["payload"] for e in own[2]["events"] if e["event_type"] == name)
            card = hand(own)[event["secondary_mission_id"]]
            for obj, change in ((event, dict(hidden=False)),
                                (event["secondary_mission_card_state"], dict(selection_payload=None)),
                                (card, dict(selection_payload=None)), (card, dict(discarded_result_id=event["result_id"]))):
                with patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify()
        row = records(own, BEACON)[0]
        with patch.dict(row["result"]["payload"], unit_instance_id=first.VEHICLE), self.assertRaises(SystemExit):
            self.verify()

    def test_no_paid_choice_or_missing_or_reused_decline(self):
        self.prepare(B)
        for viewer in (A, B):
            for kind in (draw.ORDERS, REPLACE):
                self.stage()
                reply = self.responses[viewer]
                row = records(reply, kind)[0]
                wrong = row["request"]["options"][1]
                with patch.dict(row["result"], selected_option_id=wrong["option_id"], payload=wrong["payload"]):
                    with self.assertRaises(SystemExit):
                        self.verify()
                events = reply[2]["events"]
                n = next(i for i, e in enumerate(events) if e["payload"] is row)
                del events[n-1:n+2]
                draw.skip.finish(*reply)
                with self.assertRaises(SystemExit):
                    self.verify()
            self.stage()
            reply = self.responses[viewer]
            orders, replace = [records(reply, kind)[0] for kind in (draw.ORDERS, REPLACE)]
            for obj, change in ((replace, dict(record_id=orders["record_id"])),
                                (replace["result"], dict(result_id=orders["result"]["result_id"])),
                                (replace["request"]["payload"], dict(replacement_cost_cp=0)),
                                (orders["request"]["options"][1]["payload"]["target_binding"], dict(target_player_id=A))):
                with patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_distinct_aliases_and_sources_with_private_shuffle(self):
        self.prepare(A)
        self.stage("beacon", "outflank", shuffle=True)
        self.verify()
        for viewer, other in PAIRS:
            reply = self.responses[viewer]
            original = reply[2]["events"][0]["payload"]
            foreign = self.responses[other][2]["events"][0]["payload"]
            order = records(reply, draw.ORDERS)[0]
            replacement = records(reply, REPLACE)[0]
            for obj, change in ((hand(reply)["outflank"], dict(source_result_id=foreign["result"]["result_id"])),
                                (hand(reply)["beacon"], dict(source_result_id=order["result"]["result_id"])),
                                (order["result"], dict(request_id=foreign["request"]["request_id"])),
                                (replacement["result"], dict(result_id=original["result"]["result_id"])),
                                (reply[2], dict(supplied_cursor=self.cursors[other])),
                                (reply[2]["events"][3], dict(event_id=reply[2]["events"][2]["event_id"]))):
                with patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify()
        # No visible event in B's history binds this hidden automatic source.
        hand(self.responses[B])["beacon"]["source_result_id"] = "view-result-" + "c" * 64
        self.verify()

    def test_movement_is_fresh_unanswered_and_bound_to_each_view(self):
        for owner, other in PAIRS:
            self.prepare(owner)
            for viewer in (A, B):
                self.stage()
                meta, data, delta = self.responses[viewer]
                view = data["projection"]
                board = view["battlefield_view"]
                pending = view["pending_decision"]
                for obj, change in ((pending, dict(actor_id=other)), (meta["lifecycle_status"], dict(actor_id=other)),
                        (pending["interaction"], dict(selected_entity_ids=[first.SCOUT])),
                        (board["interaction"], dict(legal_candidate_refs=[])),
                        (board["authoritative"]["models_by_id"][first.prior.UNITS[first.VEHICLE][0]], dict(state="placed")),
                        (view["public_command_point_ledgers"][0], dict(command_points=0)),
                        (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                        (view["public_secondary_mission_card_states"][0], dict(status="discarded")),
                        (view, dict(public_stratagem_use_records=[{}])),
                        (delta["events"][-1]["payload"]["options"][0], dict(option_id=first.VEHICLE)),
                        (delta, dict(has_more=True))):
                    with patch.dict(obj, change), self.assertRaises(SystemExit):
                        self.verify()
                delta["events"].append(dict(delta["events"][0], event_id="view-event-" + "a" * 64))
                draw.skip.finish(meta, data, delta)
                with self.assertRaises(SystemExit):
                    self.verify()

    def test_scoring_checkpoint_visible_only_to_a_on_the_first_turn(self):
        self.prepare(A)
        self.stage()
        name = "primary_scoring_commit_checkpoint_recorded"
        checkpoint = next(e for e in self.responses[A][2]["events"] if e["event_type"] == name)
        for change in (dict(active_secondary_mission_ids=["outflank"]), dict(active_secondary_mission_card_jsons=[])):
            with patch.dict(checkpoint["payload"]["checkpoint"], change), self.assertRaises(SystemExit):
                self.verify()
        self.prepare(B)
        self.stage()
        reply = self.responses[B]
        self.assertNotIn(name, [e["event_type"] for e in reply[2]["events"]])
        reply[2]["events"].insert(-5, checkpoint)
        draw.skip.finish(*reply)
        with self.assertRaises(SystemExit):
            self.verify()

    def test_each_decline_and_phase_event_must_match_its_own_context(self):
        for owner, _ in PAIRS:
            self.prepare(owner)
            self.stage()
            for viewer in (A, B):
                reply = self.responses[viewer]
                events = reply[2]["events"]
                for name, change in (
                        ("stratagem_window_declined", dict(result_id=events[0]["payload"]["result"]["result_id"])),
                        ("battle_shock_step_snapshot_created", dict(battle_shock_candidate_inventory=[])),
                        ("battle_shock_step_completed", dict(battle_shock_test_count=1)),
                        ("timing_window_resolved", dict(resolution_order=["mission_rules"])),
                        ("tactical_secondary_replacement_declined", dict(source_id="wrong-procedure")),
                        ("battle_phase_completed", dict(next_phase="shooting"))):
                    event = next(e["payload"] for e in events if e["event_type"] == name)
                    with self.subTest(owner=owner, viewer=viewer, name=name), patch.dict(event, change):
                        with self.assertRaises(SystemExit):
                            self.verify()

    def test_draw_order_and_retained_cards_must_agree_across_viewers(self):
        for owner, opponent in PAIRS:
            self.prepare(owner)
            self.stage()
            for key, second in (("beacon", "outflank"), ("burden-of-trust", "beacon")):
                self.responses[opponent] = replies(opponent, owner, key, second)
                with self.assertRaisesRegex(SystemExit, "players disagree"):
                    self.verify()

    def test_original_draw_receipt_and_prior_unanswered_stops(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        for owner, _ in PAIRS:
            self.prepare(owner)
            path = root / ("p4rd495-" + owner[-1] * 32 + ".json")
            fixed = "-fixed" if owner == B else ""
            mode = "--verify" + fixed
            probe.run(["--prepare" + fixed + "-draw", str(path)])
            saved = path.read_bytes()
            self.assertEqual(json.loads(saved), self.saved)
            self.responses = {p: draw.replies(p, other="burden-of-trust", before=before(p, owner)) for p in (A, B)}
            probe.run([mode + "-draw", str(path)])
            with self.assertRaises(SystemExit):
                probe.run([mode + "-keep", str(path)])
            self.stage()
            probe.run([mode + "-keep", str(path)])
            with self.assertRaises(SystemExit):
                probe.run([mode + "-draw", str(path)])
            with self.assertRaises(SystemExit):
                probe.run(["--verify-keep" if fixed else "--verify-fixed-keep", str(path)])
            self.assertEqual(path.read_bytes(), saved)
        result = output.getvalue()
        self.assertEqual(result.count("both free declines"), 2)
        self.assertIn("1 CP and 0 VP each and A's unanswered", result)
        self.assertIn("2 CP and 0 VP each and B's unanswered", result)
        for private in (SESSION, "synthetic", "view-", "beacon", "burden-of-trust", "selection_payload", first.DEEP):
            self.assertNotIn(private, result)


if __name__ == "__main__":
    unittest.main()
