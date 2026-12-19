# P3-ZONE1 verification

Use the head of `codex/p3-deployment-zones` and Core 49.3.0. The [canonical plan](../plans/unreal-migration-plan.md) owns the checklist. Use the [first Movement game](../development/p3-movement-focus.md) on Core 49.3.0. Inspect both rectangular deployment boundaries, independently of the grid. The lines are a local aid. Core retains authority over placement and movement. Only one explicit submission should advance the decision.

## Verified Windows copy

The tested Windows x64 Development Game at `272d75f` has 50 files (990,198,961 bytes). The nested executable SHA-256 is `168e67596af38b0955809f7b72afdae46e8b9c85f6b7977ba17ebf9830f053f7`. No rebuild is needed here. Start the server and prepare a fresh session using the two-terminal setup below. The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3zone\272d75f\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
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
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p3zone-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p3zone-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -ne 162 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P3-ZONE1 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

## Dedicated game

In PowerShell 7 terminal 1 start one disposable reference host. Leave it running until the verification below finishes. Allow the server to exit normally after Ctrl+C. The automated equivalent uses a separately owned server with a 15-second shutdown grace for long games. See [server shutdown](../development/core-startup.md).

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./.local/core-source-49.3.0/scripts/run_phase18m_reference_server.py --host 127.0.0.1 --port 19159
```

In terminal 2, prepare the first Movement unit choice once. Keep the receipt and session ID private. The preparation creates ten placed models, five on each side, and four unplaced reserve models.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p3_focus.py
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$taskExe = (Get-Content -LiteralPath './.local/p3zone-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
```

[Automated checks](../plans/evidence/2026-12-19-p3zone-native.json) and [P3ZONE-V1 and V2](../plans/evidence/2026-12-19-p3zone-visible.json) passed. Reproduction is optional.

## P3ZONE-V1 — Inspect both boundaries

1. Open the prepared game as A at compact size. Inspect a placed model. Note its ID, position and the revision. In Session check that the zone overlay and grid start off. Choose **Show zones**.
2. Match the two outlines to the player key. This 44 × 60 inch layout has A’s zone across Y 42–60 and B’s across Y 0–18. Enable the 5-inch grid. Check that both outlines stay in place. Inspect the same model again and compare the ID and position.
3. Hide the zones while keeping the grid. Show them again. Check the unchanged revision and zero acceptances. Refresh and verify both aids clear.

## P3ZONE-V2 — Check privacy and submit once

1. Enable zones, then hand off to B. Confirm that the board is hidden until B is ready. Maximize and confirm B starts with no outlines and cannot act for A. Show both zones and check that ownership is unchanged.
2. Hand back privately to A. Check the default is off. Enable zones again, then choose **Action** and **Submit now** for the placed squad once. Check HTTP 200, one acceptance, a new revision, no outlines and the same ten placed models. Leave Normal Move, Advance and Remain Stationary unanswered. Close with Alt+F4, verify both views and stop terminal 1 with Ctrl+C.

```powershell
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p3_focus.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Check both player views.' }
```

## Automated live checks

Run the offline controls from the checkout root. The command includes preparation and verification tests for Charge, attack counts, declarations and shared setup.

```powershell
python -I -B -m unittest discover -s tests/migration -p 'test_prepare_*.py'
if ($LASTEXITCODE -ne 0) { throw 'Verifier controls failed.' }
```

Use the same terminal 1 setup and a new terminal 2 session. The native check exercises board inspection, refresh, handoff and one accepted selection. Stop before the next command.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p3_focus.py
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
$report = Join-Path (Get-Location).Path ('.local/zone-' + [guid]::NewGuid().ToString('N'))
try {
    $env:WH_P3FOCUS_DISPOSABLE_SESSION = (Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
    & 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$report" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Movement.FocusSession' '-TestExit=Automation Test Queue Empty'
    if ($LASTEXITCODE -ne 0) { throw 'Zone test process failed.' }
    $result = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne 'Warhammer.LiveCore.Movement.FocusSession' -or $result.tests[0].state -cne 'Success') { throw 'Check the Zone report.' }
} finally { $env:WH_P3FOCUS_DISPOSABLE_SESSION = $null }
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p3_focus.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Check both player views.' }
```

Stop terminal 1 with Ctrl+C after testing. For graphical verification start again at **Dedicated game** with a fresh server and receipt.
