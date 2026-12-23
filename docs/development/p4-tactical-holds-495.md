# Hold A’s units after keeping Tactical missions on Core 49.5.0

Use Windows x64, UE 5.8.3 and PowerShell 7. Keep [49.5.0](../development/p10-core495-runtime.md), [49.4.0 and 49.3.0](../development/p10-core494-runtime.md) in separate installations. Use dedicated disposable games and free loopback ports 19158 and 19159. Keep launch logs, receipts and screenshots private. Never resubmit an uncertain command. A successful Attach health check cannot prove the server version before game creation.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,015,300,870 bytes. The executable SHA-256 is `f4458f271875b7ba81aa725c8a7620f678ffae36dc963207834bc971fdced1eb`. From a fresh PowerShell 7 terminal use the command below. Follow [the two game setups](#open-the-two-test-games) first. Each uses a fresh 49.5.0 server.

**V1 and V2** Attach as A to a fresh deployment per check.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4tactholds495\e123aee\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p4tactholds495-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p4tactholds495-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p4tactholds495-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -ne 419 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P4-TACTICAL-HOLDS495 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [host and launcher controls](../development/p10-core495-runtime.md#automated-controls-and-host-checks) on this candidate. Use the separate server below and run this Attach automation in a fresh second terminal. Stop that server with Enter after the test. Use a new server for each graphical Attach game.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p4tactholds495-client-executable.txt').Trim()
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

These four full games exercise both mission assignments and both deployment orders. Each starts from creation and checks the earlier setup steps, including the rejected placement, its replay, the corrected placement and the private handoffs. The shorter setup-only stops remain available individually in the [Overwatch guide](../development/p5-overwatch-decline-495.md#dedicated-setup-tests). They are outside this PR’s test count.

1. `Warhammer.LiveCore.Setup.FixedMovementScoutFirst495` through B keeping both Tactical cards with Scouts first.
2. `Warhammer.LiveCore.Setup.FixedMovementDeepFirst495` through B keeping both Tactical cards with Deep Strike first.
3. `Warhammer.LiveCore.Setup.TacticalDrawAScoutFirst495` through B’s unanswered Fire Overwatch after A keeps both cards and holds all units with Scouts first.
4. `Warhammer.LiveCore.Setup.TacticalDrawADeepFirst495` through B’s unanswered Fire Overwatch after A keeps both cards and holds all units with Deep Strike first.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$project = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$run = Join-Path (Get-Location).Path ('.local/formations495-live-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$name = 'Warhammer.LiveCore.Setup.FixedMovementScoutFirst495'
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
        if (!$client.WaitForExit(360000)) {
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

Use one new server for each check. Codex uses the same build’s headless Editor for deployment through step 7, including the alternate order in V2. To do this, run the dedicated test block in terminal 1. It starts its own server. Add `$null = Read-Host 'After the client exits and both views are checked, press Enter to stop'` immediately after `$result | Select-Object succeeded, failed, notRun` inside the `try` block. Use `Warhammer.LiveCore.Setup.SecondADeepDeployment495` for V1 or `Warhammer.LiveCore.Setup.SecondAScoutDeployment495` for V2. Each [setup test](#dedicated-setup-tests) stops before A’s first redeployment. It includes a rejected placement, an exact replay of the HTTP 422 response and a corrected submission. Keep this server running. This host replaces the one in [Separate server](#separate-server). Launch the Attach client in terminal 2 and open the existing session as A using the private ID from the server access log (`$record.stderr`). Begin at Refresh in step 7. For either order, use the terminal 3 preparation command in V2 once before step 8. The time limit applies to the game window. Never put the ID in a command, screenshot for publication or report.

To reproduce without Editor preparation, start the [separate server](#separate-server) instead and use the full steps below to create the game in the package. In either route check both handoffs. After closing each client, confirm the host is healthy and press Enter in terminal 1 to stop it. Managed startup is covered separately by automation.

For a bounded graphical check, setup can continue via the same public player commands through V1 step 11 or V2 step 6 for A’s draw. Verify the checkpoints below against both histories and save the draw receipt. Open that game as A in the packaged client. Check both players through Refresh and two privacy handoffs before drawing, with 13 models placed, one in reserve and 0 VP each. A must have the only draw button, with 1 CP per player. Confirm the unchanged offer and perform the draw and all remaining steps in the package. Count only actions performed in the window as graphical evidence. The full instructions below also cover manual setup.

[Automated checks](../plans/evidence/2026-12-23-p4tactholds495-native.json) and [P4-TACTICAL-HOLDS495-V1 and V2](../plans/evidence/2026-12-23-p4tactholds495-visible.json) passed. Reproduction is optional.

## P4-TACTICAL-HOLDS495-V1 — Hold the vehicle second

With the chosen server ready in terminal 1, launch the package from terminal 2.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p4tactholds495-client-executable.txt').Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

1. Create one game. As A choose Tactical. Hand off through the privacy screen. As B choose Fixed Bring It Down and Cleanse. Hand back to A. Wait for HTTP 200 after each submission.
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
11. Use Complete Pre-battle Actions once as B. Check HTTP 200. Inspect the refreshed views for both players. Verify A has one Tactical draw in Command and B waits. Refresh A. Pass to B and back. Keep 1 CP and 0 VP each. Verify both histories and create the separate draw receipt as in V2 step 6.
12. As A draw two Tactical missions once. Check HTTP 200, the titles of the current cards, 1 CP and 0 VP each, 13 placements and one reserve. Leave the next decision unanswered. Refresh. Hand off to B and check the revealed titles. Keep any private request hidden from B. Pass back to A and check both public histories. Check the draw using the step 7 command in V2. Then [resolve the hand](#resolve-the-hand-in-each-game) and hold Scouts, vehicle and Deep Strike in that order.

## P4-TACTICAL-HOLDS495-V2 — Hold Deep Strike second

With a fresh 49.5.0 server ready in terminal 1, launch the package from terminal 2.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p4tactholds495-client-executable.txt').Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

1. Repeat steps 1–4 in a fresh game. Keep A’s vehicle in Strategic Reserves. This time select Deep Strike first. Enter its three poses from the first table, review and confirm. Check eight placed and six unplaced.
2. Refresh A and choose the remaining Scouts. Repeat steps 6–7 with all five poses in the second table. With A’s redeployment still pending, find the game ID under Session. In a fresh PowerShell 7 terminal 3 check both player views. Enter the ID privately at the hidden prompt. Keep this shell open.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receipt = Join-Path (Resolve-Path -LiteralPath .local).Path ('p4rd495-' + [guid]::NewGuid().ToString('N') + '.json')
python -I -B tests/migration/verify_p4_redeploy495.py --prepare $receipt
if ($LASTEXITCODE) { throw 'Check deployment before passing.' }
```

3. Repeat step 8. Before B answers, verify A’s pass in terminal 3.

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --after-a $receipt
if ($LASTEXITCODE) { throw 'Check the first redeployment response.' }
```

4. Repeat step 9 with the attached client. Keep the game open. Verify both histories through B’s redeployment pass in terminal 3.

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify $receipt
if ($LASTEXITCODE) { throw 'Check both passes, the board and the unanswered pre-battle choice.' }
```

5. Repeat step 10. Check A’s pre-battle choice in terminal 3 before B acts.

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --after-prebattle-a $receipt
if ($LASTEXITCODE) { throw 'Check the first pre-battle response.' }
```

6. Repeat step 11, keeping both client and host running. Verify the last two decisions and prepare a new receipt in terminal 3 before A draws. Enter the same ID at the hidden prompt.

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify-prebattle $receipt
if ($LASTEXITCODE) { throw 'Check the first Tactical draw remains unanswered.' }
$drawReceipt = Join-Path (Resolve-Path -LiteralPath .local).Path ('p4rd495-' + [guid]::NewGuid().ToString('N') + '.json')
python -I -B tests/migration/verify_p4_redeploy495.py --prepare-draw $drawReceipt
if ($LASTEXITCODE) { throw 'Check the pending draw.' }
```

7. Repeat step 12 in this game. Verify both public histories and the next unanswered decision. Then [resolve the hand](#resolve-the-hand-in-each-game) and hold Scouts, Deep Strike and vehicle in that order.

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify-draw $drawReceipt
if ($LASTEXITCODE) { throw 'Check the draw and resulting views.' }
```

## Resolve the hand in each game

1. Compare the two current titles on both refreshed views. Keep Core’s replacements if it changes the initial deal automatically. Hand off through the privacy screen and return before the first answer. Only the named player may answer. A hidden decision must offer the waiting player no controls or private details.
2. Answer each prompt once in the order Core presents it. Choose Keep when offered. For Beacon choose the first eligible unit. For Burden of Trust assign the first available guard on each objective, then explicitly Skip on each remaining prompt. For A Tempting Target hand off to the opponent, choose the first offered objective and return to the Tactical player. Skip instructions for decisions that never appear. Require HTTP 200 after every answer. Do not pay, discard or request a shuffle.
3. Decline New Orders once. Check HTTP 200, both active cards and the unchanged CP balance. Decline replacement separately and check HTTP 200 again. Expect A to have only the Scouts available for selection. Keep both active titles visible. Save no new receipt. Check the Movement entry in terminal 3.

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify-keep $drawReceipt
if ($LASTEXITCODE) { throw 'Check the retained hand and first Movement decision.' }
```

4. In V1 select the Scouts directly, with no refresh or handoff after declining replacement. In V2 refresh A, hand off to B and back, then select the Scouts. Check HTTP 200 and the same hand. Hand off to B and verify that B cannot answer. Pass back to A and choose Remain Stationary.
5. Select the reserve vehicle next in V1 or Deep Strike in V2. Refresh as A. Check the same two missions and only the stationary order. Hold the unit. Select and hold the remaining unit. Wait for HTTP 200 after each submission. The vehicle stays off the board. Neither unit should change position.
6. Verify the unanswered Fire Overwatch offer through handoff and refresh as B and A. Neither player can answer it in this preview. A remains active, both have 1 CP and 0 VP, all 13 poses are unchanged and one model stays in reserve. Close normally. Check both player histories in terminal 3, verify the host and press Enter in terminal 1 to stop it.

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify-tactical-holds $drawReceipt
if ($LASTEXITCODE) { throw 'Check all three holds and the unanswered reaction.' }
```

```powershell
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
```

Codex runs both checks in sequence, one game window for up to ten minutes at a time. If a response is uncertain, stop and preserve the evidence. No owner retest is required.
