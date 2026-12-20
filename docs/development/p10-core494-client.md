# Select the Core version for player sessions

Use the [separate host procedure](../development/p10-core494-runtime.md) to prepare both Windows runtimes. Use a fresh PowerShell 7 shell, a free loopback port and the complete copied Windows Development package built from this milestone. No session, credential, seed or raw response belongs in source control.

For opt-in play use `-CoreVersion 49.4.0` in PowerShell or `--core-version 49.4.0` with the [Python launcher](../development/core-startup.md). The launchers send `-WarhammerCoreVersion=49.4.0` to the game. The native game accepts 49.3.0 or 49.4.0. Omission selects 49.3.0. Use older proof packages only with their matching runtime. Delayed spectator remains 49.3.0 Attach only. Keep 49.4.0 target-binding windows read-only until their adapter is verified.

Use a server you have identified independently. Catalog access alone cannot establish the running build. A mismatched Attach endpoint can receive a create request before its first versioned response. If creation is uncertain, do not retry or switch builds. Preserve the diagnostic privately. Keep 49.3.0 and 49.4.0 sessions separate.

## Verified Windows copy

Follow the V1–V3 instructions below. For the prepared package on this machine, replace each client launch block with the corresponding absolute command below. Run each launch once. Start the separate server before V2.

**V1** Managed 49.4.0

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Managed -CoreVersion 49.4.0 -Port 19159 -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\client494\61246ab\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

**V2** Attach 49.4.0 with the separate server already running

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\client494\61246ab\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

**V3** Managed default

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Managed -Port 19159 -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\client494\61246ab\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Build and test

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/client494-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('client494-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/client494-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -ne 207 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P10-C494 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [offline controls](../development/p10-core494-runtime.md#automated-controls-and-host-checks) on the new source. Check the Python launcher's behavior on Windows with test doubles. Native Linux execution remains deferred. For packaged Attach automation, use the separate server below and run the following in a fresh second terminal before the graphical checks. Stop the host after the automated test. Repeat the server setup for V2.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/client494-client-executable.txt').Trim()
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $exe -Mode Core -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
```

## Separate server

Use a dedicated PowerShell 7 terminal. Leave it open at the prompt during the client run. Press Enter only after the client has exited. Expect authenticated Attach health, then a normal stop of the owned process. Close the shell to discard development credentials.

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

## P10-C494-V1 — Managed 49.4.0

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/client494-client-executable.txt').Trim()
& ./scripts/Start-Client.ps1 -CoreMode Managed -CoreVersion 49.4.0 -Port 19159 -ClientExecutable $exe
```

1. Click Create a game once. Verify Player A sees secondary mission choices, a public roster with both armies and unplaced models.
2. Return to Action and choose the first fixed pair once. Wait for HTTP 200 and one acceptance. Refresh once. Check A now waits and the selection is preserved.
3. Hand off. Check that no session details or board remain before Ready. Enter B and inspect the secondary mission options. Do not choose. Close the game normally. Verify the owned 49.4.0 service stopped.

## P10-C494-V2 — Attach 49.4.0

Start the separate server above. In a fresh second terminal run the following.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/client494-client-executable.txt').Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

1. Create once, note A’s first decision and revision and hand off before choosing. Verify the private screen and enter B. Confirm B waits without submission controls.
2. Hand back through the privacy screen, refresh as A and check the same choices and A’s original revision. Close and verify host survival, then stop it via the first terminal.

## P10-C494-V3 — Default 49.3.0

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/client494-client-executable.txt').Trim()
& ./scripts/Start-Client.ps1 -CoreMode Managed -Port 19159 -ClientExecutable $exe
```

Create once and refresh. Confirm the first player, four secondary mission choices, HTTP 200 and zero accepted choices. Do not select one. Close normally and verify the 49.3.0 owner receipt.

For all three checks, Codex records the UTC date, candidate, executable hash, Core identity, visible state and shutdown outcome with a private capture index. Use one game at a time for up to ten minutes per check. Stop on an unknown command without resubmitting it. These checks block merge. No owner retest is required.
