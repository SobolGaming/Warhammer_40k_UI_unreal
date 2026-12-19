"""Synthetic two-viewer Sweep setup checks. No Core service."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).resolve().parent
helper = here / "prepare_engaged_sweep.py"
check = SimpleNamespace(**runpy.run_path(str(helper)))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_return_fight.py")))
A, B, GAME, SESSION = prior.A, prior.B, prior.GAME, prior.SESSION
fields, wound = prior.fields, prior.prior.prior


def sweep(actor):
    # Reuse the two distinct public offers and the automatic target and weapon decisions.
    rows = ([(e["event_type"], e["payload"]) for e in prior.melee.history()[0][:8]]
            if actor == B else prior.strike()[4:12])
    for answer in (rows[0][1]["result"]["payload"], rows[1][1]["proposal"]):
        row, = answer["declarations"]
        row["weapon_profile_id"] = "profile:sweep"
        row["target_allocations"][0]["attacks"] = 19
    auto = prior.rebind(rows[2:], {"profile:strike": "profile:sweep", 7: 19})
    dice, steps = [], []
    for index in range(19):
        die = wound.die(index, 1 + index % 2)
        spec = die["payload"]["spec"]
        spec.update(actor_id=actor, reason=spec["reason"].replace(":strike", ":sweep"))
        step = wound.transition(index, wound.offer(die), "miss", 0, None)[2]["payload"]
        step["payload"]["weapon_profile_id"] = "profile:sweep"
        dice.append(("dice_rolled", die["payload"]))
        steps.append((check.fight.STEP, step))
    return rows[:2], auto + dice, steps


def resilience(request):
    option = request["options"][1]
    record = prior.record(fields(request), option["payload"], "defense-result")
    record["result"]["selected_option_id"] = option["option_id"]
    tx = dict(transaction_id="tx-a", player_id=A, amount=-2, battle_round=1, cap_exempt=False,
              source_id="protect", source_kind="stratagem_spend")
    debit = dict(transaction=tx, player_id=A, applied_amount=2, requested_amount=2, battle_round=1,
                 status="applied", source_id="protect", source_kind="stratagem_spend", insufficient_reason=None)
    use = dict(player_id=A, stratagem_id="000008431004", command_point_cost=2, use_id="protect",
               command_point_transaction_id="tx-a", effects_resolved=True, request_id=request["request_id"],
               result_id="defense-result", selected_option_id=option["option_id"], target_binding=option["payload"]["target_binding"])
    return [("decision_recorded", record), ("command_points_spent", debit), ("stratagem_used", use)], tx


def scenario():
    snapshots, histories = [], []
    health = {p: [24, 24] for p in (A, B)}
    ledgers = {p: dict(player_id=p, command_points=2, transactions=[]) for p in (A, B)}
    revisions = {A: 111, B: 125}

    def capture(request, events=(), *, final=False):
        for viewer in (A, B):
            ending = prior.handoff(viewer)[0] if final else []
            history = prior.events([*events, *ending], revisions[viewer])
            if history:
                histories.append(history)
                revisions[viewer] += len(history)
            current = deepcopy(request)
            current.setdefault("is_parameterized", True)
            row = prior.row(current, revisions[viewer], health, ledgers)
            view = dict(prior.view(ledgers, final), viewer_player_id=viewer,
                        pending_proposal=current["payload"].get("proposal_request"))
            snapshots.append((row, view, current))

    b, rolls, steps = sweep(B)
    capture(b[0][1]["request"])
    events, _, request = prior.melee.defender_history()
    capture(request, [*b, *((e["event_type"], e["payload"]) for e in events[2:])])
    defense, tx = resilience(request)
    ledgers[A].update(command_points=0, transactions=[tx])
    hit = wound.offer(dict(event_id="first-hit", payload=rolls[6][1]))
    paid, state, tx = prior.payment(hit, B, check.fight.HIT)
    capture(hit, [*defense, *rolls, ("decision_requested", fields(hit))])
    for history in histories[-2:]:
        history[9]["event_id"] = "first-hit"
    steps[0][1]["payload"].update(roll_state=state, unmodified_roll=2, final_roll=2)
    ledgers[B].update(command_points=1, transactions=[tx])
    fighter, opened = prior.fighter()
    capture(fighter, [*paid, *steps, *prior.completion(B), ("decision_requested", fields(fighter)),
                      ("fight_activation_selection_requested", opened)])
    activation = prior.strike()[:4]
    capture(activation[2][1], activation)
    a, rolls, steps = sweep(A)
    first, second = prior.movement(B), prior.movement(A)
    capture(first[0][1], [*a, *rolls, *steps, *prior.completion(A), ("fight_step_completed", prior.stage(3)), *first[:2]])
    capture(second[0][1], [*first[2:], *second[:2]])
    capture(prior.handoff(A)[1], second[2:], final=True)
    saved = dict(session_id=SESSION, baseline={A: snapshots[0][0], B: snapshots[1][0]})
    return saved, snapshots, histories


def prepare(data, *, rows=False):
    saved, snapshots, histories = data
    with patch.object(check.melee, "prepare", return_value=saved) as start, \
            patch.object(check.fight, "snapshot", side_effect=snapshots), \
            patch.object(check.pile.multi, "viewer_events", side_effect=histories), \
            patch.object(check.core, "command") as sent:
        result = check.prepare_rows() if rows else check.prepare()
        start.assert_called_once_with(decline_terror=True)
        return result, [c.args for c in sent.call_args_list]


class SweepTests(unittest.TestCase):
    def test_actor_revisions_both_payments_sweeps_and_stays(self):
        data = scenario()
        result, calls = prepare(data)
        self.assertEqual(result, (SESSION, {A: 24, B: 24}))
        self.assertEqual([c[1] for c in calls], [B, A, B, A, A, B, A])
        for c, i in zip(calls, (1, 2, 5, 6, 8, 11, 12), strict=True):
            row, _, request = data[1][i]
            self.assertEqual((c[0], c[2], c[4]), (SESSION, row["revision"], request["request_id"]))
        for i in (0, 4):
            declaration, = calls[i][3]["payload"]["declarations"]
            self.assertEqual(declaration["weapon_profile_id"], "profile:sweep")
            self.assertEqual(declaration["target_allocations"][0]["attacks"], 19)
        for c, request, index in ((calls[1], data[1][2][2], 1), (calls[2], data[1][5][2], 0)):
            self.assertEqual(c[3], dict(submission_kind="finite_option", option_id=request["options"][index]["option_id"]))
        self.assertEqual(prepare(data, rows=True)[0], (SESSION, {A: data[1][-2][0], B: data[1][-1][0]}))

    def test_either_viewer_can_detect_wrong_payments_or_transition(self):
        data = scenario()
        _, snapshots, events = data
        for target, key, bad in (
                (events[2][1]["payload"], "applied_amount", 1),
                (events[3][2]["payload"], "effects_resolved", False),
                (events[2][3]["payload"], "decision_type", check.melee.GROUP),
                (events[3][9], "event_id", "changed"),
                (snapshots[4][1]["public_command_point_ledgers"][0], "command_points", 1),
                (events[4][1]["payload"]["transaction"], "amount", -2),
                (events[5][2]["payload"], "player_id", A),
                (events[4][3]["payload"], "roll_id", "Hit-die-0"),
                (events[6][1]["payload"]["activation_selection"], "request_id", "stale"),
                (events[9][1]["payload"]["proposal"]["declarations"][0], "weapon_profile_id", "profile:strike"),
                (events[-1][-1]["payload"], "actor_id", B)):
            with self.subTest(key=key), patch.dict(target, {key: bad}), self.assertRaises(SystemExit):
                prepare(data)

    def test_duplicate_transaction_stops_before_b_spends(self):
        _, snapshots, events = scenario()
        _, view, request = snapshots[2]
        view["public_command_point_ledgers"][0]["transactions"].append(dict(transaction_id="tx-a"))
        before = SimpleNamespace(row=snapshots[2][0], view=view, request=request)
        after = SimpleNamespace(events=events[2], view=snapshots[4][1])
        with self.assertRaisesRegex(SystemExit, "reused transaction"):
            check.check_resilience(before, after)

    def test_unissued_stale_or_unaffordable_choices_never_send(self):
        _, snapshots, _ = scenario()
        row, view, request = snapshots[2]
        frame = SimpleNamespace(row=row, view=view, request=request, issued=fields(request))
        choice = request["options"][1]
        for obj, key, bad in ((row, "request", "old"), (view, "viewer_player_id", B),
                              (choice, "option_id", "not-issued"), (request, "options", [choice, choice])):
            with self.subTest(key=key), patch.dict(obj, {key: bad}), patch.object(check.core, "command") as send:
                with self.assertRaises(SystemExit):
                    check.submit(SESSION, frame)
                send.assert_not_called()
        view["public_command_point_ledgers"][0]["command_points"] = 1
        row["ledgers"] = check.digest(check.roll.ledger_map(view))
        with patch.object(check.core, "command") as send, self.assertRaisesRegex(SystemExit, "unaffordable"):
            check.submit(SESSION, frame)
        send.assert_not_called()


if __name__ == "__main__":
    unittest.main()
