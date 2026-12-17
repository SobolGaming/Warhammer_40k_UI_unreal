# P3b verification on Core 49.3.0

Use the [canonical plan](../plans/unreal-migration-plan.md) for status. The coordinator runs the functional checks on native Windows x64 with the standalone Development Game. Only future visual design choices need owner review. Use Core main `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` and a disposable local session. Keep the entire copied Windows folder together. Use one game window at a time for at most ten minutes per launch.

## Prepared workstation command

For the verified local copy from `caef2931a7bfebb47dd52fef8f932a8c4d8fd3fb`, run this command in a fresh PowerShell 7 shell. No build is needed on this workstation. The complete copy contains 50 files (976,482,993.0 bytes), and the executable SHA256 is `999158e1bcdb91b0999cb149b9c4fb854005a4d39d670cfebd11026291a6ef50`.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Managed -CoreVersion '49.3.0' -Port 19158 -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3b\caef293\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

Prerequisites: native Windows x64, PowerShell 7, Git, `uv`, native Python 3.14, UE 5.8.3 with the existing C++ toolchain. The reference Core Git repository must contain the selected commit; fetching is safe, checking out/resetting that sibling is not part of these instructions. Keep existing 46/44.5/44.3 environments and packages intact.

On a fresh checkout only, create the separate 49.3 source/runtime. This command refuses existing destinations; if one exists inspect its provenance and prior result instead of deleting or overwriting it:

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$taskNativePython = 'C:\Users\Rabid\AppData\Roaming\uv\python\cpython-3.14.5-windows-x86_64-none\python.exe'
& ./scripts/Prepare-CoreDevelopmentRuntime.ps1 -CoreVersion '49.3.0' -PythonExecutable $taskNativePython
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. Do not copy just the executable or use a source-relative binaries path:

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p3b-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p3b-client-executable.txt' -Value $taskExe -Encoding utf8
Get-FileHash -LiteralPath $taskExe -Algorithm SHA256
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Resources
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -CoreVersion '49.3.0' -Port 19158
```

Keep failures and package logs. The two tests above are non-visible and do not satisfy P3B-V1/V2. Independent SOURCE results are also required before visible acceptance.

Run the required non-visible Unit gate against the just-built Editor module. This block defines its own report path and checks the structured result; preserve any failure. The coordinator uses a bounded owned-process runner for the same command. If this reproduction command does not exit within three minutes, stop this owned command and retain its logs rather than reporting a pass.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUnitReport = Join-Path (Get-Location).Path ('.local/unit-reproduction-' + [guid]::NewGuid().ToString('N'))
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$taskUnitReport" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Unit' '-TestExit=Automation Test Queue Empty'
if ($LASTEXITCODE -ne 0) { throw 'Native Unit process failed; preserve its report/logs.' }
$taskUnitResult = Get-Content -LiteralPath (Join-Path $taskUnitReport 'index.json') -Raw | ConvertFrom-Json
if ($taskUnitResult.succeeded -ne 28 -or $taskUnitResult.tests.Count -ne 28 -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected 28 successful Unit tests for this exact P3b source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A Unit test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

## P3B-V1 — Managed creation, choice and handoff

From a fresh shell after preparation/build/copy:

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$taskExe = (Get-Content -LiteralPath './.local/p3b-client-executable.txt' -Raw).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Managed -CoreVersion '49.3.0' -Port 19158 -ClientExecutable $taskExe
```

1. Connect/create; inspect supplied public army/player/faction/detachment/unit selections, Warlord and Enhancement bearers, and attachment/cargo disclosure. IDs are source identities, not invented names or current formation. Distinguish unavailable, empty and undisclosed notices where actually emitted; native tests cover states the live example does not emit.
2. Zoom the board, then click the read-only roster text to give the panel focus. Scroll through the roster and back to the action controls; panel wheel/F must not move the board. Check wrapping/readability and normal Maximize/Restore if supported.
3. Make one offered setup choice and Refresh. Inspect current source-backed roster/result; no roster editing or new action exists.
4. Hand off; outgoing roster/board/options/ID must be absent before Ready. Enter player-b and inspect current permitted disclosure; make their offered choice, Refresh and hand back through the empty screen.
5. Close normally within ten minutes. Managed must stop only its owned host. Record actual observations separately from native request-count assertions.

## P3B-V2 — Attach, failed handoff and reopen

Terminal 1: keep the existing selected development server alive through both clients, then stop it normally with Ctrl+C after terminal 2's final health check.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./.local/core-source-49.3.0/scripts/run_phase18m_reference_server.py --host 127.0.0.1 --port 19159
```

Terminal 2 can run the three automated Attach workflows first. Use a fresh PowerShell 7 shell with ordinary development credentials. Confirm a PASS and an attached healthy server before proceeding. The host must match the verified installation above. Catalog health alone cannot identify a build, and creating a session can mutate a mismatched server before Unreal rejects its response.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$taskExe = (Get-Content -LiteralPath './.local/p3b-client-executable.txt' -Raw).Trim()
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Attach -CoreVersion '49.3.0' -Endpoint 'http://127.0.0.1:19159/'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion '49.3.0' -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
```

For the two graphical clients, run the next block in terminal 2. The second client opens after the first closes and the first health check completes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$taskExe = (Get-Content -LiteralPath './.local/p3b-client-executable.txt' -Raw).Trim()
$taskSavedPlayerB = [Environment]::GetEnvironmentVariable('WH_CORE_PLAYER_B_TOKEN', 'Process')
try {
    $env:WH_CORE_PLAYER_B_TOKEN = 'diagnostic-invalid-player-b'
    & ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion '49.3.0' -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
} finally {
    [Environment]::SetEnvironmentVariable('WH_CORE_PLAYER_B_TOKEN', $taskSavedPlayerB, 'Process')
}
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion '49.3.0' -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion '49.3.0' -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion '49.3.0' -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
```

1. First client: create/choose as player-a, inspect roster and copy the session ID privately. Hand off/Ready must show actual HTTP 401 and no outgoing roster/board/private details. Close normally; the host survives.
2. Ordinary client: paste that ID and Open. Confirm same current player-a public roster/local count 0; retain the known choice without submitting another command. Hand off/Ready successfully to player-b and inspect their permitted roster. Close normally, then confirm both authenticated health checks passed and stop terminal 1's host.

Keep each launch under ten minutes. For both criteria record tester/UTC, exact source/package executable SHA256/Core SHA/build/resources, actions/results and private screenshot/log locations. Never publish real session IDs, credentials or generated seeds. Keep failed/blocked/not-run boxes unchecked. Native Linux, clean-machine and actual held-button/OS-switch/teardown remain deferred; these tests do not establish full gameplay or visual-style acceptance of a future first-class interface.
