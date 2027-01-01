# Core 49.6.0 development host

**Version history.** The standalone host switch and default in this record apply only to PR #271. For current preparation, hosting, player and package commands use the [integrated 49.6.0 guide](p10-core496-client.md).

## Live test selection

[Balanced live testing](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/blob/45a8211778614aff846db9eebf35d3a0bdb02d10/docs/plans/unreal-migration-plan.md#balanced-live-regression) applies. **Full slot 10.** The tenth slot and a new runtime require all seven on 49.5.0. Exercise the 49.6.0 host in isolation. Do not use the new runtime for gameplay in this milestone. The next scheduled full run is slot 15.

Required on this candidate under `Warhammer.LiveCore.Setup.` for Core 49.5.0 (7) — `PairReturnHoldDeepFirst495`, `FixedMovementScoutFirst495`, `PairReturnHoldScoutFirst495`, `TacticalDrawADeepFirst495`, `AttachedCommanderWreathedSecondCommand495`, `AttachedShadowLordSecondCommand495`, `AttachedShadowLordUseShooter495`. No scheduled cases deferred. For all seven gameplay controls use the [49.5.0 Editor commands](../development/p5-attached-second-command-495.md#dedicated-setup-tests) on this PR’s integrated source and Editor. Use only that guide’s dedicated tests section. Keep this milestone’s own package, host and visible instructions.

## Scope and compatibility

Use `-Standalone496` only for pre-adoption host verification. Never combine it with `-CoreVersion` or delayed observation. The ordinary preparation, server and client selectors remain limited to 49.5.0, 49.4.0 and default 49.3.0. The player adoption PR must retire 49.3.0 and remove the standalone switch as it adds 49.6.0 to the integrated profiles. Verify the replacement default and remaining delayed observer before retiring the old profile.

Use [`275cd2f`](https://github.com/SobolGaming/Warhammer_40k_AI/commit/275cd2ffc4c140373a54a3c5062a9801fdf471a0) from December 28, 2026 as the next reference. The [comparison from 49.5.0](https://github.com/SobolGaming/Warhammer_40k_AI/compare/5429e04139c7378ed6e5e95ee0ec537a90f53a95...275cd2ffc4c140373a54a3c5062a9801fdf471a0) spans 22 commits and 794 files. This milestone covers the standalone host. Start the client on default 49.3.0 or its existing exact profiles. Never move a session between versions.

I checked the file lists, normalized byte lengths and digests in both [runtime manifests](https://github.com/SobolGaming/Warhammer_40k_AI/blob/275cd2ffc4c140373a54a3c5062a9801fdf471a0/src/warhammer40k_core/_engine_build_manifest.json) and recomputed the two build IDs. The new identity is `warhammer40k-core-v2:runtime-tree-sha256-v1:4cf06a0aa748abb56c7b4465422ade4446a21736b3888fa1bb18c7494bacbccd`. Dependencies, the lock file and the reference server launcher are unchanged. Runtime installation and testing are separate steps.

| Inventory | 49.5.0 | 49.6.0 |
|---|---:|---:|
| Runtime resources including 27 schemas | 3,549 | 3,617 |
| [Contract hashes](https://github.com/SobolGaming/Warhammer_40k_AI/blob/275cd2ffc4c140373a54a3c5062a9801fdf471a0/contracts/manifest.json) verified after normalizing line endings | 187 | 189 |
| Examples bound to schemas | 99 | 101 |
| Registered decisions | 96 | 97 |
| Known external tokens | 98 | 99 |
| Interaction examples | 108 | 109 |
| Interaction kinds | 13 | 13 |
| Proposal kinds | 21 | 22 |
| Parameterized payload kinds | 26 | 27 |
| Live scenarios | 4 | 4 |

Eighteen existing contract hashes changed. All prior example-to-schema bindings remain. The two new examples are [the proposal](https://github.com/SobolGaming/Warhammer_40k_AI/blob/275cd2ffc4c140373a54a3c5062a9801fdf471a0/contracts/examples/decisions/proposals/fight_model_sacrifice.json) and its [parameterized submission](https://github.com/SobolGaming/Warhammer_40k_AI/blob/275cd2ffc4c140373a54a3c5062a9801fdf471a0/contracts/examples/decisions/parameterized/fight_model_sacrifice.json). Only the proposal payload schema changed. OpenAPI changed only the version.

### Opening a game

Both example inputs now offer `a-grievous-blow`, `assassination` and `bring-it-down` for Fixed. The [session-create.json](https://github.com/SobolGaming/Warhammer_40k_AI/blob/275cd2ffc4c140373a54a3c5062a9801fdf471a0/contracts/examples/sessions/session-create.json) SHA-256 is `876a4687d1254f673836d997bde241003d21a67d948f042128f0d082d14dea6c`. The distinct [create-session.json](https://github.com/SobolGaming/Warhammer_40k_AI/blob/275cd2ffc4c140373a54a3c5062a9801fdf471a0/contracts/examples/sessions/create-session.json) digest is `6a11fa3848eaa64e0364eecacc93f9a2f0a1e531e81bfb3b4a55d07912a10a9c`. Preserve 49.5.0 fixture bytes. Do not globally rename mission keys or offer Cleanse as Fixed on 49.6.0. Retain the [earlier HTTP 409](https://github.com/SobolGaming/Warhammer_40k_AI/issues/881) on its own pin.

On 49.5.0 the paid Draught of Terror control stops before submitting Normal Shooting. [Core #902](https://github.com/SobolGaming/Warhammer_40k_AI/issues/902) closed upstream. Confirm the issued action and both player histories on the newer gameplay profile before extending the client.

### New and changed requests

- [Exploding Horrors](https://github.com/SobolGaming/Warhammer_40k_AI/blob/275cd2ffc4c140373a54a3c5062a9801fdf471a0/docs/ADAPTER_DECISION_CONTRACT.md) uses `submit_fight_model_sacrifice` before attacks. Decline with a null target and an empty list. Otherwise require one offered enemy and ordered distinct eligible models. Submit the acting viewer’s proposal request ID and `fight_model_sacrifice`. Core rolls, resolves casualties and interrupts for any allocation or prevention. Preserve the order through these interruptions. The examples alone give no gameplay evidence.
- Check the arrival restrictions and logical terrain area IDs supplied by Core on ingress and Rapid Disembark. For a rejected path blocked by a retained casualty, preserve the completed test reference and request a corrected path for survivors. Leave geometry and eligibility decisions to Core.
- Repeat privacy checks against [Tactical selection changes](https://github.com/SobolGaming/Warhammer_40k_AI/pull/888). Check physical model and roster ownership after [casualties and replay](https://github.com/SobolGaming/Warhammer_40k_AI/pull/901), [physical re-rolls](https://github.com/SobolGaming/Warhammer_40k_AI/pull/904), and [paid re-roll recovery, Command targeting and scoring](https://github.com/SobolGaming/Warhammer_40k_AI/pull/905). Verify the added defensive, reactive movement, weapon and objective stratagems on actual requests before enabling actions.

## Prerequisites

Use Windows x64, PowerShell 7, Git, Python 3.14, uv and UE 5.8.3. Stage the exact clean source for this milestone in the primary checkout before using these commands. Use the primary checkout after integrating the parent. Run the following commands from the clean integrated revision. Prepare [49.3.0 and 49.4.0](../development/p10-core494-runtime.md) and [49.5.0](../development/p10-core495-runtime.md) first. Keep the shared reference checkout unchanged. Reserve loopback ports 19158 and 19159 for these checks. Use a fresh PowerShell session for each host. Keep credentials, receipts, logs, game identifiers and screenshots private. This workstation uses [one fixed test directory](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/blob/05cf44041c19d98efc412a7960f9543974748bb5/docs/plans/unreal-migration-plan.md#windows-playtest-slot) for every packaged test. Keep the owner’s firewall settings intact.

## One-time opt-in preparation

Use an ordinary reference checkout containing the exact object. This example keeps it under ignored development storage. For a fresh clone, use GitHub access through the usual credential manager. Leave an existing reference in place. Run only when both `.local/core-source-49.6.0` and `.local/core-49.6.0` are absent. Preparation requires fresh destinations and never replaces earlier versions.

```powershell
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE -or $candidate -cne '806b6c8f34259dff245ad60e9b48e67917728806') { throw 'Use clean player-independent host source 806b6c8f34259dff245ad60e9b48e67917728806 in the primary checkout.' }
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
$python = & ./.local/core-49.3.0/Scripts/python.exe -I -B -c 'import os, sys; print(os.path.realpath(sys._base_executable))'
if ($LASTEXITCODE) { throw 'Check Python 3.14.' }
& ./scripts/Prepare-CoreDevelopmentRuntime.ps1 -Standalone496 -ReferenceCoreRoot $ref -PythonExecutable $python
```

Expect `INSTALLED_RUNTIME_PASS`. Verify the receipt in `.local/core-49.6.0/.development-provenance.json`, its reference-unchanged flag, the identity above and a clean prepared source. The preparation verifies the installed package in isolation. Keep the full results private.

## Automated controls and host checks

From the repository root run each of the following. Inspect every PASS result. The Python launcher checks use the system Python on Windows. The remaining controls use prepared Python 3.14 environments with JSON Schema and the exact roster dependency. Linux remains untested.

The history command below reproduces the original revision only. With later source use the [current history count, digest and command](history-discovery.md#commands) in its place.

```powershell
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE -or $candidate -cne '806b6c8f34259dff245ad60e9b48e67917728806') { throw 'Use clean player-independent host source 806b6c8f34259dff245ad60e9b48e67917728806 in the primary checkout.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
foreach ($test in 'CoreRuntimeProfiles','StartClient','CoreStartupControls','CoreDevelopmentCredentials','CoreStopControls','ClientPackageGuards','DelayedSpectator') {
    & "./tests/migration/Test-$test.ps1"
}
$history = Join-Path (Get-Location).Path ('.local/development/core496-history-' + [guid]::NewGuid().ToString('N') + '.json')
python -I -B tests/migration/run_history_tests.py --expected 2024 --expected-sha256 aee905c375d44a320e1f6ac0631a6ea8e81652c9e52822cb719983ce296fdfc6 --report $history
if ($LASTEXITCODE) { throw 'Fixture controls failed.' }
python -B -m unittest discover -s tests/migration -p test_start_client.py
if ($LASTEXITCODE) { throw 'Python launcher tests failed.' }
foreach ($suite in 'test_linux_client_package.py','test_e01_boundary.py','test_build_warlord_preset494.py') {
    $envVersion = if ($suite -eq 'test_build_warlord_preset494.py') { '49.4.0' } else { '49.3.0' }
    & "./.local/core-$envVersion/Scripts/python.exe" -I -B "tests/migration/$suite"
    if ($LASTEXITCODE) { throw "Python checks failed in $suite" }
}
```

Use a separate terminal for the following check. Managed verifies the installed package before serving. Attach checks authenticated catalog access to the existing host. Its receipt must leave service identity unverified. Stop only with the Managed receipt. Exit the shell to discard development credentials.

```powershell
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE -or $candidate -cne '806b6c8f34259dff245ad60e9b48e67917728806') { throw 'Use clean player-independent host source 806b6c8f34259dff245ad60e9b48e67917728806 in the primary checkout.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
$server = $null
try {
    $server = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -Standalone496 -Port 19159
    if (!$server.owned -or $server.status -cne 'READY') { throw 'Check owned startup.' }
    $owned = Get-Content -Raw -LiteralPath $server.receiptPath | ConvertFrom-Json
    if ($owned.contractVersion -cne '49.6.0' -or $owned.coreCommit -cne '275cd2ffc4c140373a54a3c5062a9801fdf471a0' -or $owned.runtimeResourceCount -ne 3617 -or $owned.runtimeBuildId -cne 'warhammer40k-core-v2:runtime-tree-sha256-v1:4cf06a0aa748abb56c7b4465422ade4446a21736b3888fa1bb18c7494bacbccd') { throw 'Unexpected host identity.' }
    $probe = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -Standalone496 -Endpoint 'http://127.0.0.1:19159/'
    $check = Get-Content -Raw -LiteralPath $probe.receiptPath | ConvertFrom-Json
    if ($probe.owned -or $probe.status -cne 'ATTACHED_HEALTHY' -or $check.serviceIdentity -cne 'NOT_VERIFIED_BY_ATTACHMENT' -or !$check.health.authenticated -or $check.health.httpStatus -ne 200 -or $check.health.path -cne '/rules-catalog') { throw 'Check attachment.' }
    $null = Get-Process -Id $server.pid -ErrorAction Stop
    $probe | Select-Object status, owned
} finally {
    if ($server -and $server.owned) {
        $closed = & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 15
        if ($closed.status -cne 'STOPPED' -or $closed.forcedTermination) { throw 'Check owner cleanup.' }
        $closed | Select-Object status, forcedTermination
    }
}
```

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,027,896,070 bytes. The executable SHA-256 is `2e8d8fdcc7d2b1bf7aeea43d17392dad203704f3ba2daf619ad26a9bf550ab28`. From a fresh PowerShell 7 terminal use the command below. Follow [the default game check](#default-game-check) after startup. Use the default 49.3.0 runtime.

On this workstation use the [permanent playtest slot](../plans/unreal-migration-plan.md#windows-playtest-slot) and its local verification tool. If another build is installed, restage this milestone’s complete archive there first. Keep the build-specific copy for verification and evidence only. Run every packaged check from the verified installation in `current`.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$publisher = 'C:\SWDev\warhammer\.local\manual-client\tools\Publish-CurrentClient.ps1'
$receipt = (Resolve-Path -LiteralPath '.local\development\core496-outside-copy.json').Path
$build = '806b6c8f34259dff245ad60e9b48e67917728806'
$checked = & $publisher -CopyReceipt $receipt -SourceHead $build -VerifyOnly
if ($checked.clientExecutable -ine 'C:\SWDev\warhammer\.local\manual-client\current\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe' -or
    $checked.executableSha256 -ine '2e8d8fdcc7d2b1bf7aeea43d17392dad203704f3ba2daf619ad26a9bf550ab28') { throw 'Check the installed game before proceeding.' }
& .\scripts\Start-Client.ps1 -CoreMode Managed -Port 19159 -ClientExecutable $checked.clientExecutable
```

## Prepare and compile

The headless Editor commands turn off usage reporting for those processes to avoid unrelated network warnings. Keep the normal warning checks enabled.

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE -or $candidate -cne '806b6c8f34259dff245ad60e9b48e67917728806') { throw 'Use clean player-independent host source 806b6c8f34259dff245ad60e9b48e67917728806 in the primary checkout.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/core496-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder outside the checkout and retain the printed receipt path. Close the game first. The workstation helper `Resolve-PlaytestClient.ps1` stages the package in `current` before Resources and verifies the installation before every launch. Stop if validation fails.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE -or $candidate -cne '806b6c8f34259dff245ad60e9b48e67917728806') { throw 'Use clean player-independent host source 806b6c8f34259dff245ad60e9b48e67917728806 in the primary checkout.' }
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
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable (& $resolveClient -CopyReceipt $copyReceipt -SourceHead $build -Stage) -Mode Resources -CoreVersion 49.5.0
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable (& $resolveClient -CopyReceipt $copyReceipt -SourceHead $build) -Mode Core -CoreMode Managed -CoreVersion '49.5.0' -Port 19158
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable (& $resolveClient -CopyReceipt $copyReceipt -SourceHead $build) -Mode Core -CoreMode Managed -CoreVersion '49.4.0' -Port 19158
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable (& $resolveClient -CopyReceipt $copyReceipt -SourceHead $build) -Mode Core -CoreMode Managed -Port 19158
```

Run the required non-visible Unit and Camera suites against the just-built Editor module. This block defines its own report path and checks the structured result. Preserve any failure. The coordinator uses a bounded owned-process runner for the same command. If this reproduction command does not exit within 40 minutes, stop this owned command, retain its logs and mark the run incomplete.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE -or $candidate -cne '806b6c8f34259dff245ad60e9b48e67917728806') { throw 'Use clean player-independent host source 806b6c8f34259dff245ad60e9b48e67917728806 in the primary checkout.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
$ErrorActionPreference = 'Stop'
$taskUnitReport = Join-Path (Get-Location).Path ('.local/unit-reproduction-' + [guid]::NewGuid().ToString('N'))
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -NoTraceServer '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False' '-ini:Engine:[ConsoleVariables]:HomeScreen.EnableHomeScreen=0' -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$taskUnitReport" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Unit+Warhammer.LiveCore.Camera.' '-TestExit=Automation Test Queue Empty'
if ($LASTEXITCODE -ne 0) { throw 'Native Unit process failed. Preserve its report/logs.' }
$taskUnitResult = Get-Content -LiteralPath (Join-Path $taskUnitReport 'index.json') -Raw | ConvertFrom-Json
$taskExpected = @(Select-String -Path Source/WarhammerClient/Private/LiveCore/*Tests.cpp,Source/WarhammerClient/Private/Tests/LiveCoreCameraTests.cpp,Source/WarhammerClient/Private/WarhammerClientGameMode.cpp -Pattern '"(Warhammer\.LiveCore\.(?:Unit|Camera)\.[^"]+)"' | ForEach-Object { $_.Matches[0].Groups[1].Value })
if ($taskExpected.Count -ne 562 -or (Compare-Object -CaseSensitive $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P10-R496 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

After the standalone 49.6.0 check, close that shell. For packaged Attach use the separate 49.5.0 server below and this automation command in a fresh second terminal. Stop that server with Enter after the test. The default graphical test starts its own 49.3.0 host.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE -or $candidate -cne '806b6c8f34259dff245ad60e9b48e67917728806') { throw 'Use clean player-independent host source 806b6c8f34259dff245ad60e9b48e67917728806 in the primary checkout.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
$ErrorActionPreference = 'Stop'
$resolveClient = 'C:\SWDev\warhammer\.local\manual-client\tools\Resolve-PlaytestClient.ps1'
$copyReceipt = (Resolve-Path -LiteralPath (Read-Host 'Full path of the rebuilt package receipt')).Path
$build = (git rev-parse HEAD).Trim()
if (git status --porcelain) { throw 'Check the runtime revision.' }
$exe = & $resolveClient -CopyReceipt $copyReceipt -SourceHead $build
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $exe -Mode Core -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/'
```

**Rebuilt package.** The verified command above is for a prepared workstation copy. For a new build, keep the complete archive and the versioned copy. The copy step above prints a unique receipt path after comparing every file. With the game closed and your separate test host ready, use the following command in a fresh PowerShell 7 terminal **instead of** the prepared launcher for each run. Enter the printed path when asked. The local publisher stages the build in the fixed test directory, preserves the previous installation on change and verifies the complete installation before launching. Keep the original receipt and executable hash for the original build.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE -or $candidate -cne '806b6c8f34259dff245ad60e9b48e67917728806') { throw 'Use clean player-independent host source 806b6c8f34259dff245ad60e9b48e67917728806 in the primary checkout.' }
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
& .\scripts\Start-Client.ps1 -CoreMode Managed -Port 19159 -ClientExecutable $checked.clientExecutable
```

## Separate server

In terminal 1 start the 49.5.0 server for Attach only. Leave the terminal open until the client exits and Attach is checked.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$candidate = git rev-parse --verify HEAD
if ($LASTEXITCODE -or $candidate -cne '806b6c8f34259dff245ad60e9b48e67917728806') { throw 'Use clean player-independent host source 806b6c8f34259dff245ad60e9b48e67917728806 in the primary checkout.' }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
$ErrorActionPreference = 'Stop'
$server = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -CoreVersion 49.5.0 -Port 19159
try {
    if (!$server.owned -or $server.status -cne 'READY') { throw 'Check readiness.' }
    $null = Read-Host 'Press Enter after the attached client exits'
    $probe = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/'
    if ($probe.status -cne 'ATTACHED_HEALTHY' -or $probe.owned) { throw 'Check attachment.' }
} finally {
    if ($server.owned) { & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 15 | Select-Object status, forcedTermination }
}
```


[Automated checks](../plans/evidence/2026-12-29-core496-native.json) and [P10-R496-V1](../plans/evidence/2026-12-29-core496-visible.json) passed. Reproduction is optional.

## Default game check

Close earlier hosts. Use the verified Windows copy above or the rebuilt launcher with the receipt printed by Prepare and compile. Do not set a Core version for this test. Use one visible window for at most ten minutes. Confirm the running image is the nested executable in `current`. If Windows prompts for Public access, leave the game open for the desktop owner to cancel the prompt. No Public access is required.

1. Choose **Create a game** once. Inspect the first acting player, available setup choices and public rosters. Open Session and check the last HTTP response. Do not answer the opening decision.
2. Refresh once and verify the same player has the same pending decision and neither side spent CP. Close with Alt+F4. Verify the owned host receipt shows 49.3.0 and STOPPED without forced termination.
3. Codex records tester, UTC, source, package and Core identities, observations and private evidence. This check passed. No owner retest is required.
