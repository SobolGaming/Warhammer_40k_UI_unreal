"""Synthetic seventh-hit and first Wound checks. No Core process."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_fight_wound.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_melee_declaration.py")))
A, B, GAME, SESSION = prior.A, prior.B, prior.GAME, prior.SESSION
DECLINE = "decline_stratagem_window"
HIT, WOUND = "attack_sequence.hit", "attack_sequence.wound"
SCHEMA = "decision-request-view-v6-viewer-identities"
LEDGERS = {p: dict(player_id=p, command_points=1, transactions=[]) for p in (A, B)}
STRIKE = check.digest(["seq", "profile:strike"])


def die(index, face, kind=HIT):
    label = "Hit" if kind == HIT else "Wound"
    spec = dict(actor_id=B, expression=dict(quantity=1, sides=6, modifier=0), roll_type=kind, reroll_forbidden_rule_ids=[],
                reason=f"{label} roll for profile:strike attack seq:pool-001:attack-{index + 1:03d}")
    payload = dict(spec=spec, roll_id=f"{label}-die-{index}", values=[face], total=face, source="rng")
    return dict(event_type="dice_rolled", event_id=f"{label}-event-{index}", payload=payload)


def offer(event):
    # Give every copy in the existing synthetic opportunity a consistent die and window.
    roll = event["payload"]
    aliases = {"die-1": roll["roll_id"], "window": "window-" + event["event_id"],
               "event-8": event["event_id"], HIT: roll["spec"]["roll_type"]}

    def bind(value):
        if isinstance(value, dict):
            return {key: bind(v) for key, v in value.items()}
        if isinstance(value, list):
            return [bind(v) for v in value]
        return aliases.get(value, value)

    request = bind(prior.offer(roll))
    request["request_id"] = "request-" + event["event_id"]
    ui = dict(interaction_kind="opportunity_window", submission_kind="finite",
              constraints=dict(candidate_option_ids=[prior.REROLL, DECLINE]))
    return dict(request, schema_version=SCHEMA, interaction=ui, is_parameterized=False)


def row(request, revision):
    return dict(request=request["request_id"], revision=revision, cursor=f"cursor-{revision}",
                decision=check.digest(check.roll.decision_fields(request)), rows=check.digest(prior.models),
                ledgers=check.digest(LEDGERS))


def transition(index, request, result, revision, following, wounds=()):
    issued = check.roll.decision_fields(request)
    ctx = issued["payload"]["stratagem_context"]
    state = ctx["trigger_payload"]["dice_roll_state"]
    decline, = (o for o in issued["options"] if o["option_id"] == DECLINE)
    answer = dict(actor_id=B, request_id=issued["request_id"], result_id=f"declined-{index}",
                  decision_type="use_stratagem", selected_option_id=DECLINE, payload=deepcopy(decline["payload"]))
    record = dict(record_id=f"record-{index}", request=issued, result=answer)
    declined = dict(prior.TURN, active_player_id=B, player_id=B, trigger_kind="after_dice_roll",
                    timing_window_id=ctx["timing_window_id"], request_id=issued["request_id"],
                    result_id=answer["result_id"], decision_type="use_stratagem")
    detail = dict(roll_state=deepcopy(state), weapon_profile_id="profile:strike", skipped=False, generated_hits=1,
                  modifier=0, capped_modifier=0,
                  unmodified_roll=state["current_total"], final_roll=state["current_total"], is_psychic_attack=False,
                  selected_weapon_ability_ids=[], successful=result != "miss", critical=result == "critical hit")
    step = dict(step="hit", pool_index=0, attack_index=index, sequence_id="seq", payload=detail,
                attack_context_id=f"seq:pool-001:attack-{index + 1:03d}")
    rows = [("decision_recorded", record), ("stratagem_window_declined", declined), ("attack_sequence_step", step)]
    if result == "critical hit":
        rows.append(("attack_sequence_step", dict(deepcopy(step), step="critical_hit")))
    events = [dict(event_type=kind, event_id=f"hit-{index}-{i}", payload=value) for i, (kind, value) in enumerate(rows)]
    if following is None:
        events.append(dict(event_type="melee_attack_sequence_completed", event_id="complete", payload={}))
    else:
        events.extend(wounds)
        events.append(dict(event_type="decision_requested", event_id=f"offer-{index}",
                           payload=deepcopy(check.roll.decision_fields(following))))
    return [dict(e, sequence_number=i) for i, e in enumerate(events, revision + 1)]


def history(result="hit", previous=(2, 3, 5)):
    face = {"hit": 4, "critical hit": 6, "miss": 1}[result]
    issued = offer(die(6, face))
    before = dict(row(issued, 90), successes=list(previous), strike=STRIKE, face=face, cost=1,
                  requests=[check.digest(f"request-Hit-event-{i}") for i in range(7)],
                  windows=[check.digest(f"window-Hit-event-{i}") for i in range(7)],
                  rolls=[check.digest(f"Hit-die-{i}") for i in range(7)])
    wounds = [die(i, 3, WOUND) for i in previous]
    if result != "miss":
        wounds.append(die(6, 4, WOUND))
    following = offer(wounds[0]) if wounds else None
    events = transition(6, issued, result, 90, following, wounds)
    return events, before, following


class FightWoundTests(unittest.TestCase):
    def setUp(self):
        self.events, self.before, self.request = history()
        self.record, self.declined, self.step = (e["payload"] for e in self.events[:3])
        self.detail = self.step["payload"]
        self.asked = self.events[-1]["payload"]

    def reject(self, *changes, pending=False):
        for obj, key, value in changes:
            with self.subTest(field=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                request = {**self.request, **self.asked} if pending else self.request
                check.check_events(self.events, GAME, self.before, request)

    def test_last_hit_miss_or_critical_and_wounds_in_core_order(self):
        for result in ("hit", "miss", "critical hit"):
            with self.subTest(result=result):
                events, before, request = history(result)
                self.assertEqual(check.check_events(events, GAME, before, request), dict(result=result, face=3, cost=1))
        events, before, request = history("hit", ())
        self.assertEqual(check.check_events(events, GAME, before, request)["face"], 4)

    def test_bound_to_the_last_issued_decline(self):
        result = self.record["result"]
        self.reject((self.before, "decision", "stale"), (self.before, "revision", 91), (self.before, "strike", "other"),
                    (result, "selected_option_id", prior.REROLL), (result, "actor_id", A),
                    (result["payload"]["opportunity_submission"], "revision", True),
                    (self.declined, "result_id", "other"), (self.declined, "timing_window_id", "other"))

    def test_strike_step_binds_last_hit_and_source(self):
        self.reject((self.step, "attack_index", 5), (self.step, "attack_context_id", "seq:pool-001:attack-006"),
                    (self.step, "pool_index", False), (self.detail, "weapon_profile_id", "profile:sweep"),
                    (self.detail, "final_roll", 6), (self.detail, "modifier", False), (self.detail, "capped_modifier", 1),
                    (self.detail, "successful", 1), (self.detail, "critical", True), (self.detail, "generated_hits", True),
                    (self.detail["roll_state"]["original_result"], "roll_id", "Hit-die-5"), (self.detail, "skipped", 0))

    def test_critical_requires_its_corresponding_event(self):
        events, before, request = history("critical hit")
        for obj, key, value in ((events[3]["payload"], "step", "hit"), (events[3]["payload"], "attack_index", 1),
                                (events[2]["payload"]["payload"], "critical", False)):
            with self.subTest(field=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                check.check_events(events, GAME, before, request)

    def test_no_missing_or_additional_rolls_or_spend(self):
        extra = dict(self.events[3], event_id="extra", event_type="command_points_spent")
        for events in (self.events[:-1], self.events[:4] + self.events[5:], self.events[:-1] + [extra, self.events[-1]]):
            consecutive = [dict(e, sequence_number=i) for i, e in enumerate(events, 91)]
            with self.assertRaises(SystemExit):
                check.check_events(consecutive, GAME, self.before, self.request)
        self.reject((self.events[3], "event_id", self.events[1]["event_id"]), (self.events[4], "sequence_number", True))

    def test_all_wound_dice_match_successful_hit_contexts(self):
        first, second = (e["payload"] for e in self.events[3:5])
        self.reject((second, "roll_id", first["roll_id"]), (second, "roll_id", "Hit-die-1"),
                    (second["spec"], "reason", first["spec"]["reason"]), (second["spec"], "actor_id", A),
                    (second["spec"]["expression"], "quantity", True), (second["spec"], "roll_type", HIT),
                    (second, "values", [True]), (second, "total", 0), (self.before, "successes", [0, 3, 5]))

    def test_first_wound_offer_not_a_later_equal_face(self):
        wrong = offer(self.events[4])
        self.events[-1]["payload"] = check.roll.decision_fields(wrong)
        with self.assertRaises(SystemExit):
            check.check_events(self.events, GAME, self.before, wrong)

    def test_pending_actor_context_and_cost(self):
        use = self.asked["options"][0]["payload"]
        ctx = self.asked["payload"]["stratagem_context"]
        self.reject((self.request, "request_id", "stale"), (self.request, "is_parameterized", 0))
        self.reject((self.asked, "actor_id", A), (ctx, "active_player_id", A),
                    (self.asked, "request_id", "request-Hit-event-2"), (ctx, "timing_window_id", "window-Hit-event-3"),
                    (ctx["trigger_payload"], "roll_type", HIT), (use["target_binding"], "target_player_id", A),
                    (use["catalog_record"]["definition"], "command_point_cost", True), pending=True)

    def run_preparation(self, *, wrong_die=False):
        dice = [die(i, face) for i, face in enumerate((1, 1, 6, 3, 2, 4, 4))]
        requests = [offer(d) for d in dice]
        results = ["miss", "miss", "critical hit", "hit", "miss", "hit"]
        if wrong_die:
            requests[1] = offer(die(20, 1))
        revisions = {A: 70, B: 45}
        rows = {p: dict(row(requests[0], revisions[p]), strike=STRIKE, face=1, cost=1, defender_offered=True, summary={"viewer": p})
                for p in (A, B)}
        commands, reads, histories = [], [], []
        for i, result in enumerate(results):
            decline = dict(submission_kind="finite_option", option_id=DECLINE)
            commands.append(call(SESSION, B, revisions[B], decline, requests[i]["request_id"]))
            for p in (A, B):
                events = transition(i, requests[i], result, revisions[p], requests[i + 1])
                histories.append(events)
                revisions[p] = events[-1]["sequence_number"]
                reads.append((row(requests[i + 1], revisions[p]), dict(game_id=GAME), requests[i + 1]))

        def prepare(*, capture, decline_terror):
            self.assertFalse(decline_terror)
            capture.update({p: (requests[0], dice) for p in (A, B)})
            return dict(session_id=SESSION, baseline=rows)

        with patch.object(check.hit, "prepare", side_effect=prepare), patch.object(check.core, "command") as submit, \
                patch.object(check.pile, "snapshot", side_effect=reads) as snapshot, \
                patch.object(check.pile.multi, "viewer_events", side_effect=histories) as read:
            if wrong_die:
                with self.assertRaises(SystemExit):
                    check.prepare()
                self.assertEqual(submit.call_args_list, commands[:1])
                return
            saved = check.prepare()
            self.assertEqual(submit.call_args_list, commands)
            self.assertEqual(snapshot.call_count, 12)
            self.assertEqual(read.call_count, 12)
            for p in (A, B):
                before = saved["baseline"][p]
                self.assertEqual(before["summary"], {"viewer": p})
                self.assertIs(before["defender_offered"], True)
                self.assertEqual(before["successes"], [2, 3, 5])
                self.assertEqual(before["revision"], revisions[p])
                self.assertEqual(before["decision"], check.digest(check.roll.decision_fields(requests[6])))
                self.assertEqual((before["face"], before["cost"]), (4, 1))

    def test_prepare_only_six_declines_on_current_b_revisions(self):
        self.run_preparation()

    def test_wrong_hit_with_same_face_stops_before_next_command(self):
        self.run_preparation(wrong_die=True)

    def run_verification(self, *, missed=False):
        events, before, request = history("miss", ()) if missed else history()
        saved = dict(session_id=SESSION, baseline={A: dict(before, revision=123), B: before})

        def projection(session, viewer):
            rev = saved["baseline"][viewer]["revision"] + len(events)
            view = dict(game_id=GAME, viewer_player_id=viewer, projection_state_hash="a" * 64, active_player_id=B,
                        stage="battle", battle_round=1, current_battle_phase="fight", current_setup_step=None,
                        pending_decision=request, pending_proposal=None,
                        public_command_point_ledgers=list(LEDGERS.values()),
                        battlefield_view=dict(authoritative=dict(models_by_id=prior.models)))
            return rev, view

        def delta(session, viewer, original, snapshot, view):
            self.assertIs(original, saved["baseline"][viewer])
            return [dict(e, sequence_number=i) for i, e in enumerate(events, original["revision"] + 1)]

        with patch.object(check.core, "projection", side_effect=projection), \
                patch.object(check.core, "command") as submit, \
                patch.object(check.pile.multi, "viewer_events", side_effect=delta) as read:
            if missed:
                with self.assertRaisesRegex(SystemExit, "UNTESTED"):
                    check.verify(saved)
            else:
                self.assertEqual(check.verify(saved), dict(face=3, cost=1, result="hit"))
            self.assertEqual(read.call_count, 2)
            for viewer in (A, B):
                for key, value in (("rows", "e" * 64), ("ledgers", "e" * 64), ("face", True), ("successes", [True])):
                    with self.subTest(viewer=viewer, key=key), patch.dict(saved["baseline"][viewer], {key: value}):
                        with self.assertRaisesRegex(SystemExit, "failed"):
                            check.verify(saved)
            submit.assert_not_called()

    def test_both_viewers_unchanged_and_verification_never_submits(self):
        self.run_verification()

    def test_all_misses_is_explicitly_untested_without_a_retry(self):
        self.run_verification(missed=True)


if __name__ == "__main__":
    unittest.main()
