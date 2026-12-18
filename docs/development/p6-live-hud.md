# P6-HUD1 verification

Use the head of `codex/p6-live-hud` with the exact Core 49.3.0 development server. The [canonical plan](../plans/unreal-migration-plan.md) owns the checklist. Prepare the existing first Movement game through public Core commands. The fixture stops before A chooses a unit. Keep each generated session private and disposable.

## Verified Windows copy

The tested Windows x64 Development Game at `d477728` has 50 files (979,968,177 bytes). The nested executable SHA-256 is `4809587efe7a830771ef607806e22604ce117c8222ee4d33e8fcc51becdb1c96`. No rebuild is needed here. Start the server and prepare a fresh session using the two-terminal setup below. The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use this command for V1 and V2 in one window. For V3, use the separate failure test block with the saved executable path.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p6hud\d477728\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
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
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p6hud-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p6hud-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -ne 75 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P6-HUD1 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

## Dedicated game

In PowerShell 7 terminal 1 start one disposable reference host. Leave it running until the verification below finishes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./.local/core-source-49.3.0/scripts/run_phase18m_reference_server.py --host 127.0.0.1 --port 19159
```

In terminal 2 use the following block once. It launches the game using the saved executable path. The test helper sets up A’s five infantry near (2,50), a three-model Deep Strike unit and one vehicle in reserve. B deploys five infantry near (3,3). Both players finish redeployment and prebattle. Keep the printed session ID private.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p3_focus.py
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$taskExe = (Get-Content -LiteralPath './.local/p6hud-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
```

## P6HUD-V1 — Read and navigate

1. Confirm the endpoint and game controls are visible. Paste the prepared ID into **Session ID** and choose **Open existing session** as A. Note the current revision. Review the Movement choices at a compact size around 1200×720 and a larger size around 1600×900. Maximize, then restore the game to check both inspector placements. Window borders and desktop scaling affect the breakpoint. Check the entire board fits and the viewer, phase and missions remain readable.
2. Inspect the roster, scroll its contents and check the camera does not move. Zoom with the wheel over the board and press F with board focus. Inspect the placed infantry or choose **Show on board**. Check the matching unit, five highlighted tokens and the selected member’s pose. Confirm navigation leaves the revision and zero accepted actions unchanged.

## P6HUD-V2 — Change viewers and act

1. Hand off, confirm the board and private controls disappear and select Ready as B. Verify B cannot use A’s unit controls. Return to A through the curtain. Verify the old highlight is gone.
2. Submit only the placed infantry once. Confirm HTTP 200, one accepted action and the next three choices. Stop before another command. Preserve unresolved commands without retry.
3. Close with Alt+F4. Verify both players’ views in terminal 2 with the following commands. Leave terminal 1 running through V3. Retain captures locally.

```powershell
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p3_focus.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Movement focus verification failed.' }
```

## P6HUD-V3 — Failed handoff

Use the same prepared session with a child-only invalid test credential for B. The launcher inherits the change only in this block. Restore the environment even if the game fails.

```powershell
$previousB = $env:WH_CORE_PLAYER_B_TOKEN
try {
    $env:WH_CORE_PLAYER_B_TOKEN = 'hud-invalid-' + [guid]::NewGuid().ToString('N')
    $taskExe = (Get-Content -LiteralPath './.local/p6hud-client-executable.txt' -Raw -ErrorAction Stop).Trim()
    & ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
} finally { $env:WH_CORE_PLAYER_B_TOKEN = $previousB }
```

Open the same ID as A. Hand off and select Ready. Check HTTP 401 and the retry button on an opaque screen without the previous player’s session, roster, choices or board. Retry the read once, verify the same protection and close normally. Repeat the V2 verification block with the restored credentials. Stop terminal 1 with Ctrl+C.

## P6HUD-H1 — Visual direction

The coordinator supplies compact and large captures of this build. Inspect both at native size. Check whether the text and contrast are comfortable, the panels leave enough board space, and the selected unit and command buttons are easy to identify. Reply with approval or specific changes. The owner approved this direction for runtime `d477728` on 2026-12-18 UTC. Running the game again is optional. The [owner review section](../plans/unreal-migration-plan.md#owner-review-for-p6hud-h1) lists the two local captures and decision criteria.

## Automated live checks

Run the offline controls for the disposable game verifier from the checkout root.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
python -I -B -m unittest discover -s tests/migration -p test_prepare_p3_focus.py
if ($LASTEXITCODE -ne 0) { throw 'Movement focus verifier controls failed.' }
```

Use the same terminal 1 setup and a new terminal 2 session. The native check exercises local focus, refresh, player handoff and a single submission of the placed unit. Stop at A’s movement actions.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p3_focus.py
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
$report = Join-Path (Get-Location).Path ('.local/focus-' + [guid]::NewGuid().ToString('N'))
try {
    $env:WH_P3FOCUS_DISPOSABLE_SESSION = (Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
    & 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$report" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Movement.FocusSession' '-TestExit=Automation Test Queue Empty'
    if ($LASTEXITCODE -ne 0) { throw 'Movement focus test process failed.' }
    $result = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne 'Warhammer.LiveCore.Movement.FocusSession' -or $result.tests[0].state -cne 'Success') { throw 'Check the Movement focus report.' }
} finally { $env:WH_P3FOCUS_DISPOSABLE_SESSION = $null }
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p3_focus.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Check both player views.' }
```

Stop terminal 1 with Ctrl+C after testing. For graphical verification start again at **Dedicated game** with a fresh server and receipt.
