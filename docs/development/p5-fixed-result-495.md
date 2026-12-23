# Complete a game with two Fixed players on Core 49.5.0

Use Windows x64, UE 5.8.3 and PowerShell 7. Keep [49.5.0](../development/p10-core495-runtime.md), [49.4.0 and 49.3.0](../development/p10-core494-runtime.md) in separate installations. Use dedicated disposable games and free loopback ports 19158 and 19159. Keep launch logs, receipts and screenshots private. Never resubmit an uncertain command. A successful Attach health check cannot prove the server version before game creation.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,016,227,590 bytes. The executable SHA-256 is `f1f132c8a9b2e69543eec6e78454996719cc9f922c27d66b32065ff44daefeb3`. From a fresh PowerShell 7 terminal use the command below. Follow [the two game setups](#open-the-two-test-games) first. Each uses a fresh 49.5.0 server.

For full manual reproduction attach as A after deployment. The bounded V1 sample opens as A after vehicle arrival. The V2 sample opens as B at the start of the last turn.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5end495\04fde85\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p5end495-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p5end495-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p5end495-client-executable.txt' -Value $taskExe -Encoding utf8
Get-FileHash -LiteralPath $taskExe -Algorithm SHA256
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Resources -CoreVersion 49.5.0
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -CoreVersion '49.5.0' -Port 19158
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -CoreVersion '49.4.0' -Port 19158
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -Port 19158
```

Run the required non-visible Unit and Camera suites against the just-built Editor module. This block defines its own report path and checks the structured result. Preserve any failure. The coordinator uses a bounded owned-process runner for the same command. If this reproduction command does not exit within three minutes, stop this owned command, retain its logs and mark the run incomplete.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUnitReport = Join-Path (Get-Location).Path ('.local/unit-reproduction-' + [guid]::NewGuid().ToString('N'))
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$taskUnitReport" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Unit+Warhammer.LiveCore.Camera.' '-TestExit=Automation Test Queue Empty'
if ($LASTEXITCODE -ne 0) { throw 'Native Unit process failed. Preserve its report/logs.' }
$taskUnitResult = Get-Content -LiteralPath (Join-Path $taskUnitReport 'index.json') -Raw | ConvertFrom-Json
$taskExpected = @(Select-String -Path Source/WarhammerClient/Private/LiveCore/*Tests.cpp,Source/WarhammerClient/Private/Tests/LiveCoreCameraTests.cpp,Source/WarhammerClient/Private/WarhammerClientGameMode.cpp -Pattern '"(Warhammer\.LiveCore\.(?:Unit|Camera)\.[^"]+)"' | ForEach-Object { $_.Matches[0].Groups[1].Value })
if ($taskExpected.Count -ne 430 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P5-PAIR-END495 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [host and launcher controls](../development/p10-core495-runtime.md#automated-controls-and-host-checks) on this candidate. Use the separate server below and run this Attach automation in a fresh second terminal. Stop that server with Enter after the test. Use a new server for each graphical Attach game.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p5end495-client-executable.txt').Trim()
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
    if ($server.owned) { & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 15 | Select-Object status, forcedTermination }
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

Run four fresh games. Allow up to 45 minutes per full game. The client must submit each answer separately, wait for Core’s response and check both player views. Each starts at creation. Check the placement refusal, replay, correction and both private views. These full routes include the earlier setup cases. Count each full route once.

1. `Warhammer.LiveCore.Setup.PairCompleteScoutFirst495` with Scouts first, a rejected detour and a corrected direct move, direct arrival and a complete game.
2. `Warhammer.LiveCore.Setup.PairCompleteDeepFirst495` with Deep Strike deployed first, a direct Scout move, a corrected vehicle arrival and a complete game.
3. `Warhammer.LiveCore.Setup.FixedMovementScoutFirst495` with Tactical B as a control.
4. `Warhammer.LiveCore.Setup.TacticalDrawADeepFirst495` with Tactical A as a control.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$project = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$run = Join-Path (Get-Location).Path ('.local/formations495-live-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$name = 'Warhammer.LiveCore.Setup.PairCompleteScoutFirst495'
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
    $options = @($project, '-NullRHI', '-RenderOffScreen', '-unattended', '-nosplash', '-nosound', '-NoCrashDialog',
        '-NoLiveCoding', '-HttpNoProxy=127.0.0.1', '-WarhammerCoreVersion=49.5.0', "-ReportExportPath=$run\report",
        "-abslog=$run\editor.log", "-ExecCmds=Automation RunTests $name", '-TestExit=Automation Test Queue Empty')
    $quoted = ($options | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $client = Start-Process -FilePath $editor -ArgumentList $quoted -WorkingDirectory (Get-Location).Path -WindowStyle Hidden -PassThru
    try {
        if (!$client.WaitForExit(2700000)) {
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
            $closed = & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 15
            if ($closed.status -cne 'STOPPED' -or $closed.forcedTermination) { throw 'Inspect owned host shutdown.' }
            $closed | Select-Object status, forcedTermination
        }
    } finally {
        foreach ($key in $saved.Keys) { [Environment]::SetEnvironmentVariable($key, ($saved[$key] ?? [NullString]::Value), 'Process') }
    }
}
```

## Open the two test games

For the two bounded graphical checks, Codex prepares a separate game through the public player API for each deployment order and checks both histories at each stop. In V1, open as A after step 26. Check both views at B’s unanswered reaction before starting step 27. Stop the visible run at step 30. In V2, open as B at the start of B’s fifth turn, then follow steps 8–10 in V2. For these samples, the preparation helper reads the histories at each checkpoint. The Enter prompts below apply to full manual reproduction only. To reproduce the entire game, follow the steps below including the history prompts in terminal 3. Each prompt is an observation only. Do not send the next command until both views have been read.

Use one new server for each check. Codex uses the same build’s headless Editor for deployment through step 7, including the alternate order in V2. To do this, run the dedicated test block in terminal 1. It starts its own server. Add `$null = Read-Host 'After the client exits and both views are checked, press Enter to stop'` immediately after `$result | Select-Object succeeded, failed, notRun` inside the `try` block. Use `Warhammer.LiveCore.Setup.PairDeploymentScoutFirst495` for V1 or `Warhammer.LiveCore.Setup.PairDeploymentDeepFirst495` for V2. Each [setup test](#dedicated-setup-tests) stops before A’s first redeployment. It includes a rejected placement, an exact replay of the HTTP 422 response and a corrected submission. Keep this server running. This host replaces the one in [Separate server](#separate-server). Launch the Attach client in terminal 2 and open the existing session as A using the private ID from the server access log (`$record.stderr`). Begin at Refresh in step 7. For either order, use the terminal 3 preparation command in V2 once before step 8. The ten-minute limit applies to each bounded graphical sample. The full manual playthrough takes longer. Never put the ID in a command, screenshot for publication or report.

To reproduce without Editor preparation, start the [separate server](#separate-server) instead and use the full steps below to create the game in the package. In either route check both handoffs. After closing each client, confirm the host is healthy and press Enter in terminal 1 to stop it. Managed startup is covered separately by automation.

Check each of A’s Movement decisions before confirming it. Use refresh and private handoff in both games before choosing Normal Move. No other unit should move.

[Automated checks](../plans/evidence/2026-12-23-p5end495-native.json) and [P5-PAIR-END495-V1 and V2](../plans/evidence/2026-12-23-p5end495-visible.json) passed. Reproduction is optional.

## P5-PAIR-END495-V1 — Play the turns after arrival

With the chosen server ready in terminal 1, launch the package from terminal 2.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p5end495-client-executable.txt').Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

1. Create one game. As A choose Fixed Assassination and Bring It Down. Hand off through the privacy screen. As B choose Fixed Assassination and Bring It Down. Check both revealed mission pairs. Hand back to A. Wait for HTTP 200 after each submission.
2. Check A’s reserve choices include completion, Deep Strike and Strategic Reserves. Check 0 of 1,000 points and the two contributions of 0 and 300. Declare Strategic Reserves once. Refresh. Confirm the new offer has only completion and Deep Strike, with 300 points already declared.
3. Hand off to B and verify the waiting view has no reserve controls. Return to A and check the same two choices. Choose Complete Reserve Declarations. Refresh and check that A waits with 14 unplaced models. Hand off to B through the privacy screen.
4. Select B’s Scouts. Enter X, Y and facing in issued order. Review the five poses below in inches and degrees and confirm once. Check HTTP 200, five placed, nine unplaced. Pass back to A. Only use these instructions for a fresh game with the specified declarations.

| Model | B Scouts | A Scouts | A Deep Strike |
| --- | --- | --- | --- |
| 1 | 3, 3, 180 | 2, 50, 0 | 2, 50, 0 |
| 2 | 3, 4.8, 180 | 2, 51.8, 0 | 2, 51.8, 0 |
| 3 | 3, 6.6, 180 | 2, 53.6, 0 | 2, 53.6, 0 |
| 4 | 4.8, 3, 180 | 3.8, 50, 0 | — |
| 5 | 4.8, 4.8, 180 | 3.8, 51.8, 0 | — |

5. Choose A’s Scouts first. Enter their five poses from the table, review and confirm once. Wait for acceptance and check ten placed, four unplaced. Refresh A. Expect a single deployment choice for Deep Strike. Select it once.
6. Begin editing, then hand off to B while placement is pending. Check the privacy screen, waiting view without a draft and unchanged board. Pass back to A. Enter the remaining three models using the first three rows below. Review, cancel and review again.

| Remaining member | X | Y | Facing |
| --- | --- | --- | --- |
| 1 | 2 | 44 | 0 |
| 2 | 2 | 45.8 | 0 |
| 3 | 2 | 47.6 | 0 |
| 4 | 3.8 | 44 | 0 |
| 5 | 3.8 | 45.8 | 0 |

7. Confirm once and check HTTP 200. Refresh A. Verify 13 placed, one in reserve and a single Complete Redeploys control. Hand off to B and refresh. Verify the waiting view with no controls. Return to A through the privacy screen.
8. Submit Complete Redeploys once as A. Wait for HTTP 200. A must wait for B. Hand off and check B’s copy has one Complete Redeploys option. Refresh and verify the same option remains.
9. Submit it once as B. Verify HTTP 200. Refresh both views through private handoff. Check that redeployment is complete, the board remains unchanged and only A can complete pre-battle actions.
10. Refresh A. Hand off to B and back. Verify B waits and A has one Complete Pre-battle Actions control. Submit it once as A. Check HTTP 200 and that A waits. Hand off and refresh B. Confirm the same 13 models and one reserve. Do not move any Scout.
11. Use Complete Pre-battle Actions once as B. Check HTTP 200. Inspect the refreshed views for both players. Verify A reaches round-one Movement with 1 CP and 0 VP each. Check 13 placed, one unplaced, A’s Scouts ready to select and B waiting.
12. Select A’s Scouts once. Check HTTP 200. Refresh, hand off to B and confirm B cannot issue orders. Return to A, check both Remain Stationary and Normal Move, and choose Normal Move. Verify all five starting poses. Hand off once more and check that B sees no editable paths. Return to A.
13. In issued order enter the endpoints below, in inches with facing 0°. Use the V1 column for Scouts first or V2 for Deep Strike first. In V1 only, add one intermediate waypoint to the first model’s path at X 12, Y 50, facing 0°. Review the five paths. Check the original positions and the advisory endpoints before confirming.

| Model | V1 destination X, Y | V2 destination X, Y |
| --- | --- | --- |
| 1 | 6, 50 | 1, 44 |
| 2 | 6, 51.8 | 1, 45.8 |
| 3 | 6, 53.6 | 1, 47.6 |
| 4 | 7.8, 50 | 2.8, 44 |
| 5 | 7.8, 51.8 | 2.8, 45.8 |

14. V1 only. Submit the detour once and look for HTTP 422 and movement_distance_exceeded in the rejection message. The footer may already show HTTP 200 for the automatic refresh. Confirm that the five Scouts stayed at their original positions and the accepted count stayed unchanged. On Core’s fresh proposal, enter the same endpoints with no waypoint. Review the direct paths again.
15. Confirm the direct move once. Require HTTP 200. Check that only A can choose Deep Strike or the reserve vehicle. Refresh A, hand off to B through the privacy screen, refresh B and return to A. Verify the same five endpoints, eight unchanged placements, one reserve, 1 CP and 0 VP each.
16. In V1 select the vehicle, then explicitly choose Remain Stationary. In V2 do this with Deep Strike instead. Require HTTP 200 after each click. Refresh and confirm the other unit alone remains. Repeat the selection and the stationary action for that unit. Require two more HTTP 200 responses. Never submit on B’s behalf.
17. Check that A now waits. Hand off to B and refresh. Check Fire Overwatch without answering. Confirm A’s turn, both pairs, all 13 placements, the reserve, CP and VP.
18. Before B answers Fire Overwatch, start the matching [history command](#checkpoints-for-both-runs) in terminal 3. Press Enter at the first prompt. Wait for the second prompt. Leave the verifier running. As B decline Fire Overwatch once. Check HTTP 200. Keep all four public Fixed cards, 1 CP and 0 VP each. Hand off to A and verify End Shooting covers both eligible units. Do not fire.
19. Use End Shooting once as A. Check HTTP 200. Expect B’s turn in round one, 2 CP and 0 VP each and A waiting. Hand off to B. Refresh and verify B can select only the Scouts.
20. Select B’s Scouts. Check HTTP 200. Hand off to A and back, then refresh. Use Remain Stationary as B. Check HTTP 200, 13 poses including the five moved Scouts, one reserve and A’s Fire Overwatch offer. Before A answers Fire Overwatch, press Enter once in terminal 3. Wait for the round-two prompt.
21. Hand off to A. Check that only A can decline. Decline once, verify HTTP 200, then hand off to B. Only B may end Shooting. Verify a single eligible unit would be skipped, then use End Shooting once. Check HTTP 200.
22. Verify round two in both views through refresh and a return handoff. Expect A active, 3 CP and 0 VP each, the same five endpoints, eight unchanged placements, one reserve and the original missions. Return to A. Only A should see a button to select the Scouts.
23. Select the Scouts once, wait for HTTP 200 and use Remain Stationary. Verify HTTP 200 and only Deep Strike is available. Hand off to B, confirm no playable choice, return to A and refresh. Check all models stayed in place.
24. Select Deep Strike, then choose Remain Stationary. Select the vehicle. Require HTTP 200 after each click. Verify only A sees Ingress. Hand off to B and return through the privacy screen. Refresh and confirm that both views show 13 placements, the vehicle in reserve, both Fixed pairs and 3 CP and 0 VP each.
25. Use Ingress once. Check HTTP 200 and a single Strategic Reserves row. Enter X 7, Y 57, facing 0° and use Review draft. Check the marker and 13 unchanged positions. Hand off to B and verify no placement editor, marker or command appears. Return to A and check the draft is gone. Enter the pose again, review, edit and review once more.
26. Use Confirm Strategic Reserves once. Wait for HTTP 200 and 14 placed with none in reserve. Inspect the vehicle’s position. Refresh both views via handoff. Check all earlier units stayed in place, both players still have 3 CP and 0 VP and the four Fixed missions are unchanged. At B’s unanswered Fire Overwatch press Enter in terminal 3 and wait for the next prompt.
27. As B decline once. Require HTTP 200. Hand off to A. Verify End Shooting lists all three shooters, including the vehicle. Use it once. Check HTTP 200 and B’s Movement with 4 CP each.
28. As B select the Scouts, then choose Remain Stationary. Require HTTP 200 after each command. Hand off to A. At A’s Fire Overwatch press Enter in terminal 3. After the next prompt, decline once and hand back to B.
29. As B verify that End Shooting lists only B’s Scouts. Use it once and confirm round three begins with A and 5 CP each. Refresh, then hand off to A. Verify the vehicle remains placed and none of the other models moved.
30. Select the Scouts, Deep Strike and vehicle in turn as A. Use Remain Stationary separately for each. Check HTTP 200 for every command and confirm that a selected unit has to act before another selection. At B’s unanswered Fire Overwatch, press Enter in terminal 3. Refresh each player view. Check 14 placed, no reserves, all four Fixed cards and 0 VP each. The bounded V1 check ends here, with B’s reaction unanswered.
31. For a full playthrough, decline B’s reaction and end A’s Shooting as in step 27. Play B’s turn as in steps 28–29. In rounds four and five start A’s turn as in step 30, then decline and end Shooting. Repeat B’s turn in round four only. Keep both histories running. Press Enter once at every Fire Overwatch prompt before declining. Confirm both players gain one CP at the start of each turn. Finish with V2 steps 8–10.

## P5-PAIR-END495-V2 — Inspect the completed game

With a fresh 49.5.0 server ready in terminal 1, launch the package from terminal 2.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p5end495-client-executable.txt').Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

1. Repeat steps 1–4 in a fresh game. Keep A’s vehicle in Strategic Reserves. This time select Deep Strike first. Enter its three poses from the first table, review and confirm. Check eight placed and six unplaced.
2. Refresh A and choose the remaining Scouts. Repeat steps 6–7 with all five poses in the second table. With A’s redeployment still pending, find the game ID under Session. In a fresh PowerShell 7 terminal 3 check both player views. Enter the ID privately at the hidden prompt. Keep this shell open.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receipt = Join-Path (Resolve-Path -LiteralPath .local).Path ('p4rd495-' + [guid]::NewGuid().ToString('N') + '.json')
python -I -B tests/migration/verify_p4_redeploy495.py --prepare-pair $receipt
if ($LASTEXITCODE) { throw 'Check deployment before passing.' }
```

3. Repeat steps 8–12. Confirm the Scouts start in the second deployment area. Use the V2 endpoints from step 13. Move one inch toward lower X to stay clear of the corner wall. Do not add any waypoints.
4. Review the five direct paths, skip step 14 and complete steps 15–24 with Deep Strike held before the vehicle. Check both views and the unchanged mission assignments.
5. Use Ingress. Verify HTTP 200 and enter X 7, Y 55, facing 0°. Review and confirm once. Expect HTTP 422 and the edge distance violation. Verify 13 placed and the vehicle still in reserve. Refresh and check both views. Only A may select the vehicle again. Check no old placement remains.
6. Select the vehicle again and use Ingress on the new offer. Check HTTP 200 at each step. Enter X 7, Y 57, facing 0°. Review and finish as in step 26.
7. Continue steps 27–31. Keep the corrected vehicle placement and the original direct move. At the start of B’s last turn, check round five, 10 CP and 0 VP each and both Fixed pairs.
8. As B select the Scouts, then use Remain Stationary. Require HTTP 200 each time. Pass to A. Press Enter at the last Fire Overwatch prompt. Wait for the next prompt and decline once. Hand back to B. Confirm End Shooting lists one unit. Press Enter before B uses End Shooting. Wait for the completion prompt.
9. As B choose End Shooting once. Check HTTP 200, game complete and a 0–0 draw. Verify 14 placed models and no active decision. Press Enter in terminal 3 and require a PASS from both histories. Refresh, hand off to A through the privacy screen and verify the same result. Hand back. Reopen the completed game using its original ID and confirm the score is unchanged and no action is enabled.
10. Close the client. For either route confirm service health, then press Enter in terminal 1 to stop that host.

### Checkpoints for both runs

For a full playthrough, run the matching command once at B’s first Fire Overwatch offer. Reuse the private receipt from deployment. Press Enter at each of the ten Fire Overwatch offers, at B’s last Shooting offer and after game completion. A prompt is permission to continue only when the previous read has finished. The verifier keeps private events in memory. If it exits early during the full route, use a fresh game.

**V1 only**

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify-pair-end-scout-first $receipt
if ($LASTEXITCODE) { throw 'Check both histories for the Scouts-first deployment.' }
```

**V2 only**

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify-pair-end-deep-first $receipt
if ($LASTEXITCODE) { throw 'Check both histories for the Deep Strike first deployment.' }
```

**After either check**

```powershell
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
```

Codex runs both checks in sequence, one game window for up to ten minutes at a time. If a response is uncertain, stop and preserve the evidence. No owner retest is required.
