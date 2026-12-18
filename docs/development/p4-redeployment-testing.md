# P4-RD1 redeployment verification

The [canonical plan](../plans/unreal-migration-plan.md) owns scope and status. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Keep previous packages intact.

Codex completed [205 automated checks](../plans/evidence/2026-12-18-p4redeploy-native.json) and [both graphical checks](../plans/evidence/2026-12-18-p4redeploy-visible.json) on Windows x64. No owner retest is required. For an optional repeat, use a fresh disposable game.

## Prepared workstation copy

The Windows x64 standalone Development Game from `5b507dcf11a4b2b56082eefe14fc2a6c067ef156` is ready on this workstation. All 50 files (977,510,065 bytes) matched their relative paths and hashes. The nested executable SHA-256 is `dd57ad7258e04630f21afaf3acd728bb83593dd9d12dcbb5ff3fc7713379c58d`. No rebuild is needed. Go to [Dedicated game](#dedicated-game) to start the server and prepare a disposable session. After preparing the disposable game in terminal 2, this command launches the verified copy without rebuilding or setting an executable variable. Enter the private ID in the client and choose **Open existing session**.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4redeploy\5b507dc\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

Use native Windows x64, PowerShell 7, Git, `uv`, native Python 3.14 and UE 5.8.3 with the existing C++ toolchain. Fetch the selected commit into the reference Core Git repository if needed. Leave its working tree unchanged. Keep existing 46/44.5/44.3 environments and packages intact.

On a fresh checkout, create the separate 49.3 source and runtime. If the destination already exists, inspect its provenance and prior result. The command refuses existing destinations.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$taskNativePython = 'C:\Users\Rabid\AppData\Roaming\uv\python\cpython-3.14.5-windows-x86_64-none\python.exe'
& ./scripts/Prepare-CoreDevelopmentRuntime.ps1 -CoreVersion '49.3.0' -PythonExecutable $taskNativePython
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p4redeploy-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p4redeploy-client-executable.txt' -Value $taskExe -Encoding utf8
Get-FileHash -LiteralPath $taskExe -Algorithm SHA256
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Resources
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -CoreVersion '49.3.0' -Port 19158
```

Run the required non-visible Unit and Camera suites against the just-built Editor module. This block defines its own report path and checks the structured result. Preserve any failure. The coordinator uses a bounded owned-process runner for the same command. If this reproduction command does not exit within three minutes, stop this owned command and retain its logs rather than reporting a pass.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUnitReport = Join-Path (Get-Location).Path ('.local/unit-reproduction-' + [guid]::NewGuid().ToString('N'))
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$taskUnitReport" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Unit+Warhammer.LiveCore.Camera.' '-TestExit=Automation Test Queue Empty'
if ($LASTEXITCODE -ne 0) { throw 'Native Unit process failed; preserve its report/logs.' }
$taskUnitResult = Get-Content -LiteralPath (Join-Path $taskUnitReport 'index.json') -Raw | ConvertFrom-Json
$taskExpected = @(Select-String -Path Source/WarhammerClient/Private/LiveCore/*Tests.cpp,Source/WarhammerClient/Private/Tests/LiveCoreCameraTests.cpp -Pattern '"(Warhammer.LiveCore.(?:Unit|Camera).[^"]+)"' | ForEach-Object { $_.Matches[0].Groups[1].Value })
if ($taskExpected.Count -ne 53 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P4-RD1 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

## Dedicated game

In PowerShell 7 terminal 1 start one disposable reference host. Leave it running until the verification below finishes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./.local/core-source-49.3.0/scripts/run_phase18m_reference_server.py --host 127.0.0.1 --port 19159
```

In terminal 2 use the following block once. It launches the game using the saved executable path. The absolute launch command above is an alternative to its last two lines. The test helper creates a fresh disposable game through authenticated public commands. Both players select Assassination and Bring It Down. A declares strategic reserves and deep strike. B deploys scouts near (3,3), A deploys scouts near (2,50), then A completes redeploys. Keep the printed session ID private.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_redeployment.py
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$taskExe = (Get-Content -LiteralPath './.local/p4redeploy-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
```

## P4R-V1 — Original positions and privacy

1. Enter the printed ID in Session ID and select **Open existing session**. Do not create another game. Verify ten placed and four unplaced. Click B's first scout near the upper-right corner. Expect (3,3,0) facing 180°. The other five placed models belong to A.
2. Hand off and choose Ready as B. Select the offered **Redeploy** scout unit. Scroll to the five replacement rows. Use **Pick X/Y** on row one, click the board, then arm row two. Confirm only the first row has coordinates and the ten current models remain.
3. Scroll to Hand off. Check the privacy curtain. Choose Ready as A and confirm no B editor or draft. Hand back and choose Ready as B. Check fresh rows and no active pick.

## P4R-V2 — Replacement and inspection

1. Choose **Pick X/Y** for row one. Click near the upper-left corner at the initial camera angle. Aim for X 40 and Y 8 within 0.3 inches on each axis. Re-arm to adjust. Keep the picked point and note the actual values. Type (40,9.8), (40,11.6), (38.2,8) and (38.2,9.8) for rows two to five. Set each facing to 180°.
2. Review the draft. Check five pink replacement markers and ten actual models. Click B's original first model and verify its original pose. Edit, check the draft values remain and pink markers disappear, then review again. Confirm the redeployment once. Wait for Core. On an error retain the result and stop. Never repeat an uncertain submission with a new command.
3. Inspect the new first scout. Compare its identity and pose with the reviewed point. Click the empty original location, refresh and hand off to A. Check the curtain, then Ready, ten placed and four unplaced, A's prebattle choices and inspection at the replacement location. Stop before choosing a prebattle action. Close with Alt+F4.
4. In terminal 2 verify that the host survived and compare both player views against the saved baseline. Stop terminal 1 with Ctrl+C after verification.

```powershell
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_redeployment.py --verify $receiptPath --picked-first
if ($LASTEXITCODE -ne 0) { throw 'Redeployment verification failed.' }
```

## Automated tests against a dedicated host

Use a fresh session for each test. Start the dedicated server in terminal 1. In terminal 2 run the [single-model test block](../development/p4-deployment-testing.md#optional-automated-reproduction) and the [group regression](../development/p4-board-deployment-testing.md#automated-deployment-checks) using this branch’s Editor. For the group block, read `./.local/p4redeploy-client-executable.txt` in place of the old executable path. Leave terminal 1 open for the next block. The following test selects redeployment, sends a group with an off-board final member, expects a locked HTTP 422, explicitly reconciles the same command and then corrects all five placements.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_redeployment.py
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
$report = Join-Path (Get-Location).Path ('.local/redeploy-' + [guid]::NewGuid().ToString('N'))
try {
    $env:WH_P4R_DISPOSABLE_SESSION = (Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
    & 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$report" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Deployment.RedeploymentSession' '-TestExit=Automation Test Queue Empty'
    if ($LASTEXITCODE -ne 0) { throw 'Redeployment test process failed.' }
    $result = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne 'Warhammer.LiveCore.Deployment.RedeploymentSession' -or $result.tests[0].state -cne 'Success') { throw 'Check the redeployment report.' }
} finally { $env:WH_P4R_DISPOSABLE_SESSION = $null }
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_redeployment.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Check both player views.' }
```

Stop terminal 1 with Ctrl+C after testing. For graphical verification start again at **Dedicated game** with a fresh server and receipt.
