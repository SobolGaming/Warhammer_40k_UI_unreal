## Reduce the cost of client JSON validation

**P10-JSON, Windows x64, UE 5.8.3.** Based on [the 49.6.0 player branch](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/272) and [the offline timing investigation](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/283). Use `codex/faster-bound-json`. Improve the client work performed every time it checks a projection or compares an offer. Preserve every Core request and validation step. Keep direct command and creation payloads on the existing serializer. No change to profile selection, hashes, schema, UI controls or supported actions.

### Implementation

- [ ] Reduce temporary allocations during condensed JSON writing for internal bindings. Keep UE string escaping, original numeric tokens, case-sensitive key order and array order. Do not reuse computed results between reads.
- [ ] Compare exact output against the previous path, including empty and nested values, keys and strings with escapes, preserved numeric spelling, ordinary numbers, reordered objects and mixed arrays. Preserve the distinction between projection and offer digests.

### Verification

- [ ] Run a separate equivalence check on real synthetic deliveries. Compare the isolated `Warhammer.LiveCore.Unit.Attached495.DraughtCommand` case in three alternating baseline/candidate pairs. Record test and process durations, ranges and any failures. Keep only a reproducible improvement. Require independent CODE and requirements review.
- [ ] Full slot 12 after P10-C496 for a shared validation change. No variants deferred. Next scheduled full slot 15. Check actual parent before integration. Run all histories and launcher controls, Unit and Camera, Slate controls, E01 JSON preservation, packaged Resources, 49.6.0 Managed and Attach, 49.5.0 and 49.4.0 Managed and default Managed. Check delayed setup on 49.4.0 and both transport controls. Use fresh hosts and both player histories. Run all selectors below.

Core 49.5.0 under `Warhammer.LiveCore.Setup.` requires `PairReturnHoldDeepFirst495`, `FixedMovementScoutFirst495`, `PairReturnHoldScoutFirst495`, `TacticalDrawADeepFirst495`, `AttachedCommanderWreathedSecondCommand495`, `AttachedShadowLordSecondCommand495` and `AttachedShadowLordUseShooter495`. Core 49.6.0 under `Warhammer.LiveCore.Integration.` requires `RealSessionAction`, `ReopenSessionAction` and `LocalPlayerHandoffAction`. Follow [the player guide](../development/p10-core496-client.md) for runtime preparation and the same test commands, selecting this branch's integrated source and fresh output paths.

### Graphical checks

Codex runs both checks after the screen is released. Both block merge. No owner retest is required. Native Linux remains untested. Use Windows x64, PowerShell 7, a clean integrated `codex/faster-bound-json` checkout and the prepared 49.6.0 runtime. Finish the native checks first. Build and verify this candidate's complete package as in [Prepare and compile](../development/p10-core496-client.md#prepare-and-compile), substituting this branch and its commit for the old candidate. Use the [fixed installation](../plans/unreal-migration-plan.md#windows-playtest-slot) for all launches. Do not permit public network access. In the client repository run the following before each test.

```powershell
$ErrorActionPreference = 'Stop'
$head = (git rev-parse HEAD).Trim()
if ((git branch --show-current) -cne 'codex/faster-bound-json' -or (git status --porcelain)) { throw 'Check candidate.' }
$publisher = 'C:\SWDev\warhammer\.local\manual-client\tools\Publish-CurrentClient.ps1'
$receipt = (Resolve-Path -LiteralPath '.local/development/jsoncost-outside-copy.json').Path
$verified = & $publisher -CopyReceipt $receipt -SourceHead $head -VerifyOnly
$exe = $verified.clientExecutable
if ($exe -ine 'C:\SWDev\warhammer\.local\manual-client\current\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe') { throw 'Check fixed installation.' }
```

- [ ] **P10-JSON-V1** Run `./scripts/Start-Client.ps1 -CoreMode Managed -CoreVersion 49.6.0 -Port 19159 -ClientExecutable $exe`. Create one game. Choose a Fixed pair with A Grievous Blow as A, refresh, hand off through the privacy screen and choose Tactical as B. Refresh B and return to A. Confirm HTTP 200 for both choices, no private A choice on B's screen, intact rosters and a read-only stop before reserves. Close with Alt+F4. Confirm owned shutdown.
- [ ] **P10-JSON-V2** Start the [separate server](../development/p10-core496-client.md#separate-server) on loopback port 19159 in another terminal. Run `./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.6.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe`. Create once, hand off to B and check waiting with no choices. Return to A, refresh and choose Tactical. Hand off to B and choose Fixed Assassination with Bring It Down. Verify both acceptances, privacy, refresh and the same stop as V1. Close with Alt+F4. Confirm host survival and stop the separate server.

For each game limit the single window to ten minutes. Observe each expected state before acting. Never repeat an uncertain command. Record candidate, package identity, Core identity, UTC, actions, HTTP results, private capture locations and clean shutdown.
