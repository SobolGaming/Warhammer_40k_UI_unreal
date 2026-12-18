# P4-DEP3 board deployment verification

The [canonical plan](../plans/unreal-migration-plan.md) owns scope and status. Use the Windows x64 Development Game with Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Use one managed server at a time. The screen test starts from a fresh game in the client. No Python session helper is needed for the screen test.

Codex completed [201 automated checks](../plans/evidence/2026-12-18-p4board-native.json) and [both graphical checks](../plans/evidence/2026-12-18-p4board-visible.json) on Windows x64. No owner retest is required. The instructions below let you reproduce the results.

## Prepared workstation copy

No rebuild is needed on this workstation. Source `bc9191815bd2770d8253cc0a70c0bc3195017ea7` produced 50 files (977,303,217 bytes). The complete Windows folder was copied and compared by relative path and SHA-256. The nested executable SHA-256 is `95eb44e2e278841a01399d3fb8fd4df1915e945d25fd4b88961aed9aafa530ad`. With the existing isolated 49.3.0 runtime, open PowerShell 7 and run this command directly.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Managed -CoreVersion 49.3.0 -Port 19158 -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4board\bc91918\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

Follow [P4B-V1](#p4b-v1--input-and-privacy) and [P4B-V2](#p4b-v2--placement-and-inspection) below. The prepared package is a local development artifact. A different checkout needs the complete build below.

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
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p4board-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p4board-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -ne 50 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P4-DEP3 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

## Launch the screen check

From a fresh PowerShell 7 shell, use the saved executable path. Allow up to ten minutes with one visible game window. Scroll the left panel to see the current controls. Return to the top for handoff or status.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$taskExe = (Get-Content -LiteralPath './.local/p4board-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Managed -CoreVersion 49.3.0 -Port 19158 -ClientExecutable $taskExe
```

## P4B-V1 — Input and privacy

1. Choose Connect / create session. As A select the fixed pair Assassination and Bring It Down. At each switch use Hand off, verify the curtain, then Ready. Switch to B, choose the same pair, return to A and complete reserve declarations. Switch to B and choose the scout unit. Scroll to the five deployment rows. Expect zero placed and fourteen unplaced.
2. Type 11.25 in the first X and 125 in the second facing. Choose Pick X/Y for row two. Check the board prompt names row two. Click the black space beside the board and try a left drag across the board. Neither may supply a point. Check the prompt stays on row two after each attempt. Press Escape, verify the prompt disappears, then click the board. The row must remain empty apart from its facing.
3. Arm row two again. Click an open spot on the board. Only row two’s X/Y should change. Check the prompt is gone. Click elsewhere without arming and ensure those values stay put. Cancel the draft. Arm a different row and hand off. Check the privacy curtain and that A has no B editor. Return to B and check all fields are fresh and no pick is active.

## P4B-V2 — Placement and inspection

1. Frame the board if necessary. Use Pick X/Y on the first scout. Click inside the upper-right corner, about three inches from each edge. At the initial angle this is roughly 7% of the top edge width from the right and 4% of the board height down. Read the actual X/Y from the fields and aim again if needed to get within 0.25 inches of (3,3). Retain the actual picked values.
2. Give all five scouts a facing of 180°. Type (3,4.8), (3,6.6), (4.8,3) and (4.8,4.8) in rows two through five. Tab follows the numeric fields. Scroll to Review draft. Check five pink previews, zero placed, and the picked coordinates. Edit, verify the markers disappear and values remain, then review again. A click supplies coordinates only. Core decides legality.
3. Confirm all five once. Expect one additional accepted action, five blue tokens and nine unplaced. Click the first scout at the upper right. Compare its issued ID, position and facing to the reviewed row. Refresh and hand off to A. Check the same counts, A’s next choices and normal token inspection. Stop at this point. Close with Alt+F4 and confirm the owned server stops. Keep diagnostic logs and captures private.

If Core returns an error, retain the status and stop claiming a pass. For a 422 use Reconcile unknown command once. Only an unchanged, verified offer can restore the draft. Check the placement and explicitly review any correction before confirming.

## Automated deployment checks

Finish the Managed run first. In terminal 1 run only the [dedicated server block](p4-deployment-testing.md#disposable-deployment-game) on port 19159. In a fresh PowerShell 7 terminal run the [single-model regression block](p4-deployment-testing.md#optional-automated-reproduction) using the current Editor build. Skip the older guide’s packaged Attach and visible commands, which target P4-DEP1.

Leave the dedicated server running. In a fresh PowerShell 7 terminal run the following block for the P4-DEP3 packaged Attach checks and group test. The group test creates its own game. Stop the server in terminal 1 with Ctrl+C when the tests finish.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$taskExe = (Get-Content -LiteralPath './.local/p4board-client-executable.txt' -Raw).Trim()
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/'
$report = Join-Path (Get-Location).Path ('.local/group-' + [guid]::NewGuid().ToString('N'))
try {
    $env:WH_LIVE_CORE_TEST_URL = 'http://127.0.0.1:19159'
    & 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$report" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Deployment.GroupSession' '-TestExit=Automation Test Queue Empty'
    if ($LASTEXITCODE -ne 0) { throw 'Group test process failed.' }
    $result = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne 'Warhammer.LiveCore.Deployment.GroupSession') { throw 'Check the group test report.' }
} finally { $env:WH_LIVE_CORE_TEST_URL = $null }
```
