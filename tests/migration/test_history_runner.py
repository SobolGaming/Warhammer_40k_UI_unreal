"""Small independent controls for the history runner itself."""

import hashlib
import io
import json
import runpy
import tempfile
import unittest
from contextlib import redirect_stderr
from pathlib import Path
from unittest.mock import patch

runner = runpy.run_path(str(Path(__file__).with_name("run_history_tests.py")))


class HistoryRunnerTests(unittest.TestCase):
    def test_report_order_and_negative_controls(self):
        class Example(unittest.TestCase):
            def test_a(self):
                with self.subTest(private="sensitive text"):
                    if fault == "subtest":
                        self.fail("sensitive text")
                    if fault == "skip":
                        self.skipTest("sensitive text")

            def test_b(self):
                pass

        class Reversed(unittest.TestSuite):
            def run(self, result, debug=False):
                self._tests.reverse()
                return super().run(result, debug)

        a, b = Example("test_a"), Example("test_b")
        expected = hashlib.sha256((a.id() + "\n" + b.id()).encode()).hexdigest()
        with tempfile.TemporaryDirectory() as root, redirect_stderr(io.StringIO()):
            for fault in ("none", "subtest", "skip", "reordered", "substituted", "execution"):
                with self.subTest(fault=fault):
                    report = Path(root, fault)
                    suite = Reversed if fault == "execution" else unittest.TestSuite
                    cases = {"reordered": [b, a], "substituted": [a, unittest.FunctionTestCase(lambda: None)]}
                    with patch.object(unittest.TestLoader, "discover", return_value=suite(cases.get(fault, [a, b]))):
                        ok = runner["run"](2, expected_sha256=expected, report=report)
                    self.assertEqual(ok, fault == "none")
                    raw = report.read_text(encoding="utf-8")
                    self.assertNotIn("sensitive text", raw)
                    data = json.loads(raw)
                    self.assertEqual(data["passed"], ok)
                    self.assertEqual(len(data["cases"]), 2)
                    self.assertGreaterEqual(data["cases"][0]["startSeconds"], data["discoverySeconds"])
                    self.assertGreaterEqual(data["cases"][1]["seconds"], 0)
                    self.assertEqual(data["inventoryMatched"], fault in ("none", "skip", "subtest"))
                    if fault in ("skip", "subtest"):
                        self.assertEqual(data["firstProblem"]["outcome"], fault)
                        self.assertLessEqual(data["firstProblem"]["seconds"], data["wallSeconds"])
                        self.assertEqual(data["cases"][0]["outcome"], fault)
                    else:
                        self.assertIsNone(data["firstProblem"])

    def test_reload_isolation_and_cleanup_after_discovery_error(self):
        saved = vars(runpy).get("compile", compile)

        def discover(directory, *, pattern):
            self.assertEqual(Path(directory), Path(__file__).resolve().parent)
            self.assertEqual(pattern, "test_prepare_*.py")
            with tempfile.TemporaryDirectory() as root:
                path, other = Path(root, "one.py"), Path(root, "two.py")
                source = "items = []\ndef read(): return items\n"
                for script in (path, other):
                    script.write_text(source, encoding="utf-8")
                first = runpy.run_path(str(path))
                first["items"].append(1)
                second = runpy.run_path(str(path))
                self.assertEqual(first["read"](), [1])
                self.assertEqual(second["read"](), [])
                self.assertEqual(runpy.run_path(str(other))["read"].__code__.co_filename, str(other))
                path.write_text("items = [2]", encoding="utf-8")
                self.assertEqual(runpy.run_path(str(path))["items"], [2])
                path.write_text("items = [", encoding="utf-8")
                runpy.run_path(str(path))

        with patch.object(unittest.TestLoader, "discover", side_effect=discover):
            with self.assertRaises(SyntaxError):
                runner["discover"]()
        self.assertIs(vars(runpy).get("compile", compile), saved)

    def test_normal_execution_and_failure_reporting(self):
        saved = vars(runpy).get("compile", compile)

        class Example(unittest.TestCase):
            def runTest(self):
                self.assertIs(vars(runpy).get("compile", compile), saved)
                if outcome == "fail":
                    self.fail()
                if outcome == "error":
                    raise ValueError
                if outcome == "skip":
                    self.skipTest("control")

        @unittest.expectedFailure
        class Unexpected(Example):
            pass

        for outcome, count, expected in (
            ("pass", 1, 1), ("fail", 1, 1), ("error", 1, 1), ("skip", 1, 1),
            ("missing", 1, 2), ("empty", 0, 0), ("duplicate", 2, 2), ("unexpected", 1, 1),
        ):
            with self.subTest(outcome=outcome), redirect_stderr(io.StringIO()):
                case = Unexpected if outcome == "unexpected" else Example
                suite = unittest.TestSuite(case() for _ in range(count))
                with patch.object(unittest.TestLoader, "discover", return_value=suite):
                    self.assertEqual(runner["run"](expected), outcome == "pass")
