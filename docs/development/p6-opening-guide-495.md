# Choose a playable setup from Create a game on Core 49.5.0

Use Windows x64, UE 5.8.3 and PowerShell 7. Keep [49.5.0](../development/p10-core495-runtime.md), [49.4.0 and 49.3.0](../development/p10-core494-runtime.md) in separate installations. Use dedicated disposable games and free loopback ports 19158 and 19159. Keep launch logs, receipts and screenshots private. Never resubmit an uncertain command. A successful Attach health check cannot prove the server version before game creation.

Use the clean integrated player guide branch in the primary checkout after the parent merges. For a fresh build start with [Prepare and compile](#prepare-and-compile).

## Live test selection

[Balanced live testing](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/blob/45a8211778614aff846db9eebf35d3a0bdb02d10/docs/plans/unreal-migration-plan.md#balanced-live-regression) applies. **Balanced slot 9.** The HUD adds suggestions without changing command or visibility rules. Test both deployment orders through the suggested setup, plus the complementary combat and Tactical controls. The next scheduled full run is slot 10.

Required on this candidate under `Warhammer.LiveCore.Setup.` for Core 49.5.0 (4) — `PairReturnHoldDeepFirst495`, `FixedMovementScoutFirst495`, `PairMovementScoutFirst495`, `PairMovementDeepFirst495`. Defer `PairReturnHoldScoutFirst495`, `TacticalDrawADeepFirst495` and the three [attached controls](../development/p5-attached-second-command-495.md#dedicated-setup-tests) to slot 10. Those controls are `AttachedCommanderWreathedSecondCommand495`, `AttachedShadowLordSecondCommand495` and `AttachedShadowLordUseShooter495`. On a full trigger, run all five on this candidate in addition to the four required tests. Use the linked Editor commands on the same integrated source.

The four additional [activation orders](../development/p4-pair-order-495.md#dedicated-setup-tests) in #267 diverge after the shared setup. They fall outside this prompt-only change. Include them if Movement changes or the affected paths are unclear.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,027,887,878 bytes. The executable SHA-256 is `bb468a79338066e4c8a8afe0c95c5547b6a48fca623ad604c86edb46eedde96e`. From a fresh PowerShell 7 terminal use the command below. Follow [the two game setups](#open-the-two-test-games) first. Each uses a fresh 49.5.0 server.

Use Create a game as Player A for both checks. Keep the separate host running until the client has closed.

On this workstation use the [permanent playtest slot](../plans/unreal-migration-plan.md#windows-playtest-slot) and its local verification tool. If another build is installed, restage this milestone’s complete archive there first. Keep the build-specific copy for verification and evidence only. Run every packaged check from the verified installation in `current`.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$publisher = 'C:\SWDev\warhammer\.local\manual-client\tools\Publish-CurrentClient.ps1'
$receipt = (Resolve-Path -LiteralPath '.local\development\p6openingguide495-outside-copy.json').Path
$build = '28902adfbf7533966509c125ee9e29b1e8a9386e'
$checked = & $publisher -CopyReceipt $receipt -SourceHead $build -VerifyOnly
if ($checked.clientExecutable -ine 'C:\SWDev\warhammer\.local\manual-client\current\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe' -or
    $checked.executableSha256 -ine 'bb468a79338066e4c8a8afe0c95c5547b6a48fca623ad604c86edb46eedde96e') { throw 'Check the installed game before proceeding.' }
& .\scripts\Start-Client.ps1 -CoreMode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $checked.clientExecutable
```

## Prepare and compile

The headless Editor commands turn off usage reporting for those processes to avoid unrelated network warnings. Keep the normal warning checks enabled.

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$expectedSource = '28902adfbf7533966509c125ee9e29b1e8a9386e'
$actualSource = git rev-parse --verify HEAD
if ($LASTEXITCODE -or $actualSource -cne $expectedSource) { throw "Use the exact source $expectedSource in the primary checkout." }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout of the specified source.' }
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p6openingguide495-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder outside the checkout and retain the printed receipt path. Close the game first. The workstation helper `Resolve-PlaytestClient.ps1` stages the package in `current` before Resources and verifies the installation before every launch. Stop if validation fails.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$expectedSource = '28902adfbf7533966509c125ee9e29b1e8a9386e'
$actualSource = git rev-parse --verify HEAD
if ($LASTEXITCODE -or $actualSource -cne $expectedSource) { throw "Use the exact source $expectedSource in the primary checkout." }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout of the specified source.' }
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
$expectedSource = '28902adfbf7533966509c125ee9e29b1e8a9386e'
$actualSource = git rev-parse --verify HEAD
if ($LASTEXITCODE -or $actualSource -cne $expectedSource) { throw "Use the exact source $expectedSource in the primary checkout." }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout of the specified source.' }
$taskUnitReport = Join-Path (Get-Location).Path ('.local/unit-reproduction-' + [guid]::NewGuid().ToString('N'))
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -NoTraceServer '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False' '-ini:Engine:[ConsoleVariables]:HomeScreen.EnableHomeScreen=0' -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$taskUnitReport" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Unit+Warhammer.LiveCore.Camera.' '-TestExit=Automation Test Queue Empty'
if ($LASTEXITCODE -ne 0) { throw 'Native Unit process failed. Preserve its report/logs.' }
$taskUnitResult = Get-Content -LiteralPath (Join-Path $taskUnitReport 'index.json') -Raw | ConvertFrom-Json
$taskExpected = @(Select-String -Path Source/WarhammerClient/Private/LiveCore/*Tests.cpp,Source/WarhammerClient/Private/Tests/LiveCoreCameraTests.cpp,Source/WarhammerClient/Private/WarhammerClientGameMode.cpp -Pattern '"(Warhammer\.LiveCore\.(?:Unit|Camera)\.[^"]+)"' | ForEach-Object { $_.Matches[0].Groups[1].Value })
if ($taskExpected.Count -ne 562 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P6-OPENING-GUIDE495 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Use the [Core host check](../development/p10-core495-runtime.md#automated-controls-and-host-checks) on this candidate. Run only its second PowerShell block in a separate terminal and confirm the host stops. Skip its first block. This guide includes the optimized history suite and all offline launcher checks below. Run each suite once. Use the separate server below and run this Attach automation in a fresh second terminal. Stop that server with Enter after the test. Use a new server for each graphical Attach game.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$expectedSource = '28902adfbf7533966509c125ee9e29b1e8a9386e'
$actualSource = git rev-parse --verify HEAD
if ($LASTEXITCODE -or $actualSource -cne $expectedSource) { throw "Use the exact source $expectedSource in the primary checkout." }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout of the specified source.' }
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
$expectedSource = '28902adfbf7533966509c125ee9e29b1e8a9386e'
$actualSource = git rev-parse --verify HEAD
if ($LASTEXITCODE -or $actualSource -cne $expectedSource) { throw "Use the exact source $expectedSource in the primary checkout." }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout of the specified source.' }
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
$expectedSource = '28902adfbf7533966509c125ee9e29b1e8a9386e'
$actualSource = git rev-parse --verify HEAD
if ($LASTEXITCODE -or $actualSource -cne $expectedSource) { throw "Use the exact source $expectedSource in the primary checkout." }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout of the specified source.' }
$server = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -CoreVersion 49.5.0 -Port 19159
try {
    if (!$server.owned -or $server.status -cne 'READY') { throw 'Check readiness.' }
    $null = Read-Host 'Press Enter after the attached client exits'
    $probe = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/'
    if ($probe.status -cne 'ATTACHED_HEALTHY' -or $probe.owned) { throw 'Check attachment.' }
} finally {
    if ($server.owned) { & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 15 | Select-Object status, forcedTermination }
}
$stopped = Get-Content -LiteralPath $server.receiptPath -Raw | ConvertFrom-Json
if ($stopped.status -cne 'STOPPED' -or $stopped.forcedTermination) { throw 'Inspect owned host shutdown.' }
$access = [IO.File]::ReadAllText($stopped.stderr)
$posts = [regex]::Matches($access, '"POST [^"]+HTTP/1[.]1" ([0-9]+)')
$statuses = @($posts | ForEach-Object { $_.Groups[1].Value })
Write-Output ("POST count {0}, HTTP statuses {1}" -f $posts.Count, ($statuses -join ', '))
```

Run the history tests from the repository root before using the server.

The history command below reproduces the original revision only. With later source use the [current history count, digest and command](history-discovery.md#commands) in its place.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$expectedSource = '28902adfbf7533966509c125ee9e29b1e8a9386e'
$actualSource = git rev-parse --verify HEAD
if ($LASTEXITCODE -or $actualSource -cne $expectedSource) { throw "Use the exact source $expectedSource in the primary checkout." }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout of the specified source.' }
python -I -B tests/migration/run_history_tests.py --expected 2024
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

Use one new server per test. Run the following block from a fresh PowerShell 7 terminal. Repeat with each listed name after `Warhammer.LiveCore.Setup.`. Check the issued choices, handoffs, HTTP responses, clean exit and host shutdown.

| Test | Expected behavior |
| --- | --- |
| PairMovementScoutFirst495 and PairMovementDeepFirst495 | A and B see the suggested pair. A sees the vehicle and completion prompts. Both deployment orders still reach Fire Overwatch. |
| PairReturnHoldDeepFirst495 | After Deep Strike deploys first, check Normal Move and combat. B holds fire and A reaches round-two Movement. |
| FixedMovementScoutFirst495 | Tactical B still works. Suggestions never require following them. |

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$expectedSource = '28902adfbf7533966509c125ee9e29b1e8a9386e'
$actualSource = git rev-parse --verify HEAD
if ($LASTEXITCODE -or $actualSource -cne $expectedSource) { throw "Use the exact source $expectedSource in the primary checkout." }
$changes = git status --porcelain
if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout of the specified source.' }
$project = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$run = Join-Path (Get-Location).Path ('.local/p6openingguide495-live-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$name = 'Warhammer.LiveCore.Setup.PairMovementScoutFirst495'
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

[Automated checks](../plans/evidence/2026-12-29-p6openingguide495-native.json) and [P6-OPENING-GUIDE495-V1 and V2](../plans/evidence/2026-12-29-p6openingguide495-visible.json) passed. Reproduction is optional.

## Open the two test games

Use Windows x64 and the same clean build as the automated checks. Allow up to 30 minutes per window. Start the [separate server](#separate-server) in terminal 1 and run the [verified Windows copy](#verified-windows-copy) in terminal 2. The rebuilt launcher is under [Prepare and compile](#prepare-and-compile). Check the running executable is the nested game under `current`. If Windows asks about Public access, the desktop user should cancel the prompt and leave the game open. Resume after it clears.

Perform each case in a new game with a new host. Record the UTC time, package and source, anonymous observations and exit status. Keep all logs and captures private. Check HTTP 200 after each choice. Do not repeat an uncertain command. At each handoff check the privacy screen before Ready. After Ready, check that the previous player's receipt and private selection are hidden. The current player can see their own mission summary.

1. Choose Create a game. As A check the Action prompt suggests Fixed / Assassination and Bring It Down and warns that submitting locks in your choice. Inspect all four enabled options without clicking alternatives. Each choice submits immediately. Refresh and check the prompt remains. Click the suggested pair once in V1 or Tactical once in V2.
2. Verify that the waiting prompt gives A only handoff instructions. Hand off to B. Check the same mission prompt, warning and four enabled options as A. Refresh and recheck them before submitting. The text must give no clue which option A took. Click the suggested pair once in V1 or Fixed / Bring It Down and Cleanse once in V2. Before and after Refresh, check that the waiting prompt gives B only handoff instructions, with no reserve choices or advice.
3. Hand off to A. Check that the prompt advises reserving the vehicle first and skipping Declare Deep Strike. Confirm that Complete Reserve Declarations appears first, followed by Declare Deep Strike and Declare Strategic Reserves. Check the displayed 0 of 1,000 points and the contributions of 0 and 300. Refresh and recheck the advice, options and totals. Pass to B and verify the same waiting instructions with no reserve choices or advice. Return to A and recheck the vehicle advice, options and totals.
4. **V1** submit Declare Strategic Reserves once. Check 300 points declared, only completion and Deep Strike still available and the advice to complete before handing off to B. As A, refresh and recheck the advice, options and total. Pass to B. Verify the same waiting instructions with no reserve choices, totals or completion advice. Return to A and recheck the completion advice, two options and 300 points. Submit Complete Reserve Declarations once. Pass to B. Inspect B's enabled deployment choice for the five Scouts without clicking it. Leave the offer unanswered.
5. **V2** submit Complete Reserve Declarations directly at zero points. Verify the read-only deployment with 14 unplaced models. Hand off to B. Check deployment stays read-only.
6. In both cases refresh as B, return to A and refresh. Verify neither mission nor reserve suggestions remain and no placement was submitted. Close with Alt+F4. In terminal 1 press Enter. Check the Attach probe, normal server shutdown and no forced termination. After the server closes, expect six POSTs in V1 and five in V2. Create a game sends a creation request (HTTP 201) and an automatic start command (HTTP 200). Expect four further commands in V1 and three in V2, each with HTTP 200.
