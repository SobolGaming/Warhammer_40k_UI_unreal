# P4-DEP1 single-model deployment verification

The [canonical checklist](../plans/unreal-migration-plan.md) owns status. The coordinator uses the Windows x64 Development Game and Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Use only disposable sessions. Keep the whole Windows copy together. Start each block from PowerShell 7. Run one game window at a time, up to ten minutes each, after build, native and independent source checks.

The coordinator completed [native verification](../plans/evidence/2026-12-17-p4dep-native.json) and [both visible checks](../plans/evidence/2026-12-17-p4dep-visible.json) on 2026-12-17 UTC. No owner retest is required. To repeat the screen checks here, skip compilation and go to [Disposable deployment game](#disposable-deployment-game). Finish any Managed tests before launching a second test host.

## Prepared workstation copy

The verified package from `d2c656504ed01a91e7a2e56fe5730c21c5e3e816` contains 50 files (977,258,161 bytes). The nested executable SHA-256 is `0d11878da30f32063ca91a968c57f2e91e07ee355438e66556d9367c127342dd`. The following command runs the prepared copy without recompilation. Run terminal 1 and the **Visible run** session-preparation block below first. This absolute command can replace the Start-Client line there. Use a fresh disposable session on each attempt.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4dep\d2c6565\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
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
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p4dep-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p4dep-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -lt 35 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P4-DEP1 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

## Disposable deployment game

Use a dedicated fresh local Core. In terminal 1 run the following command. Leave it running through the client exit and final health check.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./.local/core-source-49.3.0/scripts/run_phase18m_reference_server.py --host 127.0.0.1 --port 19159
```

To repeat the three automated Attach workflows before preparing the position, use terminal 2 with the dedicated host running.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$taskExe = (Get-Content -LiteralPath './.local/p4dep-client-executable.txt' -Raw).Trim()
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Attach -CoreVersion '49.3.0' -Endpoint 'http://127.0.0.1:19159/'
```

### Optional automated reproduction

The native deployment test needs **its own fresh session** on that host. It performs the invalid submission, explicit reconciliation and corrected deployment. Use a fresh PowerShell 7 terminal for this test and leave terminal 1 running. The test uses the built Editor module. The automated run and the visible run must use different sessions.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p3c_session.py
if ($LASTEXITCODE -ne 0) { throw 'Session preparation failed.' }
$report = Join-Path (Get-Location).Path ('.local/deployment-' + [guid]::NewGuid().ToString('N'))
try {
    $env:WH_P4D_DISPOSABLE_SESSION = (Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
    & 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$report" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Deployment.RealSession' '-TestExit=Automation Test Queue Empty'
    if ($LASTEXITCODE -ne 0) { throw 'Deployment test process failed.' }
    $result = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne 'Warhammer.LiveCore.Deployment.RealSession') { throw 'Check the deployment test report.' }
} finally { $env:WH_P4D_DISPOSABLE_SESSION = $null }
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/verify_p4_deployment.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Viewer verification failed.' }
```

### Visible run

In terminal 2, use the development credentials supplied by the repository launcher. Check that the Attach status is `ATTACHED_HEALTHY` and that terminal 1 started the verified 49.3.0 server. Catalog health alone cannot establish its build. The helper creates a new session and submits the opening choices and first deployment via Core’s public HTTP API. It must never operate on a pre-existing game. This block copies the temporary ID to the clipboard, replacing its previous contents. Keep the ID private. After the game closes, the helper checks both final projections for the submitted placement using GET only.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskExe = (Get-Content -LiteralPath './.local/p4dep-client-executable.txt' -Raw).Trim()
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p3c_session.py
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed. Preserve the diagnostic.' }
$session = Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json
Set-Clipboard -Value $session.session_id
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/verify_p4_deployment.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Viewer verification failed.' }
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
```

## P4D-V1 — Draft and privacy

1. Paste the temporary ID in the session field and choose Open existing session as A. Expect five placed and nine unplaced models. Scroll the left panel to the offered choices and select **Submit now: Deploy army-alpha:strategic-reserve-unit**. This is an ordinary deployment choice despite the unit name.
2. Enter `bad` for X, 57 for Y and 0 for facing. Review must show a format error without sending anything. Replace X with 7 and review. Expect a distinct preview, the original counts and an unchanged revision. Click the preview. It must not act like a placed token. Select Edit pose. Check the marker disappears and the fields keep their values. Review again, then cancel. Check the marker and coordinates clear.
3. Review the same pose again. Hand off, check the empty curtain and select Ready. Verify B has no editor for A’s request. Hand back to A. Check the old pose and marker are gone. Continue in the same session.

## P4D-V2 — Reject, recover and place

1. Review X 20, Y 10 and facing 0. Confirm once. Check the actual HTTP 422 and proposal error, no extra accepted action and locked controls. Select Reconcile unknown command once. Expect the same player revision and draft after the repeated error and authenticated read. Never infer a zone diagnosis from a generic error.
2. Change X to 7 and Y to 57, keep facing 0, review and confirm once. Verify the sixth placed model, eight unplaced, one additional accepted action and no preview. Inspect the new token at (7,57,0) and refresh. The token must persist.
3. Close the game normally. Check the terminal 2 verifier passes and the service still reports ATTACHED_HEALTHY. Stop only terminal 1's dedicated host using Ctrl+C. Preserve private evidence, including failures. Do not upload IDs or raw captures.
