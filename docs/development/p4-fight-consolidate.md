# P4-FI2 verification

Use the head of `codex/p4-fight-consolidate` and Core 49.3.0. The [canonical plan](../plans/unreal-migration-plan.md) owns the checklist. Use the two-vehicle development game. The helper reaches B’s Charge phase, selects the single enemy, completes one Charge Move, declines Crushing Impact, declines both Fight start offers and plays both Pile In answers before declining Hack and Slash. B selects its fighter, declines Apoplectic Clarity and declares all seven Strike attacks against A. The helper declines Frenzied Resilience as A if offered. B declines seven hit re-rolls and spends 1 CP on the first wound re-roll. A keeps all save dice. This route needs A to have the option to respond.

## Verified Windows copy

The tested Windows x64 Development Game at `9de91c8` has 50 files (986,201,265 bytes). The nested executable SHA-256 is `b8ab4446f4a058616406e2ba0bfc9fb37ef2322e0c498794a835f89699ff2c6c`. No rebuild is needed here. Start the server and prepare a fresh session using the two-terminal setup below. The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4consolidate\9de91c8\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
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
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p4consolidate-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p4consolidate-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -ne 127 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P4-FI2 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

## Dedicated game

In PowerShell 7 terminal 1 start one disposable reference host. Leave it running until the verification below finishes. Allow the server to exit normally after Ctrl+C. The automated equivalent uses a separately owned server with a 15-second shutdown grace for long games. See [server shutdown](../development/core-startup.md).

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./.local/core-source-49.3.0/scripts/run_phase18m_reference_server.py --host 127.0.0.1 --port 19159
```

In terminal 2, run this block once. A and B move normally and skip Shooting. A skips Charge. B selects its charger, keeps the roll, selects A’s vehicle and moves to (29.5, 57.46) facing 180 degrees before declining Crushing Impact. Both sides decline Terror of Khorne to keep the defensive windows available. B moves a quarter inch during Pile In and A stays. B declines Hack and Slash, selects the normal Fight activation, declines Apoplectic Clarity and declares Strike. A declines Frenzied Resilience if offered. B keeps seven hit dice, pays for the first wound re-roll and A keeps all offered save dice. Open with only B’s vehicle remaining. Keep the receipt and session ID private.

The fixture uses Disruption against Disruption, layout 3. Both vehicles move along Y 57.46 to reach a 2.25-inch gap before the Charge Move. An unmodified 2 cannot reach this target. In that case preparation reports the miss and stops. End that host, record the untested case and use a fresh disposable game. Never resubmit or change the roll. This check needs A to retain stratagem eligibility and receive at least one invulnerable save. It also requires A’s vehicle to be destroyed with B then offered Consolidate. If Core takes a different route, preserve its results and close normally. Mark the missed criterion untested and use a fresh game. An unexpected request or mismatched history needs investigation.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = Join-Path (Get-Location).Path ('.local/p4consolidate-' + [guid]::NewGuid().ToString('N') + '.json')
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_fight_consolidate.py --prepare $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$taskExe = (Get-Content -LiteralPath './.local/p4consolidate-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
```

[Automated checks](../plans/evidence/2026-12-19-p4consolidate-native.json) and [P4CONSOLIDATE-V1 and V2](../plans/evidence/2026-12-19-p4consolidate-visible.json) passed. Reproduction is optional.

## P4CONSOLIDATE-V1 — Review staying in place

1. Open as A. Confirm the destroyed defender is absent and A waits. Hand off privately to B. Check B’s surviving fighter and the Consolidate offer. No editable path or objective selection is available in this slice.
2. Review staying in place. Edit and review again. Cancel. Check there is no dispatch, movement or acceptance. Review once more, refresh and check that B must review again.

## P4CONSOLIDATE-V2 — Confirm staying in place

1. Review and confirm once as B. Expect HTTP 200 and one acceptance. Check that B remains in place, A stays off the board and Core has completed Fight. If B must order end-turn mission scoring, expect two choices while the phase label still reads Fight. Otherwise expect B’s round-two Command choice. Verify the completion events after closing. Do not answer the new request.
2. Hand off to A and check the same board and current phase. Close with Alt+F4. Check both histories, the next decision and normal cleanup. End terminal 1 with Ctrl+C.

```powershell
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_fight_consolidate.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Check both player views.' }
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).baseline.'player-b'.summary
```

## Automated live checks

Run the offline controls from the checkout root. The command includes preparation and verification tests for Charge, attack counts, declarations and shared setup.

```powershell
python -I -B -m unittest discover -s tests/migration -p 'test_prepare_*.py'
if ($LASTEXITCODE -ne 0) { throw 'Verifier controls failed.' }
```

Use the same terminal 1 setup and a new terminal 2 session. The native check exercises review, edit, cancellation, refresh and one explicit Stay from the surviving vehicle. Stop before the next command.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = Join-Path (Get-Location).Path ('.local/p4consolidate-' + [guid]::NewGuid().ToString('N') + '.json')
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_fight_consolidate.py --prepare $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
$report = Join-Path (Get-Location).Path ('.local/consolidate-' + [guid]::NewGuid().ToString('N'))
try {
    $env:WH_P4CONSOLIDATE_DISPOSABLE_SESSION = (Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
    & 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$report" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Fight.ConsolidateSession' '-TestExit=Automation Test Queue Empty'
    if ($LASTEXITCODE -ne 0) { throw 'Consolidate test process failed.' }
    $result = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne 'Warhammer.LiveCore.Fight.ConsolidateSession' -or $result.tests[0].state -cne 'Success') { throw 'Check the Fight report.' }
} finally { $env:WH_P4CONSOLIDATE_DISPOSABLE_SESSION = $null }
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_fight_consolidate.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Check both player views.' }
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).baseline.'player-b'.summary
```

Stop terminal 1 with Ctrl+C after testing. For graphical verification start again at **Dedicated game** with a fresh server and receipt.
