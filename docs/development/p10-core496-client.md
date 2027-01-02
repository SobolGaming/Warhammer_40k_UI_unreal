# Player setup on Core 49.6.0

Use the [host preparation and contract changes](p10-core496-runtime.md) for the exact Core revision. Create a fresh standard game or reopen one of this version’s games through the end of secondary selection. The default is now 49.4.0. Use 49.5.0 for the longer gameplay routes. Current launchers reject 49.3.0 and the temporary `-Standalone496` host flag. Keep retired games on the original scripts, client and exact Core. Windows Attach on 49.4.0 is the only delayed observer and covers setup only. This preview stops before reserve declarations. Keep delayed observers, custom presets and later play on their supported versions. Keep the 49.5.0 Cleanse problem and evidence separate.

[Core’s session template](https://github.com/SobolGaming/Warhammer_40k_AI/blob/275cd2ffc4c140373a54a3c5062a9801fdf471a0/contracts/examples/sessions/session-create.json) is 225,078 bytes. Its SHA-256 is `876a4687d1254f673836d997bde241003d21a67d948f042128f0d082d14dea6c`. Use fresh game identifiers and seeds. Require 49.6.0 with build `warhammer40k-core-v2:runtime-tree-sha256-v1:4cf06a0aa748abb56c7b4465422ade4446a21736b3888fa1bb18c7494bacbccd` and the supported metadata. An authenticated Attach check alone cannot verify that build. Validate identity on create and reopen. Never retry a creation attempt whose outcome is uncertain. Before reconciling a command the client privately checks the identity of the session again. Keep the same trusted local host running throughout. There is no atomic condition preventing replacement between the check and the command.

[Automated checks](../plans/evidence/2026-12-29-client496-native.json) and [P10-C496-V1 and V2](../plans/evidence/2026-12-29-client496-visible.json) passed. Reproduction is optional.

## Live test selection

[Balanced live testing](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/blob/45a8211778614aff846db9eebf35d3a0bdb02d10/docs/plans/unreal-migration-plan.md#balanced-live-regression) applies. **Full slot 11.** The new player version changes session identity, viewer privacy and recovery. Run all seven on 49.5.0 and all three setup integrations on 49.6.0. Stop the new client before reserves. The next scheduled full run is slot 15. Test delayed setup separately on a fresh 49.4.0 host with `Test-DelayedSpectatorLive494.ps1` (Prepare, Native, Verify).

Required on this candidate under `Warhammer.LiveCore.Setup.` for Core 49.5.0 (7) — `PairReturnHoldDeepFirst495`, `FixedMovementScoutFirst495`, `PairReturnHoldScoutFirst495`, `TacticalDrawADeepFirst495`, `AttachedCommanderWreathedSecondCommand495`, `AttachedShadowLordSecondCommand495`, `AttachedShadowLordUseShooter495`. Also run `Warhammer.LiveCore.Integration.` on 49.6.0 — `RealSessionAction`, `ReopenSessionAction`, `LocalPlayerHandoffAction`. No scheduled cases deferred. For all seven gameplay controls use the [49.5.0 Editor commands](../development/p5-attached-second-command-495.md#dedicated-setup-tests) on this PR’s integrated source and Editor. Use only that guide’s dedicated tests section. Keep this milestone’s own package, host and visible instructions.

## Prerequisites

Use Windows x64, PowerShell 7, Git, Python 3.14, uv and UE 5.8.3. To rebuild this exact revision, first confirm a clean primary checkout and run `git switch --detach 63cec41dc91e71f96badce5a83d8f8d9ca3d9b20` from its root. The verified Windows copy section below uses the existing build without switching branches. Keep any new package receipt separate from the original. Prepare [49.4.0](../development/core-startup.md#prepare-a-fresh-native-windows-core-environment) and [49.5.0](../development/core-startup.md#prepare-core-4950) first. Keep the shared reference checkout unchanged. Reserve loopback ports 19158 and 19159 for these checks. Use a fresh PowerShell session for each host. Keep credentials, receipts, logs, game identifiers and screenshots private. This workstation uses [one fixed test directory](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/blob/05cf44041c19d98efc412a7960f9543974748bb5/docs/plans/unreal-migration-plan.md#windows-playtest-slot) for every packaged test. Keep the owner’s firewall settings intact.

## One-time opt-in preparation

Use an ordinary reference checkout containing the exact object. This example keeps it under ignored development storage. For a fresh clone, use GitHub access through the usual credential manager. Leave an existing reference in place. Run only when both `.local/core-source-49.6.0` and `.local/core-49.6.0` are absent. Preparation requires fresh destinations and never replaces earlier versions.

```powershell
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE) { throw 'Check the client revision.' }
$expectedSource = '63cec41dc91e71f96badce5a83d8f8d9ca3d9b20'
if ($LASTEXITCODE -or $candidate -cne $expectedSource) { throw 'Use the exact integrated player branch revision.' }
if ($LASTEXITCODE -or !(Test-Path -LiteralPath './Content/RuntimeData/Core/275cd2ffc4c140373a54a3c5062a9801fdf471a0/session-create.json' -PathType Leaf)) { throw 'Stage the 49.6.0 player preview first.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
$ref = Join-Path (Get-Location).Path '.local/development/reference-275cd2f'
$pin = '275cd2ffc4c140373a54a3c5062a9801fdf471a0'
if (!(Test-Path -LiteralPath $ref)) {
    git clone --no-checkout https://github.com/SobolGaming/Warhammer_40k_AI.git $ref
    if ($LASTEXITCODE) { throw 'Reference clone failed.' }
    git -C $ref -c core.autocrlf=false checkout --detach $pin
    if ($LASTEXITCODE) { throw 'Reference checkout failed.' }
}
if ((git -C $ref rev-parse HEAD) -cne $pin -or $LASTEXITCODE -or (git -C $ref status --porcelain) -or $LASTEXITCODE) { throw 'Check the reference commit.' }
$python = & ./.local/core-49.4.0/Scripts/python.exe -I -B -c 'import os, sys; print(os.path.realpath(sys._base_executable))'
if ($LASTEXITCODE) { throw 'Check Python 3.14.' }
& ./scripts/Prepare-CoreDevelopmentRuntime.ps1 -CoreVersion 49.6.0 -ReferenceCoreRoot $ref -PythonExecutable $python
```

Expect `INSTALLED_RUNTIME_PASS`. Verify the receipt in `.local/core-49.6.0/.development-provenance.json`, its reference-unchanged flag, the identity above and a clean prepared source. The preparation verifies the installed package in isolation. Keep the full results private.

## Offline controls

From the repository root run each of the following. Inspect every PASS result. The Python launcher checks use the system Python on Windows. Linux remains untested.

The history command below reproduces the original revision only. With later source use the [current history count, digest and command](history-discovery.md#commands) in its place.

```powershell
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE) { throw 'Check the client revision.' }
$expectedSource = '63cec41dc91e71f96badce5a83d8f8d9ca3d9b20'
if ($LASTEXITCODE -or $candidate -cne $expectedSource) { throw 'Use the exact integrated player branch revision.' }
if ($LASTEXITCODE -or !(Test-Path -LiteralPath './Content/RuntimeData/Core/275cd2ffc4c140373a54a3c5062a9801fdf471a0/session-create.json' -PathType Leaf)) { throw 'Stage the 49.6.0 player preview first.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
foreach ($test in 'CoreRuntimeProfiles','StartClient','CoreStartupControls','CoreDevelopmentCredentials','CoreStopControls','ClientPackageGuards','DelayedSpectator') {
    & "./tests/migration/Test-$test.ps1"
}
$history = Join-Path (Get-Location).Path ('.local/development/client496-history-' + [guid]::NewGuid().ToString('N') + '.json')
python -I -B tests/migration/run_history_tests.py --expected 2024 --expected-sha256 aee905c375d44a320e1f6ac0631a6ea8e81652c9e52822cb719983ce296fdfc6 --report $history
if ($LASTEXITCODE) { throw 'Fixture controls failed.' }
python -B -m unittest discover -s tests/migration -p test_start_client.py
if ($LASTEXITCODE) { throw 'Python launcher tests failed.' }
foreach ($suite in 'test_linux_client_package.py','test_e01_boundary.py','test_build_warlord_preset494.py') {
    & ./.local/core-49.4.0/Scripts/python.exe -I -B "tests/migration/$suite"
    if ($LASTEXITCODE) { throw "Python checks failed in $suite" }
}
```

Select the three 49.6.0 integrations individually. Historical Fight.CounterSession, Reaction.OverwatchSession, Deployment.FreshPathSession, Integration.RectAdvance and Integration.OvalAdvance require their 49.3.0 client revision. Current source removes those five registrations. Follow the [current selection](../plans/unreal-migration-plan.md#select-the-cases-before-testing) when testing a newer build.

Use the player candidate for these tests and for the Editor, package and graphical checks below. Keep results separate from host-only evidence.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,028,492,499 bytes. The executable SHA-256 is `f3fafca0432fe8565951ee0f8295ffa98747e7ba4ff148169f570b5ce2e8f54b`. From a fresh PowerShell 7 terminal use the command below. Follow [the Managed game](#managed-game) after startup. Select the 49.6.0 preview explicitly.

On this workstation use the [permanent playtest slot](../plans/unreal-migration-plan.md#windows-playtest-slot) and its local verification tool. If another build is installed, restage this milestone’s complete archive there first. Keep the build-specific copy for verification and evidence only. Run every packaged check from the verified installation in `current`.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$publisher = 'C:\SWDev\warhammer\.local\manual-client\tools\Publish-CurrentClient.ps1'
$receipt = (Resolve-Path -LiteralPath '.local\development\client496-outside-copy.json').Path
$build = '63cec41dc91e71f96badce5a83d8f8d9ca3d9b20'
$checked = & $publisher -CopyReceipt $receipt -SourceHead $build -VerifyOnly
if ($checked.clientExecutable -ine 'C:\SWDev\warhammer\.local\manual-client\current\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe' -or
    $checked.executableSha256 -ine 'f3fafca0432fe8565951ee0f8295ffa98747e7ba4ff148169f570b5ce2e8f54b') { throw 'Check the installed game before proceeding.' }
& .\scripts\Start-Client.ps1 -CoreMode Managed -CoreVersion 49.6.0 -Port 19159 -ClientExecutable $checked.clientExecutable
```

## Prepare and compile

The headless Editor commands turn off usage reporting for those processes to avoid unrelated network warnings. Keep the normal warning checks enabled.

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE) { throw 'Check the client revision.' }
$expectedSource = '63cec41dc91e71f96badce5a83d8f8d9ca3d9b20'
if ($LASTEXITCODE -or $candidate -cne $expectedSource) { throw 'Use the exact integrated player branch revision.' }
if ($LASTEXITCODE -or !(Test-Path -LiteralPath './Content/RuntimeData/Core/275cd2ffc4c140373a54a3c5062a9801fdf471a0/session-create.json' -PathType Leaf)) { throw 'Stage the 49.6.0 player preview first.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/client496-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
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
$expectedSource = '63cec41dc91e71f96badce5a83d8f8d9ca3d9b20'
if ($LASTEXITCODE -or $candidate -cne $expectedSource) { throw 'Use the exact integrated player branch revision.' }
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
$expectedSource = '63cec41dc91e71f96badce5a83d8f8d9ca3d9b20'
if ($LASTEXITCODE -or $candidate -cne $expectedSource) { throw 'Use the exact integrated player branch revision.' }
if ($LASTEXITCODE -or !(Test-Path -LiteralPath './Content/RuntimeData/Core/275cd2ffc4c140373a54a3c5062a9801fdf471a0/session-create.json' -PathType Leaf)) { throw 'Stage the 49.6.0 player preview first.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
$ErrorActionPreference = 'Stop'
$taskUnitReport = Join-Path (Get-Location).Path ('.local/unit-reproduction-' + [guid]::NewGuid().ToString('N'))
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -NoTraceServer '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False' '-ini:Engine:[ConsoleVariables]:HomeScreen.EnableHomeScreen=0' -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$taskUnitReport" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Unit+Warhammer.LiveCore.Camera.' '-TestExit=Automation Test Queue Empty'
if ($LASTEXITCODE -ne 0) { throw 'Native Unit process failed. Preserve its report/logs.' }
$taskUnitResult = Get-Content -LiteralPath (Join-Path $taskUnitReport 'index.json') -Raw | ConvertFrom-Json
$taskExpected = @(Select-String -Path Source/WarhammerClient/Private/LiveCore/*Tests.cpp,Source/WarhammerClient/Private/Tests/LiveCoreCameraTests.cpp,Source/WarhammerClient/Private/WarhammerClientGameMode.cpp -Pattern '"(Warhammer\.LiveCore\.(?:Unit|Camera)\.[^"]+)"' | ForEach-Object { $_.Matches[0].Groups[1].Value })
if ($taskExpected.Count -ne 567 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P10-C496 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

For packaged Attach start the [separate 49.6.0 server](#separate-server), then run this command in terminal 2. Stop the server with Enter after the test and check for normal termination. Use a new server for V2.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE) { throw 'Check the client revision.' }
$expectedSource = '63cec41dc91e71f96badce5a83d8f8d9ca3d9b20'
if ($LASTEXITCODE -or $candidate -cne $expectedSource) { throw 'Use the exact integrated player branch revision.' }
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
$expectedSource = '63cec41dc91e71f96badce5a83d8f8d9ca3d9b20'
if ($LASTEXITCODE -or $candidate -cne $expectedSource) { throw 'Use the exact integrated player branch revision.' }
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


## Default host and delayed viewer

After building the Editor, use a separate PowerShell 7 terminal at this repository’s root with port 19159 free. The host must select the default 49.4.0. The observer uses separate Attach credentials for two disposable sessions. Require a clean native test, unchanged histories and a normal owned stop. Keep the receipt private.

```powershell
$ErrorActionPreference = 'Stop'
$receiptPath = Join-Path (Get-Location).Path ('.local/p7status494-' + [guid]::NewGuid().ToString('N') + '.json')
$hostRecord = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -Port 19159
try {
    $identity = Get-Content -LiteralPath $hostRecord.receiptPath -Raw | ConvertFrom-Json
    if (!$hostRecord.owned -or $identity.contractVersion -cne '49.4.0') { throw 'Check default host.' }
    foreach ($mode in 'Prepare','Native','Verify') {
        & ./tests/migration/Test-DelayedSpectatorLive494.ps1 -Mode $mode -ReceiptPath $receiptPath
    }
} finally {
    if ($hostRecord.owned) {
        $stopped = & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $hostRecord.receiptPath -GraceSeconds 15
        $final = Get-Content -LiteralPath $hostRecord.receiptPath -Raw | ConvertFrom-Json
        if ($stopped.status -cne 'STOPPED' -or $stopped.forcedTermination -or !$final.stopCleanup.allExited) { throw 'Check cleanup.' }
    }
}
```

## Dedicated setup tests

After compiling the Editor and preparing the host, run the following three tests separately. Use a clean terminal each time and set `$name` to the exact test shown. Confirm a single creation and start per game, no reserve command and normal shutdown. Retain the reports locally and keep all credentials and game identifiers private.

1. `Warhammer.LiveCore.Integration.RealSessionAction` selects A Grievous Blow and Bring It Down. Expect one player command.
2. `Warhammer.LiveCore.Integration.ReopenSessionAction` checks B waiting, reopens as A and rejects a stale button. Select Assassination and Bring It Down. Expect one player command.
3. `Warhammer.LiveCore.Integration.LocalPlayerHandoffAction` checks A Grievous Blow and Assassination as A, then Tactical as B. Expect two player commands, hidden choices until reveal and no button at battle formations.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE) { throw 'Check the client revision.' }
$expectedSource = '63cec41dc91e71f96badce5a83d8f8d9ca3d9b20'
if ($LASTEXITCODE -or $candidate -cne $expectedSource) { throw 'Use the exact integrated player branch revision.' }
if ($LASTEXITCODE -or !(Test-Path -LiteralPath './Content/RuntimeData/Core/275cd2ffc4c140373a54a3c5062a9801fdf471a0/session-create.json' -PathType Leaf)) { throw 'Stage the 49.6.0 player preview first.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
$project = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$run = Join-Path (Get-Location).Path ('.local/client496-live-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$name = 'Warhammer.LiveCore.Integration.RealSessionAction'
$pin = '275cd2ffc4c140373a54a3c5062a9801fdf471a0'
$build = 'warhammer40k-core-v2:runtime-tree-sha256-v1:4cf06a0aa748abb56c7b4465422ade4446a21736b3888fa1bb18c7494bacbccd'
$server = $null
$saved = @{}
foreach ($key in 'WH_CORE_BASE_URL','WH_LIVE_CORE_TEST_URL','WH_CORE_ADMIN_TOKEN','WH_CORE_PLAYER_TOKEN','WH_CORE_PLAYER_B_TOKEN') {
    $saved[$key] = [Environment]::GetEnvironmentVariable($key, 'Process')
}
if ($null -ne $env:WH_CORE_SPECTATOR_TOKEN) { throw 'Use a clean player shell.' }
try {
    $server = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -CoreVersion 49.6.0 -Port 19159
    if (!$server.owned -or $server.status -cne 'READY' -or $server.endpoint -cne 'http://127.0.0.1:19159/') { throw 'Check Managed host readiness.' }
    $record = Get-Content -LiteralPath $server.receiptPath -Raw | ConvertFrom-Json
    if (!$record.owned -or $record.status -cne 'READY' -or $record.contractVersion -cne '49.6.0' -or
        $record.coreCommit -cne $pin -or $record.runtimeBuildId -cne $build -or $record.runtimeResourceCount -ne 3617 -or
        !$record.health.authenticated -or $record.health.httpStatus -ne 200) { throw 'Check the dedicated host identity.' }
    $env:WH_LIVE_CORE_TEST_URL = $server.endpoint.TrimEnd('/')
    $options = @($project, '-NullRHI', '-NoTraceServer', '-ini:Engine:[ConsoleVariables]:HomeScreen.EnableHomeScreen=0', '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False', '-RenderOffScreen', '-unattended', '-nosplash', '-nosound', '-NoCrashDialog',
        '-NoLiveCoding', '-HttpNoProxy=127.0.0.1', '-WarhammerCoreVersion=49.6.0', "-ReportExportPath=$run\report",
        "-abslog=$run\editor.log", "-ExecCmds=Automation RunTests $name", '-TestExit=Automation Test Queue Empty')
    $quoted = ($options | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $client = Start-Process -FilePath $editor -ArgumentList $quoted -WorkingDirectory (Get-Location).Path -WindowStyle Hidden -PassThru
    try {
        if (!$client.WaitForExit(600000)) {
            if (!$client.HasExited) { $client.Kill($true) }
            throw 'Owned Editor timed out. Retain private logs and discard the game without retrying.'
        }
        if ($client.ExitCode -ne 0) { throw 'Editor process failed.' }
    } finally { $client.Dispose() }
    $result = Get-Content -LiteralPath (Join-Path $run 'report/index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne $name -or
        $result.tests[0].state -cne 'Success' -or $result.tests[0].warnings -ne 0 -or $result.tests[0].errors -ne 0 -or
        $result.failed -ne 0 -or $result.succeededWithWarnings -ne 0 -or $result.notRun -ne 0 -or $result.inProcess -ne 0) {
        throw 'Expected exactly one successful Editor test with no warnings.'
    }
    $result | Select-Object succeeded, failed, notRun
} finally {
    try {
        if ($server -and $server.owned) {
            $closed = & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 15
            if ($closed.status -cne 'STOPPED' -or $closed.forcedTermination) { throw 'Inspect owned host shutdown.' }
            $closed | Select-Object status, forcedTermination
        }
    } finally {
        foreach ($key in $saved.Keys) { [Environment]::SetEnvironmentVariable($key, ($saved[$key] ?? [NullString]::Value), 'Process') }
    }
}
```

## Managed game

**P10-C496-V1** uses one window for at most ten minutes. Confirm no other host is using port 19159. In a fresh terminal run the following with the receipt from this build. Confirm the running executable is under `current`. If Windows asks for Public access, leave the game open until the desktop owner cancels the prompt. No Public access is required.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE) { throw 'Check the client revision.' }
$expectedSource = '63cec41dc91e71f96badce5a83d8f8d9ca3d9b20'
if ($LASTEXITCODE -or $candidate -cne $expectedSource) { throw 'Use the exact integrated player branch revision.' }
if ($LASTEXITCODE -or !(Test-Path -LiteralPath './Content/RuntimeData/Core/275cd2ffc4c140373a54a3c5062a9801fdf471a0/session-create.json' -PathType Leaf)) { throw 'Stage the 49.6.0 player preview first.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
$ErrorActionPreference = 'Stop'
$publisher = 'C:\SWDev\warhammer\.local\manual-client\tools\Publish-CurrentClient.ps1'
$copyReceipt = (Resolve-Path -LiteralPath (Read-Host 'Full path of the rebuilt package receipt')).Path
$record = Get-Content -LiteralPath $copyReceipt -Raw | ConvertFrom-Json
$build = (git rev-parse HEAD).Trim()
if ($record.sourceHead -cne $build -or (git status --porcelain)) { throw 'Check the runtime revision.' }
$null = & $publisher -CopyReceipt $copyReceipt -SourceHead $build
$checked = & $publisher -CopyReceipt $copyReceipt -SourceHead $build -VerifyOnly
if ($checked.clientExecutable -ine 'C:\SWDev\warhammer\.local\manual-client\current\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe' -or
    $checked.executableSha256 -ine $record.executableSha256) { throw 'Check the installed game.' }
& .\scripts\Start-Client.ps1 -CoreMode Managed -CoreVersion 49.6.0 -Port 19159 -ClientExecutable $checked.clientExecutable
```

1. Choose **Create a game** once. Verify A is acting, the public rosters are populated and only four choices appear. Expect Tactical and all three Fixed pairs from A Grievous Blow, Assassination and Bring It Down. Check that Cleanse is absent. Follow Core’s order. Never repeat an uncertain command.
2. Choose a Fixed pair containing A Grievous Blow once. Check HTTP 200, acceptance, A waiting and no B submission controls. Refresh. Choose **Hand off**, verify the private screen and then **Ready**. Check B cannot see A’s private selections or receipt. Verify B has the same four options.
3. Choose Tactical once as B. Check HTTP 200 and acceptance. Refresh B and hand back to A through the curtain. Confirm the transition to battle formations with no reserve action. Verify both public rosters remain. Close with Alt+F4 and check normal shutdown of the owned 49.6.0 server.

## Attached game

**P10-C496-V2** uses a new [separate server](#separate-server) in terminal 1 and one client window for at most ten minutes. In terminal 2 run the following with the same verified receipt. Check the installed executable and handle any Public access prompt as in V1.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE) { throw 'Check the client revision.' }
$expectedSource = '63cec41dc91e71f96badce5a83d8f8d9ca3d9b20'
if ($LASTEXITCODE -or $candidate -cne $expectedSource) { throw 'Use the exact integrated player branch revision.' }
if ($LASTEXITCODE -or !(Test-Path -LiteralPath './Content/RuntimeData/Core/275cd2ffc4c140373a54a3c5062a9801fdf471a0/session-create.json' -PathType Leaf)) { throw 'Stage the 49.6.0 player preview first.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
$ErrorActionPreference = 'Stop'
$publisher = 'C:\SWDev\warhammer\.local\manual-client\tools\Publish-CurrentClient.ps1'
$copyReceipt = (Resolve-Path -LiteralPath (Read-Host 'Full path of the rebuilt package receipt')).Path
$record = Get-Content -LiteralPath $copyReceipt -Raw | ConvertFrom-Json
$build = (git rev-parse HEAD).Trim()
if ($record.sourceHead -cne $build -or (git status --porcelain)) { throw 'Check the runtime revision.' }
$null = & $publisher -CopyReceipt $copyReceipt -SourceHead $build
$checked = & $publisher -CopyReceipt $copyReceipt -SourceHead $build -VerifyOnly
if ($checked.clientExecutable -ine 'C:\SWDev\warhammer\.local\manual-client\current\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe' -or
    $checked.executableSha256 -ine $record.executableSha256) { throw 'Check the installed game.' }
& .\scripts\Start-Client.ps1 -CoreMode Attach -CoreVersion 49.6.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $checked.clientExecutable
```

1. Create a new game once. Before acting, hand off to B. Verify the privacy screen before every Ready. B should wait with no controls. Return to A and refresh. Check the same four options.
2. Choose Tactical once as A. Wait for HTTP 200 and acceptance. Refresh A, confirm no choices and hand off to B. Confirm no private A selection or receipt is visible. Refresh B and choose the Assassination and Bring It Down pair once. Check HTTP 200 and acceptance.
3. Refresh B. Hand back to A. Check the public rosters and the read-only battle formations stop. Close with Alt+F4. Press Enter in terminal 1 and verify the server survived client exit and then stopped normally.

Both checks block this PR. Codex records UTC, source, build, Core identity, actions, results and private evidence locations. No additional owner verification is required. Keep native Linux open.
