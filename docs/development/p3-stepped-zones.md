# Stepped deployment zones on Core 49.4

Use Windows x64, UE 5.8.3, PowerShell 7 and the [two prepared Core installations](../development/p10-core494-runtime.md). Keep all session receipts, captures and logs private. Use one local server at a time on free port 19159. Use fresh disposable games. Never retry an uncertain command.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,010,009,350 bytes. The executable SHA-256 is `93647e6af6d291832006e1b8e776a0be135486d2d21a4155179e97ce8d95b1ad`. After the dedicated game setup below in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3stepped\ed1ee30\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

Check both packaged templates against the installed Core from the Unreal repository root. The checked-in templates are sufficient for normal play.

```powershell
& ./.local/core-49.4.0/Scripts/python.exe -I -B ./tests/migration/build_warlord_preset494.py --check
if ($LASTEXITCODE) { throw 'Check Warlord template' }
& ./.local/core-49.4.0/Scripts/python.exe -I -B -m unittest discover -s tests/migration -p 'test_build_warlord_preset494.py'
if ($LASTEXITCODE) { throw 'Check template tests' }
```

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p3stepped-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p3stepped-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p3stepped-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -ne 362 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P3-ZONE2 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [offline controls](../development/p10-core494-runtime.md#automated-controls-and-host-checks) against this candidate. Run the Attach automation using [a separate Core 49.4.0 server](../development/p10-core494-client.md#separate-server) in terminal 1. In terminal 2 run the following, then stop that server via its owner.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p3stepped-client-executable.txt').Trim()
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

In a new terminal 2 launch the complete copy once. Leave this shell open.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -LiteralPath ./.local/p3stepped-client-executable.txt -Raw).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

[Automated checks](../plans/evidence/2026-12-22-p3stepped-native.json) and [P3-ZONE2-V1 and V2](../plans/evidence/2026-12-22-p3stepped-visible.json) passed. Reproduction is optional.

## P3-ZONE2-V1 — Trace the steps

1. In the startup Session menu, scroll below **Open as B** and choose **Two Warlords**. Check the 49.4.0 server address, Player A, Fulgrim and 315 points per player. A has Coterie of the Conceited. B has Court of the Phoenician and Spectacle of Slaughter. Verify Layout B is selected. Select C and check the preview changes. Cancel. Verify the ordinary Create and Open controls return with no game created.
2. Open **Two Warlords** again. Verify Layout B is restored. Select C, then choose **Confirm and create** once. Before submitting a choice, read the session ID under Session and keep it private. In a third PowerShell 7 terminal run the following and enter that ID at the hidden prompt. The reader records initial player views and cannot submit a choice. Leave this terminal open.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = Join-Path (Get-Location).Path ('.local/p2fields494-' + [guid]::NewGuid().ToString('N') + '.json')
& ./.local/core-49.4.0/Scripts/python.exe -I -B ./tests/migration/prepare_p2_fields494.py --prepare $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Initial check failed.' }
```

3. In the wide layout open **Session**. Note the revision and zero accepted commands. Check the grid and zones are off. Click **Show zones**. Follow the cyan boundary for A and the orange boundary for B. Each must have one inside corner and no line across its missing corner. Check the central objective still responds to hover.
4. Enable the 5-inch grid. The 44 × 60 inch board has two steps at Y 30. Below Y 30, A’s zone reaches X 8 from the west and B’s starts at X 30 from the east. Above Y 30, the limits are X 14 and X 36. Compare both returns against the grid, allowing for obscuration by raised terrain. Hide zones and check only the grid remains. Restore the zones and resize to the compact layout. Check the same outlines. Refresh. Both aids should disappear with the same revision and zero accepted commands. Enable zones again.

## P3-ZONE2-V2 — Switch players

1. Choose **Fixed** with Assassination and Bring It Down as A. Check zones clear after the command. Show them again before handoff. Verify the next player starts with the aids off. At each change of player use **Hand off**, check the board and private details disappear and choose **Ready** for that player. Choose the same missions as B. Check HTTP 200 on each decision. Stop on any uncertain submission.
2. As A complete reserve declarations without assigning a unit. Repeat as B. Check the battlefield shown by Core is Layout C, with Central Objective 1 at approximately (26.09, 32.69) inches. Check both players have 0 CP and 0 VP and both models are unplaced.
3. Verify B is offered deployment of Fulgrim. Leave the unit unselected. Toggle the zones as B and check the same geometry and ownership. Hand off to A and check that A waits. Hand back to B, check that the same choice is available and close normally.
4. Verify the four decisions for both players in terminal 3. Stop the server with Enter in terminal 1.

```powershell
& ./.local/core-49.4.0/Scripts/python.exe -I -B ./tests/migration/prepare_p2_fields494.py --verify $receiptPath
if ($LASTEXITCODE) { throw 'Check both Warlord histories' }
```

Codex runs both checks in one window for up to ten minutes. Both block merge. Record UTC, Windows build, Core, source, executable hash, tester, visible results and private captures. No owner retest is required.

## Automated live checks

Start another fresh server in terminal 1. In a fresh terminal 2 run the following. Unreal creates the game and checks the Layout B outlines while completing nine decisions through deployment and sequencing. Stop the server from terminal 1.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$report = Join-Path (Get-Location).Path ('.local/p3stepped-report-' + [guid]::NewGuid().ToString('N'))
try {
    $env:WH_LIVE_CORE_TEST_URL = 'http://127.0.0.1:19159'
    & 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$report" '-WarhammerCoreVersion=49.4.0' '-ExecCmds=Automation RunTests Warhammer.LiveCore.Setup.Warlord494' '-TestExit=Automation Test Queue Empty'
    if ($LASTEXITCODE -ne 0) { throw 'Two Warlords test process failed.' }
    $result = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne 'Warhammer.LiveCore.Setup.Warlord494' -or $result.tests[0].state -cne 'Success') { throw 'Check the Two Warlords report.' }
 } finally { $env:WH_LIVE_CORE_TEST_URL = $null }
```

For the additional Layout C regression use fresh terminals and a new server. Repeat the block above with both instances of `Warhammer.LiveCore.Setup.Warlord494` replaced by `Warhammer.LiveCore.Setup.Fields494`. This checks the six segments per player through four decisions, ending before B selects a deployment unit. Stop the server from terminal 1.
