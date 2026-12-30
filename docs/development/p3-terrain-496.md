# Check terrain outlines on Core 49.6.0

Use [the canonical plan](../plans/unreal-migration-plan.md) for scope. On Windows x64 use PowerShell 7, Git, Python 3.12 for the offline histories, Python 3.14 for the prepared Core environments, UE 5.8.3 and the prepared 49.4.0, 49.5.0 and 49.6.0 environments. For a fresh machine, use the [runtime guide](../development/p10-core496-runtime.md) and [one-time player preparation](../development/p10-core496-client.md#one-time-opt-in-preparation) with the expected source set to the candidate below. Use the same source substitution for the [offline](../development/p10-core496-client.md#offline-controls) and [dedicated setup](../development/p10-core496-client.md#dedicated-setup-tests) commands. Use fresh hosts for all three games. Keep both graphical games at the initial choice. No gameplay submission is needed.

For a rebuild use a clean checkout at the source commit, close any running client and keep both local ports 19158 and 19159 available. Run the following from the project directory. Stage the verified copy once. Never run the archive, the versioned copy or a link. Use loopback only and keep the Public inbound blocks enabled. Record the actual executable path and SHA-256 from the verified installation.

## Verified Windows copy

Use `git switch --detach f79b47fad835cdbfa16d4e936ee63388a47ac4b2` from a clean checkout. On the original workstation while the matching copy is retained, use these values in the Managed or Attach shell. When rebuilding, use the new full receipt path printed by the build.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$build = 'f79b47fad835cdbfa16d4e936ee63388a47ac4b2'
$copyReceipt = (Resolve-Path -LiteralPath '.local\development\p3terrain496-outside-copy.json').Path
$resolveClient = 'C:\SWDev\warhammer\.local\manual-client\tools\Resolve-PlaytestClient.ps1'
```

With the clients closed, restage the retained copy if another build occupies the slot. Use the following command before the launch steps. Each launch also verifies the installation again.

```powershell
$exe = & $resolveClient -CopyReceipt $copyReceipt -SourceHead $build -Stage
```

If the receipt or original package has been retired, rebuild from this source first.

## Live test selection

**Full slot 19.** Run all seven because this change affects shared terrain presentation and projection checks. Follow the [balanced regression policy](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/blob/f3d1fb99098d9055b2d74798ba46bae33d48a1fc/docs/plans/unreal-migration-plan.md#balanced-live-regression). The next scheduled full run is slot 20.

Required on this candidate under `Warhammer.LiveCore.Setup.` for Core 49.5.0 (7) — `PairReturnHoldDeepFirst495`, `FixedMovementScoutFirst495`, `PairReturnHoldScoutFirst495`, `TacticalDrawADeepFirst495`, `AttachedCommanderWreathedSecondCommand495`, `AttachedShadowLordSecondCommand495`, `AttachedShadowLordUseShooter495`. Also run `Warhammer.LiveCore.Integration.` on 49.6.0 — `RealSessionAction`, `ReopenSessionAction`, `LocalPlayerHandoffAction`. No scheduled cases deferred. For all seven gameplay controls use the [49.5.0 Editor commands](../development/p5-attached-second-command-495.md#dedicated-setup-tests) on this PR’s integrated source and Editor. Use only that guide’s dedicated tests section. Keep this milestone’s own package, host and visible instructions.

Use the linked setup commands with this branch’s source and the expectations below. Require one creation (201), one start (200) and only the listed player commands in each game. Check both boards after every placement. Leave redeployment unanswered.

| 49.6.0 game | A’s reserve choices | A’s placement | Accepted (200) | Extra 422 responses | A’s next request |
| --- | --- | --- | --- | --- | --- |
| `RealSessionAction` | Deep Strike then Complete | Vehicle, Scouts | 10 | 2 for B | Redeploy |
| `ReopenSessionAction` | Complete immediately | Deep Strike, vehicle, Scouts | 11 | 2 for A | Redeploy |
| `LocalPlayerHandoffAction` | Strategic Reserves then Deep Strike | Scouts (5) | 8 | None | Redeploy |

In the first game, B submits Y = 45 for the fifth Scout. In the second, A submits Y = 15 for the third Deep Strike model. For each invalid placement expect HTTP 422 `proposal_invalid` without violation details ([Core #588](https://github.com/SobolGaming/Warhammer_40k_AI/issues/588)). Keep the command locked. Explicitly reconcile once with the same command ID and body. Require the same 422 and a fresh unchanged offer before editing the restored rows. Correct just that Y value to 4.8 for B or 53.4 for A, review again and confirm once.

Run the [delayed viewer check](../development/p10-core496-client.md#default-host-and-delayed-viewer) separately on a fresh 49.4.0 host.

## Prepare and compile

The headless Editor commands turn off usage reporting for those processes to avoid unrelated network warnings. Keep the normal warning checks enabled.

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE) { throw 'Check the client revision.' }
$expectedSource = 'f79b47fad835cdbfa16d4e936ee63388a47ac4b2'
if ($LASTEXITCODE -or $candidate -cne $expectedSource) { throw 'Use the exact tested source revision.' }
if ($LASTEXITCODE -or !(Test-Path -LiteralPath './Content/RuntimeData/Core/275cd2ffc4c140373a54a3c5062a9801fdf471a0/session-create.json' -PathType Leaf)) { throw 'Stage the 49.6.0 player preview first.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p3terrain496-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA -MaxParallelActions=4 "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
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
$expectedSource = 'f79b47fad835cdbfa16d4e936ee63388a47ac4b2'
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
$expectedSource = 'f79b47fad835cdbfa16d4e936ee63388a47ac4b2'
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
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P3-TERRAIN496 source.' }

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
$expectedSource = 'f79b47fad835cdbfa16d4e936ee63388a47ac4b2'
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
$expectedSource = 'f79b47fad835cdbfa16d4e936ee63388a47ac4b2'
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

## Automated footprint check

Keep `Warhammer.LiveCore.Unit.Terrain.FootprintScene` in the regular Unit run above. It builds the real scene in a temporary preview world, checks both colours, verifies the start and end of each segment including the last segment back to the first point, and clears the board. The three 49.6.0 integration games check all 16 rings, 204 vertices and six links separately from the 30 raised features.

The packaged client was built from `f79b47fad835cdbfa16d4e936ee63388a47ac4b2`. The offline checker was calibrated separately after capturing the game. Run it in the final PR checkout with the staged public mission. For a detached build checkout, retrieve the exact reviewed checker from the same repository using `git show 53266fe6f36c7e3d58b4fc0c74b198eaa26ad731 | Set-Content -Encoding utf8 .local/development/p3terrain496-image.py` after creating `.local/development` if needed. In that case use `.local/development/p3terrain496-image.py` as the script path below.

Use the following offline check on each full-resolution game-window capture listed below. Use the default framed camera, standard HUD, grid and deployment zones off, and a far board edge at least 480 pixels wide. A PNG or JPEG of just the game window works. Keep images private. Use Python with Pillow installed. If needed, create a local environment once with `py -3.12 -m venv .local/footprint-check`, then run `./.local/footprint-check/Scripts/python.exe -m pip install Pillow` and substitute that interpreter for `python`.

```powershell
function Test-TerrainFootprintCapture([string]$CapturePath) {
    if (!(Test-Path -LiteralPath $CapturePath -PathType Leaf)) { throw 'Supply the full captured game window.' }
    python -I -B -X utf8 tests/migration/check_terrain_footprints.py $CapturePath
    if ($LASTEXITCODE -eq 1) { throw 'A terrain perimeter is missing or too faint.' }
    if ($LASTEXITCODE -ne 0) { throw 'Check Python, Pillow, the mission file and capture framing.' }
}
```

Pass each filename to `Test-TerrainFootprintCapture` as its argument. The [checker](../../tests/migration/check_terrain_footprints.py) verifies the mission hash, recovers the board perspective, locates the six objective discs and samples narrow strokes along the expected edges. Raised walls can hide the outline. The checker uses the public wall geometry and camera to exclude covered samples before checking colour. It requires at least eight samples and 8% of the perimeter to be testable, then at least 60% coverage of the exposed length of **each** of ten green and six gold rings. The scene check covers full closure independently. The output arrays follow mission order within each colour. A framing error is inconclusive and requires another capture. On a capture from the affected earlier client where only buildings and discs appear, require exit code 1 and inspect the coverage. A failure to register the image cannot serve as the negative control.

## Managed game

In the original build shell use the following. For a fresh shell set `$build` to the exact source hash, `$copyReceipt` to the full rebuilt receipt path printed above and start in the repository root.

```powershell
$resolveClient = 'C:\SWDev\warhammer\.local\manual-client\tools\Resolve-PlaytestClient.ps1'
$exe = & $resolveClient -CopyReceipt $copyReceipt -SourceHead $build
if ($exe -ine 'C:\SWDev\warhammer\.local\manual-client\current\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe') { throw 'Check fixed installation.' }
./scripts/Start-Client.ps1 -CoreMode Managed -CoreVersion 49.6.0 -Port 19159 -ClientExecutable $exe
```

Use one window for up to ten minutes per game. Wait for each state change. Use Hand off, check that the curtain hides the preceding view, then use Ready for each switch. Check the creation response (201) and each accepted command (200). Keep uncertain placements locked for explicit reconciliation. Neither visible game requires a rejection.

- [x] **P3-TERRAIN496-V1** Create one standard Managed game. With the default camera, check all 16 area boundaries around the raised features, including six gold objective-linked rings and ten green rings. Check the separate objective discs and that the outlines survive Refresh. Capture the complete window before and after refresh, verify both with the image check, then close with Alt+F4. Check owned shutdown.

## Attached game

Use [the separate server](#separate-server) in a second terminal. In the first terminal resolve the same verified build again. From a fresh PowerShell in the repository root, set `$build` to the full tested source hash, `$copyReceipt` to your full package receipt path printed by the rebuild, and `$resolveClient` as in the [Managed launch](#managed-game).

```powershell
$exe = & $resolveClient -CopyReceipt $copyReceipt -SourceHead $build
./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.6.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

- [x] **P3-TERRAIN496-V2** Create a fresh standard game in Attach mode. Hand off through the opaque curtain to B before A chooses a mission. Check the waiting state, capture B’s board and verify the same footprints. Hand back to A, refresh and verify again. Confirm no player commands in either game. Close the client, check Attach health and stop the separately owned server.
