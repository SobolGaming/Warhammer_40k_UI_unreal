"""Synthetic serial Editor/host samples. No network, credentials or engine required."""

from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
import runpy
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest


tool = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("summarize_live_timing.py"))))
EPOCH = 1_800_000_000_000_000_000


def fixture(game=False):
    kinds = ["catalog", "create", "command", "view", "command", "view", "view"]
    if game:
        kinds += ["metadata", "view", "command", "command", "view"]
    host, log = [], ["ignored private text\n"]
    sent = 20_000
    for seq, kind in enumerate(kinds, 1):
        status = 422 if seq in (10, 11) else 201 if kind == "create" else 200
        host.append(dict(seq=seq, method=tool.METHOD[kind], kind=kind, status=status, start_ns=EPOCH + sent * 1000,
                         api_ns=5_000_000, elapsed_ns=7_000_000, cpu_ns=None if game else 4_000_000))
        # The second send overlaps the first callback's final millisecond.
        log.insert(-1 if seq == 2 else len(log), f"LogTemp: Display: WHLiveTime send {seq} {sent} {kind}\n")
        log.append(f"LogTemp: Display: WHLiveTime reply {seq} {sent + 10000} {sent + 12000} {status}\n")
        sent += 11_000 if seq == 1 else 15_000
    return host, log


def write_run(run):
    host, log = fixture()
    host.insert(0, dict(host[0], start_ns=EPOCH + 1_000_000))
    (run / "host.jsonl").write_text("".join(json.dumps(dict(r, seq=i)) + "\n" for i, r in enumerate(host, 1)))
    (run / "editor.log").write_text("".join(log), encoding="utf-8-sig")
    test = dict(fullTestPath=tool.OPENING, state="Success", duration=0.11, warnings=0, errors=0)
    report = dict(succeeded=1, succeededWithWarnings=0, failed=0, notRun=0, inProcess=0,
                  totalDuration=0.11, tests=[test], private="private")
    (run / "report").mkdir()
    (run / "report/index.json").write_text(json.dumps(report), encoding="utf-8-sig")
    record = dict(source="a" * 40, editorModule="B" * 64, test=tool.OPENING, status="CAPTURED",
                  gamePassed=True, hostStopped=True, editorSeconds=2, hostReadySeconds=1,
                  startedUtc="2027-01-15T07:59:57.0000000Z", finishedUtc="2027-01-15T08:00:02.0000000Z")
    (run / "capture.json").write_text(json.dumps(record))
    return report, record


class TimingTests(unittest.TestCase):
    def test_opening_partitions_window_without_double_counting_or_private_data(self):
        with TemporaryDirectory() as folder, redirect_stdout(StringIO()) as output:
            write_run(Path(folder))
            self.assertEqual(tool.main(["--run", folder]), 0)
        self.assertNotIn("private", output.getvalue())
        result = json.loads(output.getvalue())
        self.assertEqual(result["host_only_catalog"]["count"], 1)
        self.assertEqual(result["operations"]["GET view 200"]["count"], 3)
        self.assertEqual(result["all_requests"]["count"], 7)
        times = result["all_requests"]["seconds"]
        self.assertEqual(times["round_trip"]["median"], 0.010)
        self.assertAlmostEqual(result["outside_window_seconds"], 0.012)
        for key, expected in dict(api=0.035, api_cpu=0.028, server_other=0.014, transport_and_scheduling=0.021,
                                  callback=0.014, callback_overlap=0.001, apply=0.013).items():
            self.assertEqual(times[key]["total"], expected, key)
        gaps = result["inter_request_gaps"]["seconds"]
        self.assertEqual(gaps, dict(total=0.015, minimum=0, median=0.003, maximum=0.003))
        self.assertAlmostEqual(times["round_trip"]["total"] + times["apply"]["total"] + gaps["total"],
                               result["window_seconds"])

    def test_game_preserves_expected_rejections_and_unavailable_cpu(self):
        host, log = fixture(game=True)
        result = tool.analyze(tool.GAME, 1, tool.client_rows(log), tool.host_rows(map(json.dumps, host)))
        self.assertEqual(result["host_only_catalog"]["count"], 0)
        self.assertEqual(result["operations"]["POST command 422"]["count"], 2)
        self.assertIsNone(result["all_requests"]["seconds"]["api_cpu"])

    def test_bad_reports_and_unclean_or_mismatched_captures_fail_privately(self):
        with TemporaryDirectory() as folder, redirect_stderr(StringIO()) as errors, redirect_stdout(StringIO()) as out:
            run = Path(folder)
            report, record = write_run(run)
            for field, value in (("test", tool.GAME), ("gamePassed", 1), ("hostStopped", False), ("status", "FAILED"),
                                 ("source", "private"), ("editorModule", ""), ("editorSeconds", 0.01),
                                 ("startedUtc", "2028-01-01T00:00:00Z"), ("finishedUtc", "private")):
                with self.subTest(field=field):
                    (run / "capture.json").write_text(json.dumps(dict(record, **{field: value})))
                    self.assertEqual(tool.main(["--run", folder]), 1)
            (run / "capture.json").write_text(json.dumps(record))
            test, = report["tests"]
            for bad in (dict(succeeded=True), dict(succeededWithWarnings=1), dict(notRun=1), dict(totalDuration=0.1),
                        dict(tests=[test, test]), dict(tests=[dict(test, state="Fail")]), dict(tests=[dict(test, warnings=1)]),
                        dict(tests=[dict(test, errors=1)]), dict(tests=[dict(test, fullTestPath="private")])):
                with self.subTest(bad=bad), self.assertRaises(ValueError):
                    tool.test_result(dict(report, **bad))
            for corrupt in ('{"seq":2,"seq":1}', "private"):
                (run / "host.jsonl").write_text(corrupt)
                self.assertEqual(tool.main(["--run", folder]), 1)
            self.assertEqual(tool.main(["--run", str(run / "private")]), 1)
            self.assertEqual(out.getvalue(), "")
            self.assertEqual(set(errors.getvalue().splitlines()), {"Missing, inconsistent or unsupported live timing evidence."})

    def test_incomplete_mismatched_and_overlapping_requests_fail(self):
        host, log = fixture()
        client = tool.client_rows(log)
        for change in (dict(seq=3), dict(method="GET"), dict(status=200), dict(api_ns=-1), dict(api_ns=7_000_001),
                       dict(cpu_ns=None), dict(cpu_ns=True), dict(start_ns=EPOCH), dict(elapsed_ns=10_000_001),
                       dict(kind="command", status=200), dict(path="private")):
            with self.subTest(host=change), self.assertRaises(ValueError):
                rows = [host[0], dict(host[1], **change), *host[2:]]
                tool.analyze(tool.OPENING, 1, client, tool.host_rows(map(json.dumps, rows)))
        for broken in (log[:-1], log + log, log[:2] + log[3:], log[2:], log + ["WHLiveTime reply private"],
                       [line.replace("send 2 31000", "send 2 29000") for line in log],
                       [line.replace("reply 1 30000 32000", "reply 1 30000 42000") for line in log],
                       [line.replace("reply 2 41000 43000", "reply 2 41000 40000") for line in log]):
            with self.subTest(client=broken), self.assertRaises(ValueError):
                tool.client_rows(broken)
        for requests, rows, duration in ((client, host[:-1], 1), (client[:-1], host[:-1], 1),
                                         (client, [host[1]] + host, 1), (client, host, 0.09)):
            with self.subTest(lengths=(len(requests), len(rows))), self.assertRaises(ValueError):
                tool.analyze(tool.OPENING, duration, requests, rows)


if __name__ == "__main__":
    unittest.main()
