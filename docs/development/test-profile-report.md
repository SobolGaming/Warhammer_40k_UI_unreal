# Profiling the test suite

Step 1 of the [test update](../plans/test-update.md#bounded-implementation-prs) is test maintenance on base `a80822e577bf0c5bac003ed5d56e01e70bda2f62`. The [migration plan](../plans/unreal-migration-plan.md#balanced-live-regression) owns acceptance. No client, Core, package or graphical changes. No manual verification is required.

## Acceptance

- [ ] Time discovery and every synthetic history. Keep ordinary execution available. Check identity, order, exact execution, skips, failures and first failure time. Recheck the full 1,987 histories against the prior independent digest.
- [ ] Verify the archived inputs for PRs #259 through #262. Reconstruct the measured intervals, overlaps, gaps and membership from machine-readable evidence. Reject missing or inconsistent evidence. Keep private material local.
- [ ] Report which live cases would be required or deferred in eligible slots, plus the full case. Rank three experiments by estimated removable wall seconds over five merges. State limits on attribution and verify with negative controls and independent reviews.

Every existing test remains required. The report cannot select tests for execution or certify a later candidate. Later work owns fixture changes, client instrumentation and rendered pilot runs.

## Reproduce the measurements

Use PowerShell 7 and Python 3.12 from the Unreal repository root. The first loop uses synthetic data and checked-in indexes. The replay additionally requires the original private evidence tree under `.local`. Pass the path to the checkout holding it as `--root`. The replay stops if required reports are missing, changed or inconsistent. Keep all outputs in a new private directory.

```powershell
$ErrorActionPreference = 'Stop'
$out = Join-Path (Get-Location).Path ('.local/development/profile-' + [guid]::NewGuid().ToString('N'))
$null = New-Item -ItemType Directory -Path $out
foreach ($test in 'test_history_runner.py', 'test_profile_run_spans.py', 'test_compare_test_runs.py') {
    python -I -B -m unittest discover -s tests/migration -p $test -v
    if ($LASTEXITCODE) { throw "Failed $test" }
}
python -I -B tests/migration/compare_test_runs.py --root . > "$out/replay.json"
if ($LASTEXITCODE) { throw 'Cannot verify the original four runs' }
(Get-Content "$out/replay.json" -Raw | ConvertFrom-Json).estimatedSavingsPerFive
```

The full history run is independent of those archives. For this revision use the #262 count and SHA-256 of the ordered UTF-8 IDs joined by LF with no trailing newline. Review any changed inventory before updating either. For ordinary runs the report and digest flags are optional. When supplied, use a new report filename and require a zero exit code. A digest mismatch fails even when unittest prints OK. Never reuse an old report after failure.

```powershell
$out = Join-Path (Get-Location).Path ('.local/development/history-' + [guid]::NewGuid().ToString('N'))
$null = New-Item -ItemType Directory -Path $out
$digest = 'f64dea374bf6382e8bb71d1fe5eba3bbabdb45cbe1d52f809b3c8cb96c2e4814'
python -I -B tests/migration/run_history_tests.py --expected 1987 --expected-sha256 $digest --report "$out/history.json"
if ($LASTEXITCODE) { throw 'History suite or inventory failed' }
$run = Get-Content "$out/history.json" -Raw | ConvertFrom-Json
$run.cases | Sort-Object seconds -Descending | Select-Object -First 10 id,seconds
```

The history report uses a UTC start and monotonic offsets in seconds. Each case includes setup through cleanup. Wall time includes discovery and class/module fixtures but excludes interpreter startup, report writing and shutdown. The first problem records the time and kind of a unittest problem, including skips and failed subtests. Inventory mismatches have their own flag. Interrupted processes may have no report. The runner never suppresses ordinary unittest diagnostics.

## Reading the replay

The [reader](../../tests/migration/profile_run_spans.py) recognizes only the four [reviewed index pairs](../plans/test-update.md#where-the-time-goes). It checks the hashes of the reports it consumes, identities, outcomes and process boundaries. The comparison uses the measured final runs only. It does not infer retries or attribute unmeasured gaps to the screen. Launcher counts are included but lack a start. History start is inferred from the verifier end and its two elapsed times. Earlier Unit reports and histories have no separate discovery list for comparison. Each desktop selector identifies its corresponding gameplay route.

The [model](../../tests/migration/compare_test_runs.py) repeats each workload for five hypothetical merges. Only the four eligible slots can rotate unchanged live games or try a shorter second desktop scenario. Both free routes remain required. Deferred standard variants return on the next slot and paid Draught by slot five. A forced full set has no deferrals. This models neither actual eligibility nor clearance of the paid-path discrepancy. It never changes the tests run on any PR.

For isolated speed experiments assume a 25% reduction in a single test body or the Python execution interval on all five merges. Count only time that lane finishes later than its parallel work. The model treats package completion and Python completion as a barrier before live acceptance, holds gaps and machine load fixed and assumes no other work moved. The desktop target is five minutes including the host. Estimates are independent and cannot be added.
