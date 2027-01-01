# Offer a second Shuffle beside a passive mission on Core 49.6.0

Use [the canonical plan](../plans/unreal-migration-plan.md) for scope. On Windows x64 use PowerShell 7, Git, Python 3.12 for the offline histories, Python 3.14 for the prepared Core environments, UE 5.8.3 and the prepared 49.4.0, 49.5.0 and 49.6.0 environments. For a fresh machine, use the [runtime guide](../development/p10-core496-runtime.md) and [one-time player preparation](../development/p10-core496-client.md#one-time-opt-in-preparation) with the expected source set to the candidate below. Use the same source substitution for the [offline](../development/p10-core496-client.md#offline-controls) and [dedicated setup](../development/p10-core496-client.md#dedicated-setup-tests) commands. Use fresh hosts for all three games. Use the exact choices below for the two graphical games. Use only A’s Keep or the bounded Shuffle below, B’s issued objective choice, A’s Beacon carrier, A’s guard or skip per objective and A’s two free declines after the draw. Stop at any other card-specific choice or the first Movement request.

For a rebuild use a clean checkout at the source commit, close any running client and keep both local ports 19158 and 19159 available. Run the following from the project directory. Stage the verified copy once. Never run the archive, the versioned copy or a link. Use loopback only and keep the Public inbound blocks enabled. Record the actual executable path and SHA-256 from the verified installation.

For each player, **Complete Pre-battle Actions** finishes that player’s turn without moving Scouts. This preview does not offer the Scout move. Check the warning before each submission and verify only the acting player has the button. Save the full opening board before selecting missions for the [automated footprint check](p3-terrain-496.md#automated-footprint-check).

Check one CP and zero VP per player, both public card titles and all deployed models before and after the decline. Core uses fresh randomness. In round one, Core automatically replaces Defend Stronghold. If another card requires Keep first, confirm only that card. If Core replaces Defend Stronghold during the draw, only the resulting pair may be visible. Never change the seed or infer an offer from card names.

Codex verified [the Windows package and automation](../plans/evidence/2027-01-01-p2second496-native.json) and [both graphical games](../plans/evidence/2027-01-01-p2second496-visible.json). The checked steps below reproduce these paths. Before each pass both players have zero CP and VP. Confirm one CP and zero VP each on entering battle.

## Verified Windows copy

Use `git switch --detach 739c1eec326527d12b2e83db19888302fceb6e37` from a clean checkout. On the original workstation while the matching copy is retained, use these values in the Managed or Attach shell. When rebuilding, use the new full receipt path printed by the build.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$build = '739c1eec326527d12b2e83db19888302fceb6e37'
$copyReceipt = (Resolve-Path -LiteralPath '.local\development\p2second496-outside-copy.json').Path
$resolveClient = 'C:\SWDev\warhammer\.local\manual-client\tools\Resolve-PlaytestClient.ps1'
```

With the clients closed, restage the retained copy if another build occupies the slot. Use the following command before the launch steps. Each launch also verifies the installation again.

```powershell
$exe = & $resolveClient -CopyReceipt $copyReceipt -SourceHead $build -Stage
```

If the receipt or original package has been retired, rebuild from this source first.

## Live test selection

**Full slot 39.** Run all seven games to check recovery after a second private choice and a handoff that misses the first replacement. Follow the [balanced regression policy](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/blob/d8bcbbe06e028a00c6d2d298e433008a715cbb68/docs/plans/unreal-migration-plan.md#balanced-live-regression). The next scheduled full run is slot 40.

Required on this candidate under `Warhammer.LiveCore.Setup.` for Core 49.5.0 (7) — `PairReturnHoldDeepFirst495`, `FixedMovementScoutFirst495`, `PairReturnHoldScoutFirst495`, `TacticalDrawADeepFirst495`, `AttachedCommanderWreathedSecondCommand495`, `AttachedShadowLordSecondCommand495`, `AttachedShadowLordUseShooter495`. Also run `Warhammer.LiveCore.Integration.` on 49.6.0 — `RealSessionAction`, `ReopenSessionAction`, `LocalPlayerHandoffAction`. No scheduled cases deferred. For all seven gameplay controls use the [49.5.0 Editor commands](../development/p5-attached-second-command-495.md#dedicated-setup-tests) on this PR’s integrated source and Editor. Use only that guide’s dedicated tests section. Keep this milestone’s own package, host and visible instructions.

Use the linked setup commands with this branch’s source and the expectations below. Require one creation (201), one start (200) and only the listed player commands in each game. Check both boards after every placement. Keep every unit stationary and complete redeployment for A then B. Complete pre-battle in the same order without Scout moves. Use Fixed A for RealSessionAction and LocalPlayerHandoffAction. End at read-only Movement. For ReopenSessionAction choose Tactical A and Fixed B. Reopen A, draw once and check both boards including handoff, refresh and reopen. For When Drawn verify both views. The automated games select Keep, checking the second Shuffle option when eligible. The graphical games select Shuffle when available except that Attach keeps Behind Enemy Lines before shuffling Forward Position when drawn together. For the Cleanse and Plunder pair in Attach keep Cleanse before shuffling Plunder. If Defend Stronghold is waiting, confirm only that card changes after Keep. Check the new hand in both views. Count no additional command for the forced replacement. If A Tempting Target appears, confirm only B has the four choices. Select one offered objective as B. Require one acceptance. Confirm the same marker as A and the new prompt on both views. If Beacon appears, confirm that only A sees all three deployed units. Choose the vehicle as A. Confirm A alone sees the carrier through refresh, handoff and reopen. For Burden of Trust, choose the first available guard for objectives one, three and four, then Skip for all others, including the second. Check A’s exact assignments and the remaining legal rows. Verify refreshed and reopened boards with private choices visible only to A. If New Orders appears, decline once as A. Check the replacement on both views. Decline replacement once as A and check the first Movement prompt and both cards on refresh, handoff and reopen. A fresh open with two distinct draw sources cannot decline without a matching receipt. Use the original A session for that hand. For other card setup, check viewer-specific wording and no controls before and after each reload. Record the actual branch.

| 49.6.0 game | A’s reserve choices | A’s placement | Accepted (200) | Extra 422 responses | Read-only stop |
| --- | --- | --- | --- | --- | --- |
| `RealSessionAction` | Deep Strike then Complete | Vehicle, Scouts | 14 | 2 for B | Movement |
| `ReopenSessionAction` | Complete immediately | Deep Strike, vehicle, Scouts | 16 plus one per Keep, one per objective choice, one per Beacon choice, one per guard or skip and two for both declines | 2 for A | Card choice or Movement |
| `LocalPlayerHandoffAction` | Strategic Reserves then Deep Strike | Scouts (5) | 12 | None | Movement |

In the first game, B submits Y = 45 for the fifth Scout. In the second, A submits Y = 15 for the third Deep Strike model. For each invalid placement expect HTTP 422 `proposal_invalid` without violation details ([Core #588](https://github.com/SobolGaming/Warhammer_40k_AI/issues/588)). Keep the command locked. Explicitly reconcile once with the same command ID and body. Require the same 422 and a fresh unchanged offer before editing the restored rows. Correct just that Y value to 4.8 for B or 53.4 for A, review again and confirm once.

Run the [delayed viewer check](../development/p10-core496-client.md#default-host-and-delayed-viewer) separately on a fresh 49.4.0 host.

## Prepare and compile

The headless Editor commands turn off usage reporting for those processes to avoid unrelated network warnings. Keep the normal warning checks enabled.

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE) { throw 'Check the client revision.' }
$expectedSource = '739c1eec326527d12b2e83db19888302fceb6e37'
if ($LASTEXITCODE -or $candidate -cne $expectedSource) { throw 'Use the exact tested source revision.' }
if ($LASTEXITCODE -or !(Test-Path -LiteralPath './Content/RuntimeData/Core/275cd2ffc4c140373a54a3c5062a9801fdf471a0/session-create.json' -PathType Leaf)) { throw 'Stage the 49.6.0 player preview first.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p2second496-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA -MaxParallelActions=2 "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
# Exercise the real Unreal HTTP failure path with an isolated synthetic session.
& ./tests/migration/Test-DelayedSpectatorTransport.ps1 -CoreVersion 49.4.0
# Run a separate 49.6.0 player metadata timeout on a silent loopback socket with synthetic data.
& ./tests/migration/Test-DelayedSpectatorTransport.ps1 -PlayerTimeout496
```

Build/cook without a visible window, copy the **entire** archived Windows folder outside the checkout and retain the printed receipt path. Close the game first. The workstation helper `Resolve-PlaytestClient.ps1` stages the package in `current` before Resources and verifies the installation before every launch. Stop if validation fails.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE) { throw 'Check the client revision.' }
$expectedSource = '739c1eec326527d12b2e83db19888302fceb6e37'
if ($LASTEXITCODE -or $candidate -cne $expectedSource) { throw 'Use the exact tested source revision.' }
if ($LASTEXITCODE -or !(Test-Path -LiteralPath './Content/RuntimeData/Core/275cd2ffc4c140373a54a3c5062a9801fdf471a0/session-create.json' -PathType Leaf)) { throw 'Stage the 49.6.0 player preview first.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
if ($package.status -cne 'PACKAGE_CREATED_RUNTIME_UNVERIFIED' -or
    $package.sourceHead -cne (git rev-parse HEAD).Trim() -or (git status --porcelain)) {
    throw 'Use a successful build of the clean checkout.'
}
$build = $package.sourceHead
$archive = Join-Path $package.archive 'Windows'
$label = 'rebuild-' + [guid]::NewGuid().ToString('N')
$parent = Join-Path 'C:\SWDev\warhammer\.local\manual-client' "$label\$build"
$null = New-Item -ItemType Directory -Path $parent
$taskCopy = Join-Path $parent 'Windows'
Copy-Item -LiteralPath $archive -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
function Get-PlaytestInventory([string]$Root) {
    Get-ChildItem -LiteralPath $Root -File -Force -Recurse | ForEach-Object {
        [ordered]@{
            path = [IO.Path]::GetRelativePath($Root, $_.FullName).Replace('\','/')
            bytes = $_.Length
            sha256 = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash
        }
    } | Sort-Object { $_.path }
}
$inventory = @(Get-PlaytestInventory $archive)
$copy = @(Get-PlaytestInventory $taskCopy)
if (!$inventory.Count -or ($inventory | ConvertTo-Json -Compress) -cne ($copy | ConvertTo-Json -Compress)) {
    throw 'Check the complete package copy.'
}
$record = [ordered]@{
    sourceHead = $build
    archiveRoot = $archive
    copyRoot = $taskCopy
    clientExecutable = $taskExe
    files = $copy.Count
    bytes = ($copy | ForEach-Object { $_.bytes } | Measure-Object -Sum).Sum
    executableSha256 = (Get-FileHash -LiteralPath $taskExe -Algorithm SHA256).Hash
    exactMembershipAndHashes = $true
    inventory = $copy
}
$development = Join-Path (Get-Location).Path '.local\development'
$null = New-Item -ItemType Directory -Path $development -Force
$copyReceipt = Join-Path $development "$label-outside-copy.json"
$record | ConvertTo-Json -Depth 8 | Out-File -LiteralPath $copyReceipt -Encoding utf8 -NoClobber
"Rebuilt package receipt: $copyReceipt"
$resolveClient = 'C:\SWDev\warhammer\.local\manual-client\tools\Resolve-PlaytestClient.ps1'
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable (& $resolveClient -CopyReceipt $copyReceipt -SourceHead $build -Stage) -Mode Resources -CoreVersion 49.6.0
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable (& $resolveClient -CopyReceipt $copyReceipt -SourceHead $build) -Mode Core -CoreMode Managed -CoreVersion '49.6.0' -Port 19158
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable (& $resolveClient -CopyReceipt $copyReceipt -SourceHead $build) -Mode Core -CoreMode Managed -CoreVersion '49.5.0' -Port 19158
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable (& $resolveClient -CopyReceipt $copyReceipt -SourceHead $build) -Mode Core -CoreMode Managed -CoreVersion '49.4.0' -Port 19158
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable (& $resolveClient -CopyReceipt $copyReceipt -SourceHead $build) -Mode Core -CoreMode Managed -Port 19158
```

Run the required non-visible Unit and Camera suites against the just-built Editor module. This block defines its own report path and checks the structured result. Preserve any failure. The coordinator uses a bounded owned-process runner for the same command. If this reproduction command does not exit within 40 minutes, stop this owned command, retain its logs and mark the run incomplete.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE) { throw 'Check the client revision.' }
$expectedSource = '739c1eec326527d12b2e83db19888302fceb6e37'
if ($LASTEXITCODE -or $candidate -cne $expectedSource) { throw 'Use the exact tested source revision.' }
if ($LASTEXITCODE -or !(Test-Path -LiteralPath './Content/RuntimeData/Core/275cd2ffc4c140373a54a3c5062a9801fdf471a0/session-create.json' -PathType Leaf)) { throw 'Stage the 49.6.0 player preview first.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
$ErrorActionPreference = 'Stop'
$taskUnitReport = Join-Path (Get-Location).Path ('.local/unit-reproduction-' + [guid]::NewGuid().ToString('N'))
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -NoTraceServer '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False' '-ini:Engine:[ConsoleVariables]:HomeScreen.EnableHomeScreen=0' -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$taskUnitReport" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Unit+Warhammer.LiveCore.Camera.' '-TestExit=Automation Test Queue Empty'
if ($LASTEXITCODE -ne 0) { throw 'Native Unit process failed. Preserve its report/logs.' }
$taskUnitResult = Get-Content -LiteralPath (Join-Path $taskUnitReport 'index.json') -Raw | ConvertFrom-Json
$taskExpected = @(Select-String -Path Source/WarhammerClient/Private/LiveCore/*Tests.cpp,Source/WarhammerClient/Private/Tests/LiveCoreCameraTests.cpp,Source/WarhammerClient/Private/WarhammerClientGameMode.cpp -Pattern '"(Warhammer\.LiveCore\.(?:Unit|Camera)\.[^"]+)"' | ForEach-Object { $_.Matches[0].Groups[1].Value })
if ($taskExpected.Count -ne 569 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P2-SECOND496 source.' }

# Check the five separate Slate cases on the same Editor build.
$taskPilotReport = Join-Path (Get-Location).Path ('.local/slate-reproduction-' + [guid]::NewGuid().ToString('N'))
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -NoTraceServer '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False' '-ini:Engine:[ConsoleVariables]:HomeScreen.EnableHomeScreen=0' -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$taskPilotReport" '-ExecCmds=Automation RunTests Warhammer.TestPilot.DefenderSlate495.' '-TestExit=Automation Test Queue Empty'
if ($LASTEXITCODE -ne 0) { throw 'Slate process failed. Preserve the report and logs.' }
$pilot = Get-Content -LiteralPath (Join-Path $taskPilotReport 'index.json') -Raw | ConvertFrom-Json
$expectedPilot = @('Accepted','Cancelled','Deadline','LostReply','Refused') | ForEach-Object { 'Warhammer.TestPilot.DefenderSlate495.' + $_ }
if ($pilot.tests.Count -ne 5 -or $pilot.succeeded -ne 5 -or (Compare-Object -CaseSensitive $expectedPilot $pilot.tests.fullTestPath) -or @($pilot.tests | Where-Object { $_.state -cne 'Success' -or $_.warnings -or $_.errors }).Count) { throw 'Check Slate results.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

For packaged Attach start the [separate 49.6.0 server](#separate-server), then run this command in terminal 2. Stop the server with Enter after the test and check for normal termination. Use a new server for V2.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE) { throw 'Check the client revision.' }
$expectedSource = '739c1eec326527d12b2e83db19888302fceb6e37'
if ($LASTEXITCODE -or $candidate -cne $expectedSource) { throw 'Use the exact tested source revision.' }
if ($LASTEXITCODE -or !(Test-Path -LiteralPath './Content/RuntimeData/Core/275cd2ffc4c140373a54a3c5062a9801fdf471a0/session-create.json' -PathType Leaf)) { throw 'Stage the 49.6.0 player preview first.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
$ErrorActionPreference = 'Stop'
$resolveClient = 'C:\SWDev\warhammer\.local\manual-client\tools\Resolve-PlaytestClient.ps1'
$copyReceipt = (Resolve-Path -LiteralPath (Read-Host 'Full path of the rebuilt package receipt')).Path
$build = (git rev-parse HEAD).Trim()
if (git status --porcelain) { throw 'Check the runtime revision.' }
$exe = & $resolveClient -CopyReceipt $copyReceipt -SourceHead $build
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $exe -Mode Core -CoreMode Attach -CoreVersion 49.6.0 -Endpoint 'http://127.0.0.1:19159/'
```

## Separate server

In terminal 1 start the 49.6.0 server for Attach only. Leave the terminal open until the client exits and Attach is checked.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE) { throw 'Check the client revision.' }
$expectedSource = '739c1eec326527d12b2e83db19888302fceb6e37'
if ($LASTEXITCODE -or $candidate -cne $expectedSource) { throw 'Use the exact tested source revision.' }
if ($LASTEXITCODE -or !(Test-Path -LiteralPath './Content/RuntimeData/Core/275cd2ffc4c140373a54a3c5062a9801fdf471a0/session-create.json' -PathType Leaf)) { throw 'Stage the 49.6.0 player preview first.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
$ErrorActionPreference = 'Stop'
$server = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -CoreVersion 49.6.0 -Port 19159
try {
    if (!$server.owned -or $server.status -cne 'READY') { throw 'Check readiness.' }
    $null = Read-Host 'Press Enter after the attached client exits'
    $probe = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.6.0 -Endpoint 'http://127.0.0.1:19159/'
    if ($probe.status -cne 'ATTACHED_HEALTHY' -or $probe.owned) { throw 'Check attachment.' }
} finally {
    if ($server.owned) { & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 15 | Select-Object status, forcedTermination }
}
```

## Scout positions

Use the following X, Y in inches and facing in degrees for B’s five Scouts in the order offered. Scroll the Action panel as needed. Review all five rows together before confirming. Board markers are advisory until Core returns the new board.

| Model | X | Y | Facing |
| --- | --- | --- | --- |
| 1 | 3 | 3 | 180 |
| 2 | 3 | 4.8 | 180 |
| 3 | 3 | 6.6 | 180 |
| 4 | 4.8 | 3 | 180 |
| 5 | 4.8 | 4.8 | 180 |

After success check HTTP 200, the Scouts deployed message, five placed and nine unplaced. Check the five tokens in the corner, refresh B and switch to A through the curtain. Verify the same board and that only A can select a unit. After A selects a unit expect HTTP 200, an editor for its exact members in order and B’s original five Scouts.

## Positions for A

Use the first row for the vehicle, the first three for Deep Strike or all five for Scouts. Enter inches and degrees in Core’s order. For A’s second unit add 8 to each X value (11 or 12.8). For the third add 16 instead (19 or 20.8). Keep Y and facing unchanged.

| Model | X | Y | Facing |
| --- | --- | --- | --- |
| 1 | 3 | 57 | 0 |
| 2 | 3 | 55.2 | 0 |
| 3 | 3 | 53.4 | 0 |
| 4 | 4.8 | 57 | 0 |
| 5 | 4.8 | 55.2 | 0 |

For each placement confirm the exact number and position of draft markers before submitting. Wait for HTTP 200 and verify that all prior positions remain unchanged. At redeployment the acting player can only finish. After both players finish redeployment, A then B can finish pre-battle. Neither step offers position editing. Preserve the six gold and ten green terrain footprints. The [automated footprint check](p3-terrain-496.md#automated-footprint-check) uses the default board before placing units.

## Managed game

In the original build shell use the following. For a fresh shell set `$build` to the exact source hash, `$copyReceipt` to the full rebuilt receipt path printed above and start in the repository root.

```powershell
$resolveClient = 'C:\SWDev\warhammer\.local\manual-client\tools\Resolve-PlaytestClient.ps1'
$exe = & $resolveClient -CopyReceipt $copyReceipt -SourceHead $build
if ($exe -ine 'C:\SWDev\warhammer\.local\manual-client\current\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe') { throw 'Check fixed installation.' }
./scripts/Start-Client.ps1 -CoreMode Managed -CoreVersion 49.6.0 -Port 19159 -ClientExecutable $exe
```

Use one window for up to ten minutes per game. Wait for each state change. Use Hand off, check that the curtain hides the preceding view, then use Ready for each switch. Check the creation response (201) and each accepted command (200). Keep uncertain placements locked for explicit reconciliation. Neither visible game requires a rejection.

- [x] **P2-SECOND496-V1** In Managed, create a game. Both players choose Tactical. Put the vehicle and Deep Strike in reserve. Deploy B’s Scouts then A’s Scouts using the position tables. A then B choose Complete Redeploys. A then B choose Complete Pre-battle Actions. Verify ten placed and four unplaced. B must wait. Hand back to A, refresh and draw once. Follow the decision check below. Verify thirteen accepted commands plus one per Keep or Shuffle, one if B chose an objective, one if A selected a Beacon carrier, one per guard or skip and two if A declined both offers. Check owned shutdown.

## Attached game

Use [the separate server](#separate-server) in a second terminal. In the first terminal resolve the same verified build again. From a fresh PowerShell in the repository root, set `$build` to the full tested source hash, `$copyReceipt` to your full package receipt path printed by the rebuild, and `$resolveClient` as in the [Managed launch](#managed-game).

```powershell
$exe = & $resolveClient -CopyReceipt $copyReceipt -SourceHead $build
./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.6.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

- [x] **P2-SECOND496-V2** In Attach, create a game. A chooses Tactical. B chooses Fixed Assassination and Bring It Down. Put only the vehicle in reserve. Deploy B’s Scouts, A’s Deep Strike and A’s Scouts. A then B choose Complete Redeploys. A then B choose Complete Pre-battle Actions. Verify thirteen placed and one unplaced. Hand back to A, refresh and draw once. Follow the decision check below. Verify B’s Fixed missions, fifteen accepted commands plus one per Keep or Shuffle, one if B chose an objective, one if A selected a Beacon carrier, one per guard or skip and two if A declined both offers and separate server health after client exit.

**Decision check for both games.** Check A’s two public cards and refresh. Hand off behind the opaque curtain and refresh B. For When Drawn check A’s Keep button. Check for Shuffle when the opening draw pairs Behind Enemy Lines or Forward Position with Assassination, Centre Ground, Display of Might, Engage on All Fronts, No Prisoners, Outflank, Overwhelming Force, Secure No Man’s Land, A Tempting Target, Beacon, Burden of Trust, Cleanse or Plunder.

If the first Shuffle swaps Behind Enemy Lines for Forward Position or the reverse, check the unchanged companion. With Assassination, Centre Ground, Display of Might, Engage on All Fronts, No Prisoners, Outflank, Overwhelming Force or Secure No Man’s Land, stay in this client. Refresh A and B. Confirm that B has only the public titles and a private choice notice. Return to A and check that both buttons name the replacement. Shuffle it once. Check HTTP 200, the same companion and the new pair. Count a second command. The first mission can now return. Verify that A can only Keep it. Refresh A and B and follow the newly issued choices. Do not shuffle a third time. With other companions keep the existing limits.

If the original draw is Behind Enemy Lines and Defend Stronghold, check both buttons on Behind Enemy Lines and no button on Defend Stronghold. Choose Shuffle once. Verify HTTP 200. If A Grievous Blow or Bring It Down appears with Stronghold, keep that new mission once to release the mandatory redraw. Otherwise expect Core to have already replaced both original cards in the same command. Behind Enemy Lines can return on the mandatory draw. Follow the issued Keeps in order with no further Shuffle. Check both views after each action, including both new titles and the private choice notice when applicable. In this case both original cards can change. The instructions below about preserving a companion apply to other shuffles.

If Behind Enemy Lines or Forward Position appears with just one of Cleanse and Plunder, verify Keep and Shuffle for Behind Enemy Lines or Forward Position. Choose Shuffle once. Check HTTP 200. The other card stays. If the new pair is Cleanse and Plunder, follow the current Keep request. Keep Cleanse before Plunder if both are pending. If Cleanse already resolved automatically, keep only Plunder. If the shuffled title returns, keep it. Verify the action, both titles and B’s read-only view after each refresh.

On an original pair with A Grievous Blow and either Behind Enemy Lines or Forward Position, first keep A Grievous Blow. With Bring It Down and Forward Position, first keep Bring It Down. Check that only Keep appears on this first request. Verify acceptance, refresh both players and hand back to A. Expect both Keep and Shuffle on the second card and choose Shuffle once. Verify that the first mission remains. If Behind Enemy Lines appears with Bring It Down on the original draw, require both options on Behind Enemy Lines and shuffle it once. Confirm HTTP 200 and a new When Drawn request. Keep A Grievous Blow first if Core drew it. Bring It Down still requires its own Keep. If Defend Stronghold appeared, verify it stays until that Keep and is then replaced automatically. Behind Enemy Lines may return on that second replacement. It can only be kept. Refresh both players through each step and check that B sees the public pair and a private notice while A chooses. Stay in the same client for this sequence. Behind Enemy Lines and Forward Position drawn together also offer Shuffle. Verify Behind Enemy Lines first. If A keeps it, require both options on Forward Position. If A shuffles it, Forward Position still needs its own Keep. Resolve any earlier replacement prompt first. A shared draw of Cleanse and Plunder also offers Shuffle. Verify Cleanse first, then Plunder only if A kept Cleanse. Only the current issued card gets buttons. Only the replacement case described above allows a second Shuffle. Both buttons must name the requested mission. B sees the public pair and a private decision notice. Return to A. In Managed choose Shuffle on the first eligible card. In Attach, when Behind Enemy Lines and Forward Position appear together with both options, keep Behind Enemy Lines. Verify HTTP 200, refresh both views and return to A. Check both buttons on Forward Position and shuffle it once. In Attach if both Cleanse options appear, choose Keep, check HTTP 200, refresh both views and return to A. Require both buttons on Plunder and shuffle Plunder once. Otherwise choose Shuffle when offered, once per game unless the second Shuffle above applies. Verify HTTP 200, the unchanged companion and the pair Core returns. Confirm the new prompt and cards as A and B after refresh. Count one command even when Core automatically replaces Defend Stronghold. The old title can return through that extra draw. Never submit the previous offer again. If the unchanged mission needs a decision, confirm it remains pending. After any new When Drawn prompts, check Target, then Beacon, then Guard as applicable. No other player may see A’s unit choices. For all Keep-only prompts choose Keep once and check HTTP 200. If the other card is Defend Stronghold, expect Core to replace it without another player command. Record the new title. Otherwise Keep preserves both cards. Answer only newly issued requests. Check the changed prompt on both views and refresh after each Keep. After an automatic replacement, verify only the newly issued prompt is available. Check that B still sees no private choice details and the hand survives each refresh. Never choose a discard or paid replacement.

For A Tempting Target verify that A has no control. Hand off to B and refresh. Expect four choices, two central and two expansion markers. Select the first displayed objective once as B. Check HTTP 200 and record its label. Confirm the chosen marker after refresh as B and then as A. Confirm B has no more objective buttons. Check the next private instruction as A and generic notice as B, or continue to New Orders.

For Beacon, verify B has no carrier controls and only the generic private notice. Return to A. Only Scouts should be eligible in Managed. In Attach check Deep Strike and Scouts. Pick Scouts in Managed or Deep Strike in Attach. Confirm one HTTP 200 and the carrier on A’s refreshed card. Hand off to B, refresh and check that the carrier remains private. Preserve any earlier Target marker. Check for Burden of Trust or New Orders.

For Burden of Trust, confirm that B has only a private decision notice. Return to A. Check the current marker and eligible deployed units. Assign Scouts in Managed or Deep Strike in Attach to the first marker. Choose Skip on the second. In Attach assign Scouts to the third. Use Skip on all other markers. Wait for HTTP 200 and an updated card after each click. Check that assigned units leave the list, Skip remains available and A’s earlier assignments persist. After six requests refresh A, then hand off to B and refresh. Confirm that B sees New Orders without the assignments. Preserve any Beacon carrier and Target choice on the appropriate views.

If New Orders appears, confirm B has no control. Return to A and decline New Orders for free once. Check HTTP 200, refresh, hand off and verify B sees Tactical replacement with no control. Return to A and decline replacement for free once. Check HTTP 200 and the first read-only Movement choice on both views. Do not spend points, replace a card at this stage or move. Check all positions, both titles, 16 terrain footprints, one CP and zero VP each. Leave all seeds to the standard launcher. These two fresh games must pass the checks for the actual hands. Record the original pair, replacement and any automatic resolution. Cover both orders of the second Shuffle and the possible return of the original title with deterministic tests regardless of the live draws.
