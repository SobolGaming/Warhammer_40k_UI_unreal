# P4-DEP2 small-unit deployment verification

The [canonical plan](../plans/unreal-migration-plan.md) owns scope and status. Use the Windows x64 Development Game with Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Use one managed server at a time. The screen test starts from a fresh game in the client. No Python session helper is needed for the screen test.

Both [required graphical checks](../plans/evidence/2026-12-17-p4group-visible.json) passed on Windows x64 on 2026-12-17 UTC. These steps are for reproduction. No owner retest is required.

## Prepared workstation copy

No rebuild is needed on this workstation. Source `b27f8350dbbd4bafea69c8479d563d190f3c8a0e` produced 50 files (977,586,865 bytes). The complete Windows folder was copied and compared by relative path and SHA-256. The nested executable SHA-256 is `778173d0e2e353b72f23967349d74374b20dd417d9151c1a662800990e42ef49`. With the existing isolated 49.3.0 runtime, open PowerShell 7 and run this command directly.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Managed -CoreVersion 49.3.0 -Port 19158 -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4group\b27f835\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

Follow [P4G-V1](#p4g-v1--start-from-a-fresh-game) and [P4G-V2](#p4g-v2--review-and-confirm-one-group) below. The prepared package is a local development artifact. A different checkout needs the complete build below.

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
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p4group-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p4group-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -ne 44 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P4-DEP2 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

## Launch the screen check

From a fresh PowerShell 7 shell, use the saved executable path. Allow up to ten minutes with one visible game window. Scroll the left panel to see the current controls. Return to the top for handoff or status.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$taskExe = (Get-Content -LiteralPath './.local/p4group-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Managed -CoreVersion 49.3.0 -Port 19158 -ClientExecutable $taskExe
```

## P4G-V1 — Start from a fresh game

1. Choose Connect / create session. As A select the fixed pair Assassination and Bring It Down. For each player switch press Hand off, check the private view is hidden, then press Ready. Switch to B, select the same pair, then switch to A.
2. As A select Complete reserve declarations. Switch to B. Choose the scout redeploy unit for ordinary deployment. Expect five model rows in the order Core supplied, zero placed and fourteen unplaced.
3. Enter only the first X and press Review. Expect an input error and no preview or accepted action. Cancel and verify cleared fields. Enter a partial pose, switch to A and check A has no B editor. Switch back to B and verify a fresh draft.

## P4G-V2 — Review and confirm one group

1. Enter the following poses in order. Tab moves between fields. Keep the full model IDs in the order displayed.

| Row | X (in) | Y (in) | Facing (°) |
| --- | ---: | ---: | ---: |
| 1 | 3 | 3 | 180 |
| 2 | 3 | 4.8 | 180 |
| 3 | 3 | 6.6 | 180 |
| 4 | 4.8 | 3 | 180 |
| 5 | 4.8 | 45 | 180 |

2. Review the draft. Expect five pink markers and zero placed. Click a marker and check it cannot be inspected. Edit the draft, verify all markers disappear while values remain, then review again.
3. Confirm once. Verify the actual HTTP 422 and disabled deployment controls. Choose Reconcile unknown command once. Check the unchanged viewer revision, all five rows including the last Y of 45, and zero placed. No local diagnosis should replace the returned error.
4. Correct only the final Y to 4.8. Review and confirm once. Expect one additional accepted action, five placed and nine unplaced. Inspect a blue scout, check its ID, position and 180° facing, then refresh. Hand off to A and check the same counts and next deployment choices. Close normally and confirm the owned server stops. Preserve private evidence.

## Automated deployment checks

Use the [P4-DEP1 dedicated server and automated test instructions](p4-deployment-testing.md#disposable-deployment-game) for the existing single-model regression only. Finish the Managed run first. In the dedicated server terminal keep port 19159 available to that Core until both tests finish. The separate group test creates a new game in Unreal. In another PowerShell 7 terminal run the following block, then stop the dedicated server with Ctrl+C.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$taskExe = (Get-Content -LiteralPath './.local/p4group-client-executable.txt' -Raw).Trim()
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
