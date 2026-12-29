# Routed input on the disconnected session form

This is the [rendered pilot](../plans/unreal-migration-plan.md#rendered-session-form-pilot) from the [test update](../plans/test-update.md#automation-driver-for-routed-input). Use the project's Development Editor on Windows x64. Keep any game and other Editors closed. The agent needs an unlocked display with no competing input. Do not start Core. Use no launch URL, Core credentials or automatic session setup. Do not run these checks during a display hold. This is an Editor game process. The [fixed slot](../plans/unreal-migration-plan.md#windows-playtest-slot) still applies to every packaged launch.

## Prepare and run

Use PowerShell 7 from a clean working tree of the candidate. Build using UE 5.8.3 and the [installed Windows toolchain](p5-attached-defender-495.md#prepare-and-compile). Allow one process at a time, each bounded to ten minutes. Stop on unexpected failure.

```powershell
$ErrorActionPreference = 'Stop'
$engine = 'C:\Program Files\Epic Games\UE_5.8\Engine'
$project = (Resolve-Path 'WarhammerClient.uproject').Path
& "$engine\Build\BatchFiles\Build.bat" WarhammerClientEditor Win64 Development "-Project=$project" -WaitMutex -NoUBA -MaxParallelActions=2
if ($LASTEXITCODE) { throw 'Build failed' }
./scripts/Test-SessionFormDriver.ps1
./scripts/Test-SessionFormDriver.ps1 -InjectFailure
./scripts/Test-SessionFormDriver.ps1
```

The supervisor and test are implementation deliverables. Use the completed candidate for these commands. Check the actual field focus, harmless local edit, ability to identify the Create button, an obstruction over the field, replacement of the field and unusable stale references. Never dispatch Create. No live handoff or player data is in scope. On the middle run expect a specific deliberate error and positive cleanup evidence. Unexpected failures and timeouts fail the gate. Inspect the private logs, report and returned input state after each run. Do not count the injected error as a passing automation case.

## Verification

- [ ] FORM-V1 normal input, restored state, no requests.
- [ ] FORM-V2 intentional failure, cleanup and fresh successful replay.
- [ ] Inspector feasibility and adoption decision.
- [ ] Build, focused regression, timing, implementation review and requirements review.
