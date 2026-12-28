# Measuring migration test performance

The [migration plan](../plans/unreal-migration-plan.md) owns gameplay scope. This test-only change targets repeated work on Windows x64. It does not change the client, Core, public protocol, packaged games or graphical acceptance criteria.

## Acceptance

Use the merged PR #257 tree at `528bf6449725300b4ac3787f9ef37419e6a2e454` as the baseline. Compare Editor automation with the same 551 Unit and Camera tests and offline discovery with the same 1,944 Python tests. Check identity as well as totals. Time the full suites separately. Compare expensive scenarios individually. Record wall time separately from per-test durations and avoid adding concurrent jobs together. Use successful runs only for the comparison. Report differing loads or incomplete measurements.

- [ ] Share repeated construction of equivalent synthetic starting states. Give every mutable test its own copy. Preserve null values, nested arrays, intentional references, viewer isolation and distinct negative cases.
- [ ] Exercise the same choices, errors, refreshes, handoffs and recovery paths. Preserve the assertions at the integration boundaries. Compare optimized fixtures with freshly constructed ones. Check that mutation cannot affect later cases.
- [ ] Pass independent source and requirements reviews, a fresh Windows Editor build, the full native suites and all synthetic histories. Report material changes to elapsed time and remaining costs.

No manual or rendered test is required for this test-only PR. Do not count these checks as evidence for any gameplay milestone. Linux remains untested.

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
