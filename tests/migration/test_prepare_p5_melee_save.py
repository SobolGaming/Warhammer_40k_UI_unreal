"""Synthetic first-save tests. All history and projection reads are local fixtures."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import Mock, patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_melee_save.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_return_fight.py")))
casualty = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_melee_damage.py")))
A, B, GAME, SESSION = prior.A, prior.B, prior.GAME, prior.SESSION
models, units, digest = prior.models, prior.units, prior.digest


def prepare():
    dice, snapshots, hit, save = prior.setup()
    for row, view, request in snapshots:
        rows = {models[p]: dict(pose=check.pile.pose(prior.POSES[p]), state="placed") for p in (A, B)}
        row.update(rows=digest(rows))
        view["battlefield_view"]["authoritative"].update(models_by_id=rows)

    def start(*, capture, decline_terror):
        if not decline_terror:
            raise AssertionError("Both sides must decline Terror")
        capture.update({p: deepcopy((snapshots[0][2], dice)) for p in (A, B)})
        return dict(session_id=SESSION, baseline={p: deepcopy(snapshots[0][0]) for p in (A, B)})

    with patch.object(check.fight.hit, "prepare", side_effect=start), patch.object(check.core, "command") as sent, \
            patch.object(check.pile.multi, "viewer_events", side_effect=[hit, hit]), \
            patch.object(check.fight, "snapshot", side_effect=AssertionError("Unexpected verification")), \
            patch.dict(check.fight.pay.__globals__, snapshot=Mock(side_effect=[s for s in snapshots[:2] for _ in (A, B)])):
        saved = check.prepare()
        sent.assert_called_once_with(SESSION, B, snapshots[0][0]["revision"],
                                     dict(submission_kind="finite_option", option_id=snapshots[0][2]["options"][0]["option_id"]),
                                     snapshots[0][0]["request"])
        return saved, save, snapshots[2]


def verify(saved, history, after, other=None):
    with patch.object(check.fight, "snapshot", side_effect=[after, after]), \
            patch.object(check.pile.multi, "viewer_events", side_effect=[history, other if other is not None else history]), \
            patch.object(check.core, "command") as sent:
        result = check.verify(saved)
        sent.assert_not_called()
        return result


def death(collateral=False, before_paid=False):
    saved, history, (row, view, _) = prepare()
    baseline = saved["baseline"]
    for before in baseline.values():
        before.update(health={A: [20, 4], B: [20, 7]})
    first = history[:8]
    save, damage = [e["payload"] for e in first[6:]]
    damage["payload"]["damage_application"].update(starting_wounds_remaining=4, final_wounds_remaining=0, destroyed=True)
    if before_paid:
        # The original paid die is replaced with a two. A lower, later die is resolved first and kills A.
        context = "seq:pool-001:attack-002"
        throw = save["payload"]
        original = deepcopy(throw["roll_state"]["original_result"])
        original.update(roll_id="lower", values=[1], total=1)
        original["spec"]["reason"] = f"invulnerable save for {models[A]} from {context}"
        for before in baseline.values():
            before["saves"].append(dict(index=1, face=1, die=digest(original)))
        state = dict(original_result=original, current_total=1, current_values=[1], result_override=None, rerolls=[])
        for detail in (throw, damage["payload"]["saving_throw"]):
            detail.update(unmodified_roll=1, final_roll=1, resolution_rule="unmodified_1", roll_state=deepcopy(state))
        for step in (save, damage):
            step.update(attack_context_id=context, attack_index=1)
    attacked, complete, *rest = prior.completion(B)
    removal = prior.rebind(casualty.destroyed(collateral, attacked),
                            {"event-5": first[-1]["event_id"], "seq:pool-001:attack-006": save["attack_context_id"]})
    start = first[-1]["sequence_number"]
    source = f"e{start + len(removal)}"
    turn = dict(prior.TURN, active_player_id=B)
    left = dict(turn, departure_id="left", owner_player_id=A, removal_kind="destroyed", rules_unit_instance_id=units[A],
                removed_model_instance_ids=[models[A]])
    loss = dict(turn, source_model_destroyed_event_id=source, destroyed_player_id=A, destroying_player_id=B,
                destroyed_unit_instance_id=units[A], source_battlefield_departure_ids=["left"])
    departure = dict(turn, primary_battlefield_departure_state=left)
    destroyed = dict(turn, source_model_destroyed_event_id=source, primary_unit_destruction_state=loss)
    (_, asked), (_, opened) = prior.movement(B)[:2]
    for context in (asked["payload"]["proposal_request"]["context"], opened["context"]):
        context.update(legal_consolidation_modes=["objective"])
    limits = dict(candidate_option_ids=[check.pile.SUBMIT], entity_kinds=["unit", "model"],
                  proposal_schema_ref="proposal-payload.schema.json#/$defs/fight_movement",
                  submission_schema_ref="parameterized-submission.schema.json")
    ui = dict(interaction_kind="path_editor", submission_kind="parameterized", proposal_kind="consolidate",
              selected_entity_ids=[units[B]], constraints=limits)
    request = dict(asked, interaction=ui, is_parameterized=True)
    rows = [*removal, complete, ("primary_battlefield_departure_recorded", departure),
            ("primary_unit_destruction_recorded", destroyed), *rest, ("fight_step_completed", prior.stage(3)),
            ("decision_requested", asked), ("fight_movement_requested", opened)]
    first.extend(prior.events(rows, start))
    row.update(request=request["request_id"], decision=digest(asked), revision=start + len(rows), rows=baseline[A]["removed"],
               health={A: [20, 0], B: [20, 3 if collateral else 7]})
    return saved, first, (row, view, request)


class SaveTests(unittest.TestCase):
    def test_only_b_pays_during_setup(self):
        saved, _, _ = prepare()
        self.assertLess(len(json.dumps(saved).encode()), 8192)
        for row in saved["baseline"].values():
            self.assertEqual((row["face"], row["cost"]), (4, 1))
            self.assertEqual(row["health"][A], [20, 13])

    def test_failed_save_survivor(self):
        result = verify(*prepare())
        self.assertEqual((result["original"], result["replacement"], result["successful"]), (4, 2, False))
        self.assertEqual(result["remaining"], {A: 9, B: 11})
        self.assertEqual((result["actor"], result["decision"]), (A, check.fight.ACTIVATE))

    def test_successful_save_prevents_damage(self):
        saved, events, after = prepare()
        save, damage = [e["payload"]["payload"] for e in events[6:8]]
        for throw in (save, damage["saving_throw"]):
            throw.update(successful=True, target_number=2, resolution_rule="armour_save")
            throw["option"]["characteristic_target_number"] = 2
        save["save_options"] = [save["option"]]
        damage.update(damage_application=None, feel_no_pain=None)
        after[0]["health"][A][1] = 13
        self.assertIs(verify(saved, events, after)["successful"], True)

    def test_rejects_contradictions_even_when_damage_echo_matches(self):
        for rule in ("armour_save", "invulnerable_save", "unmodified_1", "unknown"):
            saved, events, after = prepare()
            save, damage = [e["payload"]["payload"] for e in events[6:8]]
            for throw in (save, damage["saving_throw"]):
                throw["resolution_rule"] = rule
            with self.subTest(rule=rule), self.assertRaisesRegex(SystemExit, "save rule"):
                verify(saved, events, after)

    def test_rejects_generic_failure_for_a_one(self):
        saved, events, after = death(before_paid=True)
        save, damage = [e["payload"]["payload"] for e in events[6:8]]
        for throw in (save, damage["saving_throw"]):
            throw["resolution_rule"] = "failed"
        with self.assertRaisesRegex(SystemExit, "save rule"):
            verify(saved, events, after)

    def test_lethal_save_with_and_without_collateral(self):
        for collateral in (False, True):
            with self.subTest(collateral=collateral):
                result = verify(*death(collateral))
                self.assertEqual(result["remaining"], {A: 0, B: 3 if collateral else 7})
                self.assertIs(result["successful"], False)
                self.assertEqual((result["actor"], result["decision"]), (B, check.fight.MOVE))

    def test_a_can_die_before_the_paid_die_is_resolved(self):
        result = verify(*death(before_paid=True))
        self.assertIsNone(result["successful"])
        self.assertEqual(result["remaining"], {A: 0, B: 7})

    def test_reject_wrong_payment_die_or_next_request(self):
        saved, events, after = prepare()
        p = [e["payload"] for e in events]
        for obj, key, bad in (
                (saved["baseline"][A], "cursor", ""),
                (saved["baseline"][B], "face", 6),
                (p[0]["result"], "actor_id", B),
                (p[1], "applied_amount", 2),
                (p[2], "affected_unit_instance_ids", [units[B]]),
                (p[3], "total", 6),
                (p[4], "current_values", [5]),
                (p[6], "attack_index", 4),
                (p[6]["payload"], "allocated_model_id", models[B]),
                (p[7]["payload"]["damage_application"], "wounds_lost", 5),
                (p[-1], "player_id", B),
                (after[0]["health"], A, [20, 12]),
                (after[0], "rows", digest({}))):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                verify(saved, events, after)

    def test_reject_wrong_destruction_or_consolidation(self):
        saved, events, after = death()
        p = {e["event_type"]: e["payload"] for e in events}
        for obj, key, bad in (
                (p["model_destroyed"], "destroying_player_id", A),
                (p["primary_unit_destruction_recorded"], "source_model_destroyed_event_id", "unrelated"),
                (p["fight_movement_requested"], "player_id", A),
                (after[2]["interaction"], "submission_kind", "finite"),
                (after[0], "rows", saved["baseline"][A]["rows"])):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                verify(saved, events, after)

    def test_one_viewer_cannot_hide_an_intervening_command(self):
        saved, events, after = prepare()
        other = deepcopy(events)
        other[8].update(event_type="decision_recorded", payload=deepcopy(events[0]["payload"]))
        with self.assertRaises(SystemExit):
            verify(saved, events, after, other)


if __name__ == "__main__":
    unittest.main()
