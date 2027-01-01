# Faster feedback on Unreal client PRs

**Windows x64, UE 5.8.3.** The [frontier-first policy](unreal-migration-plan.md#frontier-first) and [current selection](unreal-migration-plan.md#select-the-cases-before-testing) govern acceptance from slot 42. Run real games on the newest contract, expand frontier coverage every fifth runtime merge and on material risks, and reserve legacy gameplay for specific diagnostics. The previous [five-merge decision](#five-merge-decision) and costs below record historical experiments.

## Current maintenance policy

Use the [canonical retirement checklist](unreal-migration-plan.md#retire-obsolete-tests) and [current live selectors](unreal-migration-plan.md#select-the-cases-before-testing). The schedules, counts, examples and experimental cost models below retain their original scope. Remove tests for discarded rule predictions with their implementation, shared fixtures that have no remaining callers, command flags, verifier branches, stale digests and active gates. Preserve distinct contract and user-visible assertions. Compare the actual inventories and timings on the affected suite. Report concurrent work and separate wall, CPU and agent time where available.

## Live timing follow-up

This is a diagnostic for the [test improvement plan](#trace-the-rest-of-the-critical-path). It measures the Windows Editor and the installed Core 49.5.0 server on loopback. The client records when it sends each request, receives the callback and finishes processing the reply. A disposable test host records the API and HTTP handler times. Pair only a complete ordered sequence with matching operation types and status codes.

- [ ] Validate the instrumented host, privacy filters and reject incomplete or inconsistent timing data.
- [ ] Run a short opening and a longer gameplay path separately with a fresh local Core and report measured time in the API, other server work, transport and scheduling, client callback, and remaining game time. Keep overlapping intervals separate.
- [ ] Review the desktop waits separately, including the feasibility of waiting for the expected control state. Preserve the real packaged checks.
- [ ] Run independent CODE and requirements reviews. Record limitations and reproducible instructions.

The diagnostic is opt-in and confined to development Editor tests and a separate Python process. It changes no game rules, packaged executable behavior, public ports or acceptance schedule. No owner verification or new graphical approval is required. All raw logs stay private. Linux remains untested.

## Five-merge decision

**Keep the current [balanced schedule](unreal-migration-plan.md#balanced-live-regression).** The proposed narrower selection saved **zero seconds** across #263–267. All five changes required full runs. These observations provide no evidence that dropping a case would be safe. Keep full histories, Unit and Camera, fresh hosts and the required packaged and rendered checks. Keep the existing rotation for eligible unchanged variants. Slot 10 remains the next scheduled sweep.

The times below are minutes on Windows x64, UE 5.8.3 and Core 49.5.0. Headless time includes the live games. Builds and histories overlap. Desktop time covers both host lifetimes, including setup, inputs and observation. These rows describe the recorded runs on the verified sources. The times exclude reviews, repairs and earlier diagnostic runs.

| PR | Slot | Full-run reason | Live games | Through headless | Within that, live | Desktop |
| --- | ---: | --- | ---: | ---: | ---: | ---: |
| [#263](unreal-migration-plan.md#p5-attached-defender-hold495--let-b-remain-stationary-and-inspect-as-fire-overwatch) | 4 | Reversed roles and shared reactions | 7 | ≈55.8 | 39.0 | Excluded |
| [#264](evidence/2026-12-29-p5attacheddefenderdecline495-visible.json) | 5 | Scheduled sweep | 7 | 47.1 | 30.8 | 39.1 |
| [#265](evidence/2026-12-29-p5attacheddefenderend495-visible.json) | 6 | Private scoring event | 7 | 48.0 | 31.4 | 41.5 |
| [#266](evidence/2026-12-29-p5attachedsecondcommand495-visible.json) | 7 | Round-specific recovery | 7 | 52.6 | 34.7 | 40.6 |
| [#267](evidence/2026-12-29-p4pairorder495-visible.json) | 8 | Reopening a pending action | 13 | 56.6 | 43.6 | 17.3 |

The first observation is retrospective. It lacks an independent inventory and complete attempt records. Exclude it from medians and any equivalence claim. On the remaining four, the median through headless completion was **50.3 min**. The median from the first recorded start to the last host shutdown was **89.0 min**. The two largest costs were the desktop games (39.8 min) and headless live games (33.0 min). Editor Unit and Camera took 7.3 min. Histories took 8.9 min and overlapped other checks. Median total live host startup was 1.3 min. Command intervals also include Unreal work and other reads, so these measurements cannot isolate Core response latency.

Across the five observations the plan required 41 live games. The four prospective comparisons checked 34 live results, ordered Python IDs, Editor discovery and observed reports. The final comparison rejected omitted, renamed, extra, duplicate, warning and failed entries, including simulated failures of the combined command, stale submission and wrong-viewer guards. The actual negative cases still exercised the client. The initial #267 source needed a model-order correction. Only the repaired run appears above.

**Keep the measured improvements.** Reuse immutable test inputs and the faster discovery runner. Use the five panel tests for fast feedback on the affected control. Use Automation Driver for related routed-input changes and Slate Inspector for diagnosis. None of these replaces real Core or package verification. Use the [paired timing results](#core-and-client-time-on-the-same-requests) to prioritize Core command processing and investigate desktop overhead separately. Revisit additional rotation only when a genuinely eligible change has a protected fast counterpart and independently verified coverage. No change to acceptance or owner testing is required.

## Original recommendation

1. Run the fastest checks against the change first. Reuse setup within a test process. Keep a real HTTP exchange and a playable route through [Warhammer_40k_AI](https://github.com/SobolGaming/Warhammer_40k_AI) on every migration PR.
2. Spend the most effort on the two repeated desktop playthroughs. Test the same Slate controls against short, deterministic scenarios. Prove one small interaction with actual input routing. Keep packaged testing for what only a packaged game can establish.
3. Use a fifth-merge schedule for **unchanged, explicitly listed** expensive cases. Keep changed paths, failures and high-risk changes mandatory. Try the selection beside full runs first. Approve any reduction in the canonical plan and [agent guidance](../../AGENTS.md#balance-live-regression) before relying on it.

## Where the time goes

Four consecutive final candidates on this workstation used the 49.5.0 gameplay preview, all seven live Editor games and two packaged desktop games. Durations below are minutes. The two links in each row are the automated and rendered evidence indexes.

| PR | Build and cook | Python discovery + histories | Unit + Camera | Packaged automation | Seven live games | Two desktop games | Build start to last host stop |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| [#259](evidence/2026-12-28-p5attachedwarp495-native.json) · [UI](evidence/2026-12-28-p5attachedwarp495-visible.json) | 4.8 | 9.3 | 5.3 | 2.9 | 39.8 | 33.2 | 163.9 |
| [#260](evidence/2026-12-28-p5attachedbinding495-native.json) · [UI](evidence/2026-12-28-p5attachedbinding495-visible.json) | 0.4 | 12.1 | 7.9 | 3.4 | 41.5 | 31.0 | 90.4 |
| [#261](evidence/2026-12-28-p5attacheddeath495-native.json) · [UI](evidence/2026-12-29-p5attacheddeath495-visible.json) | 1.2 | 9.3 | 5.9 | 2.9 | 32.4 | 32.1 | 79.4 |
| [#262](evidence/2026-12-29-p5attacheddefender495-native.json) · [UI](evidence/2026-12-29-p5attacheddefender495-visible.json) | 5.2 | 11.7 | 7.9 | 3.0 | 31.4 | 37.5 | 86.7 |
| **Median** | **3.0** | **10.5** | **6.9** | **3.0** | **36.1** | **32.6** | **88.6** |

**Do not add the columns.** Python overlaps compilation and Editor tests. The build requests both targets and benefits from incremental compilation. The median from package start through the last headless game was **50.8 minutes**. The median union of measured intervals was about **85.7 minutes**, with 81–85% per candidate spent in the live and desktop games combined. #259 had a 77-minute gap before the first desktop host started. These timings exclude earlier drafts, repairs and separate reviews. They do not measure CPU utilization or time to merge.

For reproduction, verify the private report hashes in the linked indexes. Use the build wrapper, Python discovery plus execution ending at verifier completion, Unit process start to exit, and the five packaged reports including the outer Attach lifetime. Count each game from its own host creation through shutdown. Merge overlapping UTC intervals before summing. The 301 launcher checks lack a separate start time. Preserve gaps separately. Keep logs and player data local.

**The original sample did not isolate Core latency.** See [the paired measurements](#core-and-client-time-on-the-same-requests). Live time includes preparing the game, starting Unreal, issuing commands, reading both views, parsing, validating and shutting down. The seven hosts took a median 6.8 minutes beyond the reported Unreal test bodies. About 1.5 minutes of that was host startup. Desktop timing includes input, observation and screenshots. Optimizing the Python histories alone may save little elapsed time when the build and Editor process finish later.

### Measure the next run

- Timestamp discovery, fixtures, subprocess launch, host ready, game creation, first usable projection, each action, first reply, accepted projection, widget ready, history verification and exit. Use monotonic durations per process plus UTC for alignment. Keep a stable run identifier, source SHA, Core commit/build, profile, package hash, machine/load, first or warm build, slot and selector.
- At [the session request boundary](../../Source/WarhammerClient/Private/LiveCore/LiveCoreSession.cpp), aggregate counts and elapsed time by operation and HTTP status. Separate send-to-callback, local parse/apply, waiting for the next projection and paint/input time. Attribute network wait to the **round trip**. Only claim server execution time when measured by Core. Measure concurrent GETs and history observation as overlapping intervals. Include the launcher suite’s start time.
- Publish first-failure time, total wall time, slowest cases, time blocked on a display, failures and retries. Keep raw reports private. Exclude request bodies, credentials, URL parameters, player identifiers and private text. Preserve failed attempts. Report medians and ranges immediately and p95 after at least 20 comparable runs.

## Deep profiling and optimization decisions

**Run cheap timers on every migration PR. Keep profilers off the acceptance path.** During the initial trial, profile one slow synthetic case, one long Core path and one UI action on the same candidate as their uninstrumented baselines. At each fifth merge, use existing full-run timings to refresh the ranking. Trace only unexplained growth or a new dominant cost. Also investigate repeat timeouts, flaky retries and excess memory growth as soon as they appear.

### First measurements

On Windows x64, Python 3.12.6, source [`5f18007`](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/commit/5f1800769b46c3bdcae99c889e26724af559df6a), two synthetic tests each passed two pairs of runs, plain and with [cProfile](https://docs.python.org/3.12/library/profile.html). A headless Editor check was also running. Each invocation used a fresh interpreter and ordinary single-case discovery. The times below use the unittest case timer, excluding discovery. Neither case contacted Core.

| Test | Plain | Profiled | First experiment |
| --- | ---: | ---: | --- |
| [Binding and turn snapshots](../../tests/migration/test_prepare_attached495.py) | 3.113 / 3.382 s | 9.827 / 9.792 s | `binding_read` called `deepcopy` 752 times for event pages per run, taking 5.90 / 5.84 s including nested calls. Measure whether selectively copying mutable subtrees can preserve isolation. |
| [Return volley with both orders](../../tests/migration/test_prepare_p4_pair_return_volley495.py) | 7.334 / 7.996 s | 17.853 / 18.229 s | Ten calls to `stage_history` per run took 15.07 / 15.35 s including descendants. Compare repeated construction in `pages`, `rifle` and `batch` with sharing an immutable prefix up to the first differing action. |

The first helper already slices the event list. Look for repeated deep copies **within** those pages. Compare a fixture-specific copier or fresh decoding of immutable data with the original. Mutation subtests can change the same input in place, so a cache keyed only by player, cursor or object identity would be wrong. Keep reference identity where intentional, missing versus null fields, viewer-specific aliases, action order, independent negative mutations and every call to the production verifier. Test in both orders and individually. Reject a faster variant that masks a mutation or changes any expected error.

These samples identify where to look. The profiler increased case time by roughly 2.3–3.2 times. Cumulative times overlap. Never add parent and child time, extrapolate the samples to the whole suite or treat a profiled duration as an achievable saving.

### Reproduce the Python samples

From the repository root in PowerShell 7.3 or later with Python 3.12, run on the source above or record the exact clean source being compared. Use a new output directory. Check one named test passes in each invocation. No Unreal process or server is needed.

```powershell
$ErrorActionPreference = 'Stop'
$out = Join-Path (Get-Location).Path ('.local/development/profile-' + [guid]::NewGuid().ToString('N'))
$null = New-Item -ItemType Directory -Path $out
$cases = @(
    @('test_prepare_attached495.py', 'test_binding_checks_both_turn_snapshots_and_command_proximity_before_scoring'),
    @('test_prepare_p4_pair_return_volley495.py', 'test_both_orders_and_two_to_five_return_rifles')
)
foreach ($case in $cases) {
    $select = @('discover', '-s', 'tests/migration', '-p', $case[0], '-k', $case[1], '-v')
    $stats = Join-Path $out ($case[0] + '.prof')
    foreach ($mode in 'plain', 'profiled') {
        $log = Join-Path $out ($case[0] + '.' + $mode + '.log')
        if ($mode -eq 'plain') {
            python -I -B -m unittest @select *> $log
        } else {
            python -I -B -m cProfile -o $stats -m unittest @select *> $log
        }
        $code = $LASTEXITCODE
        $report = Get-Content -LiteralPath $log -Raw
        if ($code -or !$report.Contains($case[1]) -or $report -notmatch 'Ran 1 test in ' -or
            !$report.Trim().EndsWith('OK')) { throw "Check $log" }
        $report
    }
    python -I -B -c 'import pstats,sys; p=pstats.Stats(sys.argv[1]); p.sort_stats("time").print_stats(15); p.sort_stats("cumulative").print_stats(15); p.print_callers("deepcopy")' $stats
    if ($LASTEXITCODE) { throw 'Cannot read local profile' }
}
```

Review self time, inclusive time, call counts and callers separately. Profile discovery in its own pass using the optimized runner and the candidate’s expected count. Compare repeated imports, compilation, data construction and teardown against execution. When allocations look expensive, do a separate [tracemalloc](https://docs.python.org/3.12/library/tracemalloc.html) run. Compare snapshots before setup, after the action and after cleanup. Record peak memory and retained allocations. Snapshot differences alone miss short-lived churn.

### Core and client time on the same requests

On 2026-12-29 UTC the Windows x64 development Editor ran two separate diagnostics against fresh local Core 49.5.0 processes. The [instrumented source](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/commit/400d861c4c2f3037ae811f00df83503f4436fb3b) used the real HTTP handler and adapter. The reference checkout was unchanged. Each column is one successful observation. These are headless test timings. Do not extrapolate them to a packaged desktop game, another Core version, or total PR time.

| Elapsed time in seconds | Opening, 7 requests | DeepFirst, 504 requests |
| --- | ---: | ---: |
| Core API | 4.315 | 372.095 |
| Other server HTTP work | 0.014 | 1.064 |
| Transport, scheduling and instrumentation | 0.038 | 2.562 |
| Unreal reply handling, exclusive | 0.058 | 8.391 |
| Between requests | 0.002 | 0.395 |
| Test body outside the request window | 0.017 | 0.017 |
| **Test body** | **4.444** | **384.525** |
| Host initialization | 10.969 | 11.066 |
| Editor outside the test body | 19.711 | 19.226 |
| Other coordination, health check and teardown | 1.318 | 5.884 |
| **End to end** | **36.442** | **420.701** |

The first five elapsed categories plus the time outside the request window partition the test body. The API includes validation, rules, building responses and other adapter work. Its thread CPU time is a separate cross-check and can be coarse on Windows. Other server work includes decoding, encoding and writing HTTP responses. The transport remainder includes client dispatch, loopback, scheduling and instrumentation. Unreal reply handling measures the game-thread reply handler including parse and apply. It excludes any tail after the next send. Time between requests can include local work and test orchestration. Headless measurements exclude widget paint and desktop observation.

Core processing accounted for **97.1%** of the opening test body and **96.8%** of DeepFirst. Measured API thread CPU was 4.297 and 370.813 seconds respectively. Two successful commands took 3.323 seconds in Core during opening. In the longer game the 55 successful commands consumed 256.074 seconds, the two expected deployment rejections 2.294, the 330 view reads 68.164 and the 115 metadata reads 44.689. The opening catalog and creation accounted for the remaining 0.874 seconds. Of the 8.391 seconds of exclusive Unreal reply work, 8.348 went to views.

For successful commands on this route the median API duration rose from 1.779 seconds for the first ten to 6.766 seconds for the last ten. The most expensive took 13.141 seconds. The first and last ten views had medians of 0.037 and 0.308 seconds, and metadata reads rose from 0.066 to 0.551 seconds. These are different game states and operations. This is a reason to investigate repeated work as games progress. It does not identify the cause.

**What to try next.** First compare early and late command processing on the same Core version and separate simulation from history, validation and response construction. A 20% reduction in successful command processing would save about 51 seconds in this run. An equal percentage improvement in all Unreal reply handling would save about 1.7 seconds. These are estimates with no change in traffic. For isolated opening tests most of the end-to-end cost was startup and teardown. Use a separate diagnostic if deeper attribution inside Core is needed. Keep authorizations, player-specific views, real commands, fresh sessions and acceptance checks intact. Measure a change on the same route before claiming savings.

#### Reproduce the measurements

Use PowerShell 7 from a clean Windows checkout, a matching built Development Editor for UE 5.8, and the prepared Core 49.5.0 environment and source. Leave port 19159 on loopback free. Close the client and other Editors. Run each route separately. For a separate worktree pass the prepared client checkout as `-RuntimeCheckout` to the measurement script. The game and probes use the installed Core. The usual Attach check reads the catalog after cold catalog initialization. Initialization is included in host startup and the health request is counted separately. No live game starts until the probe succeeds.

```powershell
$ErrorActionPreference = 'Stop'
python -I -B tests/migration/test_profile_core_requests.py
if ($LASTEXITCODE) { throw 'Check the server profiler tests.' }
python -I -B tests/migration/test_summarize_live_timing.py
if ($LASTEXITCODE) { throw 'Check timing analysis tests.' }
foreach ($route in 'Opening','DeepFirst') {
    $capture = & ./tests/migration/Measure-LiveTurnaround.ps1 -Route $route
    if ($capture.status -cne 'CAPTURED') { throw 'Preserve the failed measurement.' }
    python -I -B tests/migration/summarize_live_timing.py --run $capture.run
    if ($LASTEXITCODE) { throw 'Incomplete or inconsistent measurement.' }
}
```

The [collector](../../tests/migration/profile_core_requests.py) records sequence number, route class, status, start and durations. The [analyzer](../../tests/migration/summarize_live_timing.py) checks process exit, successful test identity, serial order, counts and status across both streams. It allows a clock offset with 0.5 ms timestamp tolerance and 100 ppm drift. A completed DeepFirst report must agree with the command, metadata and projection counts after opening. Do not publish raw Editor logs or reports. Keep the data under the ignored `.local/development` directory.

The first diagnostic failed the three-second Attach check on a cold catalog. A second attempt failed as the initial projection followed a command. Neither contributes a timing result. The successful collector prepares the catalog before Attach and lets the next handler wait up to a second for the previous record to finish writing. That wait, if any, is in the transport remainder. Production deadlines remain unchanged.

#### Integrated check after the JSON change

On 29 December 2026 UTC, Codex rebuilt the Windows Development Editor at `0bb1b941008fffbde7cb707dd6c49cfecc0d69e5` after integrating PRs #272, #283 and #284. All 12 profiler and analyzer controls passed. The same Editor module ran both real 49.5.0 diagnostics against separate owned hosts. Each closed normally. The table gives seconds and counts from the paired server and client records.

| Route | Requests | Core API | Other server | Transport and scheduling | Client callback excluding overlap | Gaps and remaining time | Test | End to end |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Opening | 7 | 4.386 | 0.014 | 0.043 | 0.075 | 0.021 | 4.539 | 61.809 |
| DeepFirst | 522 | 405.897 | 1.157 | 2.678 | 8.291 | 0.501 | 418.525 | 455.509 |

The Core API accounted for 96.6% of Opening and 97.0% of DeepFirst. Its thread used 4.359 s and 404.469 s of CPU respectively. The 57 successful commands in DeepFirst took 283.199 s of API time. Its 342 views took 74.792 s, 119 metadata reads took 44.614 s and the two expected deployment refusals took 2.402 s. The analyzer validated both refusals and the exact route counts from this game. The earlier run had 55 successful commands and 504 requests overall. Use the figures to locate costs. Different request counts rule out a direct speed comparison. The short route spent 57.27 seconds outside the 4.54-second test itself.

For this workload, measure the slowest Core commands before optimizing local mouse or callback handling. For short tests, investigate sharing Editor startup across independent cases while still resetting each game and its viewer state. No coverage or required live runs were removed.

#### Timing desktop inputs

Earlier Computer Use runs had fixed waits before taking a new screenshot. The usual values were 350 ms after an ordinary click and 2.05 seconds after Refresh and Ready. After a screenshot, inspect the visible state before the next action. The interval also includes observation, choosing an action and input delivery. It cannot be attributed to a sleep or a Core request alone. The rendered Automation Driver and Inspector experiments used a separate Editor process. Their access to Slate controls does not establish access in a packaged Development game.

On 29 December 2026 UTC, Codex tested [the Windows 49.6.0 player package](evidence/2026-12-29-client496-visible.json) from `current` with Computer Use. Across two fresh games, the 29 recorded inputs included no fixed sleeps before observing the window. Median input dispatch was 131 ms and median state capture was 214 ms across 42 observations. The median time from saving an observation to starting the next recorded action was 2.85 seconds. That interval includes returning the state, inspecting it and selecting a safe action. It cannot be assigned to Core. The sample excludes closing the two windows and the separate roster-only check.

Windows accessibility exposed the title bar and system controls but no in-game choices. The reviewer used fresh captures and checked the expected player, available controls, privacy screen, HTTP status and revision before acting. Some first captures showed a pending update and required a second observation. Never send the command again to get a new observation. The measurements do not give the exact instant when a widget was painted or a paired comparison of total desktop time. Retain state checks with deadlines. Avoid adding fixed pauses after successful interactions.

A second check on [PR #284’s packaged client](evidence/2026-12-29-jsoncost-visible.json) also used no added sleeps. Median input dispatch was 132 ms across 27 actions, median capture was 226 ms across 39 observations and the median from observation to the next action was 2.525 seconds. These are separate samples on the same workstation.

#### Independent timing review during PR #298

Two distinct costs explain the long wait for results and the shorter pauses visible on the desktop. The [paired Core timing](#integrated-check-after-the-json-change) attributed about 97% of one long gameplay test to the Core API. On the desktop, editing the five placement forms in a pair of games involves 56 local field edits. The 15 draft reviews examined on PRs #295–297 sent no requests. Sampling the server access logs cannot isolate the client’s frame time.

On PRs #298–305 the input timer observed 112 field actions per pair of games. The table gives the range of the eight per-PR medians. Use all actions for dispatch, capture and image preparation. For the two intervals between actions, use only adjacent field actions in the same form (106 or 107 per pair). The medians are independent.

| Deployment field measurement | Median range |
| --- | ---: |
| Start of input to start of next input | 2.224–2.618 s |
| Input dispatch | 94–124 ms |
| Window and focus capture | 222.5–277 ms |
| Prepare and return image | 181.5–238 ms |
| Image returned to start of next input | 1.630–2.028 s |

There was no intentional sleep in these field checks. The last interval includes tool scheduling and interpreting the returned state. The best desktop experiment is to enter B’s 15 fields using real Slate input in a Development test. Verify the viewer, model, field and keyboard focus after each widget rebuild, stop before Review and require zero writes to Core while editing. Keep rendered checkpoints, confirmation, privacy and footprint checks. Halving the observed 309 seconds after the last server responses during the five drafts would save about 155 seconds per pair. This is an estimate. The installed Automation Driver and Slate Inspector experiments established Editor access only. No MCP service was enabled.

A separate diagnostic on PR #298 ran the same seven focused tests in four isolated warm Editor processes in normal, immediate, immediate, normal order. Using `Automation Now;RunTests` with the original selectors shortened mean process time from 24.10 to 18.94 seconds. All four runs discovered and passed the same seven tests. The 21.4% saving applies to this small sample. Check cold starts, full discovery and failure handling before changing the routine launcher. The estimate of 94 seconds per PR assumes 19 nonoverlapping launches each save 4.94 seconds of worker discovery.

The full local report lives in the workspace at `.local/unreal-test-optimization-298.md`. The client’s private `.local/development` folder holds `298-15b3163/worker*` and the per-game `p2*496-visible-captures/*-timings-*.json` records. The test schedule is unchanged.

### Trace the rest of the critical path

| Question | Isolated diagnostic | Evidence needed before changing code |
| --- | --- | --- |
| Which Unreal operations dominate? | Use [Timing Insights](https://dev.epicgames.com/documentation/unreal-engine/timing-insights-in-unreal-engine?application_version=5.8) on the slowest Unit case, beginning with `Attached495.DraughtCommand`. Capture CPU, frame and bookmark channels to a private local trace. Add named test scopes around fixture construction, JSON encoding, hashing, parser, projection and teardown. | Compare inclusive and exclusive time, invocation counts, game-thread stalls and worker waits. Enable task, file or load-time channels only to test a specific hypothesis. Use a separate [Memory Insights](https://dev.epicgames.com/documentation/unreal-engine/memory-insights-in-unreal-engine?application_version=5.8) capture from process start for allocator churn. |
| Is the Python engine the bottleneck? | On a disposable loopback game, correlate an anonymized operation sequence with client send, reply, parse and apply times. Pair with server-side elapsed and CPU spans when available. On a separate authorized development host, profile a bounded representative request sequence inside the server process. | Compare cold startup, setup writes, normal actions, rejected requests, refresh reads and history pagination. Distinguish Core rules calculation, serialization, queueing and idle time. Without server spans report round-trip wait as unresolved. Never change the reference checkout or repeat a mutation in the same game to collect a sample. |
| Where does the desktop wait? | On an approved rendered run, measure input to accepted revision, revision to rendered control, time until observation, redundant waits and capture cost. Trace Slate invalidation, layout and paint only on the suspect transition. | Compare the same action via session, direct handler, routed input and packaged interaction. Separate game latency from screenshot handling and operator delay. Retain focus, hit-test and physical evidence. |
| What delays the harness? | Split build, compile, link, cook, copy, verification, launch, host ready, fixture setup, observation and cleanup using existing logs first. Compare cold and warm artifacts separately. | Record process CPU, I/O volume, wait time, retries and overlap. Check for duplicate discovery, repeated setup or stalled shutdown. Keep whole-installation integrity checks, clean hosts and normal exit requirements. |

Follow [Epic’s trace channel reference](https://dev.epicgames.com/documentation/unreal-engine/unreal-insights-reference-in-unreal-engine-5?lang=en-US). Add an explicit, bounded diagnostics mode before passing trace flags through a runner. Limit capture to one scenario and a local size/time budget. Stop cleanly on excess. Keep trace files, profiler dumps and logs private and retire raw diagnostics after preserving the required evidence. A display hold permits only non-visible diagnostics.

### Decide whether to optimize

For each finding, record the source and profile, test ID, operation, call count, self time, peak memory, time on the critical path, frequency per five merges, proposed change, correctness risks and a counterexample the test must still catch. Rank by **removable wall seconds per five merges**. A task hidden entirely behind another job can save CPU without moving the merge time. Estimate that separately.

Compare at least three unprofiled baseline/candidate pairs with alternating order on the same machine. Pin engine, Core, build mode, fixture workload and concurrency. Separate cold and warm measurements. Report median, range, first failure signal and end-to-end wall time. If the gain is smaller than the run-to-run spread, collect more data or mark it inconclusive. Require identical test identities, relevant assertions, positive and negative results, viewer boundaries and cleanup. Rerun all affected gates and check the next full sweep for a regression. Keep only reproducible gains.

## Schedule evaluated in the trial

Use the [existing merge counter and complementary pair](unreal-migration-plan.md#choose-complementary-games). After #259, #260 was slot 1. Documentation, test maintenance, drafts and retries do not advance the counter. Recompute against the actual parent before merge. A forced full run never resets it. For example, #263 at slot 4 needs all seven for reversed viewer roles and catalog reuse. Slot 5 still needs the full set.

| Layer | Every migration PR | Every fifth merge and every full trigger |
| --- | --- | --- |
| Offline Python and Unreal | Discover everything. Run all cheap cases, all launcher/host guards, Camera, creation, privacy, errors, command reconciliation and all affected cases. Keep full suites until selection is proven. | All histories and Unit + Camera, including every unchanged expensive permutation. Compare exact names and timings. |
| Real Core through HTTP | One long combat route, its complementary short Tactical route and every affected workflow on fresh hosts. Both alternatives for a changed ability. | Both combat orders, both Tactical assignments, both current free attached routes and the paid stop, plus all other applicable milestone controls. |
| Packaged Windows | Keep Resources, Managed and Attach on the gameplay profile and Managed on each compatibility profile. Exercise real action, reopen, handoff and ownership cleanup. | Same checks plus any additional release or profile requirements. |
| User interface | Run focused Slate cases. For an input or HUD change, exercise the affected control through routed input and a packaged check. Preserve all specified visible runs during the pilot. | Replay the complete applicable desktop scenarios from fresh games including both player orders, focus, picking, handoff and shutdown. |
| Reviews | Separate fresh code and requirements reviews on the frozen candidate. Record actual verification in the plan and PR. | Same reviews and a coverage audit of the preceding interval. |

**Full triggers.** Run all applicable checks for a Core version, contract, shared protocol or framework change, viewer/privacy or recovery change, release, a related failure, unknown impact, incomplete inventory, uncertain counter or missing last full result. Test any new, modified or previously failed scenario immediately. Retain stronger milestone criteria, including all six activation orders when changing their behavior. An unresolved failure blocks merge.

**What stays live.** With prefix `Warhammer.LiveCore.Setup.`, use `PairReturnHoldDeepFirst495` and `FixedMovementScoutFirst495` on odd slots, `PairReturnHoldScoutFirst495` and `TacticalDrawADeepFirst495` on even slots. Each [long route](../development/p5-return-hold-495.md) exercises A’s first-round volley and B’s Hold fire, then stops at A’s unanswered round-two Movement choice. The standard games check real 422 responses, replay and correction. Attached games alone would miss those refusals. For a changed attached decision run both free branches through the new stop. Include `AttachedShadowLordUseShooter495` whenever the paid path or a dependency changes. Bind names to the pinned profile and migrate the list on a version change.

Verify one command per intent, actual status, no silent retry, both authorized histories through pagination, unchanged public facts, private receipt isolation, host survival after Attach and normal owner shutdown. Keep the read-only observer active before a long path can exhaust retained history. Preserve the [paid Draught discrepancy](https://github.com/SobolGaming/Warhammer_40k_AI/issues/902) until verified on a corrected Core. Reproduce unexpected results against the pinned public API and file a minimal sanitized Core issue for genuine engine bugs. Never train fixtures to accept an unexplained result.

### How to choose a smaller set safely

1. Extend [the optimized history runner](../../tests/migration/run_history_tests.py). Use `--expected` to check the total and uniqueness and `--expected-sha256` to enforce the reviewed ordered identities. The latter is optional for initial discovery. Keep normal full execution as the default. Load the full ordered inventory once and compare it with reviewed identities for the candidate. Check Unreal discovery against the exported report, including new CQTest names that a source-string scan could miss.
2. Maintain a short reviewed list of **individual expensive test IDs** eligible to rotate, each with workflow, dependencies, protected fast counterpart and last full result. Everything else runs. Use changed files since the integrated base plus reverse dependencies, shared fixtures, schemas and dynamic `runpy` imports. For example, a return-rifle change reaches return-volley and two-squad histories. A shared session edit with uncertain reach forces full coverage.
3. Before running, record candidate, base, Core identity, slot, full triggers, required IDs, deferred IDs, reasons and next due slot in the guide and PR. Require disjoint sets whose union equals the complete inventory. Preserve discovery order. Reject duplicates, stale mappings, missing or unexpected reports, skips, warnings, incomplete results and a selected ID that did not run. A deferred case earns no pass.
4. Compare proposed selections against full results for one five-merge cycle. Run the selected set and the remainder once each where isolation is proven. Otherwise keep a normal full run and evaluate selection offline. Test omitted, renamed, newly added, duplicated and failed cases, plus deliberate stale-command and wrong-viewer defects. Any missed required failure restores full runs until fixed. Never carry forward a pass across source changes.

## Use the existing Unreal client

### Start with one decision and two viewers

Use [the defender movement milestone](../development/p5-attached-defender-495.md). B can select Be’lakor, A can only wait, and selection alone must leave every model in place. Pin this example to #262’s five read-only follow-up choices. On later revisions assert the newly supported actions instead. Do not freeze obsolete expectations.

- **Fast session check.** Use the existing test-only `RequestAttemptForTests` and `BlockedReplyForTests` hooks in [LiveCoreSession.h](../../Source/WarhammerClient/Private/LiveCore/LiveCoreSession.h) and the [attached tests](../../Source/WarhammerClient/Private/LiveCore/LiveCoreAttached495Tests.cpp). Delay one synthetic reply, deliver it through the real parser and check that a double click, stale offer or wrong viewer cannot write again. Test explicit rejection separately from a simulated transport loss (status 0). Verify a real HTTP timeout outside the hook. Reconciliation must keep the original command ID. Keep the observer on the live path passive.
- **Slate handler check.** The [HUD](../../Source/WarhammerClient/Private/WarhammerClientGameMode.cpp) is native Slate. Add a narrow test-only way to get the actual panel and its current button. Check viewer, visibility, enabled state and projection before invoking `SButton::SimulateClick()` in a non-shipping test build. In the installed 5.8.3 `SButton.cpp` it calls the handler directly. Check the real handler, status text and resulting controls. This cannot establish hit testing, focus, clipping or mouse capture.
- **Real transport check.** Keep the genuine HTTP and Core run. The test hook intercepts before HTTP and cannot prove wire serialization or authorization. Add an isolated loopback stub only for a demonstrated transport fault that the existing seam cannot exercise. Restrict fixtures to reviewed synthetic inputs keyed by profile, viewer and stage. Never copy private game responses into the repository or implement game rules in the test harness.

### CQTest for state transitions

[Epic’s CQTest guide](https://dev.epicgames.com/documentation/unreal-engine/cqtest-test-framework-for-unreal-engine?application_version=5.8) describes fixtures and bounded conditional waits. Add the `CQTest` C++ module privately under a development Editor guard in [WarhammerClient.Build.cs](../../Source/WarhammerClient/WarhammerClient.Build.cs). Keep the engine’s sample test plugin and shipping builds out of scope. Give new fixtures an explicit context, `EngineFilter` and a distinct discoverable test name.

Use `BEFORE_EACH` to construct independent sessions. Submit once, then use `TestCommandBuilder.Until` for the expected viewer, no pending request, matching receipt, projection and next prompt. A revision change alone cannot prove success. A read-only refresh can keep its revision. For a refusal or timeout wait for its explicit terminal state. On timeout, fail with the last safe state and elapsed time. Unbind callbacks and release state on every exit. Verify success, timeout, cancellation and a subsequent test in the same process.

The [live attached check](../../Source/WarhammerClient/Private/LiveCore/LiveCoreAttached495IntegrationTests.cpp) already advances on engine ticks. Keep its working state machine. Benchmark the new fixture against the equivalent old path before expanding. Use `-NullRHI` for non-rendering checks only. Keep tests requiring a real viewport separately registered.

### Automation Driver for routed input

Follow [Epic’s Automation Driver guide](https://dev.epicgames.com/documentation/unreal-engine/automation-driver-in-unreal-engine?application_version=5.8) and the existing [rendered camera test](../../Source/WarhammerClient/Private/Tests/LiveCoreCameraRenderedTests.cpp). The current build includes the driver only for developer Editor targets. Its camera proof requires a dedicated rendered process and prohibits Core credentials. Keep that protection. Give any live UI test a separate controlled launch.

- Start with the disconnected session form. Tag the endpoint and Create controls with stable `FDriverMetaData::Id` values. Resolve one widget per `By::Id`, focus the field, type harmless local text and verify focus and value without creating a session. Cover a hidden or obstructed control that a direct handler test would miss.
- Then exercise Refresh, Hand off, the privacy curtain, Ready and a rebuilt decision button. Reacquire widgets after a rebuild. Require zero interactive old controls behind the curtain, no private receipt on return and one write for the permitted choice. Use synthetic, non-secret identifiers.
- Use the asynchronous API and tick until completion. Never block the game thread on a synchronous driver or pending future. Acquire exclusive ownership and restore input, focus, window size and delegates on success, error and timeout. Keep a real packaged check for OS focus, camera drag cancellation, picking, clipping and presentation whenever affected.

### Slate Inspector for diagnosis

[Epic’s Slate Inspector Toolset](https://dev.epicgames.com/documentation/unreal-engine/API/Plugins/SlateInspectorToolset/USlateInspectorToolset?application_version=5.8) can inspect and interact with Slate widgets. The installed plugin descriptor under `Engine/Plugins/Experimental/Toolsets/SlateInspectorToolset` marks it experimental, Editor-only, disabled by default and non-redistributable. Pilot it in an isolated Editor session with disposable synthetic data. Do not enable a remote tool service or add this plugin to the packaged game.

First confirm that the active play viewport exposes the actual game subtree. Scope a snapshot to that panel, observe a refresh, resolve a fresh control reference, click once, verify text and stop observing. Repeat after panel reconstruction. Fail the experiment if matching is ambiguous, a stale reference acts, the custom control is opaque or the tool targets editor chrome. Inspect editable content only on synthetic data. Keep captures private. Use [Widget Reflector](https://dev.epicgames.com/documentation/unreal-engine/using-the-slate-widget-reflector-in-unreal-engine) for hit testing and [Slate Insights](https://dev.epicgames.com/documentation/unreal-engine/slate-insights-in-unreal-engine) for paint or invalidation costs when needed. Neither proves the 3D board rendered correctly.

## Bounded implementation PRs

See [profiling the test suite](../development/test-profile-report.md) for step 1 commands, assumptions and results. The model runs offline and cannot change the acceptance suite.

| Order | Deliverable | Acceptance before moving on |
| --- | --- | --- |
| 1 | Timings, [deep profiling](#deep-profiling-and-optimization-decisions) and selection report | Reconstruct the full run from machine-readable spans, verify membership, rank the top three opportunities by removable wall time and report proposed deferrals without changing what runs. |
| 2 | Faster unchanged tests | Profile paired histories and the attached command case. Match all previous assertions, identities and order. Demonstrate mutation isolation and compare at least three matched runs per version. |
| 3 | One CQTest fixture and one Slate interaction | Pass success and failure cases, independent replay and cleanup. Identify the exact code path that still needs a real input test. |
| 4 | One rendered Automation Driver scenario and a separate Inspector feasibility check | Detect obstructed input and stale controls. Restore the desktop after injected failure. Keep Inspector optional if it cannot observe the game panel reliably. |
| 5 | Compare focused selection with full runs, then decide adoption | Complete a five-merge trial with no missed required failure, no unaccounted IDs and no concealed retries. Publish the measurements and revise the canonical policy, guides, PR instructions and agent guidance together if accepted. |

The [Python fixture comparison](../development/history-fixture-cost.md) records the step 2 measurements and isolation checks. On 2026-12-29 UTC, [#274](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/274) ran three matched pairs of the isolated `Attached495.DraughtCommand` case on Windows x64 under UE 5.8.3 NullRHI. The baseline was `98bae639`, the candidate `313e8f4e`. All six passed with the same single test identity and clean reports. After #266, [the integrated check](../development/attached-test-performance.md) passed all 560 Unit and Camera tests. The separate one-pair check measured 214.35 and 153.87 seconds in the isolated test. Keep it separate from the earlier pairs below.

| Order | Baseline test / process (s) | Candidate test / process (s) |
| --- | ---: | ---: |
| Baseline first | 319.70 / 342.45 | 249.09 / 271.81 |
| Candidate first | 333.16 / 356.27 | 251.25 / 273.83 |
| Baseline first | 312.87 / 334.85 | 234.26 / 256.58 |

Subtracting the candidate medians from the baseline medians gives 70.61 s less in this test (22.1%) and 70.63 s less per Editor process (20.6%). A separate diagnostic sampled about 166 process CPU seconds in 164 elapsed seconds. There was no Core service wait. Only small offline tasks overlapped the pairs. Measure whole-suite time separately and keep the full test where required.

See [the defender panel pilot](../development/defender-panel-pilot.md) for step 3. Keep the independent selector outside the existing Unit and Camera set. It exercises one interaction. It cannot replace an entire command history, a live Core check or a routed click.

[The rendered session form pilot](../development/session-form-pilot.md#windows-results-on-2026-12-29-utc) completes step 4. Retain Driver for related input changes and Inspector as an optional local diagnostic. Starting a separate Editor for every change would cost about 21 seconds on this workstation. No existing acceptance check was removed.

For step 2, the [#268 optimization](../development/unit-test-performance.md) already shares inputs and [#269](../development/history-discovery.md) optimizes discovery. On #268’s local profile, 399 paired histories took 604.5 of 774.6 test seconds. On #262, `Attached495.DraughtCommand` took 108.9 of 440.0 native test seconds. [#274](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/274) reuses serialized inputs within that one test. Reuse immutable inputs only. Preserve every real parser call, independent mutation and diagnostic name. Keep the combined command test intact when affected. Run the optimized histories once and the separate launcher and host checks once, following [#262’s instructions](../development/p5-attached-defender-495.md#prepare-and-compile).

[The five-merge decision](#five-merge-decision) closes step 5. The existing rotation stays in effect. The incomplete first observation and the lack of eligible deferrals prevent a claim of equivalent coverage from a smaller suite.

## What would count as faster

**Existing rotation.** Applying the complementary pair plus both free attached paths to each timing sample would have saved a median 16.6 minutes for the odd-slot selection or 15.2 for the even selection, relative to seven live games. This estimate applies only to eligible changes. It gives no savings on a mandatory full run. If four eligible PRs save 15 minutes each and the fifth stays full, the average saving is 12 minutes per PR. The actual saving depends on how frequently full triggers apply.

**Additional opportunity.** The longer handoff scenario alone took a median 17.3 minutes including its host. If its unchanged setup can be shortened so the entire scenario takes five minutes, that saves about 12 minutes per eligible PR. First demonstrate the same pending decision, history, private handoffs and failure detection on both routes. A shortened check cannot replace a changed deployment, input path or viewer transition. Measure the new time against the existing rotation and include the cost of the new tools.

Set pilot targets of a focused result within five minutes on a warm build and a median under 40 minutes through headless acceptance on eligible attached changes. Measure the visible work separately. Only after proving equivalence, try replacing repeated *unchanged* desktop setup with a shorter packaged check, keeping the changed action, both viewers and all required physical checks. Use only supported public setup paths. If a shorter path cannot reach the decision faithfully, keep the full playthrough. Do not promise a speedup from a tool until measured.

**Display and evidence rules.** This document needs no human or graphical verification. Before a future rendered pilot, put separate checkboxes, setup commands, expected outcomes and evidence requirements in the migration plan and PR. Run agent-operable checks when the display is available. Keep every packaged launch serial in the [verified Windows slot](unreal-migration-plan.md#windows-playtest-slot) under `current`. Never launch an archive directly. No Public access is needed. Keep Editor processes serialized on this workstation. Continue independent offline checks during display holds. Native Linux remains untested.
