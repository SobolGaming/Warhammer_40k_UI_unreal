## Reduce the cost of client JSON validation

**P10-JSON, Windows x64, UE 5.8.3.** Based on [the 49.6.0 player branch](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/272) and [the offline timing investigation](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/283). Use `codex/faster-bound-json`. Improve the client work performed every time it checks a projection or compares an offer. Preserve every Core request and validation step. Keep direct command and creation payloads on the existing serializer. No change to profile selection, hashes, schema, UI controls or supported actions.

### Implementation

- [x] Reduce temporary allocations during condensed JSON writing for internal bindings. Keep UE string escaping, original numeric tokens, case-sensitive key order and array order. Do not reuse computed results between reads.
- [x] Compare exact output against the previous path, including empty and nested values, keys and strings with escapes, preserved numeric spelling, ordinary numbers, reordered objects and mixed arrays. Preserve the distinction between projection and offer digests.

### Verification

- [x] Run a separate equivalence check on synthetic deliveries. Compare the isolated `Warhammer.LiveCore.Unit.Attached495.DraughtCommand` case in three alternating baseline/candidate pairs. Record test and process durations, ranges and any failures. Keep only a reproducible improvement. Require independent CODE and requirements review.
- [x] Full slot 12 after P10-C496 for a shared validation change. No variants deferred. Next scheduled full slot 15. Check actual parent before integration. Run all histories and launcher controls, Unit and Camera, Slate controls, E01 JSON preservation, packaged Resources, 49.6.0 Managed and Attach, 49.5.0 and 49.4.0 Managed and default Managed. Check delayed setup on 49.4.0 and both transport controls. Use fresh hosts and both player histories. Run all selectors below.

Core 49.5.0 under `Warhammer.LiveCore.Setup.` requires `PairReturnHoldDeepFirst495`, `FixedMovementScoutFirst495`, `PairReturnHoldScoutFirst495`, `TacticalDrawADeepFirst495`, `AttachedCommanderWreathedSecondCommand495`, `AttachedShadowLordSecondCommand495` and `AttachedShadowLordUseShooter495`. Core 49.6.0 under `Warhammer.LiveCore.Integration.` requires `RealSessionAction`, `ReopenSessionAction` and `LocalPlayerHandoffAction`. Follow [the player guide](../development/p10-core496-client.md) for runtime preparation and the same test commands, selecting this branch's integrated source and fresh output paths.

On 29 December 2026 UTC the independent code and requirements reviews passed. On Windows x64, `f8b41da3` matched every one of 570,284 previous writer outputs in the separate diagnostic. In three isolated pairs the median Draught case fell from 239.37 to 190.58 seconds (20.4%). The same 567 Unit and Camera tests passed in 562.85 seconds against an earlier 560.22 seconds, so there is no demonstrated suite-wide saving. Five offscreen Slate controls, 2,024 histories, 605 other offline checks, eleven real Core checks and two transport controls also passed. The integrated build also passed all 19 packaged checks. Both visible checks remain open. See [measurements and scope](#equivalence-and-repeated-work).

### Graphical checks

Codex completed both required checks. To reproduce, follow these steps. No owner retest is required. Native Linux remains untested. Use Windows x64, PowerShell 7, a clean integrated `codex/faster-bound-json` checkout and the prepared 49.6.0 runtime. Finish the native checks first. Build and verify this candidate's complete package as in [Prepare and compile](../development/p10-core496-client.md#prepare-and-compile), using the primary checkout. In those commands, replace `codex/p10-core496-client` with `codex/faster-bound-json`. Enter the printed absolute receipt path when prompted. Use the [fixed installation](../plans/unreal-migration-plan.md#windows-playtest-slot) for all launches. Do not permit public network access. Run the following before each test.

```powershell
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$head = (git rev-parse HEAD).Trim()
if ((git branch --show-current) -cne 'codex/faster-bound-json' -or (git status --porcelain)) { throw 'Check candidate.' }
$resolveClient = 'C:\SWDev\warhammer\.local\manual-client\tools\Resolve-PlaytestClient.ps1'
$receipt = (Resolve-Path -LiteralPath (Read-Host 'Absolute rebuilt package receipt path')).Path
$exe = & $resolveClient -CopyReceipt $receipt -SourceHead $head
if ($exe -ine 'C:\SWDev\warhammer\.local\manual-client\current\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe') { throw 'Check fixed installation.' }
```

- [x] **P10-JSON-V1** Run `./scripts/Start-Client.ps1 -CoreMode Managed -CoreVersion 49.6.0 -Port 19159 -ClientExecutable $exe`. Create one game. Choose a Fixed pair with A Grievous Blow as A, refresh, hand off through the privacy screen and choose Tactical as B. Refresh B and return to A. Confirm HTTP 200 for both choices, no private A choice on B's screen, intact rosters and a read-only stop before reserves. Close with Alt+F4. Confirm owned shutdown.
- [x] **P10-JSON-V2** Start the [separate server](../development/p10-core496-client.md#separate-server) on loopback port 19159 in another terminal. Run `./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.6.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe`. Create once, hand off to B and check waiting with no choices. Return to A, refresh and choose Tactical. Hand off to B and choose Fixed Assassination with Bring It Down. Verify both acceptances, privacy, refresh and the same stop as V1. Close with Alt+F4. Confirm host survival and stop the separate server.

For each game limit the single window to ten minutes. Observe each expected state before acting. Never repeat an uncertain command. Record candidate, package identity, Core identity, UTC, actions, HTTP results, private capture locations and clean shutdown.

### Equivalence and repeated work

On 2026-12-29 UTC the Windows Development Editor passed `Warhammer.LiveCore.Unit.Attached495.FailedHandoffRetry` and `Warhammer.Migration.E01Boundary.JsonPreservation` on `f8b41da36d5ac2dabb2f14f3f0dad5f64a4039e7`. The [writer](../../Source/WarhammerClient/Private/LiveCore/LiveCoreBindingJson.cpp) walks existing objects and arrays in their already established order. It calls the Unreal writer for strings, scalar values and punctuation. The input keys are still sorted and every validation and digest is computed as before.

In a separate temporary build of the same source, Codex ran `Warhammer.LiveCore.Unit.Attached495.DraughtCommand`. On every call, the diagnostic wrote the same object using the previous Unreal serializer and compared lengths and every TCHAR byte before returning the candidate text. **All 570,284 outputs matched.** The test passed once without warnings or errors. Process exit and owned job cleanup were normal. Report SHA-256 was `f9e411e8c25ac92b5ea1c39278baf55c3845a3b24b988b24bb5bff56fe7e0ca9`. The diagnostic also counted repeated content using in-memory BLAKE3 fingerprints of synthetic text, including HTTP status for replies. It did not retain those fingerprints in the report.

| Scope | Total | First occurrences | Share of text units after first occurrences |
| --- | ---: | ---: | ---: |
| Synthetic reply and status over the test | 8,588 | 2,192 | 97.2% |
| Writer outputs over the test, including fixture assembly | 570,284 | 346 | 99.0% |
| Writer outputs counted independently inside each reply | 570,061 | 249,221 | 5.5% |

The last row clears the set on every synthetic reply. The table counts text volume in TCHAR units. A repeated string can belong to a different viewer, revision, or recovery attempt. It can also appear once in a projection and once in an independent comparison. These results cannot establish redundant client validation or a percentage of saved time. No cached result, shortened scenario or modified parser is part of this change.

For future test work, start with the 12 second-round combinations in [the Draught test](../../Source/WarhammerClient/Private/LiveCore/LiveCoreAttached495Tests.cpp#L7186-L7192). The loop replays two opening histories six times each. The second effect and form index first influence the test when it decides what A sees in round two. Time those opening sequences separately before shortening any replay. Check whether repeated independent assertions can share immutable inputs while each client keeps its own state. Keep separate setup and full sequential proof where earlier state changes a refusal, player identity, receipt or stale-control result. Compare assertion and delivery coverage before making that change.


### Three timing pairs

Each run used UE 5.8.3 on Windows x64 with NullRHI and a fresh Development Editor process. Only `Warhammer.LiveCore.Unit.Attached495.DraughtCommand` ran. The baseline used `63cec41d` with documentation checkpoint `0d9760d5`. The new writer used `f8b41da3`. Each side used one frozen module across all three samples. The runs alternated order. No Core host, diagnostic probe, other build or Editor test ran concurrently. Other workstation activity was uncontrolled. The 570,284 output comparisons ran only in the separate diagnostic above.

| Pair | First to run | Previous test | New test | Saved | Previous process | New process |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 1 | Previous | 219.05 s | 159.89 s | 59.16 s | 240.61 s | 180.36 s |
| 2 | New | 239.37 s | 190.58 s | 48.79 s | 260.81 s | 212.19 s |
| 3 | Previous | 244.25 s | 194.27 s | 49.98 s | 265.69 s | 215.92 s |

**Keep the writer for integration testing.** The median test duration fell from 239.37 to 190.58 seconds, a 20.4% reduction. Process medians fell from 260.81 to 212.19 seconds, an 18.6% reduction. The smallest paired saving exceeded the spread of the three test times on either side. All six exact-name runs passed with no errors, warnings, unfinished or skipped tests, or forced process cleanup. The measurements support a saving for this case. They do not establish total PR savings or faster Core responses.

To repeat, build the Windows Development Editor separately at the two revisions. Follow the [isolated timing instructions](attached-test-performance.md#verification) with the exact selector above. Use an already built module each time and a new report directory for every invocation. Alternate the order as shown. Confirm test identity and normal exit before comparing the automation duration and full process time. The baseline reports are in `.local/development/baseline284` in the primary checkout. Candidate reports are in `.local/development/jsoncost` in the JSON worktree. For the equivalence diagnostic only, use a separate instrumented build. Write both encodings of every object, compare lengths and memory contents and use the candidate output. Compare count and mismatch totals against the saved diagnostic. Keep private artifacts local.

Independent source code and requirements reviewers passed `d6aa5e66` against `63cec41d`. Both reviewed local source and the installed UE headers read-only. They did not rerun tests. The build at `f8b41da3` adds direct includes for the condensed policy in both translation units. The evidence above uses that build.

### Broader verification

The exact 567 Windows Unit and Camera tests passed once on each build. The earlier baseline ran separately from the candidate. These were functional checks, not a controlled timing pair.

| UE automation time | Previous | New |
| --- | ---: | ---: |
| DraughtCommand | 235.27 s | 196.05 s |
| Other Attached495 tests | 110.22 s | 93.81 s |
| Profile group | 120.80 s | 157.52 s |
| All 567 including the groups above | 560.22 s | 562.85 s |
| Whole process | 586.48 s | 590.64 s |

The higher Profile time did not recur in a direct comparison. The same 152 `Warhammer.LiveCore.Unit.Profile.` cases ran four times with the same two module hashes as the Draught pairs. In order, the times were 160.95 s (previous), 154.52 s (new), 153.67 s (new) and 161.71 s (previous). All four runs passed with exact membership and no errors or warnings. A change in machine load could affect individual runs. No total suite or PR speedup is claimed.

The five `Warhammer.TestPilot.DefenderSlate495.` tests also passed with rendering disabled. These cover acceptance, cancellation, deadline, lost reply and refusal. The Unit and Camera report SHA-256 is `51c90df62a9e953b0534861568d9539d62329161b5aeea04c519d61b44362e91`. The offscreen Slate report SHA-256 is `04626195a484c0e82e81aff857626f076c486aa02c01826d60a1503c2d63b408`. All raw reports remain private in the same worktrees as the paired runs. An independent read-only reviewer reproduced the isolated timing arithmetic and checked the equivalence probe and repetition counters.

### Headless regression on the frozen source

On 29 December 2026 UTC, before merging the parent, the Windows x64 worktree at `f8b41da36d5ac2dabb2f14f3f0dad5f64a4039e7` passed the following checks. The UE 5.8.3 Editor module had SHA-256 `D306B0539872D3FB956EC4A725FE0F745D321101F0D8EFDF8051A15E3B3EB9C8`. Codex used the [player test procedure](../development/p10-core496-client.md) with that worktree's project, module and separate report directories. The prepared Python environments and Core supervisor were in the primary checkout at `0d9760d5`. The two trees matched on scripts, test helpers, project descriptor, configuration and content. Each real test used a fresh, owned loopback host. All eleven hosts stopped normally and their descendants exited.

- 2,024 synthetic Python histories passed in the original order. Discovery took 42.66 s of 817.95 s wall time. Ordered test ID SHA-256 was `aee905c375d44a320e1f6ac0631a6ea8e81652c9e52822cb719983ce296fdfc6`.
- 605 other offline cases passed, including 489 launch and supervision controls, 19 Linux package script tests on Windows, 87 boundary tests and 10 preset tests. These do not verify native Linux execution.
- The following selectors each passed once with zero errors or warnings in hidden, non-rendering Editor processes. Times are UE test durations. They exclude setup, host management, any external history checks and process startup. The first checks overlapped the independent offline history run. Compare these times only as an indication of cost.

| Test under `Warhammer.LiveCore.` | Core | Seconds |
| --- | --- | ---: |
| `Integration.RealSessionAction` | 49.6.0 | 7.03 |
| `Integration.ReopenSessionAction` | 49.6.0 | 7.07 |
| `Integration.LocalPlayerHandoffAction` | 49.6.0 | 9.87 |
| `Session.DelayedWatchSession` | 49.4.0 | 0.19 |
| `Session.DelayedWatchTransportFailure` | Synthetic | 2.07 |
| `Session.PlayerTransportTimeout496` | Synthetic | 30.03 |
| `Setup.AttachedCommanderWreathedSecondCommand495` | 49.5.0 | 339.90 |
| `Setup.AttachedShadowLordSecondCommand495` | 49.5.0 | 329.48 |
| `Setup.AttachedShadowLordUseShooter495` | 49.5.0 | 106.47 |
| `Setup.PairReturnHoldDeepFirst495` | 49.5.0 | 538.21 |
| `Setup.FixedMovementScoutFirst495` | 49.5.0 | 183.00 |
| `Setup.PairReturnHoldScoutFirst495` | 49.5.0 | 619.43 |
| `Setup.TacticalDrawADeepFirst495` | 49.5.0 | 129.11 |

Core commits were `275cd2ffc4c140373a54a3c5062a9801fdf471a0` for 49.6.0, `5429e04139c7378ed6e5e95ee0ec537a90f53a95` for 49.5.0 and `743670faed17002c2dfbb846c682e4aa34f8c23e` for 49.4.0. The transport checks used synthetic local failures. Evidence and the per-test report locations are under `.local/development/jsoncost` and `.local/development/jsoncost/live` in the JSON worktree.

### Integrated Windows package

The [integrated build and package evidence](../plans/evidence/2026-12-29-jsoncost-native.json) covers `eeb2f6806051793ce5bc700148e5cea36f66b97a` on Windows x64. The [headless source](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/commit/f8b41da36d5ac2dabb2f14f3f0dad5f64a4039e7) and this integration differ only in documentation. All files under Source, Config, Content, scripts and tests and the project descriptor are identical. PR #283 was documentation only. This is migration slot 12. Codex rebuilt the Editor, compiled and cooked the game and ran all 19 packaged checks on the verified physical `current` installation. The separately owned host survived Attach. No forced cleanup was needed. The graphical results follow.

Codex verified the Windows x64 package built from `eeb2f680` at checkpoint `7e3c7be0` using Computer Use on 29 December 2026 UTC. [Both visible checks passed](../plans/evidence/2026-12-29-jsoncost-visible.json). All 50 files were verified at the physical `current` path before each launch. Each Core 49.6.0 host recorded a fresh creation (HTTP 201), one automatic start and exactly two player commands (all HTTP 200). Both players saw one acceptance. No reserve command was sent. Managed stopped its owned host. The separate host survived Attach and then stopped cleanly. No manual verification remains.

V1 passed in Managed mode. A chose A Grievous Blow and Bring It Down. Refresh kept A waiting. The curtain hid A’s selection and receipt from B. B chose Tactical and refreshed. After a second curtain, A confirmed both public rosters and the stop at the first unanswered battle formations request.

V2 passed in Attach mode. B waited with no choices before A acted. A returned through the curtain, refreshed and chose Tactical. B saw no private A selection or receipt and chose Assassination and Bring It Down. B refreshed and handed back through the curtain. A saw both public rosters and the same read-only stop.
