# Complete round one after B’s Scout move on Core 49.5.0

Use Windows x64, UE 5.8.3 and PowerShell 7. Keep [49.5.0](../development/p10-core495-runtime.md), [49.4.0 and 49.3.0](../development/p10-core494-runtime.md) in separate installations. Use dedicated disposable games and free loopback ports 19158 and 19159. Keep launch logs, receipts and screenshots private. Never resubmit an uncertain command. A successful Attach health check cannot prove the server version before game creation.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,021,597,958 bytes. The executable SHA-256 is `d8f75484861d547aa012c2ae9faad462150a023b4cc04091362ab466a2575b21`. From a fresh PowerShell 7 terminal use the command below. For a fresh build use the separate rebuilt-package instructions in the guide. Follow [the two game setups](#open-the-two-test-games) first. Each uses a fresh 49.5.0 server.

For both checks attach as A after A has kept all three units stationary and before B’s first Fire Overwatch decline.

On this workstation use the [permanent playtest slot](../plans/unreal-migration-plan.md#windows-playtest-slot) and its local verification tool. With the client closed, the command stages this verified build if needed and checks it again before launch. Keep the build-specific copy for verification and evidence only. Run every packaged check from the verified installation in `current`.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$publisher = 'C:\SWDev\warhammer\.local\manual-client\tools\Publish-CurrentClient.ps1'
$receipt = (Resolve-Path -LiteralPath '.local\development\p5bnormalend495-outside-copy.json').Path
$build = 'eee778c89c3f9d2dc59f0c66fc811df2d1ab767f'
$null = & $publisher -CopyReceipt $receipt -SourceHead $build
$checked = & $publisher -CopyReceipt $receipt -SourceHead $build -VerifyOnly
if ($checked.clientExecutable -ine 'C:\SWDev\warhammer\.local\manual-client\current\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe' -or
    $checked.executableSha256 -ine 'd8f75484861d547aa012c2ae9faad462150a023b4cc04091362ab466a2575b21') { throw 'Check the installed game before proceeding.' }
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
$taskLogs = Join-Path (Get-Location).Path ('.local/p5bnormalend495-editor-' + [guid]::NewGuid().ToString('N'))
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
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False' '-ini:Engine:[ConsoleVariables]:HomeScreen.EnableHomeScreen=0' -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$taskUnitReport" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Unit+Warhammer.LiveCore.Camera.' '-TestExit=Automation Test Queue Empty'
if ($LASTEXITCODE -ne 0) { throw 'Native Unit process failed. Preserve its report/logs.' }
$taskUnitResult = Get-Content -LiteralPath (Join-Path $taskUnitReport 'index.json') -Raw | ConvertFrom-Json
$taskExpected = @(Select-String -Path Source/WarhammerClient/Private/LiveCore/*Tests.cpp,Source/WarhammerClient/Private/Tests/LiveCoreCameraTests.cpp,Source/WarhammerClient/Private/WarhammerClientGameMode.cpp -Pattern '"(Warhammer\.LiveCore\.(?:Unit|Camera)\.[^"]+)"' | ForEach-Object { $_.Matches[0].Groups[1].Value })
if ($taskExpected.Count -ne 529 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P5-B-NORMAL-END495 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [host and launcher controls](../development/p10-core495-runtime.md#automated-controls-and-host-checks) on this candidate. Use the separate server below and run this Attach automation in a fresh second terminal. Stop that server with Enter after the test. Use a new server for each graphical Attach game.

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

## Reproduce the offline checks

From the Unreal checkout, use PowerShell 7 with Python on PATH. These commands check the history verifiers and launcher controls without starting Unreal or a Core server.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
python -I -B -m unittest discover -s tests/migration -p 'test_prepare_*.py'
if ($LASTEXITCODE) { throw 'History verifier tests failed.' }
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

Run four fresh games. Each starts at creation. Check the placement refusal, replay, correction and both private views. These full routes include the earlier setup cases. Count each full route once.

1. `Warhammer.LiveCore.Setup.PairBNormalEndScoutFirst495` with Scouts first and a rejected B Scout path followed by correction.
2. `Warhammer.LiveCore.Setup.PairBNormalEndDeepFirst495` with Deep Strike deployed first and a direct B Scout move.
3. `Warhammer.LiveCore.Setup.FixedMovementScoutFirst495` with Tactical B as a control.
4. `Warhammer.LiveCore.Setup.TacticalDrawADeepFirst495` with Tactical A as a control.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$project = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$run = Join-Path (Get-Location).Path ('.local/formations495-live-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$name = 'Warhammer.LiveCore.Setup.PairBNormalEndScoutFirst495'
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

## Open the two test games

Use a fresh Core 49.5.0 host per run. Keep session IDs private. Never paste them into commands or publish them in evidence. Use the same client after the first graphical action. The time limit applies to the game window.

**Deployment.** For the timed runs, use the [dedicated Editor block](#dedicated-setup-tests) in terminal 1. Replace the test name with `Warhammer.LiveCore.Setup.PairDeploymentScoutFirst495` for V1 or `Warhammer.LiveCore.Setup.PairDeploymentDeepFirst495` for V2. Add `$null = Read-Host 'Press Enter after closing the client and checking host health'` immediately after `$result | Select-Object succeeded, failed, notRun` inside the `try` block. This block starts its own server, checks placement refusal, replay and correction, and completes deployment through step 7. A’s first redeployment is still pending. Leave this terminal open.

**Initial history receipt for both layouts.** Before **any** action in step 8, use the terminal 3 block under V2 containing `--prepare-pair` exactly once. Supply the private Session ID including the `session-` prefix at the hidden prompt. The Session ID is available in the dedicated host’s access log at `$record.stderr`, or under Session when playing manually. This reads both deployed boards. It submits no passes or moves. Keep that PowerShell terminal and its `$receipt` for this game only.

**Timed run.** With this receipt saved, Codex uses a workstation helper to send ten public commands for steps 8–15, ending after A holds all three units, with B’s first Fire Overwatch unanswered. Verify both histories. Only then launch the package in terminal 2 and open the existing game as A. Inspect both views and the result of step 15. Continue at step 16. Do not replay the prepared commands.

**Interactive reproduction.** To reproduce with the same Editor deployment, open the package as A at step 7 before the first pass. Capture the initial receipt as above, then play steps 8–15 yourself in the same client. Alternatively, use the [separate server](#separate-server) in terminal 1 and create the game in the package from step 1. Follow V1 or the alternate V2 order through step 7, capture the receipt, then play the remaining steps. Both interactive routes use the numbered controls below without the local preparation helper.

After the final history check, close the package normally, check Attach health in terminal 3 and press Enter in terminal 1 to stop the host. Managed startup is tested separately.

[Automated checks](../plans/evidence/2026-12-27-p5bnormalend495-native.json) and [P5-B-NORMAL-END495-V1 and V2](../plans/evidence/2026-12-27-p5bnormalend495-visible.json) passed. Reproduction is optional.

## P5-B-NORMAL-END495-V1 — Rejected detour

1. Create one game. As A choose Fixed Assassination and Bring It Down. Hand off through the privacy screen. As B choose Fixed Assassination and Bring It Down. Check both revealed mission pairs. Hand back to A. Wait for HTTP 200 after each submission.
2. Check A’s reserve choices include completion, Deep Strike and Strategic Reserves. Check 0 of 1,000 points and the two contributions of 0 and 300. Declare Strategic Reserves once. Refresh. Confirm the new offer has only completion and Deep Strike, with 300 points already declared.
3. Hand off to B and verify the waiting view has no reserve controls. Return to A and check the same two choices. Choose Complete Reserve Declarations. Refresh and check that A waits with 14 unplaced models. Hand off to B through the privacy screen.
4. Select B’s Scouts. Enter X, Y and facing in issued order. Review the five poses below in inches and degrees and confirm once. Check HTTP 200, five placed, nine unplaced. Pass back to A. Only use these instructions for a fresh game with the specified declarations.

| Model | B Scouts | A Scouts | A Deep Strike |
| --- | --- | --- | --- |
| 1 | 3, 3, 180 | 2, 50, 0 | 2, 50, 0 |
| 2 | 3, 4.8, 180 | 2, 51.8, 0 | 2, 51.8, 0 |
| 3 | 3, 6.6, 180 | 2, 53.6, 0 | 2, 53.6, 0 |
| 4 | 4.8, 3, 180 | 3.8, 50, 0 | — |
| 5 | 4.8, 4.8, 180 | 3.8, 51.8, 0 | — |

5. Choose A’s Scouts first. Enter their five poses from the table, review and confirm once. Wait for acceptance and check ten placed, four unplaced. Refresh A. Expect a single deployment choice for Deep Strike. Select it once.
6. Begin editing, then hand off to B while placement is pending. Check the privacy screen, waiting view without a draft and unchanged board. Pass back to A. Enter the remaining three models using the first three rows below. Review, cancel and review again.

| Remaining member | X | Y | Facing |
| --- | --- | --- | --- |
| 1 | 2 | 44 | 0 |
| 2 | 2 | 45.8 | 0 |
| 3 | 2 | 47.6 | 0 |
| 4 | 3.8 | 44 | 0 |
| 5 | 3.8 | 45.8 | 0 |

7. Confirm once and check HTTP 200. Refresh A. Verify 13 placed, one in reserve and a single Complete Redeploys control. Hand off to B and refresh. Verify the waiting view with no controls. Return to A through the privacy screen. Before step 8 in either game, save the initial history receipt in terminal 3 as described above.
8. Submit Complete Redeploys once as A. Wait for HTTP 200. A must wait for B. Hand off and check B’s copy has one Complete Redeploys option. Refresh and verify the same option remains.
9. Submit it once as B. Verify HTTP 200. Refresh both views through private handoff. Check that redeployment is complete, the board remains unchanged and only A can complete pre-battle actions.
10. Refresh A. Hand off to B and back. Verify B waits and A has one Complete Pre-battle Actions control. Submit it once as A. Check HTTP 200 and that A waits. Hand off and refresh B. Confirm the same 13 models and one reserve. Do not move any Scout.
11. Use Complete Pre-battle Actions once as B. Check HTTP 200. Inspect the refreshed views for both players. Verify A reaches round-one Movement with 1 CP and 0 VP each. Check 13 placed, one unplaced, A’s Scouts ready to select and B waiting.
12. Select A’s Scouts once. Check HTTP 200. Refresh, hand off to B and verify B cannot issue orders. Return to A and confirm the stationary action remains available for the same unit.
13. Choose Remain Stationary once. Verify HTTP 200, 13 unchanged placements and the reserve intact. Check A’s two remaining units and B’s waiting view. Return to A.
14. Select the vehicle in Strategic Reserves. Check that it has no position and only Remain Stationary is available. Hand off and verify B waits. Return to A, refresh and choose Remain Stationary once. Require HTTP 200 and a single remaining unit, Deep Strike.
15. Select Deep Strike explicitly. Check that only Remain Stationary is available. Use it once. Require HTTP 200, 1 CP and 0 VP each, 13 placed and one still in reserve. Verify A’s turn continues and B has an unanswered Fire Overwatch decision. Refresh and hand off to check both views. Only B can decline. Continue below.
16. Before B answers Fire Overwatch, start the matching [history command](#checkpoints-for-both-runs) in terminal 3. Wait for the first prompt. Leave the verifier running. After a fresh handoff to B, refresh and decline Fire Overwatch once. Check HTTP 200. Keep all four public Fixed cards, 1 CP and 0 VP each. Hand off to A and verify End Shooting covers both eligible units. Do not fire.
17. Use End Shooting once as A. Check HTTP 200. Expect B’s turn in round one, 2 CP and 0 VP each and A waiting. Hand off to B. Refresh and verify B can select only the Scouts.
18. Select B’s Scouts. Check HTTP 200. Hand off to A and back, then refresh. Confirm only B can choose between Remain Stationary and Normal Move. Choose Normal Move once as B. Require HTTP 200 and all five starting poses from step 4. In V1 begin editing, hand off to A and verify there is no editor or private draft. Return to B.
19. Enter the five endpoints below in issued order. All distances are in inches and all five facings stay at 180°. Only in V1, add a waypoint at X 13, Y 1, facing 180° to the first Scout before its endpoint. Review the paths without confirming. Check the starting positions, endpoints and waypoint count. In V2 pass to A during review, verify the privacy curtain, inspect the unchanged board with no draft or confirmation control and return to B. Refresh, rebuild the five direct paths and review.

| Scout | V1 final X | V2 final X | Final Y |
| --- | --- | --- | --- |
| 1 | 1.5 | 2 | 3 |
| 2 | 1.5 | 2 | 4.8 |
| 3 | 1.5 | 2 | 6.6 |
| 4 | 3.3 | 3.8 | 3 |
| 5 | 3.3 | 3.8 | 4.8 |

20. V1 only. Confirm the detour once. Require HTTP 422 for excessive distance, unchanged authoritative positions, no accepted movement and a replacement proposal. On that fresh proposal re-enter the five V1 endpoints without waypoints. Review again.
21. Confirm the direct paths once. Check HTTP 200. Refresh B, hand off through the privacy curtain, refresh A and return to B. Inspect all five moved Scouts, the eight unchanged A models, one reserve vehicle, four Fixed cards, 2 CP and 0 VP each. Check B still owns the turn and A’s Fire Overwatch is unanswered. Only A should have a free decline. In terminal 3 press Enter once before declining. Wait for both histories to reach the second prompt.
22. Hand off to A. Refresh and decline Fire Overwatch once. Check HTTP 200. Both players still have 2 CP, 0 VP and their original Fixed cards. B owns Shooting. A must wait. Pass to B and refresh. Check that End Shooting covers only B’s Scouts.
23. Use End Shooting once as B. Check HTTP 200, 3 CP and 0 VP each and no draw. Pass to A and refresh. Check the round-two Movement choice, all five moved Scouts, eight other unchanged poses, one vehicle in reserve and intact wounds. Hand off to B, check the waiting view, return to A and leave Movement unanswered. At this final stop press Enter once in terminal 3 and wait for confirmation of both histories. Finish with V2 step 5.

## P5-B-NORMAL-END495-V2 — Direct move

1. Repeat steps 1–4 in a fresh game. Keep A’s vehicle in Strategic Reserves. This time select Deep Strike first. Enter its three poses from the first table, review and confirm. Check eight placed and six unplaced.
2. Refresh A and choose the remaining Scouts. Repeat steps 6–7 with all five poses in the second table. With A’s redeployment still pending, find the full Session ID under Session. In a fresh PowerShell 7 terminal 3 check both player views. Enter the full Session ID, including the `session-` prefix, privately at the hidden prompt. Keep this shell open.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receipt = Join-Path (Resolve-Path -LiteralPath .local).Path ('p4rd495-' + [guid]::NewGuid().ToString('N') + '.json')
python -I -B tests/migration/verify_p4_redeploy495.py --prepare-pair $receipt
if ($LASTEXITCODE) { throw 'Check deployment before passing.' }
```

3. Repeat steps 8–13. Select Deep Strike second. Refresh as A, hand off to B and back, then verify that only Remain Stationary is offered. Use it once and check HTTP 200. Verify that only the reserve vehicle remains to select.
4. Select the vehicle. Check that no position or Ingress option appears. Use Remain Stationary once. Require the same end state and handoffs as step 15. Both players must still have their original Fixed cards. Complete steps 16–23 with the V2 endpoints and review handoff. Omit the detour and correction.
5. At the final stop, leave the decision unanswered and close the client. Require a PASS for both histories in terminal 3 before closing. Check the service, then press Enter in terminal 1 to stop the host.

### Checkpoints for both runs

Use one matching command below, starting **before B declines Fire Overwatch in round one**. Core discards old cursors. The verifier keeps each player’s events in memory, reading them separately at B’s offer, at A’s offer and at the final stop. Wait for each prompt before continuing. If it exits early, discard the game and restart on a fresh host.

**V1 only**

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify-pair-b-normal-end-scout-first $receipt
if ($LASTEXITCODE) { throw 'Check both histories for the Scouts-first deployment.' }
```

**V2 only**

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify-pair-b-normal-end-deep-first $receipt
if ($LASTEXITCODE) { throw 'Check both histories for the Deep Strike first deployment.' }
```

**After either check**

```powershell
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
```

Codex runs both checks in sequence, one game window for up to 30 minutes at a time. If a response is uncertain, stop and preserve the evidence. No owner retest is required.
