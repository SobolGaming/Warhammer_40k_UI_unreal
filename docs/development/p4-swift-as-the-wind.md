# P4-BF3 verification

Use the frozen candidate on `codex/p4-swift-as-the-wind` with Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. The [canonical plan](../plans/unreal-migration-plan.md) owns the checklist. A chooses [Battle Focus](p4-battle-focus.md), spends one token on Swift as the Wind, then confirms a Normal Move for five Rangers. Leave B’s Fire Overwatch unanswered.

Core grants 2 extra inches until phase end and validates the move. This case uses a short displacement to check the grant, movement, preview and handoff. It does not measure the maximum legal distance. Other units, Advance, waypoints, Overwatch resolution and Linux stay outside this check.

## Verified Windows copy

The Windows x64 Development Game built from `fa75957` has 50 files (993,842,865 bytes). The nested executable SHA-256 is `de2d35397aff4ca096010f41856ebc101ff152763c4b569595c9a756331b6d2a`. On this workstation, start Core and prepare a fresh disposable game using the two-terminal setup below. Use this absolute command in place of the final two launcher lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4swift\fa75957\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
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
$taskLogs = Join-Path (Get-Location).Path ('.local/p4swift-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p4swift-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p4swift-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -ne 204 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P4-BF3 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

## Dedicated game

In PowerShell 7 terminal 1 start one disposable reference host. Keep it running through verification. Closing it discards the game. The automated run uses a separately owned server with a 15-second shutdown grace for long games. See [server shutdown](core-startup.md).

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./.local/core-source-49.3.0/scripts/run_phase18m_reference_server.py --host 127.0.0.1 --port 19159
```

In terminal 2 prepare a fresh game. Keep the receipt and session ID private. The helper uses five Rangers from anvanth-11th and a Forgefiend from vehicle-zerkers in a disposable, non-strict development game. Through the public API, it deploys both units and selects Normal Move for A’s Rangers. It leaves the Battle Focus window unanswered. If preparation fails, retain the failure, close the host and investigate before starting again. Never repeat a command with an uncertain outcome.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = Join-Path (Get-Location).Path ('.local/p4swift-' + [guid]::NewGuid().ToString('N') + '.json')
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_swift.py --prepare $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$taskExe = (Get-Content -LiteralPath './.local/p4swift-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
```

Codex performs both required checks in this one packaged Windows x64 game with a visible desktop, mouse and keyboard. Allow up to ten minutes. Both checks block merge. Record the tester, UTC date, candidate SHA, package path and executable SHA-256, Core revision, each result and private capture location. Keep credentials and private session data out of the reports. Compare revisions only within one viewer’s history.

[Automated checks](../plans/evidence/2026-12-20-p4swift-native.json) and [P4SWIFT-V1 and V2](../plans/evidence/2026-12-20-p4swift-visible.json) passed. Reproduction is optional.

## P4SWIFT-V1 — Choose Swift as the Wind

1. Open the prepared session as A. Check Movement, five Rangers and one Forgefiend. Both players have 1 CP and 0 VP. Check the choices to decline or pay one Battle Focus token for Flitting Shadows or Swift as the Wind. Swift adds 2 inches until phase end.
2. Refresh. Verify the same options and A’s unchanged revision with zero accepted actions. Hand off privately to B. Check the curtain hides the board, then verify B cannot select a grant. Hand back to A.
3. Choose **Swift as the Wind** once. Wait for HTTP 200, one acceptance and a newer A revision. The board and balances should be unchanged. Expect the Swift Normal Move editor for five Rangers with the 2-inch bonus. There should be no Flitting Shadows effect or waypoint controls.

## P4SWIFT-V2 — Review the five paths

1. Scroll inside the Action panel as needed. Match rows by their starting position. Enter each destination in inches and keep facing at 0 degrees.

   | Start X | Start Y | End X | End Y |
   | ---: | ---: | ---: | ---: |
   | 3.5 | 58 | 3.75 | 58 |
   | 1 | 58 | 1.25 | 58 |
   | 1 | 56 | 1.25 | 56 |
   | 1 | 54 | 1.25 | 54 |
   | 1 | 52 | 1.25 | 52 |

2. Select **Review draft**. Check all five endpoints and the preview. The models should stay at their starting positions and A should still have one acceptance. Choose **Edit draft**, check the preview clears and values remain, then review again. Click **Confirm Swift as the Wind** once.
3. Expect HTTP 200, two total acceptances and a newer A revision. Check the preview clears, only the five Rangers moved, both players still have 1 CP and 0 VP, and A is waiting. Inspect a moved Ranger to confirm its new position. Hand off privately to B and check the unanswered Fire Overwatch offer. Do not bind a target or decline.
4. Close with Alt+F4. Check the attached server is still running. In the same terminal 2 verify both histories, the grant and token, model positions, balances and Overwatch offer. Retain the result. Stop terminal 1 with Ctrl+C after verification and check for normal shutdown.

```powershell
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_swift.py --verify $receiptPath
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
$taskExe = (Get-Content -LiteralPath './.local/p4swift-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Attach -CoreVersion '49.3.0' -Endpoint 'http://127.0.0.1:19159/'
```

On that host prepare a new disposable session for the dedicated Editor test. It checks the private handoffs, Swift selection, a fresh review after path refresh, one confirmed move and the resulting Fire Overwatch offer for both viewers. The verifier reads the histories without answering that choice.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = Join-Path (Get-Location).Path ('.local/p4swift-' + [guid]::NewGuid().ToString('N') + '.json')
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_swift.py --prepare $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
$report = Join-Path (Get-Location).Path ('.local/p4swift-report-' + [guid]::NewGuid().ToString('N'))
try {
    $env:WH_P4SWIFT_DISPOSABLE_SESSION = (Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
    & 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$report" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Shooting.SwiftSession' '-TestExit=Automation Test Queue Empty'
    if ($LASTEXITCODE -ne 0) { throw 'Swift as the Wind test process failed.' }
    $result = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne 'Warhammer.LiveCore.Shooting.SwiftSession' -or $result.tests[0].state -cne 'Success') { throw 'Check the Swift as the Wind report.' }
} finally { $env:WH_P4SWIFT_DISPOSABLE_SESSION = $null }
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_swift.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Check both player views.' }
```

Stop terminal 1 with Ctrl+C after testing. For graphical verification start again at **Dedicated game** with a fresh server and receipt.