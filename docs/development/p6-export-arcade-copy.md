# Export an Arcade JSON copy

Keep the original profile. Stage its JSON copy as described in [Import display preferences](../development/p6-arcade-preferences.md). In Session choose **Export Arcade copy** to write both current settings into `arcade-export.json` in the same folder. This reads the staged file again, even if you previously imported another version. The export includes all other fields unchanged. It can contain private information. Store it accordingly. Keep the source intact, and move an existing export aside before exporting again. If the write still fails, close the client and check for a leftover `arcade-export.json.pending` file. Preserve it privately before moving it aside. The client does not require a prior import or change its own saved settings.

Use Windows x64, UE 5.8.3, PowerShell 7 and the [prepared 49.3 and 49.4 installations](../development/p10-core494-runtime.md). Keep all session receipts, captures and logs private. Use only one local server at a time on free port 19159. This packaged graphical check uses the default **49.3.0**. The non-visible tests also cover **49.4.0** and [49.5.0](../development/p10-core495-runtime.md).

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,012,701,446 bytes. The executable SHA-256 is `71691b7ed756485d7426df71c805c1a3d782ca5b50ffb6b9ba15d4090e6e4276`. This exact package is for normal play after the dedicated game setup below. It can retain settings from previous launches. For the initial-file check use the fresh copy procedure in the guide.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p6export\4f4764b\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p6export-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p6export-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p6export-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -ne 391 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P6-PREF4 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [offline controls](../development/p10-core494-runtime.md#automated-controls-and-host-checks) against this candidate. Run the Attach automation using [a separate Core 49.4.0 server](../development/p10-core494-client.md#separate-server) in terminal 1. In terminal 2 run the following, then stop that server via its owner.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p6export-client-executable.txt').Trim()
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

Use a new whole-package copy with an unused Saved folder. The full example needs the existing Arcade virtual environment at commit `5088c1c`. It creates an in-memory copy of the built-in dense-debug export with a nested switch and an integer that would lose precision as a double. Do not run this procedure against a personal installation. In terminal 2 verify the host and create a fresh disposable game. The P3c helper supplies the opening decisions and B's first deployment. If preparation fails, preserve the diagnostic and close the host. Never retry on the same session. Keep terminal 2 open for the read-only check after the game exits.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$health = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/'
if ($health.status -ne 'ATTACHED_HEALTHY') { throw 'Server unavailable' }
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p3c_session.py
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed' }
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$exe = (Get-Content -LiteralPath ./.local/p6export-client-executable.txt -Raw).Trim()
$project = Split-Path (Split-Path (Split-Path $exe))
$prefs = Join-Path $project 'Saved/Preferences/display.prefs'
if (Test-Path -LiteralPath (Split-Path $prefs)) { throw 'Use a fresh package copy' }
$dir = New-Item -ItemType Directory -Path (Split-Path $prefs)
$inputCopy = Join-Path $dir.FullName 'arcade.json'
$out = Join-Path $dir.FullName 'arcade-export.json'
$arcade = 'C:\SWDev\warhammer\Warhammer_40k_UI_arcade'
Push-Location -LiteralPath $arcade
try {
    if ((git rev-parse HEAD) -cne '5088c1c49dcaff29eb59fb64b3063d30214dde73') { throw 'Check the Arcade reference' }
    $lines = & ./.venv/Scripts/python.exe -I -B -c "from warhammer40k_arcade_ui.preferences.export_profile import main; main(['--profile','dense-debug','--format','json'])"
    if ($LASTEXITCODE) { throw 'Arcade example export failed' }
} finally { Pop-Location }
$reference = ($lines -join [Environment]::NewLine) + [Environment]::NewLine
$original = $reference.Replace('"extensions": {}','"extensions": {"demo":{"show_phase":true,"count":9007199254740993}}')
$expected = $original.Replace('"show_phase": true','"show_phase": false').Replace('"cycle_overlapping_bases": true','"cycle_overlapping_bases": false')
if ($original -ceq $reference -or $expected.Length -ne ($original.Length + 2)) { throw 'Check the example format' }
[IO.File]::WriteAllText($inputCopy,$original,[Text.UTF8Encoding]::new($false))
function Confirm-ExactCopy([string]$File,[string]$ExpectedValue) {
    if ([Convert]::ToBase64String([IO.File]::ReadAllBytes($File)) -cne [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($ExpectedValue))) { throw 'File content changed' }
    if ((Test-Path -LiteralPath $prefs) -or (Test-Path -LiteralPath ($prefs + '.pending')) -or (Test-Path -LiteralPath ($out + '.pending'))) { throw 'Unexpected save or pending file' }
}
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

[Automated checks](../plans/evidence/2026-12-22-p6export-native.json) and [P6-PREF4-V1 and V2](../plans/evidence/2026-12-22-p6export-visible.json) passed. Reproduction is optional.

## P6-PREF4-V1 — Export a copy

1. Open the printed game as A, check five placed and nine unplaced models, zero accepted moves and the deployment decision. Leave deployment unanswered.
2. In Session switch both preferences Off. Scroll to **Export Arcade copy**. Read the scope, export and check the confirmation. Reset to defaults. Export again and check the refusal. Keep the current settings unsaved and exit.
3. Verify the original and the export. Preserve the input under a new name, stage the export and launch again.

```powershell
Confirm-ExactCopy $inputCopy $original
Confirm-ExactCopy $out $expected
$backup = Join-Path $dir.FullName 'first-example.json'
[IO.File]::Move($inputCopy,$backup)
[IO.File]::Copy($out,$inputCopy,$false)
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

## P6-PREF4-V2 — Reimport the copy

1. Open as A and check both preferences start On. Import the staged copy. Verify both Off, hidden phase and [front-only picking at the overlap](../development/p6-display-preferences.md#p6-pref1-v1--compare-repeated-clicks). Use the privacy curtain to hand off to B and back to A. Verify A has the same decision. Close without saving.
2. Verify the files and histories. Stop terminal 1 with Ctrl+C.

```powershell
Confirm-ExactCopy $inputCopy $expected
Confirm-ExactCopy $out $expected
Confirm-ExactCopy $backup $original
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p3c_session.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Viewer verification failed' }
```

Codex runs both checks with a synthetic dense-debug export and a nested extension. Both block merge. Record UTC, tester, source, executable, Core, UI observations and private captures. Use two sequential launches of up to ten minutes each. No owner retest is required.
