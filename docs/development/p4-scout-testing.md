# P4-SC1 Scout verification

The [canonical plan](../plans/unreal-migration-plan.md) owns scope and status. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Keep previous packages intact.

[P4S-V1 and P4S-V2](../plans/evidence/2026-12-18-p4scout-visible.json) passed on 2026-12-18. No owner retest is required. The steps below reproduce the checks.

## Prepared workstation copy

The standalone Windows x64 Development Game at `6a13823` needs no rebuild here. All 50 files matched (977,724,593 bytes). The nested executable SHA-256 is `5aaaa38983ef9de80deab6b717fad0cc87ff2f42ab7b7a9a02ac8d68266a7c22`. Go to [Dedicated game](#dedicated-game) below to start the server and prepare a game.

After the dedicated server and fresh game are ready, the following command can replace the final two lines of terminal 2’s setup block on this workstation. Run just one copy. Enter the printed ID and choose **Open existing session**.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4scout\6a13823\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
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
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p4scout-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p4scout-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -ne 56 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P4-SC1 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

## Dedicated game

In PowerShell 7 terminal 1 start one disposable reference host. Leave it running until the verification below finishes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./.local/core-source-49.3.0/scripts/run_phase18m_reference_server.py --host 127.0.0.1 --port 19159
```

In terminal 2 use the following block once. It launches the game using the saved executable path. The test helper creates a fresh disposable game through authenticated public commands. Both players select Assassination and Bring It Down. A declares strategic reserves and deep strike. B deploys scouts near (3,3), A deploys scouts near (2,50), then both players complete redeploys. Keep the printed session ID private.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_scout.py
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$taskExe = (Get-Content -LiteralPath './.local/p4scout-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
```

## P4S-V1 — Scout editing and privacy

1. Enter the printed ID in Session ID and select **Open existing session**. Verify A sees ten placed and four unplaced. Click the first scout at the lower right. Expect (2,50,0), facing 0°.
2. Select the Scout Move for A. Check the six-inch distance, five start poses and blank destination coordinates. Use **Pick X/Y** for row one, click the board and check only that row changed. **Cancel draft** should clear it while leaving the offer available.
3. Pick again, arm row two and hand off. Check the curtain. Choose Ready as B and check that A’s editor is absent. Hand back and choose Ready as A. Expect five blank coordinate pairs and no active pick.

## P4S-V2 — Review and movement

1. Pick row one near (6,50) slightly left of the lower-right group. Aim within 0.3 inches on both axes, repeating the pick if needed. Note the actual point. Type (6,51.8), (6,53.6), (7.8,50) and (7.8,51.8) in order. Leave every facing at 0°.
2. Review all five straight paths. Check that five pink endpoints appear alongside ten actual models. Inspect A’s first original at (2,50,0). Edit, confirm values remain and pink markers disappear, then review again. Choose **Confirm Scout move** once. Wait for Core. Preserve any error and stop before another submission.
3. Inspect the new first scout and compare its identity, point and facing with the review. Click its empty start. Refresh and hand off through the curtain. B should see ten placed, four unplaced, the same moved scout and the Scout Move and Complete choices. Stop before choosing either. Close the game with Alt+F4.
4. In terminal 2 check host survival and both player views. Stop terminal 1 with Ctrl+C after verification.

```powershell
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_scout.py --verify $receiptPath --picked-first
if ($LASTEXITCODE -ne 0) { throw 'Scout verification failed.' }
```

## Automated tests against a dedicated host

Use a fresh session for each test. Start the dedicated server in terminal 1. In terminal 2 run the [single-model test block](../development/p4-deployment-testing.md#optional-automated-reproduction) and the [group regression](../development/p4-board-deployment-testing.md#automated-deployment-checks) using this branch’s Editor. For the group block, read `./.local/p4scout-client-executable.txt` in place of the old executable path. Run the [redeployment regression](p4-redeployment-testing.md#automated-tests-against-a-dedicated-host) using just its final test block. Leave terminal 1 open for the next block. The following test selects Scout, sends a path over budget for the final member, expects a locked HTTP 422, explicitly reconciles the same command and then submits five corrected paths.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_scout.py
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
$report = Join-Path (Get-Location).Path ('.local/scout-' + [guid]::NewGuid().ToString('N'))
try {
    $env:WH_P4S_DISPOSABLE_SESSION = (Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
    & 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$report" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Deployment.ScoutSession' '-TestExit=Automation Test Queue Empty'
    if ($LASTEXITCODE -ne 0) { throw 'Scout test process failed.' }
    $result = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne 'Warhammer.LiveCore.Deployment.ScoutSession' -or $result.tests[0].state -cne 'Success') { throw 'Check the Scout report.' }
} finally { $env:WH_P4S_DISPOSABLE_SESSION = $null }
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_scout.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Check both player views.' }
```

Stop terminal 1 with Ctrl+C after testing. For graphical verification start again at **Dedicated game** with a fresh server and receipt.

## Additional JSON regression

The Unreal unity build brought two JSON helpers into the same compilation unit. To check the renamed test helper in isolation, run the six E01 groups with their own historical fixtures. These expand to 132 cases. Run after other Editor tests exit.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path './tests/migration/fixtures/5f509724da25a2f6ded0c2739a8e7c84bdf59c91').Path
$report = Join-Path (Get-Location).Path ('.local/scout-boundary-' + [guid]::NewGuid().ToString('N'))
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -nop4 -nowrite -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$report" "-E01FixtureRoot=$root" '-ExecCmds=Automation RunTests Warhammer.Migration.E01Boundary' '-TestExit=Automation Test Queue Empty'
if ($LASTEXITCODE -ne 0) { throw 'E01 process failed.' }
$result = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
if ($result.succeeded -ne 132 -or $result.tests.Count -ne 132 -or @($result.tests.fullTestPath | Sort-Object -Unique).Count -ne 132 -or @($result.tests | Where-Object { $_.state -ne 'Success' -or $_.fullTestPath -notlike 'Warhammer.Migration.E01Boundary.*' }).Count) { throw 'Expected 132 E01 cases.' }
```
