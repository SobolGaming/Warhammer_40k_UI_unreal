"""Run all synthetic histories with a process-local discovery optimization."""

import argparse
import hashlib
import runpy
import sys
import time
import unittest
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
        with patch.object(runpy, "compile", cached, create=True):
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


def run(expected):
    started = time.perf_counter()
    suite = discover()
    elapsed = time.perf_counter() - started
    names = list(identities(suite))
    digest = hashlib.sha256("\n".join(names).encode("utf-8")).hexdigest()
    print(f"Discovered {len(names)} tests in {elapsed:.3f}s, ordered ID SHA256 {digest}", file=sys.stderr)
    # Let unittest print details for import failures even when the count differs.
    result = unittest.TextTestRunner().run(suite)
    if expected <= 0 or len(names) != expected or len(set(names)) != expected or result.testsRun != expected:
        print(f"Expected {expected} distinct histories, each run once.", file=sys.stderr)
        return False
    return result.wasSuccessful() and not result.skipped


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--expected", type=int, required=True, help="Test count for this revision")
    raise SystemExit(0 if run(parser.parse_args().expected) else 1)
