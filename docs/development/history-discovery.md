# Offline history discovery

This test tooling change follows [the unit test optimization](unit-test-performance.md). The [migration plan](../plans/unreal-migration-plan.md) owns client acceptance. The baseline is `afde8f4db5b937b790cfb188715774eec5423d95`. Only synthetic Python histories are in scope. There is no manual, graphical, Core or package test for this change.

For current branches use [the reviewed command](#commands). The original measurements below describe their own revisions.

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

Use the inventory for the checked-out source from the Unreal repository root in PowerShell 7 with CPython 3.12. After [49.3 retirement](../plans/unreal-migration-plan.md#retirement-of-unreachable-493-tests), 1,989 histories remain. Older pinned revisions, including [#317](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/317) and the original #319 candidate, retain their own inventories. When following an earlier guide on current source, substitute the command below once. Keep its other controls.

```powershell
$history = Join-Path ([IO.Path]::GetTempPath()) ('history-' + [guid]::NewGuid().ToString('N') + '.json')
python -I -B tests/migration/run_history_tests.py --expected 1989 --expected-sha256 57a4fffa7a6e07468b76340447f296966b61f76b829f46ed4a672d4e038c64ad --report $history
if ($LASTEXITCODE) { throw 'History suite failed' }
Get-Content -LiteralPath $history -Raw | ConvertFrom-Json | Select-Object passed,inventoryMatched,expected,orderedSha256,discoverySeconds,wallSeconds
```

Review the test identities before changing either argument. Compare the old report's ordered `cases.id` values against the intended deletions and additions. Check the order of surviving identities and inspect the coverage of each changed case. Hash the approved ordered IDs as UTF-8 joined with one LF between IDs and no trailing LF. Never copy a new digest from a failed run to make it pass. Retain the report privately. Discovery and execution warnings, skips, duplicate or missing IDs, order changes, errors and failures must fail the run. The [runner controls](../../tests/migration/test_history_runner.py) are separate from the history count.

Ordinary discovery remains available for independent comparison. It has no expected inventory check.

```powershell
python -I -B -W error -m unittest discover -s tests/migration -p 'test_prepare_*.py'
if ($LASTEXITCODE) { throw 'Standard discovery failed' }
```
