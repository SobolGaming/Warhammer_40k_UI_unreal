"""Offline checks using the public index pairs and small synthetic reports."""

import hashlib
import json
import runpy
import unittest
from datetime import timedelta
from pathlib import Path
from unittest.mock import patch


HERE = Path(__file__).resolve()
tool = runpy.run_path(str(HERE.with_name("profile_run_spans.py")))
EVIDENCE = HERE.parents[2] / "docs/plans/evidence"


class RunSpanTests(unittest.TestCase):
    def test_cross_index_editor_export(self):
        native = json.loads((EVIDENCE / "2026-12-28-p5attachedbinding495-native.json").read_bytes())
        ref = tool["unit_export"](260, native)
        self.assertEqual(ref["sha256"], "8a696171aa63f8d460b5a4664f217190f73eaaca58a1c42ae8c32c41d1efdba1")
        with self.assertRaises(ValueError):
            tool["unit_export"](260, dict(native, runtimeSource="another"))
        native["native"]["UnitAndCamera"]["report"]["privatePath"] = ".local/other/result.json"
        with self.assertRaises(ValueError):
            tool["unit_export"](260, native)

    def test_log_gaps_and_redaction(self):
        lines = ['[28/Dec/2026 23:59:50] "POST /private/commands HTTP/1.1" 200 -',
                 '[28/Dec/2026 23:59:55] "GET /private/events?cursor=private HTTP/1.1" 200 -',
                 '[29/Dec/2026 00:00:02] "POST /private/commands HTTP/1.1" 422 -',
                 '[29/Dec/2026 00:00:04] "POST /private/commands HTTP/1.1" 200 -']
        data = tool["command_activity"]("\n".join(lines).encode())
        self.assertEqual(data, dict(counts={"POST 200 commands": 2, "GET 200 events": 1, "POST 422 commands": 1},
                                    medianGapSeconds=7, maxGapSeconds=12, largestGapAfterCommand=1))
        for damaged in (lines[:2], lines[::-1], lines + ["malformed"]):
            with self.assertRaises(ValueError):
                tool["command_activity"]("\n".join(damaged).encode())

    def test_only_reviewed_pairs(self):
        previous = None
        for number, route in enumerate(("warp", "binding", "death", "defender"), 259):
            with self.subTest(pr=number):
                native, visible = (next(EVIDENCE.glob(f"*-p5attached{route}495-{kind}.json"))
                                   for kind in ("native", "visible"))
                self.assertEqual(tool["indices"](native, visible)[0], number)
                if previous:
                    with self.assertRaisesRegex(ValueError, "index pair"):
                        tool["indices"](native, previous)
                previous = visible

    def test_report_digest_and_confinement(self):
        root = HERE.parents[2]
        data = b'{"status":"PASS"}'
        ref = dict(privatePath=".local/sample.json", sha256=hashlib.sha256(data).hexdigest())
        with patch.object(Path, "read_bytes", side_effect=[data, data + b"\n", FileNotFoundError]):
            self.assertEqual(tool["private"](root, ref)["status"], "PASS")
            for bad, error in ((dict(ref, privatePath="outside"), ValueError),
                               (ref, ValueError), (ref, FileNotFoundError)):
                with self.assertRaises(error):
                    tool["private"](root, bad)

    def test_history_without_test_seconds(self):
        text = ("cache\nDiscovered 2 tests in 1.250s, ordered ID SHA256 " + "a" * 64
                + "\n..\n---\nRan 2 tests in 5.750s\n\nOK\n")
        report = dict(output=text, count=2, finishedUtc="2026-12-28T00:00:04.1000000Z")
        span = tool["history"](report, 2)
        self.assertEqual(span["startUtc"], "2026-12-27T23:59:57.100000Z")
        self.assertEqual(span["seconds"], 7)
        for old, new in (("..", ".s"), ("Ran 2", "Ran 1"), ("1.250", "nan"), ("OK", "FAILED")):
            with self.subTest(change=new), self.assertRaises(ValueError):
                tool["history"](dict(report, output=text.replace(old, new)), 2)

    def test_unreal_results(self):
        first = dict(state="Success", errors=0, warnings=0, fullTestPath="First")
        second = dict(first, fullTestPath="Second")
        report = dict(succeeded=2, succeededWithWarnings=0, failed=0, notRun=0, inProcess=0,
                      tests=[first, second])
        self.assertEqual(tool["identities"](report, 2), ["First", "Second"])
        for change in (dict(tests=[first]), dict(tests=[first, first]), dict(notRun=1),
                       dict(tests=[first, dict(second, warnings=1)]),
                       dict(tests=[first, dict(second, state="Failed")])):
            with self.subTest(change=change), self.assertRaises(ValueError):
                tool["identities"](dict(report, **change), 2)

    def test_union_nested_span_and_serialization(self):
        origin = tool["utc"]("2026-12-28T00:00:00Z")

        def row(phase, start, end):
            return dict(phase=phase, **tool["interval"](origin + timedelta(seconds=start),
                                                       origin + timedelta(seconds=end)))

        spans = [row("unit", 6, 8), row("build", 0, 5), row("history", 2, 9), row("desktop", 11, 12)]
        summary = tool["timeline"](spans)
        self.assertEqual([summary[key + "Seconds"] for key in
                          ("wall", "union", "overlap", "gap", "headlessWall")], [12, 10, 5, 2, 9])
        for bad in (row("live", 7, 8), dict(row("history", 1, 2), seconds=3)):
            with self.assertRaises(ValueError):
                tool["timeline"](spans + [bad])
        with self.assertRaises(ValueError):
            row("unit", 1, 0)
        with self.assertRaises(ValueError):
            tool["utc"]("2026-12-28T00:00:00")
