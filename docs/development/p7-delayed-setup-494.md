# Delayed setup status on Core 49.4.0

Use Windows x64, PowerShell 7, UE 5.8.3 and the [prepared 49.3.0 and 49.4.0 installations](../development/p10-core494-runtime.md). Use a trusted local host on port 19159, one at a time. All receipts and captures stay private. Keep HTTP tracing off. Do not retry commands after a failure.

## Setup visibility prerequisite

The disposable verifier alone compares three views. The Unreal observer has only the delayed spectator credential. From a clean Windows PowerShell 7 terminal with the two Core installations ready, run the following once.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./tests/migration/Test-DelayedSpectator.ps1
& ./.local/core-49.4.0/Scripts/python.exe -I -B -m unittest discover -s tests/migration -p 'test_prepare_p7_watch494.py'
if ($LASTEXITCODE -ne 0) { throw 'Setup verifier tests failed.' }
$server = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -CoreVersion 49.4.0 -Port 19159
try {
    if (!$server.owned -or $server.status -cne 'READY') { throw 'Check host startup.' }
    & ./tests/migration/Test-DelayedSecondary494.ps1
    $health = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
    if ($health.owned -or $health.status -cne 'ATTACHED_HEALTHY') { throw 'Check survival.' }
} finally {
    if ($server.owned) {
        $stop = & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 15
        if ($stop.status -cne 'STOPPED' -or $stop.forcedTermination) { throw 'Check host cleanup.' }
    }
}
```

Require two games, reversing who chooses Fixed first. The other player chooses Tactical. The delayed view must hide the private choice and cards until the reveal becomes visible after A completes reserves. Confirm each reader’s earlier history is unchanged and stop before deployment. Use a fresh terminal after this verifier.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 995,030,193 bytes. The executable SHA-256 is `74b9dacc418d701760dd174069c3423f4a6031019f622e09e9d06f1efa609747`. After the dedicated game setup below in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -DelayedSpectator -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p7status494\a015090\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p7status494-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p7status494-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p7status494-client-executable.txt' -Value $taskExe -Encoding utf8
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
$taskExpected = @(Select-String -Path Source/WarhammerClient/Private/LiveCore/*Tests.cpp,Source/WarhammerClient/Private/Tests/LiveCoreCameraTests.cpp -Pattern '"(Warhammer\.LiveCore\.(?:Unit|Camera)\.[^"]+)"' | ForEach-Object { $_.Matches[0].Groups[1].Value })
if ($taskExpected.Count -ne 218 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P7-WATCH2 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [offline controls](../development/p10-core494-runtime.md#automated-controls-and-host-checks). Exercise transport errors and inspect the synthetic privacy checks. For the last command, run the [separate 49.4.0 server](../development/p10-core494-client.md#separate-server) in terminal 1, then stop it with Enter. Use a fresh host for each live workflow.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./tests/migration/Test-DelayedSpectatorTransport.ps1 -CoreVersion 49.3.0
& ./tests/migration/Test-DelayedSpectatorTransport.ps1 -CoreVersion 49.4.0
$exe = (Get-Content -Raw -LiteralPath './.local/p7status494-client-executable.txt').Trim()
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $exe -Mode Core -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
```

## Automated live checks

Recheck the [49.3.0 observer](../development/p7-delayed-status.md#automated-live-checks) on its own 49.3.0 server with this build. Then run the [separate 49.4.0 server](../development/p10-core494-client.md#separate-server) in terminal 1 and this block in a fresh terminal 2. Check the single delayed session test and both unchanged games. Stop the host in terminal 1.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$receiptPath = Join-Path (Get-Location).Path ('.local/p7status494-' + [guid]::NewGuid().ToString('N') + '.json')
& ./tests/migration/Test-DelayedSpectatorLive494.ps1 -Mode Prepare -ReceiptPath $receiptPath
& ./tests/migration/Test-DelayedSpectatorLive494.ps1 -Mode Native -ReceiptPath $receiptPath
& ./tests/migration/Test-DelayedSpectatorLive494.ps1 -Mode Verify -ReceiptPath $receiptPath
```

## Dedicated game

Start a fresh [49.4.0 host in terminal 1](../development/p10-core494-client.md#separate-server) and keep it running. In terminal 2 prepare one created and one active delayed setup view. Keep the printed active game ID and receipt private. Note the expected active delayed revision. Leave terminal 2 open after launch.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$receiptPath = Join-Path (Get-Location).Path ('.local/p7status494-' + [guid]::NewGuid().ToString('N') + '.json')
& ./tests/migration/Test-DelayedSpectatorLive494.ps1 -Mode Prepare -ReceiptPath $receiptPath
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$exe = (Get-Content -Raw -LiteralPath './.local/p7status494-client-executable.txt').Trim()
& ./scripts/Start-Client.ps1 -DelayedSpectator -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

[Automated checks](../plans/evidence/2026-12-20-p7status494-native.json) and [P7-WATCH2-V1 and V2](../plans/evidence/2026-12-20-p7status494-visible.json) passed. Reproduction is optional.

## P7-WATCH2-V1 — Open

Resize to about 1200 × 720. Verify the delayed mode and read-only controls. Enter the active game ID, confirm masking and choose Open. Check the active setup status and delayed revision against preparation. Look for any exposed actor, roll, order, card, board or handoff controls. None should appear.

## P7-WATCH2-V2 — Refresh and exit

Refresh once. Compare the stage, state and revision again. Check that no gameplay, actor or mission details appeared. Close normally and run the following in the same terminal 2.

```powershell
& ./tests/migration/Test-DelayedSpectatorLive494.ps1 -Mode Verify -ReceiptPath $receiptPath
```

Require both player views and delayed metadata for both games to match their baselines. Stop the server from terminal 1 with Enter. Both checks block merge. Codex runs them in one visible game for at most ten minutes with private captures and records UTC date, candidate, Core pin, executable hash and results. No owner retest is required.
