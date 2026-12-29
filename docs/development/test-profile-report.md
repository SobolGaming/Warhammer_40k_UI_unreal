# Profiling the test suite

Step 1 of the [test update](../plans/test-update.md#bounded-implementation-prs) is test maintenance on base `a80822e577bf0c5bac003ed5d56e01e70bda2f62`. The [migration plan](../plans/unreal-migration-plan.md#balanced-live-regression) owns acceptance. No client, Core, package or graphical changes. No manual verification is required.

## Acceptance

- [x] Time discovery and every synthetic history. Keep ordinary execution available. Check identity, order, exact execution, skips, failures and first failure time. Recheck the full 1,987 histories against the prior independent digest.
- [x] Verify the archived inputs for PRs #259 through #262. Reconstruct the measured intervals, overlaps, gaps and membership from machine-readable evidence. Reject missing or inconsistent evidence. Keep private material local.
- [x] Report which live cases would be required or deferred in eligible slots, plus the full case. Rank three experiments by estimated removable wall seconds over five merges. State limits on attribution and verify with negative controls and independent reviews.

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

## Windows findings

The replay reproduces 17 spans apiece and totals of 2,837, 2,850, 2,860 and 2,867 automated checks. Median elapsed time was 88.55 minutes with 85.66 minutes of measured work after combining overlaps. Median time through the headless games was 50.81 minutes.

| Experiment | Samples | Estimated wall seconds saved per five merges, median (range) |
| --- | ---: | ---: |
| Use the existing complementary live rotation where eligible | 4 | 3,821 (3,039–4,634) |
| Keep desktop scenario two under five minutes with equivalent checks | 4 | 2,959 (2,866–3,851) |
| Reduce DraughtCommand test time by a quarter | 3 | 76 (57–136) |
| Reduce Python history execution by a quarter | 4 | 0 (0–0) |

Only #260–262 have hash-linked Editor exports with individual times. The #260 export is referenced by the following [#261 index](../plans/evidence/2026-12-28-p5attacheddeath495-native.json). Recheck the native experiment in [PR #274](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/274) on its own parent. Python finished 214–284 seconds before packaged automation in every sample. Faster histories can still improve standalone feedback, reduce machine load and help a future run with less work in parallel.

### Where to measure next

The reader counts only methods, statuses and fixed endpoint categories in verified access logs. It measures whole-second gaps between responses to command POSTs, excluding session creation. No private identifiers or paths are emitted. These gaps include time outside Core.

- For #262 the Deep First long route took 458.5 s including 11.0 s to start the host and 428.0 s inside the Unreal test. It logged 56 successful command responses, two expected 422s and 332 projection reads. The median gap between command responses was 8 s. Check projection reads and parse/apply work before considering changes to polling. No server CPU or network latency can be inferred here.
- Across #259–262, desktop scenario two had its largest gap after command eight, at 392, 405, 303 and 369 s respectively. On #262 there were 578 event reads across the entire scenario, including the passive two-view observer. On a future approved rendered pilot, separate [placement input, privacy handoff and confirmation](p5-attached-defender-495.md) from observation, capture and server work. Preserve both histories and every physical check. No new UI action was timed directly.
- In separate synthetic memory diagnostics against the [two profiled cases](../plans/test-update.md#first-measurements), start Python tracemalloc with one frame after isolated discovery, run one case, then collect garbage before reading retained bytes. Counting calls in these diagnostics showed 752 event pages containing 48,504 entries in the binding test. Peak traced memory was 3.36 MB and 0.03 MB remained. Return volley peaked at 150.37 MB with 126.20 MB remaining, including 50.03 MB attributed to the clone helper. Its 108 roll-template lookups used 60 distinct keys with 68 misses. Prefer reducing repeated input construction over expanding caches. These are traced allocations after discovery, not process memory or time savings.

## Acceptance results

On 2026-12-29 UTC the Windows x64 CPython 3.12.6 run passed all 1,987 cases once in the original order with the #262 digest, no skips and no failures. Discovery took 86.264 s, unittest execution 790.292 s and the process 901.874 s. Other headless diagnostics overlapped. The 406 cases starting with `test_prepare_p4_pair` accounted for 580.76 s and the 110 attached cases for 69.56 s. The slowest was the two-squad terminal and reopen history at 15.44 s. A separate diagnostic of the two-to-five return rifles case saw 140 declaration builds with only four distinct viewer/order combinations. Every result matched a fresh decode of the corresponding initial state. Test sharing only those immutable inputs next.

The runner blob `c0a8062df92b4ba77b533a74d66648ec38372874` and all histories in that run match reviewed source `aadb5c7d16c370daef72b28fd0d722ac7beb60fa`. All 13 focused tests passed. Ten process controls verified success, skip, subtest failure, exception, assertion, rename, import failure, expected failure, teardown error and missing test. An existing output file stayed intact. Private reports are under `.local/development/277` in the profiling worktree. Replay used `--root ../Warhammer_40k_UI_unreal`.

Initial review of `bf43145b` identified the #260 export and a one-shot iterable of affected games. Both fixes have regression checks. Fresh independent CODE and requirements agents passed the revised source and focused results. Each received the criteria, local source and focused evidence only, with no inherited conversation, memory, author notes or peer verdicts. Both used read-only inspection without network, approvals or test execution. The implementer checked the full run separately. No new live, package, rendered or Linux testing.
