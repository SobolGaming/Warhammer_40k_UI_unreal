# Verify Tactical choices and results on Core 49.6.0

Use the [current acceptance criteria](../plans/unreal-migration-plan.md#p2-outcome--paid-and-free-tactical-choices). The following replaces the earlier decline-only instructions. Use a clean checkout at the reviewed runtime commit, PowerShell 7, UE 5.8.3 on Windows x64, Python 3.12 for offline histories and 3.14 for the prepared Core hosts. The [setup guide](p10-core496-client.md#one-time-opt-in-preparation) covers Core 49.6.0. Keep the default 49.4.0 and previous 49.5.0 hosts separate. Use [current history commands](history-discovery.md#commands). Run early commands only on the clean candidate.

**Full slot 42 on parent 2fae0b82bacf55549e4aebccb4229bb2a37aeda1.** Verify recovery and both viewers. Next scheduled full run remains 45.

Required on this candidate under `Warhammer.LiveCore.Setup.` for Core 49.5.0 (7) — `PairReturnHoldDeepFirst495`, `FixedMovementScoutFirst495`, `PairReturnHoldScoutFirst495`, `TacticalDrawADeepFirst495`, `AttachedCommanderWreathedSecondCommand495`, `AttachedShadowLordSecondCommand495`, `AttachedShadowLordUseShooter495`. Also run `Warhammer.LiveCore.Integration.` on 49.6.0 — `RealSessionAction`, `ReopenSessionAction`, `LocalPlayerHandoffAction`. No scheduled cases deferred. For all seven gameplay controls use the [49.5.0 Editor commands](../development/p5-attached-second-command-495.md#dedicated-setup-tests) on this PR’s integrated source and Editor. Use only that guide’s dedicated tests section. Keep this milestone’s own package, host and visible instructions.

Use separate games for the three [setup tests](p2-selection-496.md#live-test-selection). The Reopen test should select free answers by their issued ID, checking each real response through the next prompt. It must not depend on option index, a particular hand, or a prescribed successor.

## Build and verify

Use the [complete Editor build, packaging, copy and validation commands](p2-selection-496.md#prepare-and-compile) with both occurrences of `$expectedSource` set to the reviewed source for this PR. Use a unique label. Save the receipt path. Do not reuse the older copy or execute the archive. Run only from the verified current installation. For Attach use the [separate loopback server](p2-selection-496.md#separate-server) with this build. Keep the Public blocks enabled.

From a fresh PowerShell in the project directory with the newly built receipt available, run this block once per game. Set the mode to Attach for the second run.

```powershell
$ErrorActionPreference = 'Stop'
$mode = 'Managed'
$build = (git rev-parse --verify HEAD).Trim()
if ($LASTEXITCODE -or (git status --porcelain)) { throw 'Check reviewed runtime checkout' }
$copyReceipt = Read-Host 'Full path of the new copy receipt'
$exe = & ../.local/manual-client/tools/Resolve-PlaytestClient.ps1 -CopyReceipt $copyReceipt -SourceHead $build
if ($exe -ine 'C:\SWDev\warhammer\.local\manual-client\current\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe') { throw 'Check fixed installation' }
Get-FileHash -LiteralPath $exe -Algorithm SHA256 | Format-List
if ($mode -ceq 'Managed') {
    ./scripts/Start-Client.ps1 -CoreMode Managed -CoreVersion 49.6.0 -Port 19159 -ClientExecutable $exe
} elseif ($mode -ceq 'Attach') {
    ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.6.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
} else { throw 'Check mode' }
```

Use the [Scout position table](p2-selection-496.md#scout-positions) for both players. Follow the [two graphical checks](../plans/unreal-migration-plan.md#p2-outcome--paid-and-free-tactical-choices). Check the no-Scout warning on both pre-battle passes. Save a full opening board from each game for the [automated terrain outline check](p3-terrain-496.md#automated-footprint-check). Close each game normally before the next test.
