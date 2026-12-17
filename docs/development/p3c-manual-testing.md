# P3c model inspection verification

The [canonical checklist](../plans/unreal-migration-plan.md) owns status. The coordinator uses the Windows x64 Development Game and Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Use only disposable sessions. Keep the whole Windows copy together. Start each block from PowerShell 7. Run one game window at a time, up to ten minutes each, after build, native and independent source checks.

The coordinator completed [native verification and source reviews](../plans/evidence/2026-12-17-p3c-native.json) and [both graphical checks](../plans/evidence/2026-12-17-p3c-visible.json) on 2026-12-17 UTC. No owner retest is required. The following instructions reproduce those checks.

## Prepared workstation copy

No build is needed here. The verified copy from `855b2ba72c01ebd6066decc2bc4779065c5a740b` has 50 files (976,740,017 bytes). Its executable SHA-256 is `ae863bb3d5988f54c9b5e6479db5d651ef53a07ce8c5ec940e326f33c14498a9`. Use the following Managed command from a fresh PowerShell 7 shell. The Attach recipe below uses the same executable via the saved path.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Managed -CoreVersion '49.3.0' -Port 19158 -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3c\855b2ba\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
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
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p3c-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p3c-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskUnitResult.succeeded -ne 35 -or $taskUnitResult.tests.Count -ne 35 -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected 35 successful Unit and Camera tests for this exact P3c source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

## P3C-V1 — Undeployed setup

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$taskExe = (Get-Content -LiteralPath './.local/p3c-client-executable.txt' -Raw).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Managed -CoreVersion 49.3.0 -Port 19158 -ClientExecutable $taskExe
```

1. Create a session. Confirm the supplied models are explicitly unplaced. No model token or selected identity should appear.
2. Click an objective and blank board, then zoom. Click the read-only panel, scroll and press F. The panel must keep keyboard ownership and the board must stay still during panel input. No action should be accepted.
3. Refresh. Hand off, verify the previous details and board disappear before Ready, then check B’s view. Close normally and check the owned Core stopped.

## P3C-V2 — Placed models

Use a dedicated fresh local Core. In terminal 1 run the following command. Leave it running through the client exit and final health check.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./.local/core-source-49.3.0/scripts/run_phase18m_reference_server.py --host 127.0.0.1 --port 19159
```

To repeat the three automated Attach workflows before preparing the position, use terminal 2 with the dedicated host running.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$taskExe = (Get-Content -LiteralPath './.local/p3c-client-executable.txt' -Raw).Trim()
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Attach -CoreVersion '49.3.0' -Endpoint 'http://127.0.0.1:19159/'
```

In terminal 2, use the development credentials supplied by the repository launcher. Check that the Attach status is `ATTACHED_HEALTHY` and that terminal 1 started the verified 49.3.0 server. Catalog health alone cannot establish its build. The helper creates a new session and submits the opening choices and first deployment via Core’s public HTTP API. It must never operate on a pre-existing game. This block copies the temporary ID to the clipboard, replacing its previous contents. Keep the ID private. After the game closes, the helper performs read-only checks of both viewer revisions and projection hashes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskExe = (Get-Content -LiteralPath './.local/p3c-client-executable.txt' -Raw).Trim()
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p3c_session.py
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed. Preserve the diagnostic.' }
$session = Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json
Set-Clipboard -Value $session.session_id
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p3c_session.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Viewer verification failed.' }
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
```

1. Paste the prepared ID and select Open existing session. Check for five placed models and nine unplaced models. Note the viewer revision and accepted count before clicking.
2. Left-click one blue model, then another. Only the last token should be highlighted. Match the displayed scout model ID, player-b owner and position to the prepared placement. The five bases are at (3, 3), (3, 4.8), (3, 6.6), (4.8, 3) and (4.8, 4.8) inches at Z zero. Drag across the board with the left button and confirm selection stays put. Click and scroll the panel without changing selection or camera.
3. Scroll back to the controls. Click the already selected token to restore board focus. Zoom out a little so the models stay in view. Confirm the view changes, clear with an empty click and pick again using the new view. Verify the same revision and zero accepted actions. Refresh to clear the selection, select again and hand off. Check that the board and private inspection disappear before Ready. The next viewer must start without a selection.
4. Close normally, confirm that both player revisions and projection hashes are unchanged, check the server remains healthy and stop terminal 1 with Ctrl+C. Preserve private evidence. These tests cover inspection only. Native Linux, clean machines and held-button OS switching remain deferred.
