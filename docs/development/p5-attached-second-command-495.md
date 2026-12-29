# Choose round-two effects for Be’lakor on Core 49.5.0

Use Windows x64, UE 5.8.3 and PowerShell 7. Keep [49.5.0](../development/p10-core495-runtime.md), [49.4.0 and 49.3.0](../development/p10-core494-runtime.md) in separate installations. Use dedicated disposable games and free loopback ports 19158 and 19159. Keep launch logs, receipts and screenshots private. Never resubmit an uncertain command. A successful Attach health check cannot prove the server version before game creation.

## Live test selection

[Balanced live testing](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/blob/45a8211778614aff846db9eebf35d3a0bdb02d10/docs/plans/unreal-migration-plan.md#balanced-live-regression) applies. **Full slot 7.** Round-specific receipts, missed handoffs and viewer history affect recovery. Run all seven. The next scheduled full run is slot 10.

Required on this candidate under `Warhammer.LiveCore.Setup.` for Core 49.5.0 (7) — `PairReturnHoldDeepFirst495`, `FixedMovementScoutFirst495`, `PairReturnHoldScoutFirst495`, `TacticalDrawADeepFirst495`, `AttachedCommanderWreathedSecondCommand495`, `AttachedShadowLordSecondCommand495`, `AttachedShadowLordUseShooter495`. No scheduled cases deferred.

### Coverage comparison for PR #266

Use the clean integrated source commit for this guide on `codex/p5-attached-second-command-495`, based on `a32848d4a2e5fd407781b1a5fe1564b947fba575`, and Core 49.5.0 at `5429e04139c7378ed6e5e95ee0ec537a90f53a95`. Record the resolved commit in the PR before execution. This is observation 4 of 5 in the [testing trial](../plans/test-update.md). Slot 7 requires full coverage because the round-specific receipts, missed handoffs and viewer history affect recovery. Both selections include every case below. Defer none. Compare against a single full run and record failures, retries, elapsed time and overlapping work separately. Slot 10 is the next periodic full check.

- Require all 2,019 ordered histories. The preceding 2,009 remain and ten `test_second_command_` methods join the attached suite. The history command below checks the ordered digest and writes a fresh report.
- Require all 301 offline checks from the eight suites below. Check the complete Unit and Camera sets against Editor discovery. The previous 559 names plus `Warhammer.LiveCore.Unit.Attached495.RoundTwoChoices` give 560 unique names. The SHA-256 of the case-sensitive sorted names joined with LF and no trailing LF is `811717eade6da9c1f89bf8f897daa839f2ca0ee89a8ab5d3199e20d53823958f`. Retain execution order separately.
- Run all seven named games above, all 16 packaged checks below and both desktop checks. Resolve the two different orders and forms, then confirm A’s unanswered Movement choice. Check both routes, the paid stop and the combined DraughtCommand case.
- Run the five separate [defender panel checks](defender-panel-pilot.md#reproduce-on-windows-x64) for the shared refusal fixture. Keep them outside the 2,903 total. Check both refusal shapes, stale requests and both viewers. Keep all reports private.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,027,664,134 bytes. The executable SHA-256 is `9a4bc69596e31cac72d626e2b864d5d2c06286247a0bf413a374fb4614bcf5cb`. From a fresh PowerShell 7 terminal use the command below. Follow [the two game setups](#open-the-two-test-games) first. Each uses a fresh 49.5.0 server.

Attach as A for V1 or B for V2. Each game starts at A’s attached deployment before any placement for A.

On this workstation use the [permanent playtest slot](../plans/unreal-migration-plan.md#windows-playtest-slot) and its local verification tool. If another build is installed, restage this milestone’s complete archive there first. Keep the build-specific copy for verification and evidence only. Run every packaged check from the verified installation in `current`.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$publisher = 'C:\SWDev\warhammer\.local\manual-client\tools\Publish-CurrentClient.ps1'
$receipt = (Resolve-Path -LiteralPath '.local\development\p5attachedsecondcommand495-outside-copy.json').Path
$build = 'bca5f756b21b76bcd3d44c99cff08a36ec16505a'
$checked = & $publisher -CopyReceipt $receipt -SourceHead $build -VerifyOnly
if ($checked.clientExecutable -ine 'C:\SWDev\warhammer\.local\manual-client\current\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe' -or
    $checked.executableSha256 -ine '9a4bc69596e31cac72d626e2b864d5d2c06286247a0bf413a374fb4614bcf5cb') { throw 'Check the installed game before proceeding.' }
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
$taskLogs = Join-Path (Get-Location).Path ('.local/p5attachedsecondcommand495-editor-' + [guid]::NewGuid().ToString('N'))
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
if ($taskDigest -ine '811717eade6da9c1f89bf8f897daa839f2ca0ee89a8ab5d3199e20d53823958f') { throw 'Unexpected native test identity digest.' }
if ($taskExpected.Count -ne 560 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath -CaseSensitive)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P5-ATTACHED-SECOND-COMMAND495 source.' }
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

Run the [offline history tests](history-discovery.md) from a clean checkout at this revision and validate the new strict roster in the pinned environment before using a server.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$historyReport = Join-Path (Get-Location).Path ('.local/history-' + [guid]::NewGuid().ToString('N') + '.json')
python -I -B tests/migration/run_history_tests.py --expected 2019 --expected-sha256 e976a439ae96a158e145efcf931eb0d4733561cda5b5059b088e74bbbd2a4dcf --report $historyReport
if ($LASTEXITCODE) { throw 'Check the offline tests.' }
& ./.local/core-49.5.0/Scripts/python.exe -I -B -S ./tests/migration/prepare_attached495.py
if ($LASTEXITCODE) { throw 'Check the Core fixture.' }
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

Start with the compiled Editor from the build above and a free port. Run each test in a fresh terminal, one at a time. Let the server stop before the next run. Replace the exact test name in the command below for each subsequent run. Keep reports and logs private.

Run four fresh games. Each starts at creation. Check the placement refusal, replay, correction and both private views. These full routes include the earlier setup cases. Count each full route once. These are standard setup regression games. Use three fresh sessions for the attached group below, two for the free routes and one for the paid Draught stop.

1. `Warhammer.LiveCore.Setup.PairReturnHoldScoutFirst495` with Scouts first and a direct Scout move into rifle range.
2. `Warhammer.LiveCore.Setup.PairReturnHoldDeepFirst495` with Deep Strike first and a direct Scout move into rifle range.
3. `Warhammer.LiveCore.Setup.FixedMovementScoutFirst495` with Tactical B as a control.
4. `Warhammer.LiveCore.Setup.TacticalDrawADeepFirst495` with Tactical A as a control.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$project = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$run = Join-Path (Get-Location).Path ('.local/formations495-live-' + [guid]::NewGuid().ToString('N'))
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
    $options = @($project, '-NullRHI', '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False', '-RenderOffScreen', '-unattended', '-nosplash', '-nosound', '-NoCrashDialog',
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

### Resolving the second Command phase and checking the paid Draught stop in the Editor

Use a fresh server for each of the three tests, one at a time. Copy the pair from each row into the block below. Require one passing test and two verified histories. Complete Shooting as B on both free paths. In round two, switch to Shadow Form first and Pall of Despair after Wreathed in Shadows. After Shadow Lord, switch to Strategic Commander first and Wreathed in Shadows. Stop at A’s unanswered Movement selection. The paid path must stop at the prior Shooting type request. [Core issue #902](https://github.com/SobolGaming/Warhammer_40k_AI/issues/902) records the observed HTTP 409. The client does not send the blocked command. Expect twenty-nine POSTs including creation in each free game and seventeen in the paid game.

The free paths cross Core’s 128-event retention window for both players. A read-only observer starts with the test, collects both authorized histories in memory, and checks them against the final player projections. It cannot recover expired cursors. Discard the game if it fails.

| `$name` | `$verify` |
| --- | --- |
| `Warhammer.LiveCore.Setup.AttachedCommanderWreathedSecondCommand495` | `--verify-commanderwreathedsecondcommand` |
| `Warhammer.LiveCore.Setup.AttachedShadowLordSecondCommand495` | `--verify-shadowlordsecondcommand` |
| `Warhammer.LiveCore.Setup.AttachedShadowLordUseShooter495` | `--verify-shadowlorduseshooter` |

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$project = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$run = Join-Path (Get-Location).Path ('.local/formations495-live-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$name = 'Warhammer.LiveCore.Setup.AttachedCommanderWreathedSecondCommand495'
$verify = '--verify-commanderwreathedsecondcommand'
$pin = '5429e04139c7378ed6e5e95ee0ec537a90f53a95'
$build = 'warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326'
$server = $null
$saved = @{}
foreach ($key in 'WH_ATTACHED495_SESSION','WH_CORE_BASE_URL','WH_LIVE_CORE_TEST_URL','WH_CORE_ADMIN_TOKEN','WH_CORE_PLAYER_TOKEN','WH_CORE_PLAYER_B_TOKEN') {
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
    $receipt = Join-Path (Get-Location).Path ('.local/attached495-' + [guid]::NewGuid().ToString('N') + '.json')
    $python = (Resolve-Path -LiteralPath '.local/core-49.5.0/Scripts/python.exe').Path
    $helper = (Resolve-Path -LiteralPath 'tests/migration/prepare_attached495.py').Path
    if (Select-String -LiteralPath $record.stderr -Pattern '"POST ' -Quiet) { throw 'Use a fresh pinned host.' }
    & $python -I -B -S $helper --fresh-empty-loopback-19159 $receipt
    if ($LASTEXITCODE) { throw 'Stop and retain the setup failure.' }
    $env:WH_ATTACHED495_SESSION = (Get-Content -LiteralPath $receipt -Raw | ConvertFrom-Json).session_id
    $env:WH_CORE_ADMIN_TOKEN = $null
    $env:WH_LIVE_CORE_TEST_URL = $server.endpoint.TrimEnd('/')
    $options = @($project, '-NullRHI', '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False', '-RenderOffScreen', '-unattended', '-nosplash', '-nosound', '-NoCrashDialog',
        '-NoLiveCoding', '-HttpNoProxy=127.0.0.1', '-WarhammerCoreVersion=49.5.0', "-ReportExportPath=$run\report",
        "-abslog=$run\editor.log", "-ExecCmds=Automation RunTests $name", '-TestExit=Automation Test Queue Empty')
    $quoted = ($options | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $observer = $null
    $client = $null
    try {
        if ($verify -cne '--verify-shadowlorduseshooter') {
            $info = [Diagnostics.ProcessStartInfo]::new($python)
            $info.UseShellExecute = $false
            $info.CreateNoWindow = $true
            $info.WindowStyle = 'Hidden'
            foreach ($arg in '-I','-B','-S',$helper,$verify,$receipt) { $info.ArgumentList.Add($arg) }
            $observer = [Diagnostics.Process]::Start($info)
        }
        $client = Start-Process -FilePath $editor -ArgumentList $quoted -WorkingDirectory (Get-Location).Path -WindowStyle Hidden -PassThru
        if (!$client.WaitForExit(900000)) { throw 'Editor timeout. Discard this game.' }
        if ($client.ExitCode -ne 0) { throw 'Editor process failed.' }
        if ($observer -and (!$observer.WaitForExit(90000) -or $observer.ExitCode -ne 0)) {
            throw 'The two histories were not confirmed.'
        }
    } finally {
        foreach ($ownedProcess in $client,$observer) {
            if (!$ownedProcess) { continue }
            try {
                if (!$ownedProcess.HasExited) {
                    $ownedProcess.Kill($true)
                    if (!$ownedProcess.WaitForExit(15000)) { throw 'Inspect test process shutdown.' }
                }
            } finally { $ownedProcess.Dispose() }
        }
    }
    $result = Get-Content -LiteralPath (Join-Path $run 'report/index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne $name -or
        $result.tests[0].state -cne 'Success' -or $result.tests[0].warnings -ne 0 -or $result.tests[0].errors -ne 0 -or
        $result.failed -ne 0 -or $result.succeededWithWarnings -ne 0 -or $result.notRun -ne 0 -or $result.inProcess -ne 0) {
        throw 'Expected exactly one successful Editor test with no warnings.'
    }
    if ($verify -ceq '--verify-shadowlorduseshooter') {
        & $python -I -B -S $helper $verify $receipt
        if ($LASTEXITCODE) { throw 'Check both player checkpoints.' }
    }
    $expectedPosts = if ($verify -ceq '--verify-shadowlorduseshooter') { 17 } else { 29 }
    if (@(Select-String -LiteralPath $record.stderr -Pattern '"POST ').Count -ne $expectedPosts) { throw 'Unexpected command count.' }
    $result | Select-Object succeeded, failed, notRun
} finally {
    try {
        if ($server -and $server.owned) {
            $closed = & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 20
            if ($closed.status -cne 'STOPPED' -or $closed.forcedTermination) { throw 'Inspect owned host shutdown.' }
            $closed | Select-Object status, forcedTermination
        }
    } finally {
        foreach ($key in $saved.Keys) { [Environment]::SetEnvironmentVariable($key, ($saved[$key] ?? [NullString]::Value), 'Process') }
    }
}
```

[Automated checks](../plans/evidence/2026-12-29-p5attachedsecondcommand495-native.json) and [P5-ATTACHED-SECOND-COMMAND495-V1 and V2](../plans/evidence/2026-12-29-p5attachedsecondcommand495-visible.json) passed. Reproduction is optional.

## Open the two test games

Use a fresh server for each case. Finish the standalone Attach control and stop its host first. The following test helper uses the separately prepared [49.5.0 environment](../development/p10-core495-runtime.md) to construct strict rosters, then drives the public API. It creates one disposable game, chooses two Fixed missions for each player, leaves the armies out of reserve, places B’s lone model and selects A’s attached group. Never retry a failed mutation. Discard that host and start fresh.

In terminal 1 run the following block for V1. For V2 use a fresh terminal and change `$verify` to `--verify-shadowlordsecondcommand`. Keep the receipt and Session ID private. Leave this terminal open. The verifier begins reading both authorized histories automatically. Launch the game as soon as the receipt path appears. Wait for the verifier to finish before pressing Enter after closing the client. Use the Session ID field from the local receipt in the client only.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$python = (Resolve-Path -LiteralPath '.local/core-49.5.0/Scripts/python.exe').Path
$helper = (Resolve-Path -LiteralPath 'tests/migration/prepare_attached495.py').Path
$receipt = Join-Path (Get-Location).Path ('.local/attached495-' + [guid]::NewGuid().ToString('N') + '.json')
$server = $null
try {
    $server = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -CoreVersion 49.5.0 -Port 19159
    if (!$server.owned -or $server.status -cne 'READY' -or $server.endpoint -cne 'http://127.0.0.1:19159/') { throw 'Check dedicated host.' }
    $record = Get-Content -LiteralPath $server.receiptPath -Raw | ConvertFrom-Json
    if ($record.coreCommit -cne '5429e04139c7378ed6e5e95ee0ec537a90f53a95' -or
        $record.contractVersion -cne '49.5.0' -or !$record.health.authenticated -or
        (Select-String -LiteralPath $record.stderr -Pattern '"POST ' -Quiet)) { throw 'Use a fresh pinned host.' }
    & $python -I -B -S $helper --fresh-empty-loopback-19159 $receipt
    if ($LASTEXITCODE) { throw 'Stop and retain the failure.' }
    $env:WH_CORE_ADMIN_TOKEN = $null
    Write-Output $receipt
    $verify = '--verify-commanderwreathedsecondcommand'
    & $python -I -B -S $helper $verify $receipt
    if ($LASTEXITCODE) { throw 'Check both player checkpoints.' }
    $null = Read-Host 'Press Enter after the client closes'
    $expectedPosts = 29
    if (@(Select-String -LiteralPath $record.stderr -Pattern '"POST ').Count -ne $expectedPosts) { throw 'Unexpected command count.' }
    $probe = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/'
    if ($probe.status -cne 'ATTACHED_HEALTHY' -or $probe.owned) { throw 'Check attachment.' }
} finally {
    if ($server -and $server.owned) {
        $closed = & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 20
        if ($closed.status -cne 'STOPPED' -or $closed.forcedTermination) { throw 'Inspect shutdown.' }
    }
}
```

1. In terminal 2 use the [verified Windows copy](#verified-windows-copy) or rebuilt launcher for this revision. Check the running image in `current`. If Windows asks about Public access, the desktop user should cancel the prompt and leave the game open. Resume after it clears.
2. Enter the private Session ID, including the `session-` prefix. Open the existing session as A in V1 or as B in V2. Both see the layout, Fixed missions, public rosters and B’s lone model at (40.8, 2.4). Eleven models remain undeployed. At every handoff check the privacy screen before Ready. In V2 refresh as B and verify B has no placement controls, then hand off to A.
3. Check A’s ten circular Bodyguards and oval Leader. Try an incomplete placement and check that it cannot be confirmed. In V1 enter a partial draft, refresh and check that the board has not changed. In V2 hand off during a partial draft. Check that B sees no input, preview or command. Hand back and check that the previous draft cannot be submitted.
4. As A enter the poses in order using inches, with facing zero throughout. The first five Bodyguards have X values 27, 28.1, 29.2, 30.3 and 31.4 and Y 55. Repeat those X values at Y 56.06 for the other five. Set the Leader to (25, 55). Check each base in preview and review the entire list. In V1 use Edit to return to the draft, check that the coordinates are unchanged and review again.
5. Confirm placement once. Wait for HTTP 200 and verify all twelve positions under three physical units. Check the Leader, a Bodyguard and B’s defender. Leave this client open for the order decision. A sees a wait for B in round one, no action and 0 CP on both sides. Refresh and hand off to B.
6. Verify B sees Strategic Commander and Shadow Form as the only first-effect choices. Refresh and check the same two choices. In V2, hand off before choosing. Check that A still waits and the placement is unchanged. Hand back to B.
7. In V1 choose Strategic Commander once. Expect B at 1 CP and A at 0 CP. In V2 choose Shadow Form once and expect both at 0 CP. Wait for HTTP 200. Never retry a command with an uncertain result. Check B sees exactly Wreathed in Shadows, Pall of Despair and Shadow Lord. Verify their labels and source. Refresh and check the same three choices.
8. Hand off to A. Check A has no controls and cannot see B’s private result. Refresh, inspect the same twelve models and command points, then hand back to B. In V1 choose Wreathed in Shadows once. In V2 choose Shadow Lord once. Require HTTP 200 and A’s unanswered Movement choice for the attached unit.
9. Refresh B. Check B cannot select a unit. Hand off to A. Verify A sees one Movement choice for Daemonettes and the Infernal Enrapturess together. In V1 refresh before selecting. In V2 hand back to B, verify no command or private receipt is exposed, refresh and return to A.
10. As A select the unit once. Wait for HTTP 200. Verify only Remain Stationary is available. In V1 refresh. In V2 hand off to B, check B can only wait, refresh and hand back to A. Verify no command or private receipt crosses the curtain.
11. Choose Remain Stationary once. Expect HTTP 200 and B’s Fire Overwatch. Refresh A and check that A has no reaction control. Hand off to B. Check only a free decline is available and the twelve positions remain unchanged. In V1 refresh B before responding. In V2 pass to A, check privacy and the waiting view, refresh and hand back to B.
12. As B choose Decline Fire Overwatch once. Check HTTP 200, Shooting and A’s Draught of Terror offer. Refresh B and confirm that B has no choice to submit. Pass to A. Check the attached unit, 1 CP for A, 2 CP for B and zero VP each. Only A can decline for free or use the stratagem for 1 CP. In V1 refresh A. In V2 hand off to B, inspect the waiting view and return to A.
13. In both games A chooses Decline (0 CP) for Draught of Terror. Wait for HTTP 200. Check A still has 1 CP, B has 2, both have 0 VP and the same twelve positions remain. Refresh A, hand off to B, refresh B and hand back.
14. Select the attached unit once as A and confirm Normal Shooting once when offered. Require HTTP 200 for each action. Core should advance to Charge without attacks. Check the two Warp Surge targets, the Leader and the Bodyguards. Only the free decline may be sent, only by A.
15. In V1 refresh A and check the offer again. In V2 hand off to B, confirm no decline or paid action is available, refresh and return to A. Check the privacy screen at every handoff.
16. Decline Warp Surge once. Require HTTP 200. Check the Fight phase and B’s Binding Shadow offer for the defender. Confirm that A has no control. Refresh A, hand off to B and refresh B. Check the same twelve positions, 1 CP for A, 2 CP for B and 0 VP each. Check only the free decline is available. In V2 hand back to A, confirm the waiting view, refresh and return to B.
17. As B decline Binding Shadow once. Require HTTP 200. Confirm B is active in round one Command. A has 2 CP, B has 3 CP and both have 0 VP. Be’lakor is the only target of Death Denied. Only B can decline. There is no paid option to click.
18. Check each of B’s three numbered offers in order. The first follows Binding Shadow, the second is before Battle-shock and the third follows Command abilities. Refresh B before each decline. In V2 hand off to A at each prompt, check the waiting view, privacy and lack of controls, then hand back and check the number. Click the current free decline once. Wait for HTTP 200 and a fresh prompt before proceeding. Never retry an uncertain submission. The next offer must never submit itself.
19. After the third decline check B’s Movement prompt. Only Be’lakor is selectable. Refresh B. In V2 pass to A, verify the waiting prompt and no button, refresh and return. No model should move. Both players must still have 0 VP. A has 2 CP, B has 3 CP.
20. Click Select Be'lakor once as B. Require HTTP 200. The next prompt must identify Be’lakor and show Advance, Normal Move, both Take To Skies variants and Remain Stationary. Only Remain Stationary has a button. Refresh B and confirm the same controls. In V2 pass to A before holding, verify that none of the actions are selectable, refresh and return to B. Do not expose B’s receipt on A’s screen.
21. Click Remain Stationary once as B. Require HTTP 200. B sees A’s Fire Overwatch with no control. Refresh B and pass to A. Check the privacy screen, then check only A can decline for free. In V2 pass back to B before responding, verify the waiting view, refresh and return to A.
22. Refresh A and click Decline Fire Overwatch (free) once. Wait for HTTP 200. Do not repeat an uncertain submission. Check B’s Shooting choice with no action for A. Refresh A, pass to B, then check Be’lakor and Complete Shooting Phase. Only the latter has a button. In V2 hand back to A before completing Shooting, check the waiting view and privacy, refresh and pass to B.
23. Refresh B and choose Complete Shooting Phase once. Require HTTP 200, round two, A active and B choosing the order at 2 CP for A and 3 CP for B. Refresh B. In V2 hand off to A, check that A waits, refresh A and return to B before choosing. At every handoff check that the private view disappears before Ready and the other player sees no receipt or actions.
24. As B choose Shadow Form first in V1 or Strategic Commander first in V2. Check HTTP 200, A at 2 CP and B at 3 CP in V1 or 4 CP in V2. Check the prompt still names A’s turn and B’s choice. Verify Wreathed in Shadows, Pall of Despair and Shadow Lord. Refresh. In V2 check A’s waiting screen before returning to B.
25. Select Pall of Despair once in V1 or Wreathed in Shadows once in V2. Do not repeat an uncertain submission. Verify HTTP 200 and A’s round-two Movement selection as a read-only prompt. Refresh B, hand off to A, refresh A and return to B. Confirm twelve unchanged positions and wounds, A at 3 CP, B at 5 CP, no VP and no movement controls.
26. Close normally with Alt+F4 and press Enter in terminal 1. Require both player histories to confirm the new order, form, point gains, A’s scoring checkpoint and the unanswered selection. Require twenty-nine POSTs including creation, healthy attachment and normal shutdown. Keep logs and captures private.
