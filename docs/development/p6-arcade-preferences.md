# Import display and selection preferences from Arcade

Keep the original profile. Export it as JSON from the Arcade client. Put a copy at `WarhammerClient/Saved/Preferences/arcade.json` under the packaged Windows installation. In **Session** select **Import from Arcade** to read the copy. If the displayed changes look right, choose **Save preferences**. The two settings apply to both players. No other profile fields or HUD layouts are activated.

At Arcade commit `5088c1c` see `src/warhammer40k_arcade_ui/preferences/export_profile.py` and `schema.py`. Use an object with string `schema_version` equal to `"1"`, a nonempty string `profile_name`, and actual booleans for `hud.show_phase` and `selection.cycle_overlapping_bases`. Use UTF-8 without a BOM and no duplicate or case-colliding keys. The reader accepts up to 64 KiB. It never follows links to other settings or parses YAML. Keep the copy in a normal local directory. Importing has no effect on conflicts with an existing save.

Use Windows x64, UE 5.8.3, PowerShell 7 and the [prepared 49.3 and 49.4 installations](../development/p10-core494-runtime.md). Keep all session receipts, captures and logs private. Use only one local server at a time on free port 19159. This packaged graphical check uses the default **49.3.0**. The non-visible tests also cover **49.4.0** and [49.5.0](../development/p10-core495-runtime.md).

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,012,544,774 bytes. The executable SHA-256 is `c149a061fa371769bcd78946c0b29fad074bba223c518559a784aacebe261387`. This exact package is for normal play after the dedicated game setup below. It can retain settings from previous launches. For the initial-file check use the fresh copy procedure in the guide.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p6import\5d8d1bc\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p6import-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p6import-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p6import-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -ne 387 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P6-PREF3 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [offline controls](../development/p10-core494-runtime.md#automated-controls-and-host-checks) against this candidate. Run the Attach automation using [a separate Core 49.4.0 server](../development/p10-core494-client.md#separate-server) in terminal 1. In terminal 2 run the following, then stop that server via its owner.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p6import-client-executable.txt').Trim()
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $exe -Mode Core -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
```

After stopping the Attach host, check the newer opt-in build as well.

```powershell
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $exe -Mode Core -CoreMode Managed -CoreVersion 49.5.0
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
$exe = (Get-Content -LiteralPath ./.local/p6import-client-executable.txt -Raw).Trim()
$project = Split-Path (Split-Path (Split-Path $exe))
$prefs = Join-Path $project 'Saved/Preferences/display.prefs'
if (Test-Path -LiteralPath (Split-Path $prefs)) { throw 'Use a fresh package copy' }
$dir = New-Item -ItemType Directory -Path (Split-Path $prefs)
$inputCopy = Join-Path $dir.FullName 'arcade.json'
function Set-DisplayExample([string]$Cycle) {
    $json = '{"schema_version":"1","profile_name":"demo","hud":{"show_phase":false},"selection":{"cycle_overlapping_bases":' + $Cycle + '}}'
    if (Test-Path -LiteralPath $inputCopy) { throw 'Keep each input under its own name.' }
    [IO.File]::WriteAllText($inputCopy, $json, [Text.UTF8Encoding]::new($false))
    $script:exampleHash = (Get-FileHash -LiteralPath $inputCopy).Hash
}
function Confirm-ExampleSource([string]$Name) {
    if ((Get-FileHash -LiteralPath $inputCopy).Hash -cne $exampleHash) { throw 'Input changed' }
    [IO.File]::Move($inputCopy, (Join-Path $dir.FullName ($Name + '.json')))
}
function Open-PlayerGame {
    & ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
}
Set-DisplayExample 'false'
Open-PlayerGame
```

[Automated checks](../plans/evidence/2026-12-22-p6import-native.json) and [P6-PREF3-V1 and V2](../plans/evidence/2026-12-22-p6import-visible.json) passed. Reproduction is optional.

## P6-PREF3-V1 — Apply without saving

1. Open the printed ID as A. Keep the deployment unanswered. Note the current revision, zero accepted actions, five placed models and nine unplaced. Check both settings are On, then click **Import from Arcade**. Check the message, hidden phase and both flags Off.
2. Check overlapping models using the [wide window and repeated clicks](../development/p6-display-preferences.md#p6-pref1-v1--compare-repeated-clicks). Verify only the front model is selected. Refresh and hand off to B and back via the privacy curtain. Check the settings persist. Close without saving.
3. Verify no settings were saved. Prepare an input with an invalid string instead of a boolean. Launch again.

```powershell
Confirm-ExampleSource 'off-off'
if (Test-Path -LiteralPath $prefs) { throw 'Unexpected save' }
Set-DisplayExample '"false"'
Open-PlayerGame
```

## P6-PREF3-V2 — Reject, save and reopen

1. Reopen as A. Verify both settings are On. Import the malformed example and check for an error without path or profile contents. Verify both settings remain On. Leave the game open. In a third PowerShell 7 window use the same disposable preferences directory and keep the old input. Enter the complete folder path at the prompt.

```powershell
$dir = Read-Host 'Absolute path of disposable WarhammerClient/Saved/Preferences'
$inputCopy = Join-Path $dir 'arcade.json'
$before = '{"schema_version":"1","profile_name":"demo","hud":{"show_phase":false},"selection":{"cycle_overlapping_bases":"false"}}'
if ([IO.File]::ReadAllText($inputCopy) -cne $before -or (Test-Path -LiteralPath (Join-Path $dir 'display.prefs'))) { throw 'Check disposable input' }
[IO.File]::Move($inputCopy,(Join-Path $dir 'wrong-type.json'))
[IO.File]::WriteAllText($inputCopy,$before.Replace('"false"', 'true'),[Text.UTF8Encoding]::new($false))
(Get-FileHash -LiteralPath $inputCopy).Hash
```

2. Import again. Check that the phase disappears while cycling stays On. Save explicitly, check confirmation and close. In terminal 2 compare the mixed example hash with terminal 3, check the saved bytes and stage the opposite cycle value. Restart.

```powershell
function Confirm-MixedSave {
    $expected = "WHUI/1`nphase=0`ncycle=1`n"
    if ([Convert]::ToBase64String([IO.File]::ReadAllBytes($prefs)) -cne [Convert]::ToBase64String([Text.Encoding]::ASCII.GetBytes($expected)) -or (Test-Path -LiteralPath ($prefs + '.pending'))) { throw 'Unexpected save' }
}
if ((Get-FileHash -LiteralPath (Join-Path $dir.FullName 'wrong-type.json')).Hash -cne $exampleHash) { throw 'Rejected input changed' }
$exampleHash = Read-Host 'Mixed input hash from terminal 3'
Confirm-ExampleSource 'mixed'
Confirm-MixedSave
Set-DisplayExample 'false'
Open-PlayerGame
```

3. Check that A still sees phase Off and cycling On despite the different staged copy. Leave the deployment untouched and close. Verify the files and both histories in terminal 2. Stop terminal 1 with Ctrl+C.

```powershell
Confirm-ExampleSource 'alternate'
Confirm-MixedSave
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p3c_session.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Viewer verification failed' }
```

Codex uses the same fields inside full synthetic Arcade exports, including a dense-debug example on the last launch. Both checks block merge. Record UTC, tester, package, source, Core, UI observations and private captures. Each of the three sequential windows has a ten-minute limit. No owner retest is required.
