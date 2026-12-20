# P6-HUD2 verification

Use the frozen candidate on `codex/p6-compact-actions` with Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. The [canonical plan](../plans/unreal-migration-plan.md) owns the checklist. The helper pays for [Goaded to Fury](p4-goaded-to-fury.md). In the client, select the Ranger target as B and move the Forgefiend once. Leave B’s subsequent Movement unit selection unanswered.

This check reproduces the [compact layout issue seen during the Surge](../plans/unreal-migration-plan.md#p4-fury2--move-the-forgefiend-toward-the-selected-surge-target). Use the same disposable setup and verification script. The panel should stay still while the game is idle, even near the point at which a scrollbar appears. Other Surge sources, multiple targets or moving models, waypoints, the following Movement action and Linux are outside this check. Core determines the allowance, validates the path and advances play. The preview is advisory.

## Verified Windows copy

The Windows x64 Development Game built from `3699249` has 50 files (993,906,865 bytes). The nested executable SHA-256 is `7abc9e81126e13e92bc82ee9b5be35938b6ce33a9a6bf85d245dddf38d31a2a8`. On this workstation, start Core and prepare a fresh disposable game using the two-terminal setup below. Use this absolute command in place of the final two launcher lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p6compact\3699249\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

Use native Windows x64, PowerShell 7, Git, `uv`, native Python 3.14 and UE 5.8.3 with the existing C++ toolchain. Fetch `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` into the reference Core Git repository if needed. Leave its working tree unchanged. Keep existing 46/44.5/44.3 environments and packages intact.

On a fresh checkout, create the separate 49.3 source and runtime. If the destination already exists, inspect its provenance and prior result. The command refuses existing destinations.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$taskNativePython = 'C:\Users\Rabid\AppData\Roaming\uv\python\cpython-3.14.5-windows-x86_64-none\python.exe'
& ./scripts/Prepare-CoreDevelopmentRuntime.ps1 -CoreVersion '49.3.0' -PythonExecutable $taskNativePython
```

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p6compact-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p6compact-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p6compact-client-executable.txt' -Value $taskExe -Encoding utf8
Get-FileHash -LiteralPath $taskExe -Algorithm SHA256
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Resources
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -CoreVersion '49.3.0' -Port 19158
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
if ($taskExpected.Count -ne 205 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P6-HUD2 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

## Dedicated game

In PowerShell 7 terminal 1 start one disposable reference host. Keep it running through verification. Closing it discards the game. The automated run uses a separately owned server with a 15-second shutdown grace for long games. See [server shutdown](core-startup.md).

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./.local/core-source-49.3.0/scripts/run_phase18m_reference_server.py --host 127.0.0.1 --port 19159
```

In terminal 2 prepare a fresh game. Keep the receipt and session ID private. The helper uses five Rangers from anvanth-11th and a Forgefiend from vehicle-zerkers in a disposable, non-strict development game. Through the public API, it resolves A’s Ranger rifle shot, pays B’s 1 CP for Goaded to Fury and stops at B’s unanswered Surge selection. If preparation fails, retain the failure, close the host and investigate before starting again. Never repeat a command with an uncertain outcome.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = Join-Path (Get-Location).Path ('.local/p4surgepath-' + [guid]::NewGuid().ToString('N') + '.json')
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_surge_path.py --prepare $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$taskExe = (Get-Content -LiteralPath './.local/p6compact-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
```

Codex performs both required checks in this one packaged Windows x64 game with a visible desktop, mouse and keyboard. Allow up to ten minutes. Both checks block merge. Record the tester, UTC date, candidate SHA, package path and executable SHA-256, Core revision, each result and private capture location. Keep credentials and private session data out of the reports. Compare revisions only within one viewer’s history.

[Automated checks](../plans/evidence/2026-12-20-p6compact-native.json) and [P6-HUD2-V1 and V2](../plans/evidence/2026-12-20-p6compact-visible.json) passed. Reproduction is optional.

## P6-HUD2-V1 — Keep Review draft stable after editing

1. Size the game to 1201 × 721 pixels including the window border on this workstation. Keep that size until the test is complete. Open the prepared session as A. Check Shooting, five Rangers and one Forgefiend. A should be waiting with no Surge controls. Hand off privately to B and verify the curtain hides the board and actions until B continues.
2. Note B’s revision. Check **Surge target**, the Forgefiend, A’s Rangers, the rolled allowance of 1–6 inches and the **Choose target** and **Decline Surge** options. Check A has 1 CP and B has 0 CP. Choose **Refresh** and verify the same revision, target, allowance and balances with zero accepted commands.
3. Click **Choose target** once. Wait for HTTP 200, one acceptance and a newer B revision. Check all six models are still in place and CP is unchanged. The **Surge move** editor should show one oval Forgefiend starting at X 41, Y 58 inches, facing 180°, with the same target and allowance. Check that there is no waypoint or Stay option.

Use the distance displayed by Core for this session. For this placement the straight destination is X = 41 minus the roll, Y = 58 inches, facing 180°. Compare it with the destination printed by the helper.

| Allowance (in) | X (in) | Y (in) | Facing |
| ---: | ---: | ---: | ---: |
| 1 | 40 | 58 | 180° |
| 2 | 39 | 58 | 180° |
| 3 | 38 | 58 | 180° |
| 4 | 37 | 58 | 180° |
| 5 | 36 | 58 | 180° |
| 6 | 35 | 58 | 180° |

1. Enter the matching X, Y and facing. Scroll the Action panel if needed. Choose **Review draft**. Check the destination, straight path and oval preview toward the Rangers. The original Forgefiend stays put. Verify B’s revision is unchanged and the count remains one.
2. Scroll the Action panel until the review controls are visible. Verify the wheel did not zoom the board. Choose **Edit draft**. Check the preview clears and values remain. Keep the pointer still. Take at least three timestamped screenshots over several seconds. Compare the position of **Review draft**, the text wrapping and the scrollbar. The button should stay in one place. Verify the first click there restores the preview. A missed click, repeated layout changes or a resize needed to reach the control fails this check.

## P6-HUD2-V2 — Confirm the reviewed path without resizing

1. Scroll down again if needed. Confirm the same destination and straight preview. Click **Confirm Surge** once.
2. Wait for HTTP 200, two total acceptances and another newer B revision. Verify the draft and preview disappear. Inspect the Forgefiend at the reviewed pose and check all five Rangers stayed put. Core grants each player 1 CP as B’s turn begins. Expect A at 2 CP and B at 1 CP. Check **Movement** offers B only **Forgefiend**. Leave it unanswered.
3. Hand back privately to A. Verify the privacy curtain, then the same moved model and public balances. A should be waiting without B’s actions or any Surge preview. Close with Alt+F4 and verify the attached host is still running.
4. In the same terminal 2, check both histories, the selected target, the single path, all six model rows, wounds, VP, CP gains and the unanswered choice. Retain the result. Stop terminal 1 with Ctrl+C after verification and check for normal shutdown.

```powershell
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_surge_path.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Check both player views.' }
```

## Automated live checks

Run the offline preparation and verification controls from the checkout root.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
& ./.local/core-49.3.0/Scripts/python.exe -I -B -m unittest discover -s tests/migration -p 'test_prepare_*.py'
if ($LASTEXITCODE -ne 0) { throw 'Verifier controls failed.' }
```

Start a fresh terminal 1 host as in [Dedicated game](#dedicated-game). Use this terminal 2 block for the packaged Attach checks. Confirm the host stays running.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskExe = (Get-Content -LiteralPath './.local/p6compact-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Attach -CoreVersion '49.3.0' -Endpoint 'http://127.0.0.1:19159/'
```

On that host prepare a new disposable session for the dedicated Editor test. It checks A’s waiting view, B’s target and refresh, the selected target, a fresh review after path refresh, one confirmed Surge and the resulting Movement choice for both viewers. The verifier reads the histories without answering that choice.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = Join-Path (Get-Location).Path ('.local/p4surgepath-' + [guid]::NewGuid().ToString('N') + '.json')
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_surge_path.py --prepare $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
$report = Join-Path (Get-Location).Path ('.local/p6compact-report-' + [guid]::NewGuid().ToString('N'))
try {
    $env:WH_P4SURGEPATH_DISPOSABLE_SESSION = (Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
    & 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$report" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Shooting.FurySurgeSession' '-TestExit=Automation Test Queue Empty'
    if ($LASTEXITCODE -ne 0) { throw 'Forgefiend Surge test process failed.' }
    $result = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne 'Warhammer.LiveCore.Shooting.FurySurgeSession' -or $result.tests[0].state -cne 'Success') { throw 'Check the Forgefiend Surge report.' }
} finally { $env:WH_P4SURGEPATH_DISPOSABLE_SESSION = $null }
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_surge_path.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Check both player views.' }
```

Stop terminal 1 with Ctrl+C after testing. For graphical verification start again at **Dedicated game** with a fresh server and receipt.