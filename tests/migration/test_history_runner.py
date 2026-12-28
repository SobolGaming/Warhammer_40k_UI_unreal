"""Small independent controls for the history runner itself."""

import io
import runpy
import tempfile
import unittest
from contextlib import redirect_stderr
from pathlib import Path
from unittest.mock import patch

runner = runpy.run_path(str(Path(__file__).with_name("run_history_tests.py")))


class HistoryRunnerTests(unittest.TestCase):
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
