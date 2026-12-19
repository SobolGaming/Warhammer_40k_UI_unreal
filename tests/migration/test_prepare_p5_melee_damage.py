"""Synthetic two-view controls for save declines, ordered damage, destruction and continuation."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_melee_damage.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_melee_reroll.py")))
A, B, GAME, SESSION = prior.A, prior.B, prior.GAME, prior.SESSION
models, units, digest, fields = prior.models, prior.units, prior.digest, prior.fields
TURN = dict(game_id=GAME, phase="fight", active_player_id=B, battle_round=1)
ROWS = {models[p]: dict(state="placed", pose=dict(x=i), owner_player_id=p) for i, p in enumerate((A, B))}
LEDGERS = prior.history()[-1]


def view(a=5, b=7):
    displays = {models[p]: dict(model_instance_id=models[p], unit_instance_id=units[p], visible_status="visible",
                                starting_wounds=top, wounds_remaining=remaining)
                for p, top, remaining in ((A, 5, a), (B, 7, b))}
    rows = deepcopy(ROWS)
    if a == 0:
        rows[models[A]].update(state="destroyed", pose=None)
    return dict(model_display_by_id=displays, public_command_point_ledgers=deepcopy(list(LEDGERS.values())),
                game_id=GAME, battlefield_view=dict(authoritative=dict(models_by_id=rows)))


def row(request, revision):
    return dict(request=request["request_id"], revision=revision, cursor=f"cursor-{revision}",
                decision=digest(fields(request)), rows=digest(ROWS), ledgers=digest(LEDGERS))


def decline(request, revision):
    events = prior.prior.transition(0, request, "miss", revision, None)[:2]
    events[0]["payload"]["result"]["actor_id"] = A
    events[1]["payload"]["player_id"] = A
    return events


def preparation():
    # The final offered die is tied for the lowest. The first offered one resolves last if A survives.
    events, before, _, _ = prior.history()
    before.update(summary=dict(ready=True), rows=digest(ROWS))
    dice = events[-4:-1]
    for die, face in zip(dice, (5, 2, 2), strict=True):
        die["payload"].update(total=face, values=[face])
    offers = [prior.save_offer(e) for e in dice]
    events[-1]["payload"] = fields(offers[0])
    snapshots = [(before, view(), prior.prepared()[2])]
    histories = []
    revision = events[-1]["sequence_number"]
    for i, request in enumerate(offers):
        if i:
            events = decline(offers[i - 1], revision)
            revision += 3
            events.append(dict(event_id="next", event_type="decision_requested",
                               sequence_number=revision, payload=fields(request)))
        for _ in (A, B):
            snapshots.append((row(request, revision), view(), request))
            histories.append(events)
    original = dict(session_id=SESSION, baseline={p: deepcopy(before) for p in (A, B)})
    return original, snapshots, histories, dice, offers


def prepare(scenario):
    original, snapshots, histories, _, _ = scenario
    with patch.object(check.reroll, "prepare", return_value=original), patch.object(check.reroll, "verify"), \
            patch.object(check.pile, "snapshot", side_effect=snapshots), patch.object(check.core, "command") as sent, \
            patch.object(check.pile.multi, "viewer_events", side_effect=histories):
        return check.prepare(), sent.call_args_list


def application(actor, start, end, excess=0):
    return dict(damage_kind="normal" if actor == A else "mortal", model_instance_id=models[actor],
                target_unit_instance_id=units[actor], starting_wounds_remaining=start, final_wounds_remaining=end,
                requested_damage=start - end + excess, excess_damage_lost=excess, wounds_lost=start - end,
                destroyed=end == 0)


def pair(index, event, amount):
    die = event["payload"]
    state = dict(original_result=die, current_values=die["values"], current_total=die["total"],
                 result_override=None, rerolls=[])
    option = dict(save_kind="armour")
    throw = dict(roll_state=state, successful=amount is None, save_kind="armour", option=option, target_number=4,
                 resolution_rule="selected", unmodified_roll=die["total"], final_roll=die["total"] - 1)
    detail = dict(throw, save_options=[option], weapon_profile_id="profile:strike",
                  allocation_group_id="only", allocated_model_id=models[A])
    step = dict(pool_index=0, attack_index=index, attack_context_id=f"seq:pool-001:attack-{index + 1:03d}",
                sequence_id="seq", step="save", payload=detail)
    mitigation = None
    if amount:
        points = amount["requested_damage"]
        mitigation = dict(ignored_wounds=0, requested_wounds=points, remaining_wounds=points, source=None, rolls=[])
    outcome = dict(weapon_profile_id="profile:strike", saving_throw=deepcopy(throw),
                   damage_application=amount, feel_no_pain=mitigation)
    return [(check.STEP, step), (check.STEP, dict(step, step="damage", payload=outcome))]


def destroyed(collateral, attacked):
    descriptor = dict(mortal_wounds=dict(kind="d6", modifier=2), range_inches=6.0, trigger_roll_threshold=6)
    source = dict(source_id="effect", reaction_kind="deadly_demise", source_rule_id="rule", payload=descriptor)
    context = dict(model_instance_id=models[A], target_unit_instance_id=units[A], sequence_id="seq",
                   attack_context_id="seq:pool-001:attack-006")
    deferred = dict(context, damage_event_id="event-5")
    resolved = dict(sequence_id="seq", attacker_player_id=B, attacking_unit_instance_id=units[B],
                    pending_destruction_count=1)
    spec = dict(actor_id=A, roll_type="destruction_reaction.deadly_demise.trigger",
                reason=f"Deadly Demise trigger for effect on {models[A]}")
    face = 6 if collateral else 3
    die = dict(spec=spec, source="rng", total=face, values=[face], roll_id="trigger")
    state = dict(original_result=deepcopy(die), current_total=face, current_values=[face],
                 result_override=None, rerolls=[])
    demise = dict(descriptor=descriptor, trigger_roll=state, triggered=collateral, affected_target_unit_ids=[units[B]] if collateral else [])
    reaction = dict(context, selected_reaction_kind="deadly_demise", execution_status=(
        "resolved" if collateral else "resolved_no_effect"), selected_source=source, deadly_demise=demise)
    removal = dict(model_instance_id=models[A], source_event_id="event-5", source_phase="fight",
                   source_step="damage", removal_kind="destroyed")
    removed = dict(TURN, **deferred, attacking_unit_instance_id=units[B], attacking_model_instance_id=models[B],
                   destroying_player_id=B, damage_kind="normal", removal_record=removal)
    events = [("attack_model_destruction_deferred", deferred), attacked,
              ("attack_sequence_attacks_resolved", resolved), ("dice_rolled", die)]
    if collateral:
        spec = dict(actor_id=A, roll_type="destruction_reaction.deadly_demise.mortal_wounds",
                    expression=dict(quantity=1, sides=6, modifier=2), reroll_forbidden_rule_ids=[],
                    reason=f"Deadly Demise mortal wounds for effect into {units[B]}")
        extra = dict(spec=spec, source="rng", total=4, values=[2], roll_id="extra")
        state = dict(original_result=extra, current_values=[2], current_total=4, rerolls=[], result_override=None)
        batch = dict(target_unit_instance_id=units[B], mortal_wounds=4, ignored_mortal_wounds=0,
                     remaining_mortal_wounds_lost=0, applications=[application(B, n, n - 1) for n in range(7, 3, -1)])
        hit = dict(sequence_id="seq", source=source, source_rule_id="rule", target_unit_instance_id=units[B],
                   attack_context_id=context["attack_context_id"], mortal_wounds=4,
                   mortal_wound_roll=state, mortal_wound_application=batch)
        events.extend([("dice_rolled", extra), ("deadly_demise_mortal_wounds_applied", hit)])
    return [*events, ("destruction_reaction_resolved", reaction), ("model_destroyed", removed)]


def history(mode="wounded"):
    scenario = preparation()
    saved, _ = prepare(scenario)
    dice, last = scenario[3], scenario[4][-1]
    revision = saved["baseline"][A]["revision"]
    events = decline(last, revision)
    attacks = dict(TURN, attack_phase="fight", sequence_id="seq", attacking_unit_instance_id=units[B],
                   model_instance_ids=[models[B]])
    attacked = ("attack_sequence_models_attacked", attacks)
    lethal = mode in ("destroyed", "collateral")
    if lethal:
        rows = pair(4, dice[1], application(A, 5, 2)) + pair(5, dice[2], application(A, 2, 0, 1))
        rows += destroyed(mode == "collateral", attacked)
        projection = view(0, 3 if mode == "collateral" else 7)
    else:
        rows = pair(4, dice[1], application(A, 5, 2) if mode == "wounded" else None)
        rows += pair(5, dice[2], None) + pair(2, dice[0], None) + [attacked]
        projection = view(2 if mode == "wounded" else 5)
    proposal = dict(proposal_kind="consolidate", unit_instance_id=units[B]) if lethal else None
    request = dict(actor_id=B if lethal else A, request_id="following",
                   decision_type="submit_movement_proposal" if lethal else "select_fight_activation",
                   is_parameterized=lethal, options=[], schema_version=prior.prior.SCHEMA,
                   payload=dict(proposal_request=proposal) if lethal else {})
    projection.update(pending_decision=request, pending_proposal=proposal, stage="battle",
                      current_setup_step=None, projection_state_hash="d" * 64)
    completed = dict(sequence_id="seq", attacker_player_id=B, attacking_unit_instance_id=units[B])
    done = dict(game_id=GAME, phase="fight", battle_round=1,
                activation_selection=dict(player_id=B, unit_instance_id=units[B]))
    rows.extend([("attack_sequence_completed", completed), ("melee_attack_sequence_completed", done),
                 ("decision_requested", deepcopy(fields(request)))])
    if lethal:
        rows.append(("fight_movement_requested", dict(proposal, player_id=B, request_id="following")))
    events.extend(dict(event_type=kind, event_id=f"event-{i}",
                       sequence_number=revision + i + 1, payload=deepcopy(value))
                  for i, (kind, value) in enumerate(rows, 2))
    return saved, events, projection


def verify(data, *, other=None):
    saved, events, view = data
    views = [(events[-1]["sequence_number"], dict(view, viewer_player_id=p)) for p in (A, B)]
    with patch.object(check.core, "projection", side_effect=views), patch.object(check.core, "command") as sent, \
            patch.object(check.pile.multi, "viewer_events", side_effect=[events, other or events]):
        result = check.verify(saved)
        sent.assert_not_called()
        return result


class MeleeDamageTests(unittest.TestCase):
    def setUp(self):
        self.data = history()
        self.saved, self.events, self.view = self.data

    def test_prepare_pays_once_and_declines_only_earlier_saves(self):
        scenario = preparation()
        saved, commands = prepare(scenario)
        expected = []
        for position, actor in ((0, B), (1, A), (3, A)):
            row = scenario[1][position][0]
            choice = dict(submission_kind="finite_option", option_id=(
                prior.prior.prior.REROLL if actor == B else prior.prior.DECLINE))
            expected.append(call(SESSION, actor, row["revision"], choice, row["request"]))
        self.assertEqual(commands, expected)
        for before in saved["baseline"].values():
            self.assertEqual((before["face"], before["cost"], before["summary"]), (2, 1, {"ready": True}))
            self.assertEqual(before["request"], scenario[4][-1]["request_id"])

    def test_prepare_rejects_equal_face_substitution_and_intermediate_damage(self):
        scenario = preparation()
        scenario[1][-1][2]["payload"]["opportunity_window"]["timing_window"]["trigger_event_id"] = "stale"
        with self.assertRaises(SystemExit):
            prepare(scenario)
        scenario = preparation()
        scenario[1][3][1]["model_display_by_id"][models[A]]["wounds_remaining"] = 4
        with self.assertRaisesRegex(SystemExit, "between"):
            prepare(scenario)

    def test_survives_destroyed_or_causes_collateral_with_either_actor_next(self):
        for mode, a, b, actor in (("wounded", 2, 7, A), ("saved", 5, 7, A), ("destroyed", 0, 7, B),
                                  ("collateral", 0, 3, B)):
            with self.subTest(mode=mode):
                result = verify(history(mode))
                self.assertEqual((result["remaining"], result["actor"]), ({A: a, B: b}, actor))

    def test_accepts_immediate_request_and_checks_movement_confirmation_when_present(self):
        self.events.pop(-2)
        self.events[-1]["sequence_number"] -= 1
        self.assertEqual(verify(self.data)["actor"], A)
        data = history("destroyed")
        data[1][-1]["payload"]["player_id"] = A
        with self.assertRaisesRegex(SystemExit, "movement"):
            verify(data)

    def test_rejects_wrong_actor_decline_or_stale_receipt(self):
        result = self.events[0]["payload"]["result"]
        with patch.dict(result, actor_id=B), self.assertRaises(SystemExit):
            verify(self.data)
        with patch.dict(result, selected_option_id="pay"), self.assertRaises(SystemExit):
            verify(self.data)
        self.saved["baseline"][B]["cost"] = True
        with self.assertRaises(SystemExit):
            verify(self.data)

    def test_rejects_same_face_reorder_and_wrong_model(self):
        detail = self.events[2]["payload"]["payload"]
        state = self.events[4]["payload"]["payload"]["roll_state"]
        for key, bad in (("roll_state", state), ("allocated_model_id", models[B]), ("allocation_group_id", "other"),
                         ("successful", 0), ("target_number", True)):
            with self.subTest(key=key), patch.dict(detail, {key: bad}), self.assertRaises(SystemExit):
                verify(self.data)

    def test_rejects_wrong_accounting_or_damage_after_save(self):
        damage = self.events[3]["payload"]["payload"]
        for key, bad in (("wounds_lost", True), ("starting_wounds_remaining", 6), ("destroyed", True),
                         ("target_unit_instance_id", units[B]), ("final_wounds_remaining", 4)):
            with self.subTest(key=key), patch.dict(damage["damage_application"], {key: bad}), \
                    self.assertRaises(SystemExit):
                verify(self.data)
        self.events[5]["payload"]["payload"]["damage_application"] = damage["damage_application"]
        with self.assertRaises(SystemExit):
            verify(self.data)

    def test_rejects_wrong_destruction_cause_and_unreported_removal(self):
        data = history("destroyed")
        removed = next(e["payload"] for e in data[1] if e["event_type"] == "model_destroyed")
        with patch.dict(removed, damage_event_id="other"), self.assertRaises(SystemExit):
            verify(data)
        data[2]["battlefield_view"]["authoritative"]["models_by_id"] = ROWS
        with self.assertRaisesRegex(SystemExit, "placement"):
            verify(data)

    def test_deadly_demise_requires_d6_plus_two_and_matching_application(self):
        data = history("collateral")
        events = data[1]
        index = next(i for i, e in enumerate(events) if e["event_type"] == "deadly_demise_mortal_wounds_applied")
        die, hit = (events[i]["payload"] for i in (index - 1, index))
        self.assertEqual((die["values"], die["total"], hit["mortal_wounds"]), ([2], 4, 4))
        for obj, field, value in ((die["spec"], "roll_type", die["spec"]["roll_type"] + ".d3_source"),
                                  (die["spec"]["expression"], "modifier", 0), (die, "values", [True]),
                                  (hit, "attack_context_id", "other"), (hit, "mortal_wounds", 2),
                                  (hit["mortal_wound_roll"], "current_total", 2),
                                  (hit["mortal_wound_application"], "mortal_wounds", 2)):
            with self.subTest(field=field), patch.dict(obj, {field: value}), self.assertRaises(SystemExit):
                verify(data)

    def test_rejects_missing_collateral_or_stale_b_health(self):
        data = history("collateral")
        batch = next(e["payload"] for e in data[1] if e["event_type"] == "deadly_demise_mortal_wounds_applied")
        with patch.dict(batch, target_unit_instance_id=units[A]), self.assertRaises(SystemExit):
            verify(data)
        data[2]["model_display_by_id"][models[B]]["wounds_remaining"] = 7
        with self.assertRaisesRegex(SystemExit, "wounds"):
            verify(data)

    def test_rejects_cp_changes_and_public_model_drift(self):
        with patch.dict(self.view["public_command_point_ledgers"][0], command_points=9), self.assertRaises(SystemExit):
            verify(self.data)
        public = self.view["model_display_by_id"][models[A]]
        for key, bad in (("wounds_remaining", 5), ("visible_status", "hidden"), ("starting_wounds", True)):
            with self.subTest(key=key), patch.dict(public, {key: bad}), self.assertRaises(SystemExit):
                verify(self.data)

    def test_rejects_new_action_and_wrong_followup(self):
        for event, key, bad in ((self.events[-2], "event_type", "decision_recorded"),
                                (self.events[-3], "event_id", self.events[1]["event_id"]),
                                (self.events[2], "sequence_number", True),
                                (self.view["pending_decision"], "actor_id", B)):
            with self.subTest(key=key), patch.dict(event, {key: bad}), self.assertRaises(SystemExit):
                verify(self.data)

    def test_rejects_disagreement_even_when_wounds_match(self):
        other = deepcopy(self.events)
        other[4]["payload"]["payload"]["final_roll"] = 3
        other[5]["payload"]["payload"]["saving_throw"]["final_roll"] = 3
        with self.assertRaisesRegex(SystemExit, "disagree"):
            verify(self.data, other=other)


if __name__ == "__main__":
    unittest.main()
