"""Run all synthetic histories with a process-local discovery optimization."""

import argparse
import datetime
import hashlib
import json
import runpy
import sys
import time
import unittest
import warnings
from functools import lru_cache
from pathlib import Path
from unittest.mock import patch


def discover():
    # CPython's run_path repeatedly compiles the same scripts in these histories.
    # Cache by the actual compile arguments (including source bytes and filename).
    # run_path still reads and executes each script in its own namespace. If a
    # Python version uses another compilation path, discovery simply sees no hits.
    cached = lru_cache(maxsize=512)(compile)
    loader = unittest.TestLoader()
    try:
        # The runner's warnings policy only covers execution. Apply it to imports too.
        with warnings.catch_warnings(action="error"), patch.object(runpy, "compile", cached, create=True):
            suite = loader.discover(str(Path(__file__).resolve().parent), pattern="test_prepare_*.py")
        print(f"Discovery compilation cache {cached.cache_info()}", file=sys.stderr)
        return suite
    finally:
        cached.cache_clear()


def identities(suite):
    for case in suite:
        if isinstance(case, unittest.TestSuite):
            yield from identities(case)
        else:
            yield case.id()


class HistoryResult(unittest.TextTestResult):
    """Observe unittest's actual execution, including subtests and fixture errors."""

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        self.rows = []
        self.first_problem = None

    def startTest(self, test):
        super().startTest(test)
        self.rows.append(dict(id=test.id(), startSeconds=time.perf_counter() - self.origin,
                              outcome="incomplete"))

    def stopTest(self, test):
        row = self.rows[-1]
        row["seconds"] = time.perf_counter() - self.origin - row["startSeconds"]
        super().stopTest(test)

    def problem(self, outcome):
        # Never serialize assertion text, fixture values or subtest parameters.
        if self.first_problem is None:
            self.first_problem = dict(seconds=time.perf_counter() - self.origin, outcome=outcome)
        if self.rows and "seconds" not in self.rows[-1]:
            self.rows[-1]["outcome"] = outcome

    def addSuccess(self, test):
        self.rows[-1]["outcome"] = "passed"
        super().addSuccess(test)

    def addSubTest(self, test, subtest, err):
        if err is not None:
            self.problem("subtest")
        super().addSubTest(test, subtest, err)

    def addError(self, test, err):
        self.problem("error")
        super().addError(test, err)

    def addFailure(self, test, err):
        self.problem("failure")
        super().addFailure(test, err)

    def addSkip(self, test, reason):
        self.problem("skip")
        super().addSkip(test, reason)

    def addUnexpectedSuccess(self, test):
        self.problem("unexpectedSuccess")
        super().addUnexpectedSuccess(test)

    def addExpectedFailure(self, test, err):
        self.problem("expectedFailure")
        super().addExpectedFailure(test, err)


def run(expected, *, expected_sha256=None, report=None):
    utc = datetime.datetime.now(datetime.UTC).isoformat()
    started = time.perf_counter()
    suite = discover()
    elapsed = time.perf_counter() - started
    names = list(identities(suite))
    digest = hashlib.sha256("\n".join(names).encode("utf-8")).hexdigest()
    print(f"Discovered {len(names)} tests in {elapsed:.3f}s, ordered ID SHA256 {digest}", file=sys.stderr)
    # Let unittest print details for import failures even when the count differs.
    def collect(*args, **kwargs):
        result = HistoryResult(*args, **kwargs)
        result.origin = started
        return result

    result = unittest.TextTestRunner(resultclass=collect, warnings="error").run(suite)
    wall = time.perf_counter() - started
    ids_ok = (expected > 0 and len(names) == len(set(names)) == result.testsRun == expected
              and [row["id"] for row in result.rows] == names
              and (expected_sha256 is None or digest == expected_sha256))
    if not ids_ok:
        print(f"Expected {expected} distinct histories, each run once.", file=sys.stderr)
    passed = (ids_ok and result.wasSuccessful() and result.first_problem is None
              and all(row["outcome"] == "passed" and "seconds" in row for row in result.rows))
    if report is not None:
        data = dict(startUtc=utc, discoverySeconds=elapsed, wallSeconds=wall, expected=expected,
                    expectedSha256=expected_sha256, orderedSha256=digest, inventoryMatched=ids_ok,
                    firstProblem=result.first_problem, passed=passed, cases=result.rows)
        with Path(report).open("x", encoding="utf-8") as output:
            json.dump(data, output, indent=2)
    return passed


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--expected", type=int, required=True, help="Test count for this revision")
    parser.add_argument("--expected-sha256", help="Prior digest of ordered test IDs")
    parser.add_argument("--report", type=Path, help="Write a new private JSON timing report")
    args = parser.parse_args()
    raise SystemExit(0 if run(args.expected, expected_sha256=args.expected_sha256, report=args.report) else 1)
