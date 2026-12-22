"""Synthetic public split histories through A's next Movement offer."""

import io
import json
import os
import runpy
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).resolve().parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_split_end494.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_resolve494.py")))
split, match = prior.split, prior.prior
matrix, volley = split.base, split.base.volley
A, B = PLAYERS = split.PLAYERS
SCOUTS, DEEP, UNIT = split.TARGET, split.DEEP, split.UNIT


class Shot(volley.Journal):
    def __init__(self, journal, index, target, rolls):
        self.viewer = journal.viewer + f"-pool-{index}"
        self.events, self.view = journal.events, journal.view
        self.sequence = journal.sequence
        self.start = journal.meta["session_revision"]
        self.targets = match.MODELS[target]
        self.wounds = dict.fromkeys(self.targets, 2)
        start = len(self.events)
        with patch.dict(self.rifle.__globals__, A=B, B=A, UNIT=UNIT, TARGET=target, TURN=matrix.PHASE), \
                patch.dict(volley.squad.SCOUTS, {A: self.targets}), \
                patch.dict(prior.armour.offer.__globals__, A=B, B=A, TARGET=UNIT, GAME=match.GAME):
            self.rifle(index, rolls)
        for i in range(start, len(self.events)):
            event = self.events[i]
            event.update(sequence_number=self.start + i + 1)
            self.events[i] = json.loads(json.dumps(event).replace('"battle_round": 1', '"battle_round": 2'))


class Journal(prior.Journal):
    first = SCOUTS
    outcomes = {SCOUTS: volley.CASUALTY, DEEP: volley.CASUALTY}

    def automatic(self, kind, key):
        ids = self.answer(key)
        self.add("attack_sequence_auto_selection_recorded", dict(ids, decision_type=kind, selected_option_id=key))

    def resolve(self, rolls):
        split.Journal.resolve(self, rolls)
        self.pages["order"] = self.pages.pop("verify")
        before = self.pages["order"][2]
        self.events = before["events"]
        declaration, accepted, request = (e["payload"] for e in self.events)
        shots = declaration["result"]["payload"]["declarations"]
        pools = accepted["attack_pools"]
        if self.scout_pool == 0:
            shots.reverse()
            pools.reverse()
        self.events = deepcopy(self.events)
        self.meta.update(session_revision=before["from_revision"], event_cursor=before["supplied_cursor"])
        self.sequence = request["payload"]["sequence_id"]
        other = DEEP if self.first == SCOUTS else SCOUTS
        options = {o["label"]: o for o in request["options"]}
        self.answer(options[self.first]["option_id"])
        for target in (self.first, other):
            if target == other:
                key = options[other]["option_id"]
                self.issue(B, split.RESOLVE, dict(request["payload"], target_unit_instance_ids=[other]),
                           {key: options[other]["payload"]})
                self.pending["options"] = [options[other]]
                self.events[-1]["payload"] = deepcopy(self.pending)
                self.automatic(split.RESOLVE, key)
            index, = (n for n, shot in enumerate(shots) if shot["target_unit_instance_id"] == target)
            selected = dict(submission_kind=prior.GROUP, sequence_id=self.sequence, target_unit_instance_id=target)
            context = dict(selected, game_id=match.GAME, battle_round=2, phase="shooting",
                           attacker_player_id=B, attacking_unit_instance_id=UNIT)
            with patch.dict(matrix.snap.group_request.__globals__, TARGET=target):
                group = matrix.snap.group_request(self.viewer, {}, context, selected, shots, pools)
            option, = (o for o in group["options"] if o["payload"]["gathered_group"]["pool_indices"] == [index])
            key = option["option_id"]
            option["payload"]["gathered_group"]["signature"].update(shooting_type="normal", targeting_rule_ids=[])
            self.issue(B, prior.GROUP, dict(context, group_ids=[key]), {key: option["payload"]})
            self.automatic(prior.GROUP, key)
            Shot(self, index, target, self.outcomes[target])
            attack = dict(sequence_id=self.sequence, attacking_unit_instance_id=UNIT)
            self.add("attack_sequence_models_attacked", dict(matrix.PHASE, **attack, attack_phase="shooting",
                     model_instance_ids=[shots[index]["attacker_model_instance_id"]]))
        self.add("attack_sequence_completed", dict(attack, attacker_player_id=B))
        self.add("shooting_phase_completed", dict(matrix.PHASE, phase_body_status="shooting_phase_complete",
                 skipped_unit_ids=[]))
        self.transition(B, 2)

    def save(self, stage, *args):
        if stage == "a3":
            option, = (o for o in self.pending["options"] if o["option_id"] == DEEP)
            living = [m for m in match.MODELS[DEEP] if self.view["model_display_by_id"][m]["wounds_remaining"]]
            option["payload"]["model_instance_ids"] = living
        super().save(stage, *args)


class SplitEndTests(unittest.TestCase):
    split = prior.ResolveTests.split
    play = prior.ResolveTests.play
    reject = prior.ResolveTests.reject

    def setUp(self):
        self.enterContext(patch.dict(prior.ResolveTests.setUp.__globals__, Journal=Journal, check=check.resolve))
        prior.ResolveTests.setUp(self)

    def observe(self, stage, reader=check.run):
        return split.SplitTests.observe(self, stage, reader)

    def prepare(self):
        with redirect_stdout(io.StringIO()) as output:
            check.run(["--prepare", str(self.path)])
        self.assertIn("44 decisions", output.getvalue())
        self.sent.assert_called_once()
        self.http.reset_mock()
        del os.environ[check.resolve.setup.core.TOKENS[check.resolve.setup.core.ADMIN]]

    def rebuild(self, first=SCOUTS, scouts=volley.MISSES, deep=volley.MISSES):
        with patch.dict(match.POINTS, {DEEP: split.LANDING}), patch.object(Journal, "first", first), \
                patch.dict(Journal.outcomes, {SCOUTS: scouts, DEEP: deep}):
            self.pages = {p: Journal(p, match.prior.fixture(p)).pages for p in PLAYERS}

    def split_pages(self):
        # The original two-casualty test spans 143 visible events. Simulate
        # a real retention boundary with viewer-specific cursors.
        for player in PLAYERS:
            meta, envelope, _ = deepcopy(self.pages[player]["order"])
            tail = self.pages[player]["verify"][2]
            prefix = deepcopy(tail)
            rows = tail["events"]
            cut = next(i for i, row in enumerate(rows) if row["event_type"] == "attack_sequence_models_attacked") + 10
            self.assertLessEqual(cut, 128)
            self.assertLessEqual(len(rows) - cut, 128)
            prefix["events"], tail["events"] = rows[:cut], rows[cut:]
            request = rows[cut - 1]["payload"]
            cursor = player + "-second"
            revision = prefix["from_revision"] + cut
            state = check.digest(cursor)
            for page in meta, envelope:
                page.update(session_revision=revision, event_cursor=cursor, projection_state_hash=state)
            meta["lifecycle_status"].update(pending_request_id=request["request_id"], decision_type=request["decision_type"])
            view = envelope["projection"]
            view["projection_state_hash"] = state
            view["pending_decision"].update(deepcopy(request))
            prefix.update(to_revision=revision, next_cursor=cursor, projection_state_hash=state)
            tail.update(from_revision=revision, supplied_cursor=cursor)
            self.pages[player]["second"] = (meta, envelope, prefix)

    def test_checkpoint_across_retention_limit(self):
        self.prepare()
        self.assertGreater(len(self.pages[A]["verify"][2]["events"]), 128)
        self.split_pages()
        self.assertIn("unanswered hit", self.observe("second"))
        file = check.second_file(self.path)
        original = file.read_bytes()
        with self.assertRaises(SystemExit):
            self.observe("second")
        for _ in range(2):
            self.assertIn("59 decisions", self.observe("verify"))
        self.assertEqual(original, file.read_bytes())
        self.sent.assert_called_once()

    def test_checkpoint_cannot_hide_resync_or_wrong_boundary(self):
        self.prepare()
        self.split_pages()
        page = self.pages[B]["second"][2]
        self.reject("second", [(page, "resync_required", True), (page, "has_more", True),
                               (page["events"][-10], "event_type", "extra"),
                               (page["events"][-1]["payload"], "request_id", "wrong")])
        self.assertFalse(check.second_file(self.path).exists())
        self.observe("second")
        tail = self.pages[A]["verify"][2]
        self.reject("verify", [(tail, "resync_required", True), (tail, "supplied_cursor", "wrong"),
                               (tail, "from_revision", tail["from_revision"] + 1),
                               (tail["events"][0]["payload"]["request"], "request_id", "wrong")])

    def test_checkpoint_cannot_swap_players_or_skip_initial_rolls(self):
        self.prepare()
        self.split_pages()
        self.observe("second")
        file = check.second_file(self.path)
        original = json.loads(file.read_bytes())
        for changed in ({A: original[B], B: original[A]}, {A: original[A]}, {}):
            file.write_text(json.dumps(changed))
            with self.assertRaises(SystemExit):
                self.observe("verify")
        original[A]["events"][7]["payload"]["total"] = 99
        file.write_text(json.dumps(original))
        with self.assertRaisesRegex(SystemExit, "changed second rifle receipt"):
            self.observe("verify")

    def test_both_casualties_and_repeated_verification(self):
        self.prepare()
        saved = {p: p.read_bytes() for p in self.path.parent.glob("*.json")}
        for _ in range(2):
            result = self.observe("verify")
            self.assertIn("59 decisions", result)
            self.assertLess(result.index("Scouts"), result.index("Deep Strike"))
            self.assertEqual(result.count("2 wounds lost"), 2)
            self.assertIn("5 CP and 0 VP", result)
        self.assertEqual({p: p.read_bytes() for p in self.path.parent.glob("*.json")}, saved)
        self.sent.assert_called_once()

    def test_misses_critical_saves_and_wounds(self):
        self.prepare()
        for scouts, deep, count in ((volley.MISSES, volley.MISSES, 49), (volley.FAILED_WOUND, volley.SAVES, 55),
                                    (((6, 4), (5, 6), (6, 4)), volley.CASUALTY, 60)):
            with self.subTest(count=count):
                self.rebuild(scouts=scouts, deep=deep)
                self.assertIn(f"{count} decisions", self.observe("verify"))

    def test_reverse_order_only_when_requested(self):
        self.prepare()
        self.rebuild(DEEP, volley.MISSES, volley.CASUALTY)
        with self.assertRaises(SystemExit):
            self.observe("verify")

        def reverse(args):
            facts = check.verify(Path(args[1]), DEEP)
            self.assertEqual([(row["target"], row["lost"]) for row in facts], [(DEEP, 2), (SCOUTS, 0)])

        self.observe("verify", reverse)

    def test_four_allocations_show_kept_dice_before_sorting(self):
        self.prepare()
        passed = ((6, 4), (5, 6), (6, 4))
        self.rebuild(scouts=passed, deep=passed)
        result = self.observe("verify")
        self.assertIn("61 decisions", result)
        self.assertEqual(result.count("save 6, save 4), 2 allocation choices, 0 wounds lost"), 2)

    def test_only_the_defenders_first_offered_option(self):
        self.prepare()
        for player in (B, A):
            events = self.pages[player]["verify"][2]["events"]
            i = next(i for i, e in enumerate(events) if e["event_type"] == "decision_requested"
                     and e["payload"]["decision_type"] == volley.ALLOCATE)
            request = events[i]["payload"]
            request["options"].reverse()
            request["payload"]["legal_model_ids"].reverse()
            events[i+1]["payload"]["request"] = deepcopy(request)
            if player == B:
                self.assertIn("59 decisions", self.observe("verify"))
            else:
                with self.assertRaisesRegex(SystemExit, "wrong actor or choice"):
                    self.observe("verify")

    def test_bad_modes_receipt_or_chain(self):
        for args in ([], ["--order", "x"], ["--verify", "x"], ["--verify", str(self.path)] * 2,
                     ["--verify", str(self.path), "--prepare", str(self.path)]):
            with self.assertRaises(SystemExit):
                check.run(args)
        self.http.assert_not_called()
        self.prepare()
        saved = json.loads(self.file.read_bytes())
        saved["order"][B]["history"] = "c" * 64
        self.file.write_text(json.dumps(saved))
        with self.assertRaises(SystemExit):
            self.observe("verify")

    def test_automatic_target_and_each_model_before_unit_completion(self):
        self.prepare()
        events = self.pages[A]["verify"][2]["events"]
        completed = [e for e in events if e["event_type"] == "attack_sequence_models_attacked"]
        i = events.index(completed[0])
        choice, record, auto, group, _, group_auto = (e["payload"] for e in events[i+1:i+7])
        record["request"] = choice
        self.reject("verify", [(events[0], "event_id", "changed"), (events[i+1], "event_type", "dice_rolled"),
                               (choice["payload"], "target_unit_instance_ids", [SCOUTS]),
                               (choice["payload"], "sequence_id", "stale"), (auto, "result_id", "wrong"),
                               (group["payload"], "target_unit_instance_id", SCOUTS),
                               (group_auto, "request_id", "stale"), (completed[0], "payload", completed[1]["payload"]),
                               (completed[1], "event_type", "attack_sequence_completed")])

    def test_wrong_decline_dice_damage_or_movement(self):
        self.prepare()
        meta, page, delta = self.pages[B]["verify"]
        view = page["projection"]
        events = delta["events"]

        def last(kind):
            return next(e["payload"] for e in reversed(events) if e["event_type"] == kind)

        damage = last("attack_sequence_step")["payload"]["damage_application"]
        casualty = last("model_destroyed")
        roll = last("dice_rolled")
        self.reject("verify", [(roll["spec"], "actor_id", B), (roll, "source", "manual"),
                               (last("stratagem_window_declined"), "player_id", B),
                               (damage, "target_unit_instance_id", SCOUTS), (casualty, "damage_event_id", "wrong"),
                               (view["model_display_by_id"][casualty["model_instance_id"]], "wounds_remaining", 1),
                               (meta["visibility"], "player_id", A), (delta, "has_more", True),
                               (view["public_command_point_ledgers"][1], "command_points", 4),
                               (view["public_victory_point_ledgers"][0], "victory_points", 1),
                               (view["pending_decision"], "options", []), (last("decision_requested"), "actor_id", B)])

    def test_two_consistent_but_different_roll_histories(self):
        self.prepare()
        original = self.pages[B]
        self.rebuild()
        self.pages[B] = original
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            self.observe("verify")


if __name__ == "__main__":
    unittest.main()
