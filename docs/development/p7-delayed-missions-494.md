# Delayed secondary missions on Core 49.4

Use Windows x64, UE 5.8.3, PowerShell 7 and the [two prepared Core installations](../development/p10-core494-runtime.md). Keep all session receipts, captures and logs private. Use one local server at a time on free port 19159. Use fresh disposable games. Never retry an uncertain command.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,008,445,959 bytes. The executable SHA-256 is `678e910ef9e13abea789294709270463c8c80a06175a7e3359ab42002c67de9e`. After the dedicated game setup below in the two terminals, substitute this command for the final two lines in terminal 2. Use the same command again after closing the first observer.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -DelayedSpectator -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p7missions494\ec82000\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p7missions494-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p7missions494-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p7missions494-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -ne 344 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P7-WATCH3 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [offline controls](../development/p10-core494-runtime.md#automated-controls-and-host-checks) against this candidate. Run the Attach automation using [a separate server](../development/p10-core494-client.md#separate-server) in terminal 1. In terminal 2 run the following, then stop that server via its owner.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./tests/migration/Test-DelayedSpectatorTransport.ps1 -CoreVersion 49.3.0
& ./tests/migration/Test-DelayedSpectatorTransport.ps1 -CoreVersion 49.4.0
$exe = (Get-Content -Raw -LiteralPath './.local/p7missions494-client-executable.txt').Trim()
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $exe -Mode Core -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
```

## Dedicated game

Use a fresh [Core 49.4.0 server](../development/p10-core494-client.md#separate-server) in terminal 1. In a new PowerShell 7 terminal 2 prepare two disposable games and launch the packaged spectator. Keep both terminals open. The observer is tied to one game per launch. Keep printed IDs private.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$receiptPath = Join-Path (Get-Location).Path ('.local/p7missions494-' + [guid]::NewGuid().ToString('N') + '.json')
& ./tests/migration/Test-DelayedSpectatorMissions494.ps1 -Mode Prepare -ReceiptPath $receiptPath
$games = Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json
$games.hidden_session_id
$exe = (Get-Content -LiteralPath ./.local/p7missions494-client-executable.txt -Raw).Trim()
& ./scripts/Start-Client.ps1 -DelayedSpectator -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

[Automated checks](../plans/evidence/2026-12-22-p7missions494-native.json) and [P7-WATCH3-V1 and V2](../plans/evidence/2026-12-22-p7missions494-visible.json) passed. Reproduction is optional.

## P7-WATCH3-V1 — Check withheld missions

1. In a compact window enter the first printed ID. Check masking and open. Verify the expected delayed revision and setup status. Check there are no player actions, board or private choices.
2. Click **Secondary missions**. Check the message says the missions have not been revealed. Neither side’s choices should appear. Refresh and check the mission result clears. Click **Secondary missions** again and verify the same hidden result. Close normally.

## P7-WATCH3-V2 — Read disclosed missions

In terminal 2 run the following.

```powershell
$games.session_id
& ./scripts/Start-Client.ps1 -DelayedSpectator -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

1. Open the second printed ID. Verify the delayed metadata without mission details. Click **Secondary missions**. Check A has Fixed Assassination and Bring It Down while B has Tactical. No card contents, player actions or private information should appear.
2. Refresh, verify the mission display disappears and request missions again. Confirm the same public labels and revision. Close normally and run the following in terminal 2. Verify both delayed views stayed unchanged. Stop the server with Enter in terminal 1.

```powershell
& ./tests/migration/Test-DelayedSpectatorMissions494.ps1 -Mode Verify -ReceiptPath $receiptPath
```

Codex runs both blocking checks in separate windows for up to ten minutes each and records UTC, candidate, Core pin, executable hash, private captures and results. No owner retest is required.

## Automated live checks

On another fresh [49.4.0 server](../development/p10-core494-client.md#separate-server) in terminal 1, run the following in a new terminal 2. Verify the single Unreal mission observer test passed. Stop the host from terminal 1.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$receiptPath = Join-Path (Get-Location).Path ('.local/p7missions494-' + [guid]::NewGuid().ToString('N') + '.json')
& ./tests/migration/Test-DelayedSpectatorMissions494.ps1 -Mode Prepare -ReceiptPath $receiptPath
& ./tests/migration/Test-DelayedSpectatorMissions494.ps1 -Mode Native -ReceiptPath $receiptPath
& ./tests/migration/Test-DelayedSpectatorMissions494.ps1 -Mode Verify -ReceiptPath $receiptPath
```
