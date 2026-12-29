"""Negative controls for the archived what-if analysis."""

import runpy
import unittest
from pathlib import Path

tool = runpy.run_path(str(Path(__file__).with_name("compare_test_runs.py")))
proposal, potential = tool["proposal"], tool["potential"]


class ScheduleTests(unittest.TestCase):
    def setUp(self):
        self.names = [
            "AttachedCommanderWreathedDefenderUnit495", "AttachedShadowLordDefenderUnit495",
            "AttachedShadowLordUseShooter495", "PairReturnHoldDeepFirst495", "FixedMovementScoutFirst495",
            "PairReturnHoldScoutFirst495", "TacticalDrawADeepFirst495",
        ]
        self.games = [dict(name=n, phase="live", passed=1, seconds=10) for n in self.names]
        self.run_data = dict(pr=262, contract="49.5.0", expectedLive=self.names, spans=self.games)

    def test_order_impact_and_complete_partitions(self):
        for slot in range(1, 11):
            with self.subTest(slot=slot):
                self.assertEqual(proposal(self.run_data, slot)["required"], self.names)
                choice = proposal(self.run_data, slot, full=False)
                keep = self.names[:2] + (self.names[3:5] if slot % 2 else self.names[5:])
                self.assertEqual(choice["required"], keep if slot % 5 else self.names)
                self.assertEqual([d["name"] for d in choice["deferred"]],
                                 [n for n in self.names if n not in choice["required"]])
                for d in choice["deferred"]:
                    self.assertEqual(d["due"], (slot // 5 + 1) * 5 if d["name"] == self.names[2] else slot + 1)
        changed = proposal(self.run_data, 1, full=False, affected=iter([self.names[2], self.names[6]]))
        self.assertEqual(changed["required"], self.names[:5] + self.names[6:])

    def test_stale_or_incomplete_coverage(self):
        for replacement in ([], self.games[1:2], [dict(self.games[0], passed=0)],
                            [dict(self.games[0], name="Renamed")], self.games[:1] * 2):
            with self.subTest(replacement=replacement), self.assertRaises(ValueError):
                proposal(dict(self.run_data, spans=self.games[1:] + replacement), 1, full=False)
        for change in (dict(contract="49.6.0"), dict(expectedLive=self.names[:-1])):
            with self.assertRaises(ValueError):
                proposal(dict(self.run_data, **change), 1)
        with self.assertRaises(ValueError):
            proposal(self.run_data, 1, affected=["unknown"])
        with self.assertRaises(ValueError):
            proposal(self.run_data, 0)

    def test_overlapping_work_is_not_a_wall_saving(self):
        history = dict(phase="history", endUtc="2026-12-28T00:00:50Z", testSeconds=40)
        self.games.extend([dict(phase="unit", draughtCommandSeconds=16), history,
                           dict(phase="desktop", name="two", seconds=420),
                           dict(phase="package", endUtc="2026-12-28T00:00:53Z")])
        self.assertEqual(potential(self.run_data)["secondsPerFive"], dict(
            eligibleLiveRotation=120, desktopTwoToFiveMinutes=480, quarterOffDraughtCommand=15,
            quarterOffHistoryExecution=0))
        history["endUtc"] = "2026-12-28T00:01:10Z"
        self.assertEqual(potential(self.run_data)["secondsPerFive"], dict(
            eligibleLiveRotation=120, desktopTwoToFiveMinutes=480, quarterOffDraughtCommand=0,
            quarterOffHistoryExecution=50))
