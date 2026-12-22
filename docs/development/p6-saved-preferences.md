# Saved display and selection preferences

Use Windows x64, UE 5.8.3, PowerShell 7 and the [two prepared Core installations](../development/p10-core494-runtime.md). Keep all session receipts, captures and logs private. Use only one local server at a time on free port 19159. This packaged graphical check uses the default **49.3.0**. The non-visible tests also cover **49.4.0**.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,010,369,798 bytes. The executable SHA-256 is `c194ea9fa14b19c25b30b0f02b1a48186ad9a4a833543b95a269fc62efd54d26`. This exact package is for normal play after the dedicated game setup below. It can retain settings from previous launches. For the initial-file check use the fresh copy procedure in the guide.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p6save\30fdd27\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p6save-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p6save-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p6save-client-executable.txt' -Value $taskExe -Encoding utf8
Get-FileHash -LiteralPath $taskExe -Algorithm SHA256
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Resources -CoreVersion 49.4.0
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -CoreVersion '49.4.0' -Port 19158
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -Port 19158
```

Run the required non-visible Unit and Camera suites against the just-built Editor module. This block defines its own report path and checks the structured result. Preserve any failure. The coordinator uses a bounded owned-process runner for the same command. If this reproduction command does not exit within three minutes, stop this owned command, retain its logs and mark the run incomplete.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUnitReport = Join-Path (Get-Location).Path ('.local/unit-reproduction-' + [guid]::NewGuid().ToString('N'))
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$taskUnitReport" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Unit+Warhammer.LiveCore.Camera.' '-TestExit=Automation Test Queue Empty'
if ($LASTEXITCODE -ne 0) { throw 'Native Unit process failed. Preserve its report/logs.' }
$taskUnitResult = Get-Content -LiteralPath (Join-Path $taskUnitReport 'index.json') -Raw | ConvertFrom-Json
$taskExpected = @(Select-String -Path Source/WarhammerClient/Private/LiveCore/*Tests.cpp,Source/WarhammerClient/Private/Tests/LiveCoreCameraTests.cpp,Source/WarhammerClient/Private/WarhammerClientGameMode.cpp -Pattern '"(Warhammer\.LiveCore\.(?:Unit|Camera)\.[^"]+)"' | ForEach-Object { $_.Matches[0].Groups[1].Value })
if ($taskExpected.Count -ne 368 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P6-PREF2 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [offline controls](../development/p10-core494-runtime.md#automated-controls-and-host-checks) against this candidate. Run the Attach automation using [a separate Core 49.4.0 server](../development/p10-core494-client.md#separate-server) in terminal 1. In terminal 2 run the following, then stop that server via its owner.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p6save-client-executable.txt').Trim()
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $exe -Mode Core -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
```

## Dedicated game

In a new PowerShell 7 terminal 1 run the reference server on Core **49.3.0**. Keep that terminal open.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./.local/core-source-49.3.0/scripts/run_phase18m_reference_server.py --host 127.0.0.1 --port 19159
```

Use a new whole-package copy with an unused Saved folder. Do not run this procedure against a personal installation. In terminal 2 verify the host and create a fresh disposable game. The P3c helper supplies the opening decisions and B's first deployment. If preparation fails, preserve the diagnostic and close the host. Never retry on the same session. Keep terminal 2 open for the read-only check after the game exits.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$health = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/'
if ($health.status -ne 'ATTACHED_HEALTHY') { throw 'Server unavailable' }
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p3c_session.py
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed' }
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$exe = (Get-Content -LiteralPath ./.local/p6save-client-executable.txt -Raw).Trim()
$project = Split-Path (Split-Path (Split-Path $exe))
$prefs = Join-Path $project 'Saved/Preferences/display.prefs'
if (Test-Path -LiteralPath (Split-Path $prefs)) { throw 'Use a fresh package copy' }
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

[Automated checks](../plans/evidence/2026-12-22-p6save-native.json) and [P6-PREF2-V1 and V2](../plans/evidence/2026-12-22-p6save-visible.json) passed. Reproduction is optional.

## P6-PREF2-V1 — Save changes

1. Open the printed ID as A with **Open existing session**. Verify five placed models, nine unplaced, and A's deployment choice. Note the revision and zero accepted decisions. Do not choose a unit in any launch.
2. Open Session. In Preferences, both switches should be On. Turn **Phase in header** Off and save. Check the confirmation. Turn **Cycle overlapping models** Off and save again. Check the confirmation.
3. Reset both without saving. Confirm the phase returns and the panel indicates unsaved changes. Close normally. Leave terminal 1 running.

## P6-PREF2-V2 — Reload and restore

Use the same PowerShell 7 terminal 2 for these checks. Verify the complete two-setting file and launch again.

```powershell
function Confirm-DisplayPreferences([string]$Value) {
    $expected = "WHUI/1`nphase=$Value`ncycle=$Value`n"
    if ([Convert]::ToBase64String([IO.File]::ReadAllBytes($prefs)) -cne [Convert]::ToBase64String([Text.Encoding]::ASCII.GetBytes($expected))) { throw 'Unexpected settings' }
    if (Test-Path -LiteralPath ($prefs + '.pending')) { throw 'Pending write' }
}
Confirm-DisplayPreferences '0'
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

1. Reopen as A with the same ID. Check both Off and phase hidden. Use Refresh. Hand off to B through the curtain. Check the waiting view retains both preferences. Return to A through the curtain.
2. Reset both to defaults and save. Check the confirmation and restored phase. Close. Verify and launch a third time.

```powershell
Confirm-DisplayPreferences '1'
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

Reopen as A. Verify both On, phase visible, same revision and no accepted changes. Close normally. Confirm the settings and both histories, then stop terminal 1 with Ctrl+C.

```powershell
Confirm-DisplayPreferences '1'
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p3c_session.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Viewer verification failed' }
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
```

Both checks block merge. Codex records UTC, tester, package, source, Core, outcomes, settings checks and private captures in three sequential game windows, each limited to ten minutes. No owner retest is required.
