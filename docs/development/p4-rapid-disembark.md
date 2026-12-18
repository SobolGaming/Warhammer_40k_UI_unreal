# P4-DS2 verification

Use the head of `codex/p4-rapid-disembark` with the exact Core 49.3.0 development server. The [canonical plan](../plans/unreal-migration-plan.md) owns the checklist. This disposable roster uses the development server’s non-strict profile and an explicit manifest for a single passenger. It is a test case only. Strict army legality and custom roster creation are outside this check.

## Verified Windows copy

The tested Windows x64 Development Game at `0100a85` has 50 files (978,898,609 bytes). The nested executable SHA-256 is `613753f3f8edd5e9bc482d8ca5beb1a492b8dde18001b007b05914ea2efee632`. No rebuild is needed here. Start the server and prepare a fresh session using the two-terminal setup below. The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4rp\0100a85\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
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
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p4rp-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p4rp-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -ne 72 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P4-DS2 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

## Dedicated game

In PowerShell 7 terminal 1 start one disposable reference host. Leave it running until the verification below finishes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./.local/core-source-49.3.0/scripts/run_phase18m_reference_server.py --host 127.0.0.1 --port 19159
```

In terminal 2 use the following block once. It launches the game using the saved executable path. The test helper `prepare_p4_disembark.py` creates a fresh disposable game through authenticated public commands. A keeps one three-model Deep Strike unit in reserve and deploys a transport with one passenger aboard. B deploys five infantry. B completes redeployment and prebattle choices. In the first Movement phase A makes a Normal Move with the transport from (7,57) to (5,57), then selects the passenger and Disembark. Core offers only Rapid Disembark. Keep the printed session ID private.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_disembark.py --rapid
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$taskExe = (Get-Content -LiteralPath './.local/p4rp-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
```

[Automated checks](../plans/evidence/2026-12-18-p4rp-native.json) and [P4RP-V1 and V2](../plans/evidence/2026-12-18-p4rp-visible.json) passed. Reproduction is optional.

## P4RP-V1 — Draft without moving

1. Paste the printed ID into **Session ID** and click **Open existing session** as A. Check Movement, six placed models, four unplaced models, a single empty Rapid Disembark row and no path controls. Click the large carrier near the lower right of the framed board. Check X 5, Y 57, facing zero. Scroll inside the left panel as needed.
2. Select **Pick X/Y**, then click empty board space. Check that X and Y fill and facing stays empty. Cancel the draft. Verify that all fields clear and no new token appears.

## P4RP-V2 — Place and hand off

1. Type **8.5** for X, **57** for Y and **0** for facing. Select **Review draft**. Verify a pink marker beside the carrier and six unchanged tokens. Edit and check the marker disappears and all three fields remain. Review again.
2. Choose **Confirm Rapid Disembark** once. Wait for HTTP 200. Verify seven placed, three unplaced and only the remaining Deep Strike unit offered for selection. Inspect the passenger’s identity, position and facing. Hand off, check the privacy curtain, select Ready as B and inspect the same passenger. Check the absence of A’s controls. Stop before another choice. Preserve unresolved commands without replaying them.
3. Close with Alt+F4. In terminal 2 verify host survival, both player views and the nine other unchanged models. Stop terminal 1 with Ctrl+C after verification. Save results privately.

```powershell
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_disembark.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Disembark verification failed.' }
```

## Automated live checks

Run the offline controls for the disposable game verifier from the checkout root.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
python -I -B -m unittest discover -s tests/migration -p test_prepare_p4_disembark.py
if ($LASTEXITCODE -ne 0) { throw 'Disembark verifier controls failed.' }
```

Use the same terminal 1 setup and a new terminal 2 session. The native test submits (15,57) and expects a recorded HTTP 422 with disembark_distance. It checks stale controls, explicit passenger and action reselection, a fresh request and placement at (8.5,57). Verify both player views against the pre-action inventory.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_disembark.py --rapid
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
$report = Join-Path (Get-Location).Path ('.local/disembark-' + [guid]::NewGuid().ToString('N'))
try {
    $env:WH_P4RP_DISPOSABLE_SESSION = (Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
    & 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$report" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Placement.RapidDisembarkSession' '-TestExit=Automation Test Queue Empty'
    if ($LASTEXITCODE -ne 0) { throw 'Rapid Disembark test process failed.' }
    $result = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne 'Warhammer.LiveCore.Placement.RapidDisembarkSession' -or $result.tests[0].state -cne 'Success') { throw 'Check the Rapid Disembark report.' }
} finally { $env:WH_P4RP_DISPOSABLE_SESSION = $null }
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_disembark.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Check both player views.' }
```

Stop terminal 1 with Ctrl+C after testing. For graphical verification start again at **Dedicated game** with a fresh server and receipt.
