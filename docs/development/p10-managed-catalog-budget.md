# Allow a slow first catalog response during Managed startup

Use Windows x64, UE 5.8.3 and PowerShell 7. Keep [49.5.0](../development/p10-core495-runtime.md), [49.4.0 and 49.3.0](../development/p10-core494-runtime.md) in separate installations. Use dedicated disposable games and free loopback ports 19158 and 19159. Keep launch logs, receipts and screenshots private. Never resubmit an uncertain command. A successful Attach health check cannot prove the server version before game creation.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,015,506,694 bytes. The executable SHA-256 is `aba000681ba35df6dde7135aaef320ab67ca536b5670750248420eee5bf6e102`. From a fresh PowerShell 7 terminal use the command below. Start the client with port 19159 available.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Managed -CoreVersion 49.5.0 -Port 19159 -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p10cat495\688557b\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p10cat495-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p10cat495-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p10cat495-client-executable.txt' -Value $taskExe -Encoding utf8
Get-FileHash -LiteralPath $taskExe -Algorithm SHA256
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Resources -CoreVersion 49.5.0
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -CoreVersion '49.5.0' -Port 19158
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
if ($taskExpected.Count -ne 421 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P10-CAT495 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [host and launcher controls](../development/p10-core495-runtime.md#automated-controls-and-host-checks) on this candidate. Use the separate server below and run this Attach automation in a fresh second terminal. Stop that server with Enter after the test. The graphical check below starts its own server.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p10cat495-client-executable.txt').Trim()
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $exe -Mode Core -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/'
```

## Separate server

In terminal 1 start the pinned development server. Leave the terminal open until the client exits and Attach is checked.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$server = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -CoreVersion 49.5.0 -Port 19159
try {
    if (!$server.owned -or $server.status -cne 'READY') { throw 'Check readiness.' }
    $null = Read-Host 'Press Enter after the attached client exits'
    $probe = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/'
    if ($probe.status -cne 'ATTACHED_HEALTHY' -or $probe.owned) { throw 'Check attachment.' }
} finally {
    if ($server.owned) { & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 15 | Select-Object status, forcedTermination }
}
```

## Reproduce the offline checks

From the Unreal checkout, use PowerShell 7 with Python on PATH. These commands check the history verifiers and launcher controls without starting Unreal or a Core server.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
python -I -B -m unittest discover -s tests/migration -p 'test_prepare_*.py'
if ($LASTEXITCODE) { throw 'History verifier tests failed.' }
python -B -m unittest discover -s tests/migration -p test_start_client.py
if ($LASTEXITCODE) { throw 'Python launcher tests failed.' }
foreach ($name in @('Test-CoreRuntimeProfiles','Test-StartClient','Test-CoreStartupControls','Test-CoreDevelopmentCredentials','Test-CoreStopControls','Test-ClientPackageGuards','Test-DelayedSpectator')) {
    $result = & "./tests/migration/$name.ps1"
    if ($result -is [string]) { $result = $result | ConvertFrom-Json }
    if ($result.status -notlike 'PASS*' -or !$result.cases) { throw "Failed $name" }
    "$name passed $($result.cases) checks."
}
```

## Dedicated startup checks

Use a fresh PowerShell 7 terminal. Run the two checks sequentially. Use an unoccupied loopback port. Leave the default 60-second startup budget unchanged.

```powershell
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
foreach ($iteration in 1,2) {
    $server = $null
    try {
        $server = & ./scripts/Start-CoreDevelopmentServer.ps1 -CoreVersion 49.5.0 -Mode Managed -Port 19159
        if (!$server.owned -or $server.status -cne 'READY') { throw 'Unexpected host' }
        $owner = Get-Content -LiteralPath $server.receiptPath -Raw | ConvertFrom-Json
        if ($owner.contractVersion -cne '49.5.0' -or $owner.coreCommit -cne '5429e04139c7378ed6e5e95ee0ec537a90f53a95' -or
            $owner.health.httpStatus -ne 200 -or !$owner.health.authenticated) { throw 'Check host version and health' }
        $attached = & ./scripts/Start-CoreDevelopmentServer.ps1 -CoreVersion 49.5.0 -Mode Attach -Endpoint 'http://127.0.0.1:19159/'
        if ($attached.status -cne 'ATTACHED_HEALTHY' -or $attached.owned) { throw 'Check Attach' }
        $passive = & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $attached.receiptPath
        if ($passive.status -cne 'ATTACHED_NOT_STOPPED' -or $passive.owned -or !(Get-Process -Id $server.pid -ErrorAction Stop)) { throw 'Attach affected the owner' }
    } finally {
        if ($server -and $server.owned) {
            $stopped = & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 15
            if ($stopped.status -cne 'STOPPED' -or $stopped.forcedTermination) { throw 'Check server shutdown' }
        }
    }
    $record = Get-Content -LiteralPath $server.receiptPath -Raw | ConvertFrom-Json
    if (!$record.stopCleanup.allExited) { throw 'Owner cleanup incomplete' }
    $errors = @(Select-String -LiteralPath $record.stderr -Pattern '^[A-Za-z.]+(?:Error|Exception|Timeout):')
    [pscustomobject]@{run=$iteration; status=$record.status; exceptions=$errors.Count}
}
```

Read the private server logs for both attempts. Check that the authenticated rules catalog request reached HTTP 200 and note any disconnects. The readiness check finishes on JSON response headers. It does not read the entire catalog. The synthetic timing controls in `Test-CoreStartupControls.ps1` cover a 6.5-second initial response, a 15-second timeout with a bounded retry, the last milliseconds of a short budget and a response at the deadline.

[Automated checks](../plans/evidence/2026-12-23-p10cat495-native.json) and [P10-CAT495-V1](../plans/evidence/2026-12-23-p10cat495-visible.json) passed. Reproduction is optional.

## P10-CAT495-V1 — Start and close the packaged client

After both dedicated servers exit, start the Windows package in a fresh terminal.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p10cat495-client-executable.txt').Trim()
& ./scripts/Start-Client.ps1 -CoreMode Managed -CoreVersion 49.5.0 -Port 19159 -ClientExecutable $exe
```

1. Confirm that one game window opens. Choose standard game creation once. Wait for an HTTP 200 response and Player A’s choice of Tactical or Fixed missions. Verify both rosters are present.
2. Leave the choice unanswered. Refresh once. Confirm the same player, missions and setup step. Close with Alt+F4. The launcher must exit normally.
3. Inspect the corresponding private owner receipt in `.local/development/core-host`. Check `STOPPED`, `stopCleanup.allExited`, no forced termination and the correct Core revision. Record server exceptions, if any. Check that the package, project configuration and parent environment are unchanged. Keep the receipt, session identifiers and images private.

Codex runs one game for up to ten minutes. No owner retest is required.
