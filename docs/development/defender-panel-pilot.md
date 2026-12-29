# Defender panel pilot

Step 3 of the [test update](../plans/test-update.md#bounded-implementation-prs) starts at `261ffb7a64288f5c29a40815a12bc555d11bec70`. The [migration plan](../plans/unreal-migration-plan.md#cqtest-and-the-defender-panel) governs acceptance. Keep the pilot separate from shipped builds and existing unit selectors. This PR adds fast synthetic coverage only. No gameplay behavior, test deferral, manual check or graphical run is in scope.

## Acceptance

- [x] Use a development Editor CQTest fixture with an explicit filter, a fresh session per case and bounded conditional waits. Reuse synthetic 49.5.0 documents and exercise the real session parser and Slate handler for selecting B’s defender. Do not open a window or contact a server.
- [x] B can act once. A waits. An old delivery, a second click and clicks during the request cannot send a second command. Delay one answer, check the matching receipt, projection and next prompt, and confirm selection keeps model positions. Distinguish explicit refusal from a lost response. Preserve command identity through reconciliation.
- [x] Verify teardown and independent replay after success, timeout and cancellation. Build Development Editor, check automation names, timings, warnings and failures, run relevant regressions and obtain independent reviews. Treat synthetic outcomes separately from HTTP and rendered results.
- [x] Identify the remaining routed input and graphical checks. Preserve all existing live and desktop requirements. The later rendered pilot owns physical focus, hit testing, clipping, obstruction and presentation.

## Reproduce on Windows x64

Use PowerShell 7, Git, Python 3.12 and [the Development Editor toolchain](p5-attached-defender-495.md#prepare-and-compile). Close other Editors. From a clean checkout of this PR, build once. No Core installation, credentials, play window or mouse input are needed.

```powershell
$ErrorActionPreference = 'Stop'
$engine = 'C:\Program Files\Epic Games\UE_5.8\Engine'
$project = (Resolve-Path 'WarhammerClient.uproject').Path
$out = Join-Path $PWD ('.local\development\defender-' + [guid]::NewGuid().ToString('N'))
$null = New-Item -ItemType Directory -Path $out
& "$engine\Build\BatchFiles\Build.bat" WarhammerClientEditor Win64 Development "-Project=$project" -WaitMutex -NoUBA -MaxParallelActions=2 "-UBARootDir=$out\uba" "-Log=$out\editor-build.log"
if ($LASTEXITCODE) { throw 'Build failed' }

$legacy = @(git grep -h -o -E 'Warhammer\.LiveCore\.(Unit|Camera)\.[A-Za-z0-9_.]+' 261ffb7a -- Source)
if ($LASTEXITCODE -or $legacy.Count -ne 556) { throw 'Baseline inventory changed' }
$focus = 'Warhammer.TestPilot.DefenderSlate495.'
$pilot = @('Accepted','Cancelled','Deadline','LostReply','Refused') | ForEach-Object { $focus + $_ }
function Invoke-DefenderSuite([string]$name, [string]$selector, [string[]]$expected, [int]$minutes) {
    if (Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue) { throw 'Editor already running' }
    $run = Join-Path $out $name
    $null = New-Item -ItemType Directory -Path $run
    $options = @(('"'+$project+'"'), '-NullRHI', '-RenderOffScreen', '-unattended', '-nosplash',
        '-nosound', '-NoCrashDialog', '-NoLiveCoding', '-NoTraceServer', '-stdout', '-FullStdOutLogOutput',
        '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False',
        '-ini:Engine:[ConsoleVariables]:HomeScreen.EnableHomeScreen=0', "-abslog=`"$run\native.log`"",
        "-ReportExportPath=`"$run\report`"", "-ExecCmds=`"Automation RunTests $selector`"",
        '-TestExit="Automation Test Queue Empty"')
    $process = Start-Process "$engine\Binaries\Win64\UnrealEditor-Cmd.exe" -WindowStyle Hidden -PassThru `
        -ArgumentList $options -RedirectStandardOutput "$run\out.log" -RedirectStandardError "$run\error.log"
    try {
        if (!$process.WaitForExit(60000 * $minutes)) {
            if (!$process.HasExited) { $process.Kill($true) }
            throw "Timeout in $name"
        }
        $process.WaitForExit()
        if ($process.ExitCode -ne 0) { throw "Editor failed in $name" }
    } finally { $process.Dispose() }
    $expected | python -I -B -c "import json,runpy,sys; names=sys.stdin.read().splitlines(); check=runpy.run_path('tests/migration/profile_run_spans.py')['identities']; got=check(json.load(open(sys.argv[1],encoding='utf-8-sig')),len(names)); sys.exit(0 if names and set(got)==set(names) else 'Unexpected membership')" "$run\report\index.json"
    if ($LASTEXITCODE) { throw "Unexpected results in $name" }
}
Invoke-DefenderSuite 'pilot' $focus $pilot 5
Invoke-DefenderSuite 'repeat' $focus $pilot 5
Invoke-DefenderSuite 'regression' 'Warhammer.LiveCore.Unit+Warhammer.LiveCore.Camera.' $legacy 25
```

The 556 baseline names are specific to this revision. CQTest generates the five pilot names, so comparing only quoted strings in C++ would miss them. Require a complete report, matching identities and zero unexpected errors, skips and warnings. Inspect the duration of each test in `report/index.json` and measure the entire process when comparing costs. Keep diagnostics local.

## Coverage boundary

The [fixture](../../Source/WarhammerClient/Private/Tests/DefenderPanelPilotTests.inl) replays synthetic histories and gives the parser B’s last receipt. The [offscreen panel](../../Source/WarhammerClient/Private/WarhammerClientGameMode.cpp) uses a placeholder for the world and acknowledges the parsed board. It checks the actual widget tree and invokes the button built by `SLiveCorePanel::RefreshOptions`. The delegate calls `SubmitAttachedDefenderUnit`. Reads and writes stop at the existing test hook before credentials or HTTP. The hook supplies the pending panel notification and the fixture delivers the held callback.

A 422 with a matching journal entry is final. Status zero leaves a command unresolved until reconciliation resends the exact ID and bytes. The intentionally withheld result expires a CQTest wait. Cancellation means discarding a held reply and shutting down the synthetic session. Neither case simulates the network stack. Keep real HTTP and Core checks for wire details, authorization, actual timeout and recovery.

`SButton::SimulateClick` calls the handler directly. The later rendered pilot still needs Slate hit testing, down/up routing, capture, focus, double-click consumption, clipped and obstructed controls, post-refresh geometry, paint, the 3D board and desktop restoration on failure. Preserve both player views and all packaged checks from the verified `current` slot. A direct handler result grants no physical or graphical credit.

## Results on 2026-12-29 UTC

Windows x64, Unreal Engine 5.8.3, Development Editor and NullRHI. Source `e237fb3ed4c4a0b15ef87830cb96b45f44f5a3e3`. Raw build logs, process records and reports are private under `.local/development/280/build-3` in the profiling checkout.

| Run | Passed | Time in tests | Process time |
| --- | ---: | ---: | ---: |
| Pilot | 5 | 6.08 s | 29.45 s |
| New process | 5 | 6.42 s | 29.68 s |
| Existing Unit and Camera | 556 | 523.68 s | 553.44 s |

The pilot ran Accepted, Cancelled, Deadline, LostReply and Refused in that order twice. In each process a fresh session completed after cancellation and the expected wait timeout. Both delayed acceptance and recovery reached the correct receipt, projection, text, control set and unchanged twelve-model board. The cancellation case exercises explicit fixture cleanup with a held callback. The external abort fallback was source-reviewed only. The two clean pilot runs meet the five-minute focused target with an already built Editor. They exercise a smaller path than the existing command test. Time alone establishes no equivalent replacement.

The initial cold build took about 260 seconds and reported the known C4701 warnings in `E02WorldProofGameMode.cpp` and `E02WorldInputTests.cpp`. The final incremental build took about 21 seconds. Additional history checks overlapped, so these figures do not estimate build performance. All final reports matched their expected identities with zero skips, warnings or failed tests, and all three processes returned zero.

The first source review found that testing only the old button’s eligibility could miss unexpected controls. Now the test checks the actual option count and the displayed details for both players. On `d8bfc8b5` all five initial checks passed. Adding bounded terminal waits on `e0be08da` produced a real test failure. The refusal wait timed out at 2,005 ms because a journalled rejection retains the local command record. The corrected case requires a known HTTP 422 outcome, the rejection text, no outstanding callback and no further reads or writes on retry or stale click. Production refusal handling is unchanged.

Fresh independent CODE and requirements agents passed the frozen source and pilot evidence. Each worked read-only with the original criteria, relevant source, installed UE interfaces and local results. Neither inherited chat history, used memory, obtained approvals, executed tests, received author or peer notes, or contacted external services. The implementer separately verified the full suite and matched binary and report hashes. The existing command suite checks exact wire identifier case. Keep that coverage when considering the smaller pilot. No new live, packaged, graphical or Linux result is claimed.
