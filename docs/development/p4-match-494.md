# Finish one five-round Fixed game on Core 49.4.0

Use Windows x64, UE 5.8.3, PowerShell 7 and the [two prepared Core installations](../development/p10-core494-runtime.md). Keep all session receipts, captures and logs private. Use one local server at a time on free port 19159. Use fresh disposable games. Never retry an uncertain command.

### Packaged run blocked before game creation

On 2026-12-21 UTC, Codex started the package from `457c39f` at checkpoint `1463320` on Windows x64 with opt-in Core 49.4.0. A Windows Security request for public-network access covered the game. The [ten-minute run ended at the time limit](../plans/evidence/2026-12-21-p4match494-blocked.json). The supervisor closed the game and stopped the local host. No UI decision was submitted. The executable and all four configuration files were unchanged. This attempt stopped before V1. V2 through V6 did not run.

- [x] **P4-FRESH4-Windows — Desktop owner, only if prompted.** If Windows Security asks whether to allow public networks to access **WarhammerClient**, choose **Cancel** and tell Codex the prompt is gone. The test connects to Core on `127.0.0.1` and needs no public-network permission. Codex will confirm that Session setup is unobstructed and record the UTC time and result here. If the prompt has already closed, the next run can proceed after confirming that Session setup is unobstructed. Codex verified unobstructed Session setup at 2026-12-22T03:47:14.048Z. All six checks passed in a fresh game. No owner gameplay test is required.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,005,955,249 bytes. The executable SHA-256 is `af5c1640c0d6631a5c84676206c4aac7c923269be9d4b6367edb5a659e92a7dd`. After the dedicated game setup below in the two terminals, use the following in place of the last two lines of the terminal 2 launch block. Run the launcher line again at each indicated restart.

```powershell
$exe = 'C:\SWDev\warhammer\.local\manual-client\p4match494\457c39f\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

## Prepare and compile

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p4match494-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p4match494-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p4match494-client-executable.txt' -Value $taskExe -Encoding utf8
Get-FileHash -LiteralPath $taskExe -Algorithm SHA256
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Resources -CoreVersion 49.4.0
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
$taskExpected = @(Select-String -Path Source/WarhammerClient/Private/LiveCore/*Tests.cpp,Source/WarhammerClient/Private/Tests/LiveCoreCameraTests.cpp -Pattern '"(Warhammer\.LiveCore\.(?:Unit|Camera)\.[^"]+)"' | ForEach-Object { $_.Matches[0].Groups[1].Value })
if ($taskExpected.Count -ne 315 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P4-FRESH4 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [offline controls](../development/p10-core494-runtime.md#automated-controls-and-host-checks) against this candidate. Run the Attach automation using [a separate Core 49.4.0 server](../development/p10-core494-client.md#separate-server) in terminal 1. In terminal 2 run the following, then stop that server via its owner.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p4match494-client-executable.txt').Trim()
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $exe -Mode Core -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
```

## Dedicated game

In terminal 1 start a new dedicated Core 49.4.0 server on port 19159. Leave it running until verification.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$server = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -CoreVersion 49.4.0 -Port 19159
try {
    if (!$server.owned -or $server.status -cne 'READY') { throw 'Check readiness.' }
    $null = Read-Host 'Press Enter after the attached client exits'
    $probe = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
    if ($probe.status -cne 'ATTACHED_HEALTHY' -or $probe.owned) { throw 'Check attachment.' }
} finally {
    if ($server.owned) { & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 15 | Select-Object status, forcedTermination }
}
```

In a new terminal 2 launch the complete copy once. Leave this shell open.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -LiteralPath ./.local/p4match494-client-executable.txt -Raw).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

[Automated checks](../plans/evidence/2026-12-21-p4match494-native.json) and [P4-FRESH4-V1 through V6](../plans/evidence/2026-12-22-p4match494-visible.json) passed. Reproduction is optional.

## P4-FRESH4-V1 — Create and deploy

1. Choose **Create a game**. Before submitting a choice, read the session ID under Session and keep it private. In a third PowerShell 7 terminal run the following and enter that ID at the hidden prompt. The reader records initial player views and cannot submit a choice. Leave this terminal open.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = Join-Path (Get-Location).Path ('.local/p4match494-' + [guid]::NewGuid().ToString('N') + '.json')
& ./.local/core-49.4.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_match494.py --prepare $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Initial check failed.' }
```

2. In Action, A chooses **Fixed** with Assassination and Bring It Down. Use **Hand off**, verify that the board and private data disappear, and choose **Ready** for B. Repeat this at every change of player. B chooses the same pair. Wait for HTTP 200 and an accepted action after each submission. Stop on errors or uncertainty.
3. As A, check the current reserve points, limit and separate contributions. Declare Strategic Reserves for the strategic reserve unit, then Deep Strike for the deep strike unit. Leave both Scout units for deployment.
4. As B, select the Scout unit for deployment. Use Session → Show zones if offered and return to Action. Enter the five rows in order. Review five pink markers and confirm once. Check five placed. As A repeat for the other Scouts. Check ten placed and four unplaced. Use inches for X and Y. B faces 180° and A faces 0° throughout.

| Row | B deployment | A deployment | A Normal Move |
| --- | --- | --- | --- |
| 1 | 1, 17 | 1, 43 | 1, 39 |
| 2 | 1, 15.2 | 1, 44.8 | 1, 40.8 |
| 3 | 1, 13.4 | 1, 46.6 | 1, 42.6 |
| 4 | 2.8, 17 | 2.8, 43 | 2.8, 39 |
| 5 | 2.8, 15.2 | 2.8, 44.8 | 2.8, 40.8 |

## P4-FRESH4-V2 — Complete round one

1. Continue in the same game. Wait until the deployment is committed and A has the next choice. Close normally, leave the server running, repeat terminal 2, and use **Open existing session** with the same private ID.
2. A then B choose **Complete redeploys**. A then B choose **Complete prebattle actions**. Check that instructions match the visible offer and private views stay separate. In Movement select A’s placed Scouts and **Normal Move**. Enter the final column above, keep facing 0° and use no waypoints. Check the review and confirm once.
3. Check the Session outcome for HTTP 200, accepted and committed. Check one CP each, five moved Scouts, the opposing Scouts and both reserve choices. **Before selecting either reserve** record the first part of both histories in terminal 3. Core retains only a limited number of events.

```powershell
& ./.local/core-49.4.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_match494.py --checkpoint $receiptPath
if ($LASTEXITCODE) { throw 'Movement checkpoint failed.' }
```

4. As A select Deep Strike, check its three models and choose **Remain Stationary**. Repeat for the single Strategic Reserves model. Verify both remain off-board. Pass to B and decline Fire Overwatch once for free. Pass to A, check the Scouts are listed as skipped and end Shooting once. Verify a committed command and HTTP 200 in Session.
5. Pass to B. Verify round one, B's turn, 2 CP and 0 VP each and one five-model Movement choice. **Before selecting it** record both views in terminal 3.

```powershell
& ./.local/core-49.4.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_match494.py --turn $receiptPath
if ($LASTEXITCODE) { throw 'First turn checkpoint failed.' }
```

6. Select B’s Scouts and choose **Remain Stationary**. Pass to A, decline Fire Overwatch once for free, check both players still have 2 CP and pass to B. Check that ending Shooting will skip B’s Scouts and submit completion once. In Session check HTTP 200 and commitment. Check B waits without A’s controls.
7. Pass to A. Check round two, Movement, A acting and 3 CP and 0 VP each. Verify ten healthy Scouts, four off-board models and the offers for A’s three units. Leave this choice unanswered.

## P4-FRESH4-V3 — Bring on both reserves and finish round two

At A’s round-two **Choose a unit to move**, check 3 CP and 0 VP each. In terminal 3 save both players’ cursors using the original match receipt. Expect 25 decisions.

```powershell
function Test-FreshMatchHistory([string]$Stage) {
    & ./.local/core-49.4.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_match494.py "--$Stage" $receiptPath
    if ($LASTEXITCODE -ne 0) { throw "History check failed at $Stage" }
}
Test-FreshMatchHistory a2
```

Leave terminal 1 running uninterrupted. Close window two normally. Launch window three in terminal 2. Reuse this command and the same private **Session ID** throughout.

```powershell
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

Choose **Open existing session** for A or **Open as B** for B. Allow one window at a time, ten minutes maximum each. Close early at a settled prompt if needed. Reopen as the same player without repeating actions or checkpoints.

Use **Submit now** for each unit and movement option. After each command check **Session** for HTTP 200, `command_committed`, `accepted=true, committed=true` and one more accepted action in this view. To pass, choose **Hand off**, check the curtain hides the board and private details, then choose **Ready** for the named player. Expect zero accepted actions in the new view. **Stop immediately on an unexpected choice, failed check or uncertain command. Never resubmit.**

Open as A. Check ten placed Scouts and four unplaced models. For each reserve below, submit the unit then **Ingress**. Scroll in **Action** and enter **X (in)**, **Y (in)** and **Facing (°)** in displayed row order. Choose **Review draft**. Check one pink marker per row and unchanged placed models. Choose **Edit draft**, verify values remain and markers clear, then **Review draft** again. Confirm once before continuing.

| Unit in order | Rows as X, Y, facing | Button | Placed / unplaced |
| --- | --- | --- | --- |
| Strategic Reserves vehicle | (7, 57, 0) | **Confirm Strategic Reserves** | 11 / 3 |
| Deep Strike squad | (2, 56, 0), (2, 58, 0), (4, 58, 0) | **Confirm Deep Strike** | 14 / 0 |

1. Submit A’s Scouts then **Remain Stationary**. Pass to B for **Decline Fire Overwatch**. Firing costs 1 CP and declining is free. Pass back to A. At **Choose a shooter**, submit **End Shooting and skip** once after checking it lists all offered shooters in order, including the Scouts.
2. Pass to B. Before selecting a mover run `Test-FreshMatchHistory b2` in terminal 3. Expect 35 decisions and 4 CP each. Submit B’s Scouts then **Remain Stationary**. Pass to A for **Decline Fire Overwatch** and back to B for **End Shooting and skip 1 unit** listing B’s Scouts.
3. Pass to A. Run `Test-FreshMatchHistory a3` at 39 decisions and 5 CP each. Close normally.

## P4-FRESH4-V4 — Play rounds three and four

Launch window four as A. A selects Scouts, Deep Strike squad then vehicle. B selects only B’s Scouts. Submit **Remain Stationary** after each unit. Repeat V3’s free decline and Shooting skip every turn. Expect 14 unchanged models and 0 VP each.

Pass to the next player and run each terminal 3 check **before** selecting a mover. Close normally after the a4 check and open window five as A to play round four. Close again after the a5 check. This keeps each round within the ten-minute limit.

| Turn finished | Next Movement check | Decisions | CP each |
| --- | --- | --- | --- |
| A3 | `Test-FreshMatchHistory b3` | 47 | 6 |
| B3 | `Test-FreshMatchHistory a4` | 51 | 7 |
| A4 | `Test-FreshMatchHistory b4` | 59 | 8 |
| B4 | `Test-FreshMatchHistory a5` | 63 | 9 |

## P4-FRESH4-V5 — Finish round five and hand off

1. Launch window six as A. Repeat A’s turn. Pass to B and run `Test-FreshMatchHistory b5` before Movement. Expect 71 decisions and 10 CP each. Close normally after this checkpoint. Launch window seven as B to finish the game.
2. Repeat B’s Movement and A’s free decline. Pass back to B. At **Choose a shooter** run `Test-FreshMatchHistory shoot` at 74 decisions. Then submit **End Shooting and skip 1 unit** once.
3. Check B’s single committed action. Record B’s revision privately. Expect **Game complete / Round 5**, **Draw / Final VP A 0 B 0**, 14 undamaged models and no gameplay choices.
4. Choose **Hand off**. Check the result and board disappear. Choose **Ready / Player A**. Check the same read-only result, zero accepted actions and no old receipt. **Refresh** and verify A’s own revision, board and result stay unchanged. Close normally.

## P4-FRESH4-V6 — Reopen the completed game as B

Launch window eight. Enter the same **Session ID** and choose **Open as B**. Check the read-only draw, B’s own final revision and zero accepted actions before and after **Refresh**. Close normally and wait for launcher exit.

Run `Test-FreshMatchHistory verify` in terminal 3. Expect 75 decisions, both arrivals, 14 undamaged models, no attacks, 10 CP each and a 0–0 draw. Press Enter in terminal 1. Check the host survived the client and stopped without forced termination.

Codex runs all six checks. Each one blocks merge. Record UTC, Windows build, Core, source, executable hash, tester, visible results and private captures. No owner retest is required.

## Automated live checks

Start another fresh server in terminal 1. In a fresh terminal 2 run the following. Unreal creates the game and performs the 75 decisions with private handoffs. Allow up to 30 minutes for this automated game. Late turns can take more than 30 seconds each. Check for one committed receipt per choice and no extra submission. Stop the server from terminal 1.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$report = Join-Path (Get-Location).Path ('.local/p4match494-report-' + [guid]::NewGuid().ToString('N'))
try {
    $env:WH_LIVE_CORE_TEST_URL = 'http://127.0.0.1:19159'
    & 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$report" '-WarhammerCoreVersion=49.4.0' '-ExecCmds=Automation RunTests Warhammer.LiveCore.Fresh.Match494' '-TestExit=Automation Test Queue Empty'
    if ($LASTEXITCODE -ne 0) { throw 'fresh match test process failed.' }
    $result = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne 'Warhammer.LiveCore.Fresh.Match494' -or $result.tests[0].state -cne 'Success') { throw 'Check the fresh match report.' }
 } finally { $env:WH_LIVE_CORE_TEST_URL = $null }
```
