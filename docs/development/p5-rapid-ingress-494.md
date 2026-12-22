# Review and decline Rapid Ingress on Core 49.4

Use Windows x64, UE 5.8.3, PowerShell 7 and the [two prepared Core installations](../development/p10-core494-runtime.md). For launch regressions also [prepare 49.5.0](../development/p10-core495-runtime.md). Keep all session receipts, captures and logs private. Use one local server at a time on free port 19159. Use fresh disposable games. Never retry an uncertain command.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,011,369,222 bytes. The executable SHA-256 is `c27fd1443e359d53b79730d942234cfbc835407bb0c412fa99b0996fc2d2e19b`. After the dedicated game setup below in the two terminals, substitute this command for the final two lines in terminal 2. Use one new disposable game.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5rapid494\510dae2\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p5rapid494-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p5rapid494-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p5rapid494-client-executable.txt' -Value $taskExe -Encoding utf8
Get-FileHash -LiteralPath $taskExe -Algorithm SHA256
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Resources -CoreVersion 49.4.0
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -CoreVersion '49.4.0' -Port 19158
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -CoreVersion '49.5.0' -Port 19158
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
if ($taskExpected.Count -ne 379 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P5-RAPID1 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [offline controls](../development/p10-core494-runtime.md#automated-controls-and-host-checks) against this candidate. Run the Attach automation using [a separate Core 49.4.0 server](../development/p10-core494-client.md#separate-server) in terminal 1. In terminal 2 run the following, then stop that server via its owner.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p5rapid494-client-executable.txt').Trim()
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $exe -Mode Core -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
```

## Dedicated game

In terminal 1 start a new dedicated Core 49.4.0 server on port 19159. Leave it running until verification.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$server = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -CoreVersion 49.4.0 -Port 19159
try {
    if (!$server.owned -or $server.status -cne 'READY') { throw 'Check readiness.' }
    $null = Read-Host 'Press Enter after the attached client exits'
    $probe = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
    if ($probe.status -cne 'ATTACHED_HEALTHY' -or $probe.owned) { throw 'Check attachment.' }
} finally {
    if ($server.owned) { & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 15 | Select-Object status, forcedTermination }
}
```

In a new terminal 2 prepare a disposable game and open the packaged client. Keep this terminal open. Setup uses 36 issued decisions. It keeps A’s vehicle in Strategic Reserves, brings in Deep Strike and stops when A must order reactions at the end of B’s Movement. Do not proceed on error. Keep the printed ID private.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = Join-Path (Get-Location).Path ('.local/p4match494-' + [guid]::NewGuid().ToString('N') + '.json')
& ./.local/core-49.4.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_rapid494.py --until-order $receiptPath
if ($LASTEXITCODE) { throw 'Check the opening game' }
$receiptPath
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$exe = (Get-Content -LiteralPath ./.local/p5rapid494-client-executable.txt -Raw).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

[Automated checks](../plans/evidence/2026-12-22-p5rapid494-native.json) and [P5-RAPID1-V1 and V2](../plans/evidence/2026-12-22-p5rapid494-visible.json) passed. Reproduction is optional.

## P5-RAPID1-V1 — Choose a reaction

1. Open as A. Verify the two choices are **Fire Overwatch first** and **Rapid Ingress first**. Refresh and check their order. Hand off, check the privacy screen, enter B and check that B waits. Return to A through the privacy screen.
2. Select **Fire Overwatch first** once. Wait for acceptance. Choose **Decline Fire Overwatch** once. This button acts immediately. Only the later Rapid Ingress decline requires review. Wait for the next revision. Expect A’s Rapid Ingress offer on B’s second Movement turn. Check its 1 CP base cost and the free decline.
3. In a new PowerShell 7 terminal 3 verify both player histories and record this offer once. Keep this terminal open.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receipt = Read-Host 'Local receipt path from terminal 2'
$python = './.local/core-49.4.0/Scripts/python.exe'
& $python -I -B ./tests/migration/verify_p4_rapid494.py --record-offer $receipt
if ($LASTEXITCODE) { throw 'Check the two decisions and the original order.' }
```

## P5-RAPID1-V2 — Decline for free

1. Review the decline and cancel. Review again and refresh. Check the confirmation clears. Open the review again and hand off to B. Verify privacy and B’s waiting view. Return to A and check no review remains. Only the original PR #176 build lacks a paid option for this offer. In [PR #178 and later](../development/p5-rapid-target-494.md), leave the separate 1 CP vehicle option untouched during this free-decline check. Verify the original offer in terminal 3.

```powershell
& $python -I -B ./tests/migration/verify_p4_rapid494.py --offer $receipt
if ($LASTEXITCODE) { throw 'Check the unchanged offer.' }
```

2. Open a fresh review and confirm one free decline. Verify HTTP 200, accepted and committed. Hand off to B and leave Shooting unanswered. Check 4 CP and 0 VP each, 13 models placed and A’s vehicle in reserve. Close normally and verify both histories in terminal 3. Stop the server with Enter in terminal 1.

```powershell
& $python -I -B ./tests/migration/verify_p4_rapid494.py --verify $receipt
if ($LASTEXITCODE) { throw 'Check the decline and the 39th decision.' }
```

Codex runs both blocking checks in one game window limited to ten minutes. Keep UTC times, source, tester, package hashes, observed outcomes and private evidence. No owner retest is required.

## Automated live checks

Start a fresh dedicated server in terminal 1. In a new terminal 2 use the commands below to play through the Overwatch decline before opening a dedicated Unreal test. Run the Editor check with a five-minute limit. Verify both histories and stop the server with Enter in terminal 1.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$attached = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
if ($attached.owned -or $attached.status -cne 'ATTACHED_HEALTHY') { throw 'Check the dedicated host.' }
if ($env:WH_P4RAPID494_DISPOSABLE_SESSION -or $env:WH_P4TURN494_DISPOSABLE_SESSION) { throw 'Use a fresh shell.' }
$python = './.local/core-49.4.0/Scripts/python.exe'
$receipt = Join-Path (Get-Location).Path ('.local/p4match494-' + [guid]::NewGuid().ToString('N') + '.json')
& $python -I -B ./tests/migration/prepare_p4_rapid494.py --prepare $receipt
if ($LASTEXITCODE) { throw 'Stop after setup failure.' }
& $python -I -B ./tests/migration/verify_p4_rapid494.py --offer $receipt
if ($LASTEXITCODE) { throw 'Check the 38-decision opening before proceeding.' }
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$project = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$report = Join-Path (Get-Location).Path ('.local/p4rapid494-report-' + [guid]::NewGuid().ToString('N'))
$testName = 'Warhammer.LiveCore.Movement.RapidIngress494'
try {
    $env:WH_P4RAPID494_DISPOSABLE_SESSION = (Get-Content -LiteralPath $receipt -Raw | ConvertFrom-Json).session_id
    & $editor $project -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$report" '-WarhammerCoreVersion=49.4.0' "-ExecCmds=Automation RunTests $testName" '-TestExit=Automation Test Queue Empty'
    if ($LASTEXITCODE) { throw 'Editor failed. Keep the private report and do not repeat.' }
    $result = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne $testName -or
        $result.tests[0].state -cne 'Success' -or $result.tests[0].warnings -ne 0 -or $result.tests[0].errors -ne 0) {
        throw 'Check the private Rapid Ingress report. Do not repeat.'
    }
} finally {
    $env:WH_P4RAPID494_DISPOSABLE_SESSION = $null
}
& $python -I -B ./tests/migration/verify_p4_rapid494.py --verify $receipt
if ($LASTEXITCODE) { throw 'Check both histories and the 39th decision.' }
```
