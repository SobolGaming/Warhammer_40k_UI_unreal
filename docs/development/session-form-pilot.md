# Routed input on the disconnected session form

This is the [rendered pilot](../plans/unreal-migration-plan.md#rendered-session-form-pilot) from the [test update](../plans/test-update.md#automation-driver-for-routed-input). Use the project's Development Editor on Windows x64. Keep any game and other Editors closed. The agent needs an unlocked display with no competing input. Do not start Core. Use no launch URL, Core credentials or automatic session setup. Do not run these checks during a display hold. This is an Editor game process. The [fixed slot](../plans/unreal-migration-plan.md#windows-playtest-slot) still applies to every packaged launch.

## Prepare and run

Use PowerShell 7 from the root of a clean candidate checkout. On Windows x64, install Git and [UE 5.8.3 with the Windows toolchain](p5-attached-defender-495.md#prepare-and-compile) first. Allow one process at a time, each bounded to ten minutes. Stop on unexpected failure.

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

Check the actual field focus, harmless local edit, ability to identify the Create button, an obstruction over the field, replacement of the field and unusable stale references. Never dispatch Create. No live handoff or player data is in scope. On the middle run expect a specific deliberate error and positive cleanup evidence. Unexpected failures and timeouts fail the gate. Inspect the private logs, report and returned input state after each run. Do not count the injected error as a passing automation case.

## Verification

- [x] FORM-V1 normal input, restored state, no requests.
- [x] FORM-V2 intentional failure, cleanup and fresh successful replay.
- [x] Inspector feasibility and adoption decision.
- [x] Build, focused regression, timing, implementation review and requirements review.

## Windows results on 2026-12-29 UTC

Codex supervised the rendered checks with UE 5.8.3 on Windows x64. Candidate `7b36401b90fba5eceffa136d0a2f5e9d75521a50` used the Development Editor DLL with SHA-256 `660B82BC730F3CF641F01AD74C95870A958CEE907FB59924930E592A0118AEA3`. Build 4 succeeded at 05:26:00 UTC. The five `Warhammer.TestPilot.DefenderSlate495.` cases passed in 23.09 s including startup. All three `tests/migration/Test-OwnedBuildProcess.ps1` cases passed. The private build and regression results are under `.local/development/281/build-4/`.

Each Driver run selected exactly `Warhammer.Rendered.SessionForm.Driver`. The agent checked the process path and confirmed that no test window remained after each run. The test witnessed restored platform input, focus, cursor, button and capture state, original field, delegates and window dimensions. Completion required the automation queue to exit and the owned job to empty. No Create click or Core request occurred.

| Start UTC | Check | Process / test seconds | Report SHA-256 |
| --- | --- | ---: | --- |
| 05:26:33 | FORM-V1 passed | 21.498 / 0.251 | `56EB5FD1FD7E9E804DED133D695C48F98A9F8598DE5EB31322126C9810F7FDAA` |
| 05:27:03 | FORM-V2 expected test failure, cleanup verified | 21.362 / 0.349 | `5AC2B0DDD3C27CEF2C1E3FF513D48321E2DEA5BCB3102F9BC3932122BB63B132` |
| 05:27:36 | FORM-V1 fresh replay passed | 21.304 / 0.252 | `B20A857B1006DF86AFED7113DBDF389B98B4E3DC3A9994C77F51DE5A542F42F1` |

The private `.local/development/session-form-*/result.json` files bind each start time to its DLL, automation export in `report/index.json` and `editor.log`. Earlier attempts remain separate. A normal run on `e3ecfd0b` passed in 23.92 s and a firewall prompt appeared during the experiment. On `bbf470ec` the normal run passed in 21.45 s. The 21.33 s injection **failed verification**. UE exported a fourth informational event after the deliberate error. The updated checker requires that exact trailing cleanup message on failure, the three ordered input observations in both modes, and a clean queue exit. UE can return process code zero on test failure.

## Choosing the tool

Use Driver for changes to the disconnected form, hit testing, focus or widget replacement. It detected the obstruction, rejected the stale handle and routed text through the rebuilt field. A successful case took about a quarter second inside a 21-second process. Adding that launch to unrelated PRs would increase their cost. This experiment cannot replace live gameplay, packaged input, a privacy handoff or a visual design review.

Slate Inspector worked as a local diagnostic. The isolated Editor probe used the disconnected 49.4.0 preview, no Core host and no remote tool service. It opened a single standalone play window twice in succession. Each time it matched the game mode and window, observed only that subtree and compared cached content with a fresh source-qualified snapshot. It chose Two Warlords, Layout C, Layout B and Cancel. It checked each replacement for fresh button references and stopped observing before ending play. Ten observed states, eight clicks, four rebuilds, two observer removals and two window closures took 24.15 s at 05:28 UTC. Private evidence is under `.local/development/281/inspector-*/` with log SHA-256 `92F15E49864C6707EC5205B9E16986E544D6A6F799EFDA21C83824CB08E1C898`. New references alone do not prove an old reference cannot act. Keep Inspector optional and outside the project and packages.

Both experiments used the authorized fixed installation at `C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe`. This exception covers the two Editor experiments only. Keep packaged tests in the physical `current` installation. Leave firewall decisions to the desktop owner.

Separate fresh CODE and requirements reviews passed the frozen implementation and the supplied local evidence. The reviewers had no inherited chat, peer conclusions or author notes. They worked read-only without launching programs, requesting approvals or using memory. Their offline evidence establishes the in-process restoration checks and process exit. The coordinator checked the installed UE version, exact five regression identities and responsive desktop window enumeration with no remaining test window after each exit. There was no manual user retest. We declined to adopt Inspector as an acceptance test because the probe did not try dispatching an obsolete reference.
