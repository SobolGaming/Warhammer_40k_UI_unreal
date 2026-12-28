"""Synthetic player GET histories for three Scout rifles on Standard 49.5.0."""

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

prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_allocate495.py"))))
declare, first, probe, A, B = prior.prior, prior.first, prior.probe, prior.A, prior.B
MODELS, STEP = prior.MODELS, prior.STEP
MISS, FAIL, WOUND, CRITICAL = prior.MISS, prior.FAIL, prior.WOUND, prior.CRITICAL
SCOUT_FIRST = "--verify-pair-scout-loop-scout-first"
DEEP_FIRST = "--verify-pair-scout-loop-deep-first"
# The save faces are in roll order. The public results are in resolution order.
EMPTY = (MISS, MISS), (), ()
PASS = (CRITICAL, CRITICAL), (6, 5), (True, True)
INJURY = (FAIL, WOUND), (2,), (False,)
LOSS = (WOUND, WOUND), (1, 2), (False, False)
HANDOFF = (WOUND, CRITICAL), (5, 2), (False, True)


def clone_history(history):
    """Copy nested synthetic pages, including tuples and shared references."""
    # Only round-trip our own in-memory data. Never read serialized input.
    return marshal.loads(marshal.dumps(history))


def stage_history(case, build, *args, **kwargs):
    """Keep the cached pages private even when a test mutates nested event data."""
    case.pages = {v: clone_history(build(v, *args, **kwargs)) for v in (A, B)}
    case.index = 0
    case.calls.clear()


@cache
def roster_template(viewer, deep):
    cards = prior.prefix(viewer, deep, (MISS, MISS), ())[1]["projection"]
    return {key: cards[key] for key in ("model_display_by_id", "unit_display_by_id", "public_army_rosters")}


def opening(viewer, deep):
    page = declare.replies(viewer, deep)
    page[1]["projection"].update(deepcopy(roster_template(viewer, deep)))
    return page


@lru_cache(maxsize=16)
def roll_template(viewer, deep, pool, attacks, faces):
    # Cache only the roll events, before the game-specific aliases, sequence
    # numbers, and surviving model inventory are bound to fresh containers.
    group = prior.saves.wounds.hits.group
    original = group.replies
    with patch.object(group, "replies", side_effect=lambda *a, **k: original(*a, **dict(k, pool=pool))):
        history = prior.prefix(viewer, deep, attacks, faces)[2]["events"]
    start = next(i for i, event in enumerate(history) if event["event_type"] == "decision_recorded"
                 and event["payload"]["result"]["decision_type"] == probe.GROUP)
    return history[start:-1 if faces else -2]


def batch(viewer, deep, pool, attacks, faces, issued, revision, number, alive, injured, allocated):
    events = roll_template(viewer, deep, pool, attacks, faces)
    use, = [o for o in events[3]["payload"]["options"] if o["option_id"] != probe.DECLINE]
    catalog = use["payload"]["catalog_record"]["record_id"]
    offset = revision + 1 - events[0]["sequence_number"]
    names = {}
    for event in events:
        if event["event_type"] == "decision_requested":
            body = event["payload"]["payload"]
            for key in (body["legal_action_fingerprint"], body["opportunity_window"]["state_hash"]):
                names[key] = probe.digest([viewer, number, key])

    def bind(value, key=None):
        if isinstance(value, list):
            return [bind(item) for item in value]
        if isinstance(value, dict):
            return {k: bind(v, k) for k, v in value.items()}
        if key == "sequence_number":
            return value + offset
        if isinstance(value, str) and value.startswith("view-") and value != catalog:
            return value.rsplit("-", 1)[0] + "-" + probe.digest([number, value])
        if key == "reason":
            return value.replace(MODELS[0], alive[0])
        return names.get(value, value)

    events = bind(events)
    record = events[0]["payload"]
    record["request"] = deepcopy(issued)
    record["result"]["request_id"] = issued["request_id"]
    if faces:
        detail = prior.saves.wounds.steps(events, "allocate")[0]["payload"]
        common = dict(wounded_model_ids=injured, already_allocated_model_ids=alive if allocated else [])
        detail["allocation_context"].update(common, alive_model_ids=alive)
        group = detail["allocation_group"]
        reasons = ["legal_allocation_group"]
        if allocated:
            reasons.append("already_allocated_group_priority")
        if injured:
            reasons.append("wounded_group_priority")
        group.update(common, model_ids=alive, wounded=bool(injured), legality_reasons=sorted(reasons),
                     group_id=viewer + "-group-of-" + str(len(alive)))
        detail.update(allocation_groups=[deepcopy(group)], allocation_order_group_ids=[group["group_id"]])
    return events


def allocation_order(alive, chosen, deep):
    order = alive[1:] + alive[:1] if not chosen else alive[2:] + alive[:2]
    return order, -1 if deep != bool(chosen) else 0


def rifle(previous, viewer, deep, number, spec, allocated, wrong_group, wrong_choice):
    # The previous page's events are replaced in full below.
    meta, data = deepcopy(previous[:2])
    delta = previous[2].copy()
    view = data["projection"]
    pending = view["pending_decision"]
    cards = view["model_display_by_id"]

    def survivors(left=None):
        return [m for m in MODELS if cards[m]["wounds_remaining"] and
                (left is None or cards[m]["wounds_remaining"] == left)]

    def alias(kind):
        return f"view-{kind}-{first.BASE[viewer] + 10000 * number + len(events):064x}"

    def request(row):
        events.append(dict(event_id=alias("event"), event_type="decision_requested", payload=deepcopy(row)))

    # Each new offer reverses the remaining displayed order independently
    # of group_ids. B's order differs from A's throughout.
    pool = ((1, 3, 0, 4, 2) if deep else (3, 1, 4, 0, 2))[number - 1]
    if wrong_group == number:
        pool = 2
    attacks, faces, passed = spec
    events = batch(viewer, deep, pool, attacks, faces, probe.fresh.decision(pending), delta["to_revision"],
                   number, survivors(), survivors(1), allocated)
    delta.update(supplied_cursor=delta["next_cursor"], from_revision=delta["to_revision"], events=events)
    selected = events[0]["payload"]["result"]
    shot, = selected["payload"]["gathered_group"]["contributions"]
    indices = [i for i, outcome in enumerate(attacks) if outcome and outcome[1]]
    windows = [e for e in events if e["event_type"] == "decision_requested" and e["payload"]["actor_id"] == B]
    chosen = 0
    departure = []
    for n, (face, index, window) in enumerate(sorted(zip(faces, indices, windows, strict=True))):
        state = window["payload"]["payload"]["stratagem_context"]["trigger_payload"]["dice_roll_state"]
        alive, injured = survivors(), survivors(1)
        body = prior.saves.allocation(events, state, index, alive)
        body["allocation_context"].update(alive_model_ids=alive, wounded_model_ids=injured,
                                          already_allocated_model_ids=alive if n or allocated else [])
        order, pos = allocation_order(alive, chosen, deep)
        forced = injured or (alive if len(alive) == 1 else [])
        if forced:
            model, = forced
        else:
            if wrong_choice == (number, chosen):
                pos = -1 - pos
            model = order[pos]
            chosen += 1
        options = [dict(option_id=m, label=m, payload=dict(submission_kind=probe.ALLOCATE_MODEL, selected_model_id=m))
                   for m in (order if viewer == B else reversed(order))]
        asked = dict(request_id=alias("request"), actor_id=B, decision_type=probe.ALLOCATE_MODEL,
                     options=options, payload=body)
        if not forced:
            request(asked)
            events.extend(departure)
            departure.clear()
        # Reuse one die's save, damage and removal fixture. A forced model
        # has neither a requested decision nor a record in the player delta.
        wound, = [e for e in events if e["event_type"] == STEP and e["payload"]["step"] == "wound"
                  and e["payload"]["attack_index"] == index]
        source = meta, data, dict(delta, events=[window, wound, dict(event_type="decision_requested", payload=asked)])
        with patch.dict(first.BASE, {viewer: first.BASE[viewer] + number * 10000 + n * 2000}):
            single = (MISS, WOUND) if index else (WOUND, MISS)
            tail = prior.tail(viewer, source, deep, single, (face,), (passed[n],), MODELS.index(model),
                              damage_only=True)
        events.extend(tail[2]["events"][int(bool(forced)):])
        if not chosen and events[-1]["event_type"] == "primary_battlefield_departure_recorded":
            departure.append(events.pop())
        after = tail[1]["projection"]
        cards[model] = after["model_display_by_id"][model]
        pieces = view["battlefield_view"]["authoritative"]["models_by_id"]
        pieces[model] = after["battlefield_view"]["authoritative"]["models_by_id"][model]
    completed = dict(game_id=first.GAME, battle_round=1, active_player_id=A, phase="shooting",
                     attack_phase="shooting", sequence_id=selected["payload"]["sequence_id"],
                     attacking_unit_instance_id=declare.SCOUT, model_instance_ids=[shot["attacker_model_instance_id"]])
    events.append(dict(event_type="attack_sequence_models_attacked", event_id=alias("event"), payload=completed))
    used = selected["selected_option_id"]
    pending["request_id"] = alias("request")
    pending["options"] = [o for o in reversed(pending["options"]) if o["option_id"] != used]
    pending["payload"]["group_ids"].remove(used)
    pending["interaction"]["constraints"]["candidate_option_ids"] = [o["option_id"] for o in pending["options"]]
    request(probe.fresh.decision(pending))
    events.extend(departure)
    meta["lifecycle_status"]["pending_request_id"] = pending["request_id"]
    view["battlefield_view"]["interaction"]["request_id"] = pending["request_id"]
    return declare.pair.skip.finish(meta, data, delta)


@cache
def pages(viewer, deep, specs, wrong_group=None, wrong_choice=None):
    result = [opening(viewer, deep)]
    allocated = False
    for number, spec in enumerate(specs, 1):
        result.append(rifle(result[-1], viewer, deep, number, spec, allocated, wrong_group, wrong_choice))
        allocated |= bool(spec[1])
    return result


def check_target_interruption(case, receipt, mode, *, deep, after):
    before = receipt.read_bytes()
    for viewer in (A, B):
        for pending in (True, False):
            with case.subTest(mode=mode, viewer=viewer, after=after, pending=pending), \
                    redirect_stdout(io.StringIO()) as interrupted:
                case.stage(deep, (LOSS,) * after)
                meta, data, delta = case.pages[viewer][after]
                events = delta["events"]
                # The request immediately after this casualty and rifle completion
                # can be superseded in the projection. Check its history independently.
                i, = [n + 1 for n, event in enumerate(events)
                      if event["event_type"] == "attack_sequence_models_attacked"]
                case.assertEqual(events[i]["event_type"], "decision_requested")
                offer = events[i]["payload"]
                case.assertEqual(offer["decision_type"], probe.GROUP)
                case.assertEqual(len(offer["options"]), 5 - after)
                offer.update(decision_type="select_target_replacement", payload={},
                             options=[dict(option_id="decline_target_replacement", label="Decline replacement",
                                           payload=dict(target_ids=None))])
                if pending:
                    del events[i + 1:]
                    meta["lifecycle_status"].update(decision_type=offer["decision_type"],
                                                    pending_request_id=offer["request_id"])
                    view = data["projection"]
                    view["pending_decision"].update(deepcopy(offer))
                    view["battlefield_view"]["interaction"]["request_id"] = offer["request_id"]
                    declare.pair.skip.finish(meta, data, delta)
                with case.assertRaisesRegex(SystemExit, "select_target_replacement.*unanswered.*incomplete"):
                    probe.run([mode, str(receipt)])
                case.assertEqual(case.index, after)
                reads = [A, A, A, B, B, B] * after + ([A] * 3 if viewer == B else [])
                case.assertEqual(case.calls, reads + [viewer] * (2 if pending else 3))
                case.assertNotIn("PASS", interrupted.getvalue())
                case.assertEqual(receipt.read_bytes(), before)


class PairScoutLoop495(unittest.TestCase):
    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=first.SESSION))
        self.responses = {p: declare.board(declare.pair.replies(p)) for p in (A, B)}
        self.saved = probe.prepare(pair=True, in_range=True)

    def stage(self, deep=False, specs=(INJURY, HANDOFF, PASS), **kwargs):
        stage_history(self, pages, deep, specs, **kwargs)

    def get(self, viewer, path):
        if hasattr(self, "pages"):
            self.responses = {p: self.pages[p][self.index] for p in (A, B)}
            if path.startswith(f"/sessions/{first.SESSION}/events?"):
                self.calls.append(viewer)
                cursor = (self.pages[viewer][self.index - 1][0]["event_cursor"] if self.index
                          else self.saved["baseline"][viewer]["cursor"])
                self.assertEqual(path, f"/sessions/{first.SESSION}/events?cursor={cursor}&limit=500")
                return self.responses[viewer][2]
        return declare.PairDeclare495.get(self, viewer, path)

    def advance(self):
        self.index += 1
        self.assertLessEqual(self.index, 3)
        self.assertEqual(self.calls, [A, A, A, B, B, B] * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots = probe.verify_pair_scout_loop(self.saved, mode)
        self.assertEqual((self.index, self.calls), (3, [A, A, A, B, B, B] * 4))
        return shots

    def test_both_orders_require_three_complete_rifles_and_stop_at_two(self):
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            for specs in ((EMPTY,) * 3, (PASS,) * 3, (LOSS,) * 3, (INJURY, HANDOFF, PASS)):
                with self.subTest(deep=deep, specs=specs):
                    self.stage(deep, specs)
                    event = self.pages[A][0][2]["events"][0]
                    old, copied = clone_history(((self.saved, self.pages), event))
                    # Keep shared references within the snapshot, but isolate
                    # the payload from mutations made by the verifier.
                    self.assertIs(copied, old[1][A][0][2]["events"][0])
                    self.assertIsNot(copied["payload"], event["payload"])
                    shots = self.verify(mode)
                    self.assertEqual(old, (self.saved, self.pages))
                    self.assertEqual([s["pool"] for s in shots], [1, 3, 0] if deep else [3, 1, 4])
                    for viewer in (A, B):
                        sizes = [len(page[2]["events"]) for page in self.pages[viewer]]
                        self.assertTrue(all(size <= 128 for size in sizes))
                        self.assertGreater(sum(sizes), 128)
                        self.assertEqual([len(page[2]["events"][-1]["payload"]["options"])
                                          for page in self.pages[viewer]], [5, 4, 3, 2])

    def test_wounded_scout_dies_before_first_explicit_choice_then_two_new_choices(self):
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            self.stage(deep)
            shots = self.verify(mode)
            first_hit, = shots[0]["allocations"]
            forced, asked = shots[1]["allocations"]
            last = shots[2]["allocations"]
            self.assertEqual((first_hit["remaining"], forced["remaining"]), (1, 0))
            self.assertEqual((forced["chosen"], forced["model"]), (False, first_hit["model"]))
            self.assertEqual((forced["outcome"][0], asked["outcome"][0]), (2, 1))
            self.assertTrue(asked["chosen"])
            survivors = [m for m in MODELS if m != forced["model"]]
            self.assertEqual(asked["model"], survivors[0 if deep else 1])
            self.assertEqual([a["model"] for a in last], [asked["model"], survivors[2 if deep else 1]])
            self.assertTrue(all(a["chosen"] for a in last))
            for viewer in (A, B):
                events = self.pages[viewer][2][2]["events"]
                body, = [e["payload"]["payload"] for e in events if e["event_type"] == "decision_requested"
                         and e["payload"]["decision_type"] == probe.ALLOCATE_MODEL]
                self.assertEqual(body["allocation_group"]["model_ids"], MODELS)
                self.assertEqual(body["legal_model_ids"], survivors)
                with patch.dict(body, legal_model_ids=MODELS), self.assertRaisesRegex(SystemExit, "Scout model choice"):
                    self.verify(mode)

    def test_primary_departure_follows_the_boundary_that_records_the_casualty(self):
        for specs, before in (((LOSS, LOSS, LOSS), "model_destroyed"),
                              ((INJURY, INJURY, EMPTY), "decision_requested"),
                              ((INJURY, HANDOFF, PASS), "decision_requested")):
            self.stage(specs=specs)
            self.verify()
            for viewer in (A, B):
                events = self.pages[viewer][2][2]["events"]
                i, = [i for i, event in enumerate(events) if event["event_type"] == "primary_battlefield_departure_recorded"]
                self.assertEqual(events[i - 1]["event_type"], before)
                if specs[1] == INJURY:
                    self.assertEqual(i, len(events) - 1)
                elif specs[1] == HANDOFF:
                    self.assertEqual(events[i + 1]["event_type"], "decision_recorded")
                else:
                    first = self.pages[viewer][1][2]["events"]
                    prior_edge = first[-3]["payload"]["primary_battlefield_departure_state"]
                    edge = events[i]["payload"]["primary_battlefield_departure_state"]
                    with patch.dict(edge, departure_id=prior_edge["departure_id"]), \
                            self.assertRaisesRegex(SystemExit, "repeated Scout departure"):
                        self.verify()
                swapped = events.copy()
                swapped[i], swapped[i - 1] = swapped[i - 1], swapped[i]
                with patch.dict(self.pages[viewer][2][2], events=swapped), self.assertRaises(SystemExit):
                    self.verify()

    def test_delayed_first_allocation_then_tied_saves_stay_on_the_wounded_model(self):
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            self.stage(deep, (((MISS, FAIL), (), ()), INJURY, ((WOUND, WOUND), (5, 5), (True, True))))
            shots = self.verify(mode)
            self.assertFalse(shots[0]["allocations"])
            injury, = shots[1]["allocations"]
            resolved = shots[2]["allocations"]
            self.assertEqual([a["outcome"][0] for a in resolved], [1, 2])
            self.assertTrue(all(not a["chosen"] and a["model"] == injury["model"]
                                and a["remaining"] == 1 for a in resolved))

    def test_only_the_current_actor_order_counts_and_choices_reset_each_rifle(self):
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            for bad in (dict(wrong_group=2), dict(wrong_group=3), dict(wrong_choice=(2, 0)),
                        dict(wrong_choice=(3, 0)), dict(wrong_choice=(3, 1))):
                with self.subTest(deep=deep, bad=bad), self.assertRaisesRegex(SystemExit, "finite answer"):
                    self.stage(deep, **bad)
                    self.verify(mode)
        self.stage()
        # A's history is internally consistent but uses another defender.
        self.pages[A] = pages(A, False, (INJURY, HANDOFF, PASS), wrong_choice=(3, 1))
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            self.verify()

    def test_each_cursor_bridge_and_terminal_request_belong_to_this_viewer(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            start = self.pages[viewer][0][0]
            for index in (1, 2, 3):
                meta, data, delta = self.pages[viewer][index]
                view = data["projection"]
                before = self.pages[other][index - 1][0]
                for row, change in (
                    (delta, dict(from_revision=delta["from_revision"] + 1)),
                    (delta, dict(supplied_cursor=before["event_cursor"])),
                    (delta, dict(next_cursor=start["event_cursor"])),
                    (delta, dict(projection_state_hash=start["projection_state_hash"])),
                    (delta, dict(has_more=True)), (delta, dict(resync_required=True)),
                    (delta, dict(visibility_role="administrator")), (meta["visibility"], dict(player_id=other)),
                    (view, dict(viewer_player_id=other)), (view, dict(active_player_id=B)),
                    (view, dict(battle_round=2)), (view, dict(current_battle_phase="movement")),
                    (view["public_command_point_ledgers"][0], dict(command_points=0)),
                    (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                    (view["public_secondary_mission_card_states"][3], dict(status="discarded")),
                    (view["primary_rules_unit_turn_start_snapshots"][0], dict(source_id="stale")),
                    (view["pending_decision"], dict(options=[])),
                ):
                    with self.subTest(viewer=viewer, page=index, field=next(iter(change))), patch.dict(row, change), \
                            self.assertRaises(SystemExit):
                        self.verify()
                with patch.dict(data, revision_retention_limit=129), patch.dict(delta, revision_retention_limit=129), \
                        self.assertRaisesRegex(SystemExit, "repeated or changed"):
                    self.verify()
            with patch.dict(meta, event_cursor=start["event_cursor"]), patch.dict(data, event_cursor=start["event_cursor"]), \
                    patch.dict(delta, next_cursor=start["event_cursor"]), self.assertRaisesRegex(SystemExit, "repeated or changed"):
                self.verify()

    def test_aliases_rolls_declines_removals_and_rifle_bindings_survive_page_boundaries(self):
        self.stage()
        for viewer in (A, B):
            start, first_page, second, last = self.pages[viewer]
            old = first_page[2]["events"]
            current = second[2]["events"]
            final = last[2]["events"]
            removal, = [e["payload"] for e in current if e["event_type"] == "model_destroyed"]
            casualty = removal["model_instance_id"]
            view = last[1]["projection"]
            dead = view["battlefield_view"]["authoritative"]["models_by_id"][casualty]
            history = start[2]["events"]
            window = current[3]["payload"]["payload"]["opportunity_window"]
            earlier = old[3]["payload"]["payload"]["opportunity_window"]
            use, = [o for o in current[3]["payload"]["options"] if o["option_id"] != probe.DECLINE]
            save = prior.saves.wounds.steps(current, "save")[0]["payload"]
            step, = prior.saves.wounds.steps(current, "allocate")
            for row, change in (
                (current[0], dict(event_id=old[0]["event_id"])),
                (current[1], dict(event_id=history[-1]["event_id"])),
                (current[1]["payload"], dict(roll_id=old[2]["payload"]["roll_id"])),
                (current[0]["payload"], dict(record_id=old[0]["payload"]["record_id"])),
                (current[0]["payload"]["result"], dict(result_id=old[0]["payload"]["result"]["result_id"])),
                (current[0]["payload"], dict(request=old[0]["payload"]["request"])),
                (current[4]["payload"]["result"], dict(selected_option_id=use["option_id"])),
                (current[5]["payload"], dict(player_id=B)), (window, dict(anchor_event_ids=earlier["anchor_event_ids"])),
                (window, dict(state_hash=earlier["state_hash"])),
                (use["payload"]["catalog_record"], dict(record_id="view-record-" + "e" * 64)),
                (step["payload"]["allocation_context"], dict(wounded_model_ids=[])),
                (step["payload"]["allocation_group"], dict(already_allocated_model_ids=[])),
                (save, dict(allocated_model_id=MODELS[4])), (removal, dict(damage_event_id=old[0]["event_id"])),
                (removal["removal_record"], dict(source_step="hit")), (dead, dict(state="placed")),
                (dead, dict(pose=removal["destroyed_model_placement"]["pose"])),
                (view["model_display_by_id"][casualty], dict(wounds_remaining=1)),
                (final[-2]["payload"], dict(model_instance_ids=[])),
                (final[-1]["payload"]["payload"], dict(group_ids=old[-1]["payload"]["payload"]["group_ids"])),
                (final[-1]["payload"]["options"][0]["payload"]["gathered_group"], dict(pool_indices=[3])),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_no_skipping_a_page_replaying_an_offer_or_answering_a_fourth_group(self):
        self.stage()
        with self.assertRaisesRegex(SystemExit, "loop mode"):
            self.verify(prior.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        with patch("builtins.input", return_value="skip"), redirect_stdout(io.StringIO()), \
                self.assertRaisesRegex(SystemExit, "empty line"):
            probe.verify_pair_scout_loop(self.saved, SCOUT_FIRST)
        for viewer in (A, B):
            start, one, two, last = self.pages[viewer]
            for skipped in ([start, two, two, last], [start, one, one, last]):
                with patch.dict(self.pages, {viewer: skipped}), self.assertRaises(SystemExit):
                    self.verify()
            meta, data, delta = deepcopy(last)
            view = data["projection"]
            key = start[2]["events"][-1]["payload"]["request_id"]
            meta["lifecycle_status"]["pending_request_id"] = key
            view["pending_decision"]["request_id"] = key
            view["battlefield_view"]["interaction"]["request_id"] = key
            delta["events"][-1]["payload"]["request_id"] = key
            with patch.dict(self.pages, {viewer: [start, one, two, (meta, data, delta)]}), \
                    self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                self.verify()
            extra = deepcopy(last)
            extra[2]["events"].append(dict(event_id="view-event-" + "c" * 64, event_type="decision_recorded", payload={}))
            declare.pair.skip.finish(*extra)
            with patch.dict(self.pages, {viewer: [start, one, two, extra]}), self.assertRaisesRegex(SystemExit, "answered"):
                self.verify()

    def test_cli_keeps_receipt_private_and_reports_only_after_the_third_enter(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        before = receipt.read_bytes()
        output = self.enterContext(redirect_stdout(io.StringIO()))
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            self.stage(deep)
            probe.run([mode, str(receipt)])
        self.stage()
        del self.pages[B][3][2]["events"][0]["payload"]["result"]["result_id"]
        with self.assertRaises(SystemExit) as error:
            probe.run([SCOUT_FIRST, str(receipt)])
        self.assertEqual(receipt.read_bytes(), before)
        report = output.getvalue()
        self.assertEqual(report.count("PASS - both histories"), 2)
        for n in (4, 3, 2):
            self.assertEqual(report.count(f"Press Enter with A's {n} remaining groups unanswered."), 3)
        for text in ("first displayed group three times", "last displayed group three times",
                     "B made 4 allocation choices", "Core handled 1 automatically", "B lost 1 Scout.",
                     "1 CP and 0 VP each", "A's two remaining groups unanswered."):
            self.assertIn(text, report)
        for private in ("synthetic", "view-", first.SESSION, prior.TARGET, prior.UNIT, str(root)):
            self.assertNotIn(private, report + str(error.exception))

        check_target_interruption(self, receipt, SCOUT_FIRST, deep=False, after=1)
        check_target_interruption(self, receipt, DEEP_FIRST, deep=True, after=3)
