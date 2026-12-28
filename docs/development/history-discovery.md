# Offline history discovery

This test tooling change follows [the unit test optimization](unit-test-performance.md). The [migration plan](../plans/unreal-migration-plan.md) owns client acceptance. The baseline is `afde8f4db5b937b790cfb188715774eec5423d95`. Only synthetic Python histories are in scope. There is no manual, graphical, Core or package test for this change.

## Acceptance

- [x] Reduce repeated work during discovery. Use the standard unittest loader and the existing `test_prepare_*.py` pattern. Include the same 1,944 test identities in the same order and execute each once. Keep all assertions and integration checks.
- [x] Reuse only immutable compiled code within one discovery pass. Load files normally and execute them in fresh namespaces. Preserve changed source, filenames, exceptions and independent mutations. Restore ordinary behavior before tests run, including when discovery raises. Leave the normal discovery command available.
- [x] Fail the run for missing tests, failures, errors, unexpected successes or skips. Exercise passing and failing controls, obtain fresh code and requirements reviews, and report both discovery and execution time. Do not claim an improvement from omitting tests.

## Windows results

Both fresh read-only Codex reviews passed for source `feabd1aa1d454d49c00a6c3606139ff51cde9201`. The code reviewer and requirements auditor each had the frozen criteria and local source. They received no prior conversation, author notes or peer verdicts and used no network, test execution or approval requests. Codex ran the checks separately on 2026-12-28 UTC with Windows x64 and CPython 3.12.6. Linux remains untested.

| Offline histories (seconds) | Standard after PR #268 | With this runner |
|---|---:|---:|
| Discovery | 292.6 | 86.0 |
| Test execution | 775.6 | 784.1 |
| Discovery plus execution | 1,068.2 | 870.2 |

Discovery saved 206.6 seconds (70.6%). Full process time with this runner was 894.7 seconds including interpreter startup and shutdown. The comparison excludes that overhead. Timing varies with other headless jobs. Only discovery uses the optimization. Differences in execution time also reflect workstation load and timing instrumentation.

All 1,944 histories passed in order without skips. The new digest matched the independent lists from both standard runs before and after PR #268. Compare SHA256 of UTF-8 test IDs joined by a single LF without a trailing newline, `db7b098e4744858bf957826cc9223b50cd0a426eaeae37091bc7e096baf51876` for this revision. The runner checks the expected count and uniqueness. Compare the digest separately to catch reordering or same-count substitutions. Explain any deliberate changes to the ID list in the PR.

The two runner tests passed, including named negative cases. In seven separate process checks, only success returned zero. Missing tests, no tests, a skip, failure, exception and import failure returned one. An initial diagnostic incorrectly expected unittest to print OK for an empty suite. After accounting for its NO TESTS RAN message all seven exit codes and summaries matched. The runner itself was unchanged. Treat a nonzero exit as failure even if unittest prints `OK (skipped=1)`.

## How it works

Many histories recursively load identical Python sources with `runpy.run_path`. This runner lets CPython reuse a compiled code object for the same source bytes, filename and compilation parameters during single-threaded discovery. It recorded 57,824 hits and 234 misses. It still reads and executes every file in a fresh namespace. The cache is bounded to 512 entries, never written to disk and discarded even when discovery raises. Nothing changes in the interpreter's built-ins or the verifier. The optimization depends on how CPython resolves `compile` inside `runpy`. If the implementation changes, zero hits may mean discovery ran at ordinary speed. Recheck timings after Python upgrades.

Run the separate controls when changing the runner.

```powershell
python -I -B -m unittest discover -s tests/migration -p test_history_runner.py -v
if ($LASTEXITCODE) { throw 'History runner controls failed' }
```

## Commands

From the Unreal repository root on Windows with Python 3.12, run one of these in PowerShell. Use a fresh process per run. Replace 1944 with the expected count on later revisions. Check the exit code and compare the reported number of tests to the expected count for the candidate.

```powershell
python -I -B tests/migration/run_history_tests.py --expected 1944
if ($LASTEXITCODE) { throw 'History suite failed' }
```

For an independent comparison, use the original command.

```powershell
python -I -B -m unittest discover -s tests/migration -p 'test_prepare_*.py'
if ($LASTEXITCODE) { throw 'Standard discovery failed' }
```
