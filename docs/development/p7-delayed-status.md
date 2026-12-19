# P7-WATCH1 verification

Use the head of `codex/p7-delayed-status` and Core 49.3.0. The [canonical plan](../plans/unreal-migration-plan.md) owns the checklist. Open delayed status on the trusted local reference server. The observer reads session metadata only. One launch observes one known session. If the ID was wrong, close the observer and launch it again. This is a separate mode for the new executable. Keep older executables on their original launcher and verification instructions. Keep this host running until verification finishes. The development server has no persistent game store.

## Verified Windows copy

The tested Windows x64 Development Game at `487cade` has 50 files (992,161,457 bytes). The nested executable SHA-256 is `c650fbb1490c4870dcd467a34d1e9f71aaaa9b16a55de99d1060cc8bd04bc674`. No rebuild is needed here. Start the server and prepare a fresh session using the two-terminal setup below. The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -DelayedSpectator -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p7watch\487cade\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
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
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p7watch-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p7watch-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -ne 185 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P7-WATCH1 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

## Dedicated game

In PowerShell 7 terminal 1 start one disposable reference host. Leave it running until the verification below finishes. Allow the server to exit normally after Ctrl+C. The automated equivalent uses a separately owned server with a 15-second shutdown grace for long games. See [server shutdown](../development/core-startup.md).

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./.local/core-source-49.3.0/scripts/run_phase18m_reference_server.py --host 127.0.0.1 --port 19159
```

In terminal 2 prepare two disposable setup games. The test helper uses ordinary setup and player credentials for its fixtures and a distinct registered spectator for delayed metadata. It restores the environment after each command. Keep both IDs and the receipt private. If preparation fails, stop the host, keep the failure and investigate. Avoid replaying commands.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$receiptPath = Join-Path (Get-Location).Path ('.local/p7watch-' + [guid]::NewGuid().ToString('N') + '.json')
& ./tests/migration/Test-DelayedSpectatorLive.ps1 -Mode Prepare -ReceiptPath $receiptPath
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$taskExe = (Get-Content -LiteralPath './.local/p7watch-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Start-Client.ps1 -DelayedSpectator -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
```

[Automated checks](../plans/evidence/2026-12-19-p7watch-native.json) and [P7WATCH-V1 and V2](../plans/evidence/2026-12-19-p7watch-visible.json) passed. Reproduction is optional.

## P7WATCH-V1 — Open delayed status

1. Start in a compact window. Check the read-only delay label and the absence of creation, board, order and handoff controls. Enter the prepared active session ID. Confirm the entry is masked and choose Open.
2. Check the active setup state and compare the spectator revision with the preparation result. No player, actor, roll, mission, event or projection details should be present.

## P7WATCH-V2 — Refresh and close

1. Refresh once. Check the same delayed stage, state and revision with no gameplay controls. Close the client. Verify both player views and both delayed snapshots remain unchanged.
2. Stop terminal 1 with Ctrl+C after this check.

```powershell
& ./tests/migration/Test-DelayedSpectatorLive.ps1 -Mode Verify -ReceiptPath $receiptPath
```

## Automated live checks

Run these synthetic checks from the repository root after building. The transport test reserves a non-listening loopback port. It checks that the error reaches the observer and that neither the synthetic ID nor the credential appears in the Editor log or test report after exit. Then start a fresh server in terminal 1 as above. For the live portion use a separate terminal 2 and a new receipt. The native test checks two delayed states, each against one known ID. Allow three minutes for the Editor command and retain failures.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./tests/migration/Test-StartClient.ps1
& ./tests/migration/Test-DelayedSpectator.ps1
& ./tests/migration/Test-DelayedSpectatorTransport.ps1
python -I -B -m unittest discover -s tests/migration -p 'test_prepare_*.py'
if ($LASTEXITCODE) { throw 'Preparation controls failed.' }
python -B -m unittest discover -s tests/migration -p 'test_start_client.py'
if ($LASTEXITCODE) { throw 'Launcher controls failed.' }
```

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$receiptPath = Join-Path (Get-Location).Path ('.local/p7watch-' + [guid]::NewGuid().ToString('N') + '.json')
foreach ($mode in @('Prepare','Native','Verify')) {
    & ./tests/migration/Test-DelayedSpectatorLive.ps1 -Mode $mode -ReceiptPath $receiptPath
}
```

Stop terminal 1 with Ctrl+C after testing. Repeat with a fresh pair of games for graphical verification.
