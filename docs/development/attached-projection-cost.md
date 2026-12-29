# Where the Draught of Terror test spends time

**Keep the existing fixtures. Optimize JSON writing first.** On Windows x64, one instrumented run of `Warhammer.LiveCore.Unit.Attached495.DraughtCommand` spent 207.95 of 215.37 seconds in client reply handling. The entire time outside those calls was 7.42 seconds. Eliminating every remaining test preparation cost could save at most 3.5% in this observation. Building the full synthetic projection text itself took 1.17 seconds.

## Measurement

This test uses synthetic inputs and no Core connection. See the [earlier fixture work](attached-test-performance.md) and [measurement plan](../plans/test-update.md#trace-the-rest-of-the-critical-path). The instrumented run used the source of [the parent client](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/272) at `63cec41dc91e71f96badce5a83d8f8d9ca3d9b20` plus the plan-only checkpoint `5022cc3f` and a local timing probe. The display was reserved for the owner. Other workstation load was uncontrolled. No other client or Editor check ran concurrently.

Each row charges only the time spent outside its measured children. The counters cover the game thread of the one test. They measure elapsed time, including scheduling and timer overhead. A call can enter several measured regions. Do not sum call counts as independent operations.

| Timed region | Calls | Exclusive seconds |
| --- | ---: | ---: |
| Condensed JSON output | 571,048 | 85.213 |
| Deserialize values | 18,244 | 46.129 |
| Sort keys recursively | 570,284 | 27.507 |
| Check decoded keys | 18,244 | 27.038 |
| Projection digest outside sorting and writing | 88,162 | 10.447 |
| Other client reply work | 8,588 | 9.588 |
| Check JSON grammar and limits | 18,389 | 5.153 |
| Offer digest outside sorting and writing | 482,122 | 2.034 |
| Build projection text | 67 | 1.169 |
| Other test work | 1 | 0.583 |
| Change a fixture | 2,212 | 0.259 |
| Bind or rebind a fixture | 223 | 0.211 |
| Look up a fixture | 1,055 | 0.043 |
| Other parser work | 18,389 | 0.003 |

The full parser span was 78.32 seconds. Grammar and bounds checks can stop a read before the other passes. The combined fixture binding and rebinding span was 4.70 seconds including nested calls. Some JSON output time belongs to fixture construction. Never add the inclusive spans to the table.

In the uninstrumented full suite on `63cec41d` the test used 235.27 of 560.22 seconds, with some overlap with Python histories. It took 158.3 seconds on the preceding client. These different loads and revisions cannot establish a speedup. Neither the headless integration profile nor desktop pauses account for this offline time.

## Repeat the diagnostic

1. Use Windows x64 and the Development Editor from UE 5.8.3 on a separate checkout of the source above. Use the [isolated selector](attached-test-performance.md#verification). Keep other test processes closed. Use NullRHI, RenderOffScreen, unattended mode, no splash, sound, live coding or trace server.
2. For a separate diagnostic build, add scoped timers using `FPlatformTime::Seconds()` and a thread-local pointer to the current scope. Enter only for the duration of the single test. Count each scope on exit. Accumulate elapsed time, subtract child durations for exclusive time, and add the whole duration to the immediate parent. Log only the label, count and two durations after the test. The local probe and raw reports remain outside the project.
3. In [LiveCoreAttached495Tests.cpp](../../Source/WarhammerClient/Private/LiveCore/LiveCoreAttached495Tests.cpp) time the whole test, its synthetic reply callback, `Projection`, `BindProjectionHash`, `FDraughtInputs::Get` and `FDraughtInputs::ReplaceResult`. In [CoreBoundaryEvidence.cpp](../../Source/WarhammerClient/Private/Migration/CoreBoundaryEvidence.cpp) time `ParseObject`, its initial syntax check, the key-reader phase and final deserialization. The key phase includes cleanup of the reader after deserialization. In [LiveCoreSession.cpp](../../Source/WarhammerClient/Private/LiveCore/LiveCoreSession.cpp) time `Json`, `OfferDigest`, `LiveCoreAttached495::ProjectionHash` and each outer call to `SortOfferKeys`. Count one sort per tree.
4. Check one success with the exact test identity, zero errors, warnings, skips or unfinished tests, normal process exit and empty owned job. Sum exclusive times and compare with the scoped total to within one millisecond. Restore the uninstrumented source before timing any optimization.

On 2026-12-29 UTC the diagnostic passed. Editor reported 215.390 seconds for the test and the process took 237.661 seconds. The exclusive sum and outer interval differed by two microseconds after rounding. The instrumented report SHA-256 was `f51c021b5b7dc25dccfcbb084e8a29e757fe45420afb8779baef65b1ce8a7bbc`. Codex kept the local patch, timing header, report and logs under `.local/development/cost283` in the performance worktree.

## Decision and verification

- [x] Identify the expensive regions in an isolated run. Client JSON output and parsing dominate.
- [x] Preserve all scenarios, delivery counts, parser calls, malformed cases, exact bytes, number spelling, array order, viewer isolation, recovery and test independence. Only documentation remains in this change. The temporary instrumentation has been removed.
- [x] Rule out an additional fixture change in this PR. Changes to shared production code need a separate bounded PR. Compare at least three alternating uninstrumented baseline and candidate pairs, medians and ranges, equivalent output, assertion and test identities, and complete affected regressions there. No optimization is claimed in this measurement.
- [x] Independent code and requirements reviews passed the diagnostic on `c172ff3b`. The two fresh reviewers checked the local patch, timing outputs and clean report read-only. Neither reran tests or independently verified other workstation activity.

No manual, graphical or additional acceptance checks are required for this diagnostic record. No production, test or compatibility behavior changes. Native Linux remains untested.
