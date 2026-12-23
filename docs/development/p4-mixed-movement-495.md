# Move A’s Scouts with one Tactical and one Fixed player

Use Windows x64, UE 5.8.3 and PowerShell 7. Keep [49.5.0](../development/p10-core495-runtime.md), [49.4.0 and 49.3.0](../development/p10-core494-runtime.md) in separate installations. Use dedicated disposable games and free loopback ports 19158 and 19159. Keep launch logs, receipts and screenshots private. Never resubmit an uncertain command. A successful Attach health check cannot prove the server version before game creation.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,016,354,566 bytes. The executable SHA-256 is `02a91dab31349fb4992eebec4b7245a39a9eeca3ba7d13801a444d9233626abb`. From a fresh PowerShell 7 terminal use the command below. Follow [the two game setups](#open-the-two-test-games) first. Each uses a fresh 49.5.0 server.

**V1 and V2** Attach as A to a fresh game for each check. The screen tests opened after the setup passes. V1 also completed the two-card draw and free declines before opening the window. To reproduce the setup by hand, attach at deployment as described below.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4mixed495\ce595fd\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p4mixed495-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p4mixed495-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p4mixed495-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -ne 432 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P4-MIXED-NORMAL495 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [host and launcher controls](../development/p10-core495-runtime.md#automated-controls-and-host-checks) on this candidate. Use the separate server below and run this Attach automation in a fresh second terminal. Stop that server with Enter after the test. Use a new server for each graphical Attach game.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p4mixed495-client-executable.txt').Trim()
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

Run these four tests in turn. Each game starts at creation, checks the refusal and replay of an invalid deployment, corrects it and reads both player views. The two Scouts-first runs also correct a recorded path rejection. The two Deep Strike first runs use direct paths. Verify that B’s first Fire Overwatch remains unanswered.

1. `Warhammer.LiveCore.Setup.MixedTacticalScoutFirst495` with Tactical A.
2. `Warhammer.LiveCore.Setup.MixedTacticalDeepFirst495` with Tactical A.
3. `Warhammer.LiveCore.Setup.MixedFixedScoutFirst495` with Fixed A.
4. `Warhammer.LiveCore.Setup.MixedFixedDeepFirst495` with Fixed A.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$project = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$run = Join-Path (Get-Location).Path ('.local/formations495-live-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$name = 'Warhammer.LiveCore.Setup.MixedTacticalScoutFirst495'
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
        if (!$client.WaitForExit(720000)) {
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

Codex prepares each disposable game through deployment with the same build’s headless Editor. The setup helper uses public player commands to pass redeployment and pre-battle actions, and in V1 to draw, keep both cards and decline both exchanges. The helper checks both histories before A’s first Movement decision. The graphical checks begin by opening the game as A, verifying both player views and selecting A’s Scouts. Only actions performed in the packaged window count as graphical evidence.

For optional reproduction from the beginning, follow the steps below with the [separate server](#separate-server). Use one fresh host per game. Keep IDs out of published reports and screenshots.

[Automated checks](../plans/evidence/2026-12-23-p4mixed495-native.json) and [P4-MIXED-NORMAL495-V1 and V2](../plans/evidence/2026-12-23-p4mixed495-visible.json) passed. Reproduction is optional.

## P4-MIXED-NORMAL495-V1 — Move after A keeps both cards

For this optional walkthrough, start a fresh Core 49.5.0 server in terminal 1 and leave it running. In PowerShell 7 terminal 2, launch the packaged client.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$exe = (Get-Content -Raw -LiteralPath './.local/p4mixed495-client-executable.txt').Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

Use the privacy screen for every handoff. Submit each choice once and wait for HTTP 200 before continuing, except for the deliberate HTTP 422 in step 17. If a response is uncertain, stop and preserve the private evidence. Never repeat an uncertain command.

1. Create a Standard game. Choose **Tactical** as A. Hand off to B and choose **Fixed** with **Bring It Down** and **Cleanse**. Check both revealed choices and return to A.
2. Check that A can complete declarations, choose Deep Strike or declare Strategic Reserves. Expect 0 of 1,000 points declared and contributions of 0 and 300. Choose **Strategic Reserves** for the vehicle. Refresh A and check 300 points declared with only completion and Deep Strike left.
3. Hand off to B and check that B waits without reserve controls. Return to A and choose **Complete Reserve Declarations**. Refresh and check that all 14 models are unplaced. Hand off to B.
4. Select B’s Scouts. Use the table in issued model order. Each entry gives X and Y in inches, then facing in degrees. Review and confirm B’s five placements. Check five placed and nine unplaced. Return to A.

| Model | B Scouts | A Scouts | A Deep Strike | A Scouts after moving |
| --- | --- | --- | --- | --- |
| 1 | 3, 3, 180 | 2, 50, 0 | 2, 44, 0 | 6, 50, 0 |
| 2 | 3, 4.8, 180 | 2, 51.8, 0 | 2, 45.8, 0 | 6, 51.8, 0 |
| 3 | 3, 6.6, 180 | 2, 53.6, 0 | 2, 47.6, 0 | 6, 53.6, 0 |
| 4 | 4.8, 3, 180 | 3.8, 50, 0 | — | 7.8, 50, 0 |
| 5 | 4.8, 4.8, 180 | 3.8, 51.8, 0 | — | 7.8, 51.8, 0 |

5. Deploy A’s **Scouts first** using the A Scouts column. Review and confirm. Check ten placed and four unplaced. Refresh A and select the remaining Deep Strike unit.
6. Begin editing and pass to B. Verify B sees the unchanged board without A’s draft. Return to A. Enter the three Deep Strike poses, review, cancel the review and review again.
7. Confirm the three placements. Refresh A and check 13 placed, the vehicle in reserve and one **Complete Redeploys** button. Hand off to B, refresh and verify B waits without controls. Return to A.
8. Choose **Complete Redeploys** as A. Check A waits, then hand off to B and refresh. Only B can now complete redeployment.
9. Choose **Complete Redeploys** as B. Refresh both views through handoff. Check the unchanged board and that only A can complete pre-battle actions.
10. As A choose **Complete Pre-battle Actions**. Hand off to B and refresh. Check 13 placed, one in reserve and no Scout movement.
11. As B choose **Complete Pre-battle Actions**. Return to A and refresh. Verify A’s round-one Command phase, 1 CP and 0 VP each and a single draw for A. Hand off to B and back. B waits and A’s draw remains available.

**Before A draws**, open PowerShell 7 terminal 3. Enter the game ID from Session only at the hidden prompt. Keep this shell open and the receipt, game ID, logs and captures private.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$drawReceipt = Join-Path (Resolve-Path -LiteralPath .local).Path ('p4rd495-' + [guid]::NewGuid().ToString('N') + '.json')
python -I -B tests/migration/verify_p4_redeploy495.py --prepare-draw $drawReceipt
if ($LASTEXITCODE) { throw 'Check the unanswered draw for A.' }
```

12. As A draw two Tactical missions once. Refresh, hand off to B and back and compare the two revealed titles. The waiting player must see no private choices or controls. Leave the next decision unanswered while checking both histories in terminal 3.

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify-draw $drawReceipt
if ($LASTEXITCODE) { throw 'Check the draw and the next unanswered decision.' }
```

13. Resolve only the prompts Core issues, in order. Keep the current pair if Core automatically replaces a card. Choose **Keep** whenever offered. For **A Tempting Target**, hand off to B to choose the first offered objective, then return to A. For **Beacon**, select the first eligible unit. For **Burden of Trust**, assign the first available guard on each objective and explicitly choose **Skip** on each remaining prompt. Only the named player may answer.
14. Decline **New Orders**, then separately decline replacement. Check A retains both active cards, B keeps both Fixed cards and each player still has 1 CP and 0 VP. Leave A’s first Movement choice open for this check in terminal 3. Reuse the original draw receipt.

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify-keep $drawReceipt
if ($LASTEXITCODE) { throw 'Check both cards, both free declines and entry into Movement.' }
```

15. Select A’s Scouts. Refresh A, hand off to B and check B cannot issue orders. Return to A. Check **Remain Stationary** and **Normal Move** are available. Choose **Normal Move**. Verify all five starting poses. Hand off and check B has no editable paths. Return to A.
16. Enter the five endpoints in the last column. For **model 1 only**, add an intermediate waypoint at X 12, Y 50, facing 0°. Review all five paths. Check the first path goes from (2, 50) through (12, 50) to (6, 50). The other four go directly to their destinations. The preview is advisory.
17. Confirm the detour once. Expect a **recorded HTTP 422** for excessive distance on model 1. Check the five original positions and unchanged accepted count. Wait for Core’s new proposal for this same move. Enter the same five destinations without the waypoint. Review all five direct paths again.
18. Confirm once and require HTTP 200. Refresh A, hand off to B, refresh B and return to A. Check the five Scouts each moved four inches along +X, with unchanged Y and facing. The other eight placements and the vehicle in reserve stay unchanged. A can select the vehicle or Deep Strike. B waits.
19. Select the **vehicle** in Strategic Reserves. Refresh A, hand off to B and back, then choose **Remain Stationary** as A. Check the vehicle has no board position and only Deep Strike remains. Select **Deep Strike** and choose **Remain Stationary** separately.
20. **Leave B’s Fire Overwatch unanswered.** Refresh both views through handoff. A is still active in round-one Movement. Check the five new positions, eight unchanged placements, one reserve, both mission pairs and 1 CP and 0 VP each. Close the client normally and keep the server running.

In terminal 3, check both histories against the original draw receipt. Expect one rejected detour, one corrected move, the vehicle hold, the Deep Strike hold and B’s unanswered reaction. Check for `PASS` and `ATTACHED_HEALTHY` before pressing Enter in terminal 1 to stop this server.

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify-tactical-normal-holds-scout-first $drawReceipt
if ($LASTEXITCODE) { throw 'Check the retained cards, corrected Scout move, both holds and unanswered Fire Overwatch.' }
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
```

## P4-MIXED-NORMAL495-V2 — Move before B draws

Use a new Core 49.5.0 server in terminal 1 and a fresh Standard game for this optional walkthrough. Launch the package from PowerShell 7 terminal 2.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$exe = (Get-Content -Raw -LiteralPath './.local/p4mixed495-client-executable.txt').Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

Use the privacy screen at every handoff. Wait for HTTP 200 after each submission. Stop on an uncertain response and preserve the private evidence without resubmitting.

1. As A choose **Fixed** with **Assassination** and **Bring It Down**. Hand off to B and choose **Tactical**. Verify the revealed choices and return to A.
2. Start at 0 of 1,000 points. Choose **Strategic Reserves** for A’s vehicle alone. Refresh A and check 300 points declared with only completion and Deep Strike left.
3. Hand off to B and verify B waits without reserve controls. Return to A and choose **Complete Reserve Declarations**. Refresh, check 14 unplaced and pass to B.
4. Select B’s Scouts. Enter X and Y in inches and facing in degrees in issued order. Review and confirm B’s five poses. Check five placed and nine unplaced. Return to A.

| Model | B Scouts | A Deep Strike | A Scouts | A Scouts after moving |
| --- | --- | --- | --- | --- |
| 1 | 3, 3, 180 | 2, 50, 0 | 2, 44, 0 | 1, 44, 0 |
| 2 | 3, 4.8, 180 | 2, 51.8, 0 | 2, 45.8, 0 | 1, 45.8, 0 |
| 3 | 3, 6.6, 180 | 2, 53.6, 0 | 2, 47.6, 0 | 1, 47.6, 0 |
| 4 | 4.8, 3, 180 | — | 3.8, 44, 0 | 2.8, 44, 0 |
| 5 | 4.8, 4.8, 180 | — | 3.8, 45.8, 0 | 2.8, 45.8, 0 |

5. Deploy A’s **Deep Strike first**. Review and confirm all three poses. Check eight placed and six unplaced. Refresh A and select A’s Scouts.
6. Begin editing and hand off to B. Check the board stays unchanged and A’s draft is private. Return to A. Enter the five A Scouts poses, review, cancel the review and review again.
7. Confirm the five placements. Refresh A and check 13 placed, one in reserve and a single **Complete Redeploys** button. Hand off to B, refresh and check B waits without controls. Return to A.

**Before A passes redeployment**, open a fresh PowerShell 7 terminal 3. Enter the game ID from Session only at the hidden prompt. Keep this shell open and the receipt, game ID, logs and captures private.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receipt = Join-Path (Resolve-Path -LiteralPath .local).Path ('p4rd495-' + [guid]::NewGuid().ToString('N') + '.json')
python -I -B tests/migration/verify_p4_redeploy495.py --prepare-fixed $receipt
if ($LASTEXITCODE) { throw 'Check the deployed board before A passes.' }
```

8. Choose **Complete Redeploys** as A. Verify A waits. Hand off to B and refresh. Check only B can complete redeployment.
9. Choose **Complete Redeploys** as B. Refresh both views through handoff. A alone can complete pre-battle actions.
10. Choose **Complete Pre-battle Actions** as A. Check A waits. Hand off to B and refresh. Verify 13 unchanged placements and one reserve.
11. Choose **Complete Pre-battle Actions** as B. Return to A. Refresh both views through handoff and verify A reaches round-one Movement with 1 CP and 0 VP each. B waits and has drawn no cards. Run this check in terminal 3 before selecting the Scouts.

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --after-fixed-prebattle $receipt
if ($LASTEXITCODE) { throw 'Check the four passes and first Movement choice.' }
```

12. Select A’s **Scouts** first in Movement. Refresh A and hand off to B. Verify B has no order controls. Return to A and choose **Normal Move**. Check the five starting poses from the A Scouts column, beginning at (2, 44). Hand off to B and back and confirm only A can edit the paths.
13. Use the final column for a direct one-inch move toward lower X for every Scout. Add no waypoints. Review all five advisory paths, checking unchanged Y and facing. Confirm once. Refresh A, hand off to B, refresh B and return to A. Verify the five destinations, eight unchanged placements and one reserve. A can select Deep Strike or the vehicle.
14. Select **Deep Strike**. Refresh as A, hand off to B and back, and choose **Remain Stationary** as A. Check all three models stayed in place and only the reserve vehicle remains. Select the **vehicle** and separately choose **Remain Stationary**. Verify the vehicle remains off the board.
15. **Leave B’s Fire Overwatch unanswered**, even if B can choose **Decline Fire Overwatch**. Refresh and check both views through handoff. A is still active in round-one Movement with both Fixed cards. B has yet to draw. Verify 13 placed, one in reserve and 1 CP and 0 VP each. Close the client normally, leaving the server running.

In terminal 3, reuse the original redeployment receipt. Expect both histories to show four passes, one direct Scout move, Deep Strike held before the vehicle and B’s unanswered reaction. Check for `PASS` and `ATTACHED_HEALTHY` before pressing Enter in terminal 1 to stop the server.

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify-fixed-normal-holds-deep-first $receipt
if ($LASTEXITCODE) { throw 'Check the direct Scout move, both holds and unanswered Fire Overwatch.' }
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
```

Codex runs the checks one at a time for up to ten minutes per window. No owner retest is required.
