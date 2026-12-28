# Measuring migration test performance

The [migration plan](../plans/unreal-migration-plan.md) owns gameplay scope. This test-only change targets repeated work on Windows x64. It does not change the client, Core, public protocol, packaged games or graphical acceptance criteria.

## Acceptance

Use the merged PR #257 tree at `528bf6449725300b4ac3787f9ef37419e6a2e454` as the baseline. Compare Editor automation with the same 551 Unit and Camera tests and offline discovery with the same 1,944 Python tests. Check identity as well as totals. Time the full suites separately. Compare expensive scenarios individually. Record wall time separately from per-test durations and avoid adding concurrent jobs together. Use successful runs only for the comparison. Report differing loads or incomplete measurements.

- [x] Share repeated construction of equivalent synthetic starting states. Give every mutable test its own copy. Preserve null values, nested arrays, intentional references, viewer isolation and distinct negative cases.
- [x] Exercise the same choices, errors, refreshes, handoffs and recovery paths. Preserve the assertions at the integration boundaries. Compare optimized fixtures with freshly constructed ones. Check that mutation cannot affect later cases.
- [x] Pass independent source and requirements reviews, a fresh Windows Editor build, the full native suites and all synthetic histories. Report material changes to elapsed time and remaining costs.

No manual or rendered test is required for this test-only PR. Do not count these checks as evidence for any gameplay milestone. Linux remains untested.

## What changed

The tests now construct each synthetic shooting position once for the relevant player, game and board. They copy before changing any nested rows. Declaration, roll and allocation cases build the request they use without constructing a second board. Where a handoff returns to the same step, the test can reuse that viewer’s serialized response. It still delivers each response to the session and checks the resulting state.

The Python history tests share the work of staging two players and resetting counters. They reuse the constant portions of the attack and roster data, build only the damage events needed by the rifle loop and copy each mutable history separately. The copy helper round-trips data that it creates in memory. It accepts no serialized input. All negative cases still use the real verifier. Histories with different casualty policies keep separate inputs.

A single control now checks fresh and copied data, alias identity and nested mutation isolation. Related checks that take different actions or fail at different boundaries still have individual names. Follow the [recurring test guidance](../../AGENTS.md#keep-recurring-tests-fast). When adding scenarios, reuse the input up to the first differing decision. Keep each changed input independent. Repeat the actual client call and verifier for every behavior under test. Avoid sharing expected answers or caching responses across viewers.

## Results

Codex measured [PR #268](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/268) on 2026-12-28 UTC, Windows x64, UE 5.8.3 Development Editor and Python 3.12.6. All 551 Unreal and 1,944 Python test identities matched and passed, without skips. Independent code and requirements reviews of `ef9a1a54f7a5346a8ae2e746ed8e5c1706052cad` passed. The reviewers used separate fresh Codex sessions with instructions for read-only source inspection, no inherited conversation, results, peer assessments, network or test execution.

| Timing in seconds | Baseline | Optimized | Time saved |
|---|---:|---:|---:|
| All Unit and Camera tests | 1,202.8 | 390.7 | 67.5% |
| Of those, Scout return fire | 491.8 | 51.9 | 89.4% |
| Return rifle subset | 84.2 | 7.0 | 91.7% |
| Return volley | 80.1 | 6.3 | 92.1% |
| Two squads | 57.4 | 12.6 | 78.0% |
| All offline histories | 1,114.8 | 774.6 | 30.5% |
| Of those, the 28 edited modules | 868.7 | 540.3 | 37.8% |
| Python including discovery | 1,392.5 | 1,068.2 | 23.3% |

Rows overlap. The per-test rows sum measured case durations. Editor wall time between the first test starting and the last finishing was 1,208.7 seconds before and 400.5 after. The Python timer ran from the start of discovery to completion of the suite, excluding interpreter startup and shutdown. Discovery took 276.6 seconds before and 292.6 after. Compilation, packaging, live server calls and graphical testing are separate. The workstation also ran other headless migration checks. These single-run comparisons are sensitive to machine load.

The baseline Editor report used `131486de1256e39c1c47bbc93ab49fca14211824` with identical source, assets, configuration and tests to the merge. The optimized Editor report used `ef9a1a54f7a5346a8ae2e746ed8e5c1706052cad`. Synthetic projection setup messages fell from 24,610 to 573. The first local trial failed its new equivalence assertion. Preserving the strict reader’s original numeric spellings fixed it. All four targeted tests then passed. The first full run passed before review tightened the isolation check to compare both controls against a fresh build. The table uses the full rerun after that change.

For Python, a timed unittest result recorded every test ID and its elapsed time during standard discovery. The baseline used a clean Git archive of the merge. An earlier timing run overlapped fixture edits and is excluded. Optimized Python files were identical between `d1dedab` and `ef9a1a5`. Ten sampled synthetic histories matched their original digests across both players. No historical game evidence or Core contract was changed.

The private timing records are in the performance checkout under `.local/development/`. Use `summary-unreal.json` for native report hashes and `compare-python.json` for the offline comparison. The baseline native report remains in the main checkout.

## Reproduce

From PowerShell 7 at the root of a clean checkout, use the same UE 5.8.3 installation and Python interpreter on both revisions. Preserve both output directories. Run the two timings sequentially for the most comparable results. The native command uses the Editor without graphics or audio. No packaged game, live host, credentials or player sessions are involved.

```powershell
$ErrorActionPreference = 'Stop'
$ue = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries'
$project = (Resolve-Path WarhammerClient.uproject).Path
$report = Join-Path (Get-Location).Path ('.local/performance-' + [guid]::NewGuid().ToString('N'))
& "$ue\DotNET\UnrealBuildTool\UnrealBuildTool.exe" WarhammerClientEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE -NoUBA -MaxParallelActions=2
if ($LASTEXITCODE) { throw 'Editor build failed' }
$timer = [Diagnostics.Stopwatch]::StartNew()
& "$ue\Win64\UnrealEditor-Cmd.exe" $project -NullRHI -NoTraceServer '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False' '-ini:Engine:[ConsoleVariables]:HomeScreen.EnableHomeScreen=0' -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$report" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Unit+Warhammer.LiveCore.Camera.' '-TestExit=Automation Test Queue Empty'
if ($LASTEXITCODE) { throw 'Editor automation failed' }
"Windows Editor seconds including startup and exit $($timer.Elapsed.TotalSeconds)"
$results = Get-Content (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
$expected = @(Select-String -Path Source/WarhammerClient/Private/LiveCore/*Tests.cpp,Source/WarhammerClient/Private/Tests/LiveCoreCameraTests.cpp,Source/WarhammerClient/Private/WarhammerClientGameMode.cpp -Pattern '"(Warhammer\.LiveCore\.(?:Unit|Camera)\.[^"]+)"' | ForEach-Object { $_.Matches[0].Groups[1].Value })
if ($results.failed -or $results.notRun -or $results.inProcess -or $results.succeededWithWarnings -or $results.succeeded -ne $expected.Count -or (Compare-Object $expected $results.tests.fullTestPath)) { throw 'Incomplete or unexpected test set' }
$results.tests | Sort-Object duration -Descending | Select-Object -First 10 fullTestPath,duration
$timer.Restart()
python -I -B -m unittest discover -s tests/migration -p 'test_prepare_*.py'
if ($LASTEXITCODE) { throw 'Offline histories failed' }
"Offline seconds including discovery $($timer.Elapsed.TotalSeconds)"
```

Check the Python summary for skipped tests and the expected count on the selected revision. Python's reported `Ran ... tests in ...` duration excludes discovery. The outer timer includes it.
