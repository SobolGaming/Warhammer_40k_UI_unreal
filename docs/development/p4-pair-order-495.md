# Choose which unit activates first on Core 49.5.0

Use Windows x64, UE 5.8.3 and PowerShell 7. Keep [49.5.0](../development/p10-core495-runtime.md), [49.4.0 and 49.3.0](../development/p10-core494-runtime.md) in separate installations. Use dedicated disposable games and free loopback ports 19158 and 19159. Keep launch logs, receipts and screenshots private. Never resubmit an uncertain command. A successful Attach health check cannot prove the server version before game creation.

## Live test selection

[Balanced live testing](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/blob/45a8211778614aff846db9eebf35d3a0bdb02d10/docs/plans/unreal-migration-plan.md#balanced-live-regression) applies. **Full slot 8.** Reopening changes the permitted movement choices. Run all seven for recovery and all six stationary activation orders. Count overlapping controls once. The next scheduled full run is slot 10.

Required on this candidate under `Warhammer.LiveCore.Setup.` for Core 49.5.0 (13) — `PairReturnHoldDeepFirst495`, `FixedMovementScoutFirst495`, `PairReturnHoldScoutFirst495`, `TacticalDrawADeepFirst495`, `AttachedCommanderWreathedSecondCommand495`, `AttachedShadowLordSecondCommand495`, `AttachedShadowLordUseShooter495`, `PairOrderDSV495`, `PairOrderDVS495`, `PairOrderVSD495`, `PairOrderVDS495`, `PairMovementScoutFirst495`, `PairMovementDeepFirst495`. No scheduled cases deferred. For the three attached controls use the [49.5.0 Editor commands](../development/p5-attached-second-command-495.md#dedicated-setup-tests) on this PR’s integrated source and Editor. Use only that guide’s dedicated tests section. Keep this milestone’s own package, host and visible instructions. The four standard controls appear in both guides. Run each once.

The six stationary Editor routes retain A’s selection through refresh and handoff. In [V1](#open-the-two-test-games), reopen the unanswered Scout action in the same game to check what A can do without the selection history. Record this result with V1.

### Coverage comparison for PR #267

Use the clean integrated source commit for this guide on `codex/p4-pair-order-495`, based on `e29292f3dc22c7775507da61509e6f4a7d6c04bb`, and Core 49.5.0 at `5429e04139c7378ed6e5e95ee0ec537a90f53a95`. Record the resolved commit in the PR before execution. This is observation 5 of 5 in the [testing trial](../plans/test-update.md). Slot 8 changes selection recovery after reopening, so it requires a full run. Compare actual and proposed coverage on that run. Record failures, retries, elapsed time and overlapping work. The next periodic full check is slot 10.

- Require 2,024 ordered histories. Keep all 2,019 prior cases and five additions for paired Movement. The history command below checks the ordered digest and writes a fresh report.
- Require 301 offline checks. Compare Editor discovery to the previous 560 Unit and Camera names plus `Warhammer.LiveCore.Unit.Profile.FixedPairOrder495` and `Warhammer.LiveCore.Unit.Profile.FixedPairOrderGuards495`. The 562 sorted case-sensitive names joined with LF and no trailing LF must produce SHA-256 `aeb5580272de5635d76b382cb365eebd0f917e43aaf6d0b2d3d6ba2c6d43b147`. Record execution order separately.
- Include all 13 live games, 16 packaged tests and both desktop checks. Confirm each stationary order with the right deployment and verify handoff, reopening and B’s pending reaction. Keep the five separate [panel checks](defender-panel-pilot.md#reproduce-on-windows-x64) outside the 2,916 automated total. Defer none.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,027,833,606 bytes. The executable SHA-256 is `eccf2289e8ef1f6d033265710d715ed130592b7c3f77d980256894e6e8867fde`. From a fresh PowerShell 7 terminal use the command below. Follow [the two game setups](#open-the-two-test-games) first. Each uses a fresh 49.5.0 server.

Attach as A in both games. Open the separate session at A’s first redeployment. Check the deployment order before choosing any action.

On this workstation use the [permanent playtest slot](../plans/unreal-migration-plan.md#windows-playtest-slot) and its local verification tool. If another build is installed, restage this milestone’s complete archive there first. Keep the build-specific copy for verification and evidence only. Run every packaged check from the verified installation in `current`.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$publisher = 'C:\SWDev\warhammer\.local\manual-client\tools\Publish-CurrentClient.ps1'
$receipt = (Resolve-Path -LiteralPath '.local\development\p4pairorder495-outside-copy.json').Path
$build = 'ceabeb67b4d713bc2019b49b31daaad78369d86c'
$checked = & $publisher -CopyReceipt $receipt -SourceHead $build -VerifyOnly
if ($checked.clientExecutable -ine 'C:\SWDev\warhammer\.local\manual-client\current\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe' -or
    $checked.executableSha256 -ine 'eccf2289e8ef1f6d033265710d715ed130592b7c3f77d980256894e6e8867fde') { throw 'Check the installed game before proceeding.' }
& .\scripts\Start-Client.ps1 -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $checked.clientExecutable
```

## Prepare and compile

The headless Editor commands turn off usage reporting for those processes to avoid unrelated network warnings. Keep the normal warning checks enabled.

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p4pairorder495-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder outside the checkout and retain the printed receipt path. Close the game first. The workstation helper `Resolve-PlaytestClient.ps1` stages the package in `current` before Resources and verifies the installation before every launch. Stop if validation fails.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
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
$ErrorActionPreference = 'Stop'
$taskUnitReport = Join-Path (Get-Location).Path ('.local/unit-reproduction-' + [guid]::NewGuid().ToString('N'))
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -NoTraceServer '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False' '-ini:Engine:[ConsoleVariables]:HomeScreen.EnableHomeScreen=0' -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$taskUnitReport" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Unit+Warhammer.LiveCore.Camera.' '-TestExit=Automation Test Queue Empty'
if ($LASTEXITCODE -ne 0) { throw 'Native Unit process failed. Preserve its report/logs.' }
$taskUnitResult = Get-Content -LiteralPath (Join-Path $taskUnitReport 'index.json') -Raw | ConvertFrom-Json
$taskExpected = @(Select-String -Path Source/WarhammerClient/Private/LiveCore/*Tests.cpp,Source/WarhammerClient/Private/Tests/LiveCoreCameraTests.cpp,Source/WarhammerClient/Private/WarhammerClientGameMode.cpp -Pattern '"(Warhammer\.LiveCore\.(?:Unit|Camera)\.[^"]+)"' | ForEach-Object { $_.Matches[0].Groups[1].Value })
[string[]]$taskNames = $taskUnitResult.tests.fullTestPath
[Array]::Sort($taskNames, [StringComparer]::Ordinal)
$taskBytes = [Text.Encoding]::UTF8.GetBytes(($taskNames -join "`n"))
$taskDigest = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($taskBytes))
if ($taskDigest -ine 'aeb5580272de5635d76b382cb365eebd0f917e43aaf6d0b2d3d6ba2c6d43b147') { throw 'Unexpected native test identity digest.' }
if ($taskExpected.Count -ne 562 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath -CaseSensitive)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P4-PAIR-ORDER495 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Use the [Core host check](../development/p10-core495-runtime.md#automated-controls-and-host-checks) on this candidate. Run only its second PowerShell block in a separate terminal and confirm the host stops. Skip its first block. This guide includes the optimized history suite and all offline launcher checks below. Run each suite once. Use the separate server below and run this Attach automation in a fresh second terminal. Stop that server with Enter after the test. Use a new server for each graphical Attach game.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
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
& .\scripts\Start-Client.ps1 -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $checked.clientExecutable
```

## Separate server

In terminal 1 start the pinned development server. Leave the terminal open until the client exits and Attach is checked.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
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

Run the history tests from the repository root before using the server.

The history command below reproduces the original revision only. With later source use the [current history count, digest and command](history-discovery.md#commands) in its place.

```powershell
$historyReport = Join-Path (Get-Location).Path ('.local/history-' + [guid]::NewGuid().ToString('N') + '.json')
python -I -B tests/migration/run_history_tests.py --expected 2024 --expected-sha256 aee905c375d44a320e1f6ac0631a6ea8e81652c9e52822cb719983ce296fdfc6 --report $historyReport
if ($LASTEXITCODE) { throw 'Check history tests.' }
```

## Check the launchers offline

From the Unreal checkout, use PowerShell 7 with Python on PATH. The history command above runs the fixture checks once. The following commands cover the launchers without starting Unreal or a Core server.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
python -B -m unittest discover -s tests/migration -p test_start_client.py
if ($LASTEXITCODE) { throw 'Python launcher tests failed.' }
foreach ($name in @('Test-CoreRuntimeProfiles','Test-StartClient','Test-CoreStartupControls','Test-CoreDevelopmentCredentials','Test-CoreStopControls','Test-ClientPackageGuards','Test-DelayedSpectator')) {
    $result = & "./tests/migration/$name.ps1"
    if ($result -is [string]) { $result = $result | ConvertFrom-Json }
    if ($result.status -notlike 'PASS*' -or !$result.cases) { throw "Failed $name" }
    "$name passed $($result.cases) checks."
}
```

## Dedicated setup tests

Use the compiled Editor. Run one test per fresh host, replacing the last component of the test name in the block below. Each game starts with creation, deployment, a rejected placement and its replay, then a correction. Count a full route only once. The order of units listed here is their activation order.

| Test following `Warhammer.LiveCore.Setup.` | What to verify |
| --- | --- |
| PairOrderDSV495 | Deep Strike, Scouts, vehicle |
| PairOrderDVS495 | Deep Strike, vehicle, Scouts |
| PairOrderVSD495 | Vehicle, Scouts, Deep Strike |
| PairOrderVDS495 | Vehicle, Deep Strike, Scouts |
| PairMovementScoutFirst495 | Scouts, vehicle, Deep Strike |
| PairMovementDeepFirst495 | Scouts, Deep Strike, vehicle |
| PairReturnHoldScoutFirst495 | Scout-first Normal Move and combat after Scouts deploy first |
| PairReturnHoldDeepFirst495 | Scout-first Normal Move and combat after Deep Strike deploys first |
| FixedMovementScoutFirst495 | Tactical B control |
| TacticalDrawADeepFirst495 | Tactical A control |

The first six tests must leave B’s Fire Overwatch unanswered with 13 placed models, the reserve vehicle, 1 CP and 0 VP each. For a later Scout activation, Normal Move must be absent. Only a proven Scout-first activation offers the current path editor. The last four tests check the existing routes. Complete the three attached tests linked above as well.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$project = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$run = Join-Path (Get-Location).Path ('.local/p4pairorder495-live-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$name = 'Warhammer.LiveCore.Setup.PairReturnHoldScoutFirst495'
$pin = '5429e04139c7378ed6e5e95ee0ec537a90f53a95'
$build = 'warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326'
$server = $null
$saved = @{}
foreach ($key in 'WH_CORE_BASE_URL','WH_LIVE_CORE_TEST_URL','WH_CORE_ADMIN_TOKEN','WH_CORE_PLAYER_TOKEN','WH_CORE_PLAYER_B_TOKEN') {
    $saved[$key] = [Environment]::GetEnvironmentVariable($key, 'Process')
}
if ($null -ne $env:WH_CORE_SPECTATOR_TOKEN) { throw 'Use a clean player shell.' }
try {
    $server = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -CoreVersion 49.5.0 -Port 19159
    if (!$server.owned -or $server.status -cne 'READY' -or $server.endpoint -cne 'http://127.0.0.1:19159/') { throw 'Check Managed host readiness.' }
    $record = Get-Content -LiteralPath $server.receiptPath -Raw | ConvertFrom-Json
    if (!$record.owned -or $record.status -cne 'READY' -or $record.contractVersion -cne '49.5.0' -or
        $record.coreCommit -cne $pin -or $record.runtimeBuildId -cne $build -or $record.runtimeResourceCount -ne 3549 -or
        !$record.health.authenticated -or $record.health.httpStatus -ne 200) { throw 'Check the dedicated host identity.' }
    $env:WH_LIVE_CORE_TEST_URL = $server.endpoint.TrimEnd('/')
    $options = @($project, '-NullRHI', '-NoTraceServer', '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False', '-RenderOffScreen', '-unattended', '-nosplash', '-nosound', '-NoCrashDialog',
        '-NoLiveCoding', '-HttpNoProxy=127.0.0.1', '-WarhammerCoreVersion=49.5.0', "-ReportExportPath=$run\report",
        "-abslog=$run\editor.log", "-ExecCmds=Automation RunTests $name", '-TestExit=Automation Test Queue Empty')
    $quoted = ($options | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $client = Start-Process -FilePath $editor -ArgumentList $quoted -WorkingDirectory (Get-Location).Path -WindowStyle Hidden -PassThru
    try {
        if (!$client.WaitForExit(3600000)) {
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

[Automated checks](../plans/evidence/2026-12-29-p4pairorder495-native.json) and [P4-PAIR-ORDER495-V1 and V2](../plans/evidence/2026-12-29-p4pairorder495-visible.json) passed. Reproduction is optional.

## Open the two test games

Run these checks sequentially. Use a fresh terminal 1 for each case. Allow at most 30 minutes per visible game. Keep private session identifiers out of shell history, public screenshots and reports. The block starts a disposable local host and uses the Editor to reach A’s first redeployment. It replaces the [separate server](#separate-server). Use a separate PowerShell window to inspect the local access log at the path printed by terminal 1. Supply its full session ID, including the `session-` prefix, at the hidden prompt. Keep the server open until the packaged client has closed.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$project = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$run = Join-Path (Get-Location).Path ('.local/p4pairorder495-live-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$case = Read-Host 'Enter V1 or V2'
if ($case -cnotin 'V1','V2') { throw 'Check the case.' }
$name = if ($case -ceq 'V1') { 'Warhammer.LiveCore.Setup.PairDeploymentDeepFirst495' } else { 'Warhammer.LiveCore.Setup.PairDeploymentScoutFirst495' }
$mode = if ($case -ceq 'V1') { '--verify-pair-order-dsv' } else { '--verify-pair-order-vds' }
$pin = '5429e04139c7378ed6e5e95ee0ec537a90f53a95'
$build = 'warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326'
$server = $null
$saved = @{}
foreach ($key in 'WH_CORE_BASE_URL','WH_LIVE_CORE_TEST_URL','WH_CORE_ADMIN_TOKEN','WH_CORE_PLAYER_TOKEN','WH_CORE_PLAYER_B_TOKEN') {
    $saved[$key] = [Environment]::GetEnvironmentVariable($key, 'Process')
}
if ($null -ne $env:WH_CORE_SPECTATOR_TOKEN) { throw 'Use a clean player shell.' }
try {
    $server = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -CoreVersion 49.5.0 -Port 19159
    if (!$server.owned -or $server.status -cne 'READY' -or $server.endpoint -cne 'http://127.0.0.1:19159/') { throw 'Check Managed host readiness.' }
    $record = Get-Content -LiteralPath $server.receiptPath -Raw | ConvertFrom-Json
    if (!$record.owned -or $record.status -cne 'READY' -or $record.contractVersion -cne '49.5.0' -or
        $record.coreCommit -cne $pin -or $record.runtimeBuildId -cne $build -or $record.runtimeResourceCount -ne 3549 -or
        !$record.health.authenticated -or $record.health.httpStatus -ne 200) { throw 'Check the dedicated host identity.' }
    $env:WH_LIVE_CORE_TEST_URL = $server.endpoint.TrimEnd('/')
    $options = @($project, '-NullRHI', '-NoTraceServer', '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False', '-RenderOffScreen', '-unattended', '-nosplash', '-nosound', '-NoCrashDialog',
        '-NoLiveCoding', '-HttpNoProxy=127.0.0.1', '-WarhammerCoreVersion=49.5.0', "-ReportExportPath=$run\report",
        "-abslog=$run\editor.log", "-ExecCmds=Automation RunTests $name", '-TestExit=Automation Test Queue Empty')
    $quoted = ($options | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $client = Start-Process -FilePath $editor -ArgumentList $quoted -WorkingDirectory (Get-Location).Path -WindowStyle Hidden -PassThru
    try {
        if (!$client.WaitForExit(3600000)) {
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
    $receipt = Join-Path (Resolve-Path -LiteralPath '.local').Path ('p4rd495-' + [guid]::NewGuid().ToString('N') + '.json')
    Write-Host 'Use the complete disposable session ID from the private Core access log.'
    Write-Host $record.stderr
    python -I -B tests/migration/verify_p4_redeploy495.py --prepare-pair $receipt
    if ($LASTEXITCODE) { throw 'Check both starting views before opening the game.' }
    $null = Read-Host 'Open the verified client in terminal 2. After all three units hold, close the client and press Enter'
    python -I -B tests/migration/verify_p4_redeploy495.py $mode $receipt
    if ($LASTEXITCODE) { throw 'Inspect the two player histories.' }
    $check = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/'
    if ($check.status -cne 'ATTACHED_HEALTHY' -or $check.owned) { throw 'Check server health.' }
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

In terminal 2 run the [verified Windows copy](#verified-windows-copy) after the receipt is prepared. For a new build use the rebuilt package instructions under [Prepare and compile](#prepare-and-compile). Verify the running image is in `current`. Open the existing game as A with the same private session ID. Wait for HTTP 200 after each command. Never retry a command whose outcome is unclear.

1. Check 13 placed models, one vehicle in Strategic Reserves, four revealed Fixed cards and no Tactical draw. The forward unit at Y 50 is Deep Strike in V1 and Scouts in V2. Refresh A. Hand off to B, verify the privacy screen before Ready and check that B waits. Return to A. Check the privacy screen and absence of prior controls or receipts at every handoff.
2. Choose Complete Redeploys once as A, then once as B. Do the same for Complete Pre-battle Actions as A and B. Refresh B, check the waiting view, then hand off to A. Verify first-round Movement and 1 CP and 0 VP for each player.
3. A sees Deep Strike, Scouts and the vehicle in that order. Check their membership, including the reserve with no board position. After each selection, refresh the action and verify the same selected unit. Pass to B, verify no command is available and return to A. Follow the case below before submitting each hold. Choose Remain Stationary once per unit. No Ingress, path or Normal Move is available in either check. Check that every activated unit stays out of the following list.
4. Follow the selected case.
   - **V1** selects Deep Strike, then Scouts, then the vehicle. Expect Scouts and vehicle after the first hold. After selecting the Scouts and completing step 3’s handoff, leave their action unanswered. With no command in flight or awaiting reconciliation, choose **Session > Return to start**. Check that the board, ID and old controls clear. Enter the same private session ID and choose **Open existing session** as A. Verify the unchanged board, the pending Scout action with only Remain Stationary and no prior command receipt. Hold the Scouts once and verify HTTP 200 and just the vehicle remaining. Record the reopened choice and result in V1’s private evidence. Select and hold the vehicle.
   - **V2** selects the vehicle, then Deep Strike, then Scouts. Expect Deep Strike and Scouts after the first hold and just Scouts after the second. Keep this game open throughout the three holds.
5. After the third hold, refresh A and pass to B. Check B’s Fire Overwatch offer and leave it unanswered. Refresh and return to A. Check the same board, the reserve, points and no unexpected disclosures. Close with Alt+F4. Press Enter in terminal 1. Verify both histories, healthy attachment and normal host shutdown without forced termination.
