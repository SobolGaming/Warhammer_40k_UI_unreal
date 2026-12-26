# Finish a Fixed game after both Scout volleys on Core 49.5.0

Use Windows x64, UE 5.8.3 and PowerShell 7. Keep [49.5.0](../development/p10-core495-runtime.md), [49.4.0 and 49.3.0](../development/p10-core494-runtime.md) in separate installations. Use dedicated disposable games and free loopback ports 19158 and 19159. Keep launch logs, receipts and screenshots private. Never resubmit an uncertain command. A successful Attach health check cannot prove the server version before game creation.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,020,930,822 bytes. The executable SHA-256 is `16fef96b145db6bfc9312005a842e0f7ff0763e191ec9057723b11e4a30b72a2`. From a fresh PowerShell 7 terminal use the command below. Follow [the two game setups](#open-the-two-test-games) first. Each uses a fresh 49.5.0 server.

For V1 attach as A before the first rifle choice. For V2 keep the completed Editor game running and reopen the result separately as A and B.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5twosquads495\53f653e\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

The headless Editor commands turn off usage reporting for those processes to avoid unrelated network warnings. Keep the normal warning checks enabled.

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p5twosquads495-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p5twosquads495-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p5twosquads495-client-executable.txt' -Value $taskExe -Encoding utf8
Get-FileHash -LiteralPath $taskExe -Algorithm SHA256
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Resources -CoreVersion 49.5.0
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -CoreVersion '49.5.0' -Port 19158
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -CoreVersion '49.4.0' -Port 19158
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -Port 19158
```

Run the required non-visible Unit and Camera suites against the just-built Editor module. This block defines its own report path and checks the structured result. Preserve any failure. The coordinator uses a bounded owned-process runner for the same command. If this reproduction command does not exit within 40 minutes, stop this owned command, retain its logs and mark the run incomplete.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUnitReport = Join-Path (Get-Location).Path ('.local/unit-reproduction-' + [guid]::NewGuid().ToString('N'))
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False' '-ini:Engine:[ConsoleVariables]:HomeScreen.EnableHomeScreen=0' -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$taskUnitReport" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Unit+Warhammer.LiveCore.Camera.' '-TestExit=Automation Test Queue Empty'
if ($LASTEXITCODE -ne 0) { throw 'Native Unit process failed. Preserve its report/logs.' }
$taskUnitResult = Get-Content -LiteralPath (Join-Path $taskUnitReport 'index.json') -Raw | ConvertFrom-Json
$taskExpected = @(Select-String -Path Source/WarhammerClient/Private/LiveCore/*Tests.cpp,Source/WarhammerClient/Private/Tests/LiveCoreCameraTests.cpp,Source/WarhammerClient/Private/WarhammerClientGameMode.cpp -Pattern '"(Warhammer\.LiveCore\.(?:Unit|Camera)\.[^"]+)"' | ForEach-Object { $_.Matches[0].Groups[1].Value })
if ($taskExpected.Count -ne 513 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P5-TWO-SQUADS495 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [host and launcher controls](../development/p10-core495-runtime.md#automated-controls-and-host-checks) on this candidate. Use the separate server below and run this Attach automation in a fresh second terminal. Stop that server with Enter after the test. Use a new server for each graphical Attach game.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p5twosquads495-client-executable.txt').Trim()
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $exe -Mode Core -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/'
```

## Separate server

In terminal 1 start the pinned development server. Leave the terminal open until the client exits and Attach is checked.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$server = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -CoreVersion 49.5.0 -Port 19159
try {
    if (!$server.owned -or $server.status -cne 'READY') { throw 'Check readiness.' }
    $null = Read-Host 'Press Enter after the attached client exits'
    $probe = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/'
    if ($probe.status -cne 'ATTACHED_HEALTHY' -or $probe.owned) { throw 'Check attachment.' }
} finally {
    if ($server.owned) { & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 90 | Select-Object status, forcedTermination }
}
```

## Reproduce the offline checks

From the Unreal checkout, use PowerShell 7 with Python on PATH. These commands check the history verifiers and launcher controls without starting Unreal or a Core server.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
python -I -B -m unittest discover -s tests/migration -p 'test_prepare_*.py'
if ($LASTEXITCODE) { throw 'History verifier tests failed.' }
python -B -m unittest discover -s tests/migration -p test_start_client.py
if ($LASTEXITCODE) { throw 'Python launcher tests failed.' }
foreach ($name in @('Test-CoreRuntimeProfiles','Test-StartClient','Test-CoreStartupControls','Test-CoreDevelopmentCredentials','Test-CoreStopControls','Test-ClientPackageGuards','Test-DelayedSpectator')) {
    $result = & "./tests/migration/$name.ps1"
    if ($result -is [string]) { $result = $result | ConvertFrom-Json }
    if ($result.status -notlike 'PASS*' -or !$result.cases) { throw "Failed $name" }
    "$name passed $($result.cases) checks."
}
```

## Dedicated setup tests

Start with the compiled Editor from the build above and a free port. Run each test in a fresh terminal, one at a time. Let the server stop before the next run. Replace the exact test name in the command below for each subsequent run. Keep reports and logs private.

Run four fresh games. Each starts at creation. After each game allow up to 90 seconds for the owned reference server to exit normally. Treat any forced termination as a failed shutdown, even if every process exited. Check the placement refusal, replay, correction and both private views. These full routes include the earlier setup cases. Count each full route once.

1. `Warhammer.LiveCore.Setup.PairTwoSquadsScoutFirst495` with Scouts first and a direct Scout move into range.
2. `Warhammer.LiveCore.Setup.PairTwoSquadsDeepFirst495` with Deep Strike deployed first and a direct Scout move.
3. `Warhammer.LiveCore.Setup.FixedMovementScoutFirst495` with Tactical B as a control.
4. `Warhammer.LiveCore.Setup.TacticalDrawADeepFirst495` with Tactical A as a control.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$project = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$run = Join-Path (Get-Location).Path ('.local/formations495-live-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$name = 'Warhammer.LiveCore.Setup.PairTwoSquadsScoutFirst495'
$pin = '5429e04139c7378ed6e5e95ee0ec537a90f53a95'
$build = 'warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326'
$server = $null
$saved = @{}
foreach ($key in 'WH_CORE_BASE_URL','WH_LIVE_CORE_TEST_URL','WH_CORE_ADMIN_TOKEN','WH_CORE_PLAYER_TOKEN','WH_CORE_PLAYER_B_TOKEN') {
    $saved[$key] = [Environment]::GetEnvironmentVariable($key, 'Process')
}
if ($null -ne $env:WH_CORE_SPECTATOR_TOKEN) { throw 'Use a clean player shell.' }
try {
    $server = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -CoreVersion 49.5.0 -Port 19159
    if (!$server.owned -or $server.status -cne 'READY' -or $server.endpoint -cne 'http://127.0.0.1:19159/') { throw 'Check Managed host readiness.' }
    $record = Get-Content -LiteralPath $server.receiptPath -Raw | ConvertFrom-Json
    if (!$record.owned -or $record.status -cne 'READY' -or $record.contractVersion -cne '49.5.0' -or
        $record.coreCommit -cne $pin -or $record.runtimeBuildId -cne $build -or $record.runtimeResourceCount -ne 3549 -or
        !$record.health.authenticated -or $record.health.httpStatus -ne 200) { throw 'Check the dedicated host identity.' }
    $env:WH_LIVE_CORE_TEST_URL = $server.endpoint.TrimEnd('/')
    $options = @($project, '-NullRHI', '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False', '-RenderOffScreen', '-unattended', '-nosplash', '-nosound', '-NoCrashDialog',
        '-NoLiveCoding', '-HttpNoProxy=127.0.0.1', '-WarhammerCoreVersion=49.5.0', "-ReportExportPath=$run\report",
        "-abslog=$run\editor.log", "-ExecCmds=Automation RunTests $name", '-TestExit=Automation Test Queue Empty')
    $quoted = ($options | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $client = Start-Process -FilePath $editor -ArgumentList $quoted -WorkingDirectory (Get-Location).Path -WindowStyle Hidden -PassThru
    try {
        if (!$client.WaitForExit(9000000)) {
            if (!$client.HasExited) { $client.Kill($true) }
            throw 'Owned Editor timed out. Retain private logs and discard the game without retrying.'
        }
        if ($client.ExitCode -ne 0) { throw 'Editor process failed.' }
    } finally { $client.Dispose() }
    $result = Get-Content -LiteralPath (Join-Path $run 'report/index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne $name -or
        $result.tests[0].state -cne 'Success' -or $result.tests[0].warnings -ne 0 -or $result.tests[0].errors -ne 0 -or
        $result.failed -ne 0 -or $result.succeededWithWarnings -ne 0 -or $result.notRun -ne 0 -or $result.inProcess -ne 0) {
        throw 'Expected exactly one successful Editor test with no warnings.'
    }
    $result | Select-Object succeeded, failed, notRun
} finally {
    try {
        if ($server -and $server.owned) {
            $closed = & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 90
            if ($closed.status -cne 'STOPPED' -or $closed.forcedTermination) { throw 'Inspect owned host shutdown.' }
            $closed | Select-Object status, forcedTermination
        }
    } finally {
        foreach ($key in $saved.Keys) { [Environment]::SetEnvironmentVariable($key, ($saved[$key] ?? [NullString]::Value), 'Process') }
    }
}
```

## Open the two test games

The steps below give the full interactive route. Timed V1 opens in the package before step 22. For timed V2 go straight to [Timed V2 with a completed game](#timed-v2-with-a-completed-game). Check the five-rifle declaration and both histories before selecting any rifle. Keep the same client through the remaining choices.

Use one new server for each check. Codex uses the same build’s headless Editor for deployment through step 7, including the alternate order in V2. To do this, run the dedicated test block in terminal 1. It starts its own server. Add `$null = Read-Host 'After the client exits and both views are checked, press Enter to stop'` immediately after `$result | Select-Object succeeded, failed, notRun` inside the `try` block. Use `Warhammer.LiveCore.Setup.PairScoutRangeScoutFirst495` for V1 or `Warhammer.LiveCore.Setup.PairScoutRangeDeepFirst495` for V2. Each [setup test](#dedicated-setup-tests) stops before A’s first redeployment. It includes a rejected placement, an exact replay of the HTTP 422 response and a corrected submission. Keep this server running. This host replaces the one in [Separate server](#separate-server). For manual reproduction, launch the Attach client in terminal 2 and open the existing session as A using the private ID from the server access log (`$record.stderr`). Begin at Refresh in step 7. For either order, use the terminal 3 preparation command in V2 once before step 8. For timed V1 Codex prepares steps 8–21 before launch using 15 public player commands. This includes the direct move, both holds, free decline and five-rifle declaration. Open the packaged client as A immediately after the five-rifle declaration, while all five groups are unanswered. At step 22 start the verifier before selecting any group. Keep that client open for the whole attack and all handoffs. Use the indicated order, keep the dice and check both histories after each rifle. A new client opened at Deep Strike cannot establish the prior attack and must withhold B’s shooting selection. Stop on any mismatch or interruption. The dedicated Editor handles all actions up to the final result for timed V2. Use the interactive steps below to reproduce without the local preparation helper. The time limit applies to the game window. Never put the ID in a command, screenshot for publication or report.

To reproduce without Editor preparation, start the [separate server](#separate-server) instead and use the full steps below to create the game in the package. In either route check both handoffs. After closing each client, confirm the host is healthy and press Enter in terminal 1 to stop it. Managed startup is covered separately by automation.

Check each of A’s Movement decisions before confirming it. Use refresh and private handoff in both games before choosing Normal Move. No other unit should move.

[Automated checks](../plans/evidence/2026-12-26-p5twosquads495-native.json) and [P5-TWO-SQUADS495-V1 and V2](../plans/evidence/2026-12-26-p5twosquads495-visible.json) passed. Reproduction is optional.

Rifle buttons show how many targets were visible and in range **when the volley was declared**. These counts can include a Scout destroyed by an earlier rifle in that volley. Check current survivors against the board and public roster. Only eligible survivors may appear for a new assignment. The model inspector counts a destroyed Scout as unplaced. Check reserves separately.

## P5-TWO-SQUADS495-V1 — First rifle group

With the chosen server ready in terminal 1, launch the package from terminal 2.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p5twosquads495-client-executable.txt').Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

1. Create one game. As A choose Fixed Assassination and Bring It Down. Hand off through the privacy screen. As B choose Fixed Assassination and Bring It Down. Check both revealed mission pairs. Hand back to A. Wait for HTTP 200 after each submission.
2. Check A’s reserve choices include completion, Deep Strike and Strategic Reserves. Check 0 of 1,000 points and the two contributions of 0 and 300. Declare Strategic Reserves once. Refresh. Confirm the new offer has only completion and Deep Strike, with 300 points already declared.
3. Hand off to B and verify the waiting view has no reserve controls. Return to A and check the same two choices. Choose Complete Reserve Declarations. Refresh and check that A waits with 14 unplaced models. Hand off to B through the privacy screen.
4. Select B’s Scouts. Enter X, Y and facing in issued order. Review the five poses below in inches and degrees and confirm once. Check HTTP 200, five placed, nine unplaced. Pass back to A. Only use these instructions for a fresh game with the specified declarations.

| Model | B Scouts | A Scouts | A Deep Strike |
| --- | --- | --- | --- |
| 1 | 1, 17, 180 | 1, 43, 0 | 2, 50, 0 |
| 2 | 1, 15.2, 180 | 1, 44.8, 0 | 2, 51.8, 0 |
| 3 | 1, 13.4, 180 | 1, 46.6, 0 | 2, 53.6, 0 |
| 4 | 2.8, 17, 180 | 2.8, 43, 0 | — |
| 5 | 2.8, 15.2, 180 | 2.8, 44.8, 0 | — |

5. Choose A’s Scouts first. Enter their five poses from the table, review and confirm once. Wait for acceptance and check ten placed, four unplaced. Refresh A. Expect a single deployment choice for Deep Strike. Select it once.
6. Begin editing, then hand off to B while placement is pending. Check the privacy screen, waiting view without a draft and unchanged board. Pass back to A. Enter the remaining three Deep Strike models using the table above. Review, cancel and review again.

7. Confirm once and check HTTP 200. Refresh A. Verify 13 placed, one in reserve and a single Complete Redeploys control. Hand off to B and refresh. Verify the waiting view with no controls. Return to A through the privacy screen.
8. Submit Complete Redeploys once as A. Wait for HTTP 200. A must wait for B. Hand off and check B’s copy has one Complete Redeploys option. Refresh and verify the same option remains.
9. Submit it once as B. Verify HTTP 200. Refresh both views through private handoff. Check that redeployment is complete, the board remains unchanged and only A can complete pre-battle actions.
10. Refresh A. Hand off to B and back. Verify B waits and A has one Complete Pre-battle Actions control. Submit it once as A. Check HTTP 200 and that A waits. Hand off and refresh B. Confirm the same 13 models and one reserve. Do not move any Scout.
11. Use Complete Pre-battle Actions once as B. Check HTTP 200. Inspect the refreshed views for both players. Verify A reaches round-one Movement with 1 CP and 0 VP each. Check 13 placed, one unplaced, A’s Scouts ready to select and B waiting.
12. Select A’s Scouts once. Check HTTP 200. Refresh, hand off to B and confirm B cannot issue orders. Return to A, check both Remain Stationary and Normal Move, and choose Normal Move. Verify all five starting poses. Hand off once more and check that B sees no editable paths. Return to A.
13. Both deployments use the same positions. Enter the following five endpoints in inches, all facing 0°. Use the same model order as in the setup table. Leave waypoints empty.

| Model | X | Y |
| --- | --- | --- |
| 1 | 1 | 37.2 |
| 2 | 1 | 39 |
| 3 | 1 | 40.8 |
| 4 | 2.8 | 39 |
| 5 | 2.8 | 40.8 |

14. Review the five direct paths. Check that only the proposed endpoints have changed.
15. Confirm the direct move once. Require HTTP 200. Check that only A can choose Deep Strike or the reserve vehicle. Refresh A, hand off to B through the privacy screen, refresh B and return to A. Verify the same five endpoints, eight unchanged placements, one reserve, 1 CP and 0 VP each.
16. In V1 select the vehicle, then explicitly choose Remain Stationary. In V2 do this with Deep Strike instead. Require HTTP 200 after each click. Refresh and confirm the other unit alone remains. Repeat the selection and the stationary action for that unit. Require two more HTTP 200 responses. Never submit on B’s behalf.
17. Check that A now waits. Hand off to B and refresh. Confirm B has Fire Overwatch on A’s turn. Check both pairs, all 13 placements, the reserve, CP and VP. Decline Fire Overwatch once for free. Check HTTP 200. Verify B waits and both players still have 1 CP.
18. Hand off to A. Check that A can select the Scouts or skip both shooters. Select the Scouts once. Require HTTP 200 and a Normal Shooting choice. Refresh, hand off to B and back. B must have no action.
19. As A choose Normal Shooting once. Require HTTP 200 and a declaration against B’s Scouts. Select four rifles, starting from the last row in V1. Verify the counter and that review is unavailable. Select the fifth and choose Review selected (5). Verify the single target and all five rifles. Do not confirm yet.
20. In V1 cancel the review after selecting in reverse display order. Check that no attack was submitted, then rebuild the full review. In V2 hand off while reviewing and check the privacy screen. Verify B cannot act. Return to A, refresh and rebuild the full review. Verify that no shot was submitted.
21. Confirm shooting once. Check HTTP 200. Confirm five distinct rifle groups with two attacks each. Refresh and hand off to B. Check B has no group controls. Return to A and verify the same five choices. Confirm 13 models placed, one reserve, four Fixed missions and 1 CP and 0 VP each.
22. Before choosing any group, run the matching V1 or V2 verification command at the end of this page in terminal 3. Leave it running. Wait for confirmation of the five groups.
23. Select the first displayed rifle group in V1 or the last in V2. Check HTTP 200 after every submission. Require A to see the first hit die and a free option to keep it. On the first rifle refresh A, pass to B and back and confirm A sees the same die and group. B must have no private die or command. On later rifles pass control only when the deciding player changes until step 38. Check the privacy curtain and that the player waiting has no action at each change.
24. Keep A’s first hit roll once. Check the separate offer for the second attack. Keep that hit roll once. The values may match. If Core moves straight to the remaining groups, continue at step 29.
25. Keep each wound roll Core offers as A. Check the original attack number, which can start at two. Only A can act. A second offer must name a later attack. Go to step 29 if the group ends.
26. For armour, check A has no die value or controls. Hand off through the privacy screen. Verify B sees the armour die. Keep each armour roll once for free. A remains active. Never assign a die on behalf of Core.
27. When Core asks B to choose a defender, check each available position against the current survivors. Only B can select. Choose the first displayed Scout in V1 or the last in V2. On a second explicit choice for the same rifle, choose the opposite end of the list. If Core assigns a die automatically, check the result without submitting anything.
28. Verify the remaining wounds and any removals against Core’s results. Start with 13 placed and one vehicle in reserve. For each Scout destroyed, expect one fewer placed and one more unplaced in the inspector. Only the vehicle is in reserve. All survivors must stay in position. A model already removed cannot appear as a new defender. If Core interrupts the attack for target replacement, stop. Verify the read-only prompt in both views, record the casualty and preserve the run. Do not decline. Press Enter once in terminal 3 at the pending prompt. Expect an incomplete result identifying `select_target_replacement`. This branch does not establish the remaining rifle sequence.
29. At the next unanswered group choice or after Core selects the final rifle, press Enter once in terminal 3. Require both histories to agree. Expect four remaining groups after the first rifle, then three, then two. Up to that point verify only the selected rifle disappeared, even if the display order changed. After the fourth, verify Core chose the final rifle without any further input.
30. If B still has the screen, check that B cannot act and hand back to A. Check both Fixed pairs, one reserve and 1 CP and 0 VP each. If four, three or two groups remain, only A can select one. Repeat steps 23–30 as A while a group choice remains. Stop if either history fails or the visible state differs.
31. When Core selects the last rifle, check the automatic selection message and A’s first hit die. Repeat steps 24–28 for this last rifle. A wounded or lone defender may take the next die automatically. Check any final casualties, including an empty Scout unit if Core removed the last defender. Hand back to A if necessary. Check that A can choose between Deep Strike and End Shooting. The skip must name only Deep Strike. Press Enter in terminal 3 and wait for both histories to verify this checkpoint.
32. Require both options for A. Highlight Deep Strike and confirm the three placed models. Choose Deep Strike once. Require HTTP 200 and the Normal Shooting offer. Press Enter once in terminal 3 and wait for the verifier to check the selection.
33. Check A’s Normal Shooting offer. Select Normal Shooting once. Check HTTP 200. Core should complete Shooting without an attack by Deep Strike and without skipping any unit. Inspect the next request without answering. Confirm the same positions, surviving Scouts, wounds, one reserved vehicle, four Fixed missions and 0 VP each. Expect one of the following Core requests.

   - A’s Fight can pause for B to choose a coherency casualty with 1 CP each.
   - B’s Command can pause for Insane Bravery with 2 CP each.
   - B can be in Movement with 2 CP each.
   - If B has no Scouts left, check for A’s second Movement phase with 3 CP each.

34. Hand off to B. Verify the result in both views. Press Enter in terminal 3. If Core stopped for another decision or advanced to round two, leave it unanswered, preserve the incomplete run and close normally. This run cannot count as a B Movement check. Continue only when both histories confirm B’s Movement.
35. Expect only B’s surviving Scouts to be selectable. Compare positions and wounds against the attack result. Select the Scouts once. Check HTTP 200 and the movement options. Press Enter in terminal 3 and wait for confirmation.
36. Check that B can keep the same unit in place. Choose Remain Stationary once. Require HTTP 200. Verify the positions, health, model counts, missions, reserve, 2 CP and 0 VP each. Pass to A and inspect the Fire Overwatch offer without answering it. Check that only A has a free decline.
37. With A’s Fire Overwatch still pending, press Enter in terminal 3. Wait for confirmation from both histories. As A decline once for free. Require HTTP 200, B’s Shooting phase and no new damage or movement. Verify both players still have 2 CP and 0 VP each.
38. Refresh A and hand off to B. Confirm A had no Shooting controls. Refresh B. Verify that only B can choose between the surviving Scouts and skipping that unit alone. Press Enter in terminal 3 and wait for confirmation of A’s free decline.
39. Check the survivors, highlight the Scouts and select them once as B. Require HTTP 200. Refresh B, hand off to A and return. Verify only B can choose Normal Shooting. Press Enter once in terminal 3 and wait for both histories.
40. Choose Normal Shooting as B. Check HTTP 200. Compare the surviving bearers, wounds and eligible rifles against A’s Scouts. Require 2 CP and 0 VP each, four Fixed missions and one reserve. If Core completes without attacks, stops for another decision or offers fewer than two eligible rifles, leave the next request unanswered and record an incomplete run. Refresh B, hand off to A, confirm A has no declaration controls, refresh and return to B. Press Enter once in terminal 3 to verify both views before answering.
41. Select every eligible rifle except one, in reverse order for V1 and display order for V2. Verify the count, target and that the partial selection cannot proceed. Select the remaining rifle and review. Check that no destroyed bearer, illegal shot or second target appears. Do not confirm yet.
42. In V1 cancel the review. Refresh B and check that no attack was submitted. In V2 pass to A while reviewing. Check the privacy curtain, confirm A cannot see or submit the draft and return to B. Refresh. Require a fresh empty selection. Rebuild the full selection and review.
43. Confirm once as B. Require HTTP 200. Verify Core picked A’s Scouts as the target. Count B’s groups and match each rifle to its bearer. Require two to five groups and two shots per group. Refresh B, hand off to A, refresh and return to B. Only B can choose a group. Press Enter once in terminal 3 and wait for confirmation from both histories.
44. Select B’s first displayed group in V1 or last in V2. Check HTTP 200 and B’s first hit die. Refresh B and confirm the same face. Hand off to A, check A cannot see the die or answer, refresh A and return to B. Confirm the same rifle and face. Press Enter once in terminal 3 and wait for both histories to confirm the group and both rolls.
45. As B keep the first hit die once for free. Check the second offer, even if the value is identical. Keep that die once. Keep each issued wound roll separately as B. Check HTTP 200 after each choice and wait for Core’s response. If no save is required, go to step 48.
46. Hand off to A and inspect the armour die. Refresh, pass to B and back and check only A sees the face and can answer. Keep each issued save once. Verify B remains the active player and the next assignment belongs to A.
47. Choose the first eligible A Scout in V1 or the last in V2, even if the save passed. If Core asks again choose the opposite end of the list. If Core automatically assigns a second die to the wounded Scout, verify the result without a second click. Inspect the assigned model, wounds and any removal on the board. Check that B’s models have not changed.
48. Refresh, hand off and check both views after each rifle. Expect B’s original survivors, A’s remaining wounds and removals, 0 VP, four Fixed missions and one vehicle in reserve. If there are at least two rifles left, confirm only B has a group choice and the chosen group is gone. If one remains, verify Core’s automatic selection and the first hit die visible only to B. Press Enter once in terminal 3 at the checkpoint for the completed rifle. Require both histories to agree. If Core asks B to replace a target, leave it unanswered with 2 CP each. Record the interruption and whether Deep Strike was offered. Do not count this as a finished volley.
49. While groups remain selectable, choose the first displayed one for V1 or the last for V2. Verify its bearer, HTTP 200 and the new private die. For the automatic final group do not select again. Repeat steps 45–48 for each rifle. Hand off to the acting player before each choice. For later groups press Enter only after resolving that rifle. Never replay a completed command.
50. On the final rifle require Core to finish Shooting without skipping any unit. Expect A’s round-two Movement with 3 CP and 0 VP each. Verify at least three Scouts per side, exact survivors, wounds, positions, one vehicle in reserve and both pairs of Fixed missions. Leave any interruption unanswered and record the incomplete check. Hand off to A. Verify that A alone can select a unit. Wait for the verifier from step 48 before continuing.
51. As A select the Scouts, choose Remain Stationary, select Deep Strike, choose Remain Stationary and select the reserve vehicle. Make each choice once. After each submission require HTTP 200. Refresh A, pass to B and return. Verify only the expected next action is available to A and none to B. Check all models, wounds, reserves, Fixed missions and points remain unchanged.
52. Confirm that only A can choose Ingress and that the vehicle remains in reserve. Press Enter in terminal 3. Require both histories to confirm all five decisions. For the full V2 route follow steps 5 and 6 under V2 instead of step 53.
53. Choose Ingress once. Check HTTP 200 and a single Strategic Reserves row. Enter X 7, Y 57 and facing 0°. Review the draft and inspect its marker. Hand off to B and verify no editor, marker or command is visible. Return to A and verify the draft is gone. Enter the pose again, review, edit and review once more.
54. Confirm Strategic Reserves once. Wait for HTTP 200. Inspect the vehicle at (7, 57, 0°). Expect one additional model on the board with none in reserve and no change to the previous placements, surviving Scouts, wounds, four missions, 3 CP or 0 VP per player. Refresh A, pass to B, refresh B and return. Verify that only B has a free decline and that all 3 CP remain.
55. Press Enter in terminal 3. Wait for confirmation of the arrival in both histories. Hand off to B. Decline Fire Overwatch once. Expect HTTP 200 with 3 CP each. Refresh B and hand off to A. Check that A can end Shooting, skipping Deep Strike, the Scouts and the vehicle. No other unit should appear.
56. Press Enter in terminal 3. Wait for both histories to confirm the free decline. Refresh A, pass to B and return. Verify that B cannot act. As A end Shooting once and wait for HTTP 200. Check round two, B’s turn and Movement. Verify 4 CP and 0 VP each, all four Fixed cards, the vehicle, survivors, wounds and no remaining reserve.
57. Refresh A and pass to B. Confirm that only B can select the surviving Scouts. Refresh B, pass back and return. Press Enter in terminal 3 and wait for both histories to agree. In timed V1 require PASS. Leave the choice unanswered, close the game, check host health and stop the server. For full games continue below.
58. In round two select B’s surviving Scouts and choose Remain Stationary. Expect unchanged health, 4 CP, 0 VP, no reserve and the vehicle at (7, 57, 0°). At each step through the last turn submit once, require HTTP 200, refresh, hand off and check only the acting player can advance. Preserve all positions, damage and mission cards. Leave any different decision unanswered and record the incomplete check.
59. Before A declines Fire Overwatch, press Enter in terminal 3. Wait for both histories to agree. Decline for free as A. As B end Shooting, skipping only the Scouts.
60. Verify round three, A’s turn, 5 CP and 0 VP each. As A select and hold each unit separately in this order — Scouts, Deep Strike, vehicle. Check that B alone can decline Overwatch. Refresh and hand off both ways. Press Enter in terminal 3.
61. In rounds three through five, before every Fire Overwatch decline wait for both histories to agree. Use the verifier once at each prompt, including the checkpoint in step 60. Only the opposing player declines, for free. Then the active player ends Shooting. A skips three units. B skips only the Scouts. Each new turn adds 1 CP each with 0 VP each.
62. In B’s turns in rounds three through five, select the Scouts and hold position. In A’s turns in rounds four and five repeat the three holds in step 60. Each time, follow step 61 for Overwatch and Shooting. After A declines in round five press Enter and wait for confirmation before B ends Shooting once.
63. Check that round five ends with a 0–0 draw at 10 CP each. Require no further command. Refresh, hand off, check the final state in both views and press Enter in terminal 3 for the final PASS. Return to start, reopen as the other player and confirm the result. Close, check host health and stop the server.

## P5-TWO-SQUADS495-V2 — Last rifle group

With a fresh 49.5.0 server ready in terminal 1, launch the package from terminal 2.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p5twosquads495-client-executable.txt').Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

1. Repeat steps 1–4 in a fresh game. Keep A’s vehicle in Strategic Reserves. This time select Deep Strike first. Enter its three poses from the first table, review and confirm. Check eight placed and six unplaced.
2. Refresh A and choose the remaining Scouts. Repeat steps 6–7 with all five A Scout poses in the first table. With A’s redeployment still pending, find the game ID under Session. In a fresh PowerShell 7 terminal 3 check both player views. Enter the ID privately at the hidden prompt. Keep this shell open.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receipt = Join-Path (Resolve-Path -LiteralPath .local).Path ('p4rd495-' + [guid]::NewGuid().ToString('N') + '.json')
python -I -B tests/migration/verify_p4_redeploy495.py --prepare-pair-range $receipt
if ($LASTEXITCODE) { throw 'Check deployment before passing.' }
```

3. Repeat steps 8–15. Use the same direct paths as in V1.
4. Repeat steps 16–52 with Deep Strike held before the vehicle. Use the V2 handoff while reviewing the five rifles.
5. Choose Ingress once and expect HTTP 200. Enter X 7, Y 55 and facing 0°. Review the pose and confirm once. Require HTTP 422 and the edge distance violation. Verify the same placed models and one vehicle still in reserve. Refresh and check both views. Only A can reselect the vehicle. The rejected draft must be gone.
6. Select the vehicle again, then choose Ingress on the fresh offer. Check HTTP 200 after each action. Enter X 7, Y 57 and facing 0°. Review the draft and follow V1 steps 54–63 with the full Deep Strike first verifier below.
7. At step 22 use only one of the following commands. The shorter V1 mode stops at step 57. The two full modes continue through step 63. Keep terminal 3 and its receipt. Wait for each prompt and check before continuing. Core retains limited history.

**Timed V1**

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify-pair-two-squads-turn-scout-first $receipt
if ($LASTEXITCODE) { throw 'Check both histories up to the second Movement choice for B.' }
```

**Full game with Scouts first**

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify-pair-two-squads-scout-first $receipt
if ($LASTEXITCODE) { throw 'Check both histories for the Scouts-first deployment.' }
```

**Full game with Deep Strike first**

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify-pair-two-squads-deep-first $receipt
if ($LASTEXITCODE) { throw 'Check both histories for the Deep Strike first deployment.' }
```

### Timed V2 with a completed game

1. Use the [dedicated setup command](#dedicated-setup-tests) in terminal 1 with `Warhammer.LiveCore.Setup.PairTwoSquadsDeepFirst495`. Add the wait inside the try block as described under [Open the two test games](#open-the-two-test-games). This Editor game plays through round five, including the rejected and corrected arrival. Require one successful test with both reopens. Keep its server running and locate its disposable ID privately from the server access log.
2. In a new terminal 3 on the same machine, run this check. Enter the ID privately at the prompt. Require agreement on the final board, survivors and score. It reads the current projections only.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
python -I -B tests/migration/verify_p4_redeploy495.py --verify-pair-two-squads-terminal-snapshot
if ($LASTEXITCODE) { throw 'Check both final projections.' }
```

3. In terminal 2 launch the package in Attach mode. Open the completed game as A. Inspect the draw, 10 CP and 0 VP each and surviving models. Refresh, pass to B, refresh and return. Both views must stay read-only. Compare the number and health of the Scouts with the Editor result. Confirm the vehicle is on the board and no reserve remains.
4. Return to start, use Open as B with the same private ID, then refresh and pass to A. Verify the same final result with no submit control. Close the package, check host health and press Enter in terminal 1 to stop the server.

**After either check, before stopping the server**

```powershell
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
```

Codex runs both checks in sequence, one game window for up to 60 minutes at a time. Keep the actual dice results. Identify any outcome covered only by synthetic tests. If a response is uncertain, stop and preserve the evidence. No owner retest is required.
