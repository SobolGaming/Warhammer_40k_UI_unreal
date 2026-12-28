# Fire one Scout rifle in reply on Core 49.5.0

Use Windows x64, UE 5.8.3 and PowerShell 7. Keep [49.5.0](../development/p10-core495-runtime.md), [49.4.0 and 49.3.0](../development/p10-core494-runtime.md) in separate installations. Use dedicated disposable games and free loopback ports 19158 and 19159. Keep launch logs, receipts and screenshots private. Never resubmit an uncertain command. A successful Attach health check cannot prove the server version before game creation.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,021,007,622 bytes. The executable SHA-256 is `28ba3525877a8cf049c53338fe3770c554d073cb3a0168fc1483ff1a26e9aa9e`. From a fresh PowerShell 7 terminal use the command below. For a fresh build use the separate rebuilt-package instructions in the guide. Follow [the two game setups](#open-the-two-test-games) first. Each uses a fresh 49.5.0 server.

**V1 and V2** Attach as A to a fresh deployment per check.

On this workstation use the [permanent playtest slot](../plans/unreal-migration-plan.md#windows-playtest-slot) and its local verification tool. With the client closed, the command stages this verified build if needed and checks it again before launch. Keep the build-specific copy for verification and evidence only. Run every packaged check from the verified installation in `current`.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$publisher = 'C:\SWDev\warhammer\.local\manual-client\tools\Publish-CurrentClient.ps1'
$receipt = (Resolve-Path -LiteralPath '.local\development\p5returnone495-outside-copy.json').Path
$build = '7a1d3562f9311218e44469c6f9dca226ab617078'
$null = & $publisher -CopyReceipt $receipt -SourceHead $build
$checked = & $publisher -CopyReceipt $receipt -SourceHead $build -VerifyOnly
if ($checked.clientExecutable -ine 'C:\SWDev\warhammer\.local\manual-client\current\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe' -or
    $checked.executableSha256 -ine '28ba3525877a8cf049c53338fe3770c554d073cb3a0168fc1483ff1a26e9aa9e') { throw 'Check the installed game before proceeding.' }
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
$taskLogs = Join-Path (Get-Location).Path ('.local/p5returnone495-editor-' + [guid]::NewGuid().ToString('N'))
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
if ($taskExpected.Count -ne 516 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P5-RETURN-ONE495 source.' }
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

Run four fresh games. Each starts at creation. Check the placement refusal, replay, correction and both private views. These full routes include the earlier setup cases. Count each full route once. In the two Fixed games require at least two eligible rifles for B and the exact single selection in step 41. Record incomplete runs separately.

1. `Warhammer.LiveCore.Setup.PairReturnOneScoutFirst495` with Scouts first and a direct Scout move into range.
2. `Warhammer.LiveCore.Setup.PairReturnOneDeepFirst495` with Deep Strike deployed first and a direct Scout move.
3. `Warhammer.LiveCore.Setup.FixedMovementScoutFirst495` with Tactical B as a control.
4. `Warhammer.LiveCore.Setup.TacticalDrawADeepFirst495` with Tactical A as a control.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$project = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$run = Join-Path (Get-Location).Path ('.local/formations495-live-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$name = 'Warhammer.LiveCore.Setup.PairReturnOneScoutFirst495'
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
        if (!$client.WaitForExit(2700000)) {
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

**Deployment.** For the timed runs, use the [dedicated Editor block](#dedicated-setup-tests) in terminal 1. Replace the test name with `Warhammer.LiveCore.Setup.PairScoutRangeScoutFirst495` for V1 or `Warhammer.LiveCore.Setup.PairScoutRangeDeepFirst495` for V2. Add `$null = Read-Host 'Press Enter after closing the client and checking host health'` immediately after `$result | Select-Object succeeded, failed, notRun` inside the `try` block. This block starts its own server, checks placement refusal, replay and correction, and completes deployment through step 7. A’s first redeployment is still pending. Leave this terminal open.

**Initial history receipt for both layouts.** Before **any** action in step 8, use the terminal 3 block under V2 containing `--prepare-pair-range` exactly once. Supply the private Session ID including the `session-` prefix at the hidden prompt. The Session ID is available in the dedicated host’s access log at `$record.stderr`, or under Session when playing manually. This reads both deployed boards. It submits no passes or moves. Keep that PowerShell terminal and its `$receipt` for this game only.

**Timed run.** With this receipt saved, Codex uses a workstation helper to send 15 public commands for steps 8–21, ending at A’s five pending rifle groups. Verify both histories. Only then launch the package in terminal 2 and open the existing game as A. Inspect both views and the result of step 21. Continue at step 22. Start the matching terminal 3 history verifier before selecting a group and keep it running through both volleys. Do not replay the prepared commands.

**Interactive reproduction.** To reproduce with the same Editor deployment, open the package as A at step 7 before the first pass. Capture the initial receipt as above, then play steps 8–21 yourself in the same client. Alternatively, use the [separate server](#separate-server) in terminal 1 and create the game in the package from step 1. Follow V1 or the alternate V2 order through step 7, capture the receipt, then play the remaining steps. Both interactive routes use the numbered controls below without the local preparation helper.

After the final history check, close the package normally, check Attach health in terminal 3 and press Enter in terminal 1 to stop the host. Managed startup is tested separately.

[Automated checks](../plans/evidence/2026-12-27-p5returnone495-native.json) and [P5-RETURN-ONE495-V1 and V2](../plans/evidence/2026-12-27-p5returnone495-visible.json) passed. Reproduction is optional.

## P5-RETURN-ONE495-V1 — First rifle group

With the chosen server ready in terminal 1, launch the package from terminal 2.

Use the [verified Windows launch command](#verified-windows-copy) for this run. Check that it identifies the intended build before opening the session.

1. Create one game. As A choose Fixed Assassination and Bring It Down. Hand off through the privacy screen. As B choose Fixed Assassination and Bring It Down. Check both revealed mission pairs. Hand back to A. Wait for HTTP 200 after each submission.
2. Check A’s reserve choices include completion, Deep Strike and Strategic Reserves. Check 0 of 1,000 points and the two contributions of 0 and 300. Declare Strategic Reserves once. Refresh. Confirm the new offer has only completion and Deep Strike, with 300 points already declared.
3. Hand off to B and verify the waiting view has no reserve controls. Return to A and check the same two choices. Choose Complete Reserve Declarations. Refresh and check that A waits with 14 unplaced models. Hand off to B through the privacy screen.
4. Select B’s Scouts. Enter X, Y and facing in issued order. Review the five poses below in inches and degrees and confirm once. Check HTTP 200, five placed, nine unplaced. Pass back to A. Only use these instructions for a fresh game with the specified declarations.

| Model | B Scouts | A Scouts | A Deep Strike |
| --- | --- | --- | --- |
| 1 | 1, 17, 180 | 1, 43, 0 | 2, 50, 0 |
| 2 | 1, 15.2, 180 | 1, 44.8, 0 | 2, 51.8, 0 |
| 3 | 1, 13.4, 180 | 1, 46.6, 0 | 2, 53.6, 0 |
| 4 | 2.8, 17, 180 | 2.8, 43, 0 | — |
| 5 | 2.8, 15.2, 180 | 2.8, 44.8, 0 | — |

5. Choose A’s Scouts first. Enter their five poses from the table, review and confirm once. Wait for acceptance and check ten placed, four unplaced. Refresh A. Expect a single deployment choice for Deep Strike. Select it once.
6. Begin editing, then hand off to B while placement is pending. Check the privacy screen, waiting view without a draft and unchanged board. Pass back to A. Enter the remaining three Deep Strike models using the table above. Review, cancel and review again.

7. Confirm once and check HTTP 200. Refresh A. Verify 13 placed, one in reserve and a single Complete Redeploys control. Hand off to B and refresh. Verify the waiting view with no controls. Return to A through the privacy screen. Before step 8 in either game, save the initial history receipt in terminal 3 as described above.
8. Submit Complete Redeploys once as A. Wait for HTTP 200. A must wait for B. Hand off and check B’s copy has one Complete Redeploys option. Refresh and verify the same option remains.
9. Submit it once as B. Verify HTTP 200. Refresh both views through private handoff. Check that redeployment is complete, the board remains unchanged and only A can complete pre-battle actions.
10. Refresh A. Hand off to B and back. Verify B waits and A has one Complete Pre-battle Actions control. Submit it once as A. Check HTTP 200 and that A waits. Hand off and refresh B. Confirm the same 13 models and one reserve. Do not move any Scout.
11. Use Complete Pre-battle Actions once as B. Check HTTP 200. Inspect the refreshed views for both players. Verify A reaches round-one Movement with 1 CP and 0 VP each. Check 13 placed, one unplaced, A’s Scouts ready to select and B waiting.
12. Select A’s Scouts once. Check HTTP 200. Refresh, hand off to B and confirm B cannot issue orders. Return to A, check both Remain Stationary and Normal Move, and choose Normal Move. Verify all five starting poses. Hand off once more and check that B sees no editable paths. Return to A.
13. Both deployments use the same positions. Enter the following five endpoints in inches, all facing 0°. Use the same model order as in the setup table. Leave waypoints empty.

| Model | X | Y |
| --- | --- | --- |
| 1 | 1 | 37.2 |
| 2 | 1 | 39 |
| 3 | 1 | 40.8 |
| 4 | 2.8 | 39 |
| 5 | 2.8 | 40.8 |

14. Review the five direct paths. Check that only the proposed endpoints have changed.
15. Confirm the direct move once. Require HTTP 200. Check that only A can choose Deep Strike or the reserve vehicle. Refresh A, hand off to B through the privacy screen, refresh B and return to A. Verify the same five endpoints, eight unchanged placements, one reserve, 1 CP and 0 VP each.
16. In V1 select the vehicle, then explicitly choose Remain Stationary. In V2 do this with Deep Strike instead. Require HTTP 200 after each click. Refresh and confirm the other unit alone remains. Repeat the selection and the stationary action for that unit. Require two more HTTP 200 responses. Never submit on B’s behalf.
17. Check that A now waits. Hand off to B and refresh. Confirm B has Fire Overwatch on A’s turn. Check both pairs, all 13 placements, the reserve, CP and VP. Decline Fire Overwatch once for free. Check HTTP 200. Verify B waits and both players still have 1 CP.
18. Hand off to A. Check that A can select the Scouts or skip both shooters. Select the Scouts once. Require HTTP 200 and a Normal Shooting choice. Refresh, hand off to B and back. B must have no action.
19. As A choose Normal Shooting once. Require HTTP 200 and a declaration against B’s Scouts. Select four rifles, starting from the last row in V1. Verify the counter and that review is unavailable. Select the fifth and choose Review selected (5). Verify the single target and all five rifles. Do not confirm yet.
20. In V1 cancel the review after selecting in reverse display order. Check that no attack was submitted, then rebuild the full review. In V2 hand off while reviewing and check the privacy screen. Verify B cannot act. Return to A, refresh and rebuild the full review. Verify that no shot was submitted.
21. Confirm shooting once. Check HTTP 200. Confirm five distinct rifle groups with two attacks each. Refresh and hand off to B. Check B has no group controls. Return to A and verify the same five choices. Confirm 13 models placed, one reserve, four Fixed missions and 1 CP and 0 VP each.
22. Before choosing any group, run the matching V1 or V2 verification command at the end of this page in terminal 3. Leave it running. Wait for confirmation of the five groups.
23. Select the first displayed rifle group in V1 or the last in V2. Check HTTP 200 after every submission. Require A to see the first hit die and a free option to keep it. On the first rifle refresh A, pass to B and back and confirm A sees the same die and group. B must have no private die or command. On later rifles pass control only when the deciding player changes until step 38. Check the privacy curtain and that the player waiting has no action at each change.
24. Keep A’s first hit roll once. Check the separate offer for the second attack. Keep that hit roll once. The values may match. If Core moves straight to the remaining groups, continue at step 29.
25. Keep each wound roll Core offers as A. Check the original attack number, which can start at two. Only A can act. A second offer must name a later attack. Go to step 29 if the group ends.
26. For armour, check A has no die value or controls. Hand off through the privacy screen. Verify B sees the armour die. Keep each armour roll once for free. A remains active. Never assign a die on behalf of Core.
27. When Core asks B to choose a defender, check each available position against the current survivors. Only B can select. Choose the first displayed Scout in V1 or the last in V2. On a second explicit choice for the same rifle, choose the opposite end of the list. If Core assigns a die automatically, check the result without submitting anything.
28. Verify the remaining wounds and any removals against Core’s results. Start with 13 placed and one vehicle in reserve. For each Scout destroyed, expect one fewer placed and one more unplaced in the inspector. Only the vehicle is in reserve. All survivors must stay in position. A model already removed cannot appear as a new defender. If Core interrupts the attack for target replacement, stop. Verify the read-only prompt in both views, record the casualty and preserve the run. Do not decline. Press Enter once in terminal 3 at the pending prompt. Expect an incomplete result identifying `select_target_replacement`. This branch does not establish the remaining rifle sequence.
29. At the next unanswered group choice or after Core selects the final rifle, press Enter once in terminal 3. Require both histories to agree. Expect four remaining groups after the first rifle, then three, then two. Up to that point verify only the selected rifle disappeared, even if the display order changed. After the fourth, verify Core chose the final rifle without any further input.
30. If B still has the screen, check that B cannot act and hand back to A. Check both Fixed pairs, one reserve and 1 CP and 0 VP each. If four, three or two groups remain, only A can select one. Repeat steps 23–30 as A while a group choice remains. Stop if either history fails or the visible state differs.
31. When Core selects the last rifle, check the automatic selection message and A’s first hit die. Repeat steps 24–28 for this last rifle. A wounded or lone defender may take the next die automatically. Check any final casualties, including an empty Scout unit if Core removed the last defender. Hand back to A if necessary. Check that A can choose between Deep Strike and End Shooting. The skip must name only Deep Strike. Press Enter in terminal 3 and wait for both histories to verify this checkpoint.
32. Require both options for A. Highlight Deep Strike and confirm the three placed models. Choose Deep Strike once. Require HTTP 200 and the Normal Shooting offer. Press Enter once in terminal 3 and wait for the verifier to check the selection.
33. Check A’s Normal Shooting offer. Select Normal Shooting once. Check HTTP 200. Core should complete Shooting without an attack by Deep Strike and without skipping any unit. Inspect the next request without answering. Confirm the same positions, surviving Scouts, wounds, one reserved vehicle, four Fixed missions and 0 VP each. Expect one of the following Core requests.

   - A’s Fight can pause for B to choose a coherency casualty with 1 CP each.
   - B’s Command can pause for Insane Bravery with 2 CP each.
   - B can be in Movement with 2 CP each.
   - If B has no Scouts left, check for A’s second Movement phase with 3 CP each.

34. Hand off to B. Verify the result in both views. Press Enter in terminal 3. If Core stopped for another decision or advanced to round two, leave it unanswered, preserve the incomplete run and close normally. This run cannot count as a B Movement check. Continue only when both histories confirm B’s Movement.
35. Expect only B’s surviving Scouts to be selectable. Compare positions and wounds against the attack result. Select the Scouts once. Check HTTP 200 and the movement options. Press Enter in terminal 3 and wait for confirmation.
36. Check that B can keep the same unit in place. Choose Remain Stationary once. Require HTTP 200. Verify the positions, health, model counts, missions, reserve, 2 CP and 0 VP each. Pass to A and inspect the Fire Overwatch offer without answering it. Check that only A has a free decline.
37. With A’s Fire Overwatch still pending, press Enter in terminal 3. Wait for confirmation from both histories. As A decline once for free. Require HTTP 200, B’s Shooting phase and no new damage or movement. Verify both players still have 2 CP and 0 VP each.
38. Refresh A and hand off to B. Confirm A had no Shooting controls. Refresh B. Verify that only B can choose between the surviving Scouts and skipping that unit alone. Press Enter in terminal 3 and wait for confirmation of A’s free decline.
39. Check the survivors, highlight the Scouts and select them once as B. Require HTTP 200. Refresh B, hand off to A and return. Verify only B can choose Normal Shooting. Press Enter once in terminal 3 and wait for both histories.
40. Choose Normal Shooting as B. Check HTTP 200. Compare the surviving bearers, wounds and eligible rifles against A’s Scouts. Require 2 CP and 0 VP each, four Fixed missions and one reserve. If Core completes without attacks, stops for another decision or offers fewer than two eligible rifles, leave the next request unanswered and record an incomplete run. Refresh B, hand off to A, confirm A has no declaration controls, refresh and return to B. Press Enter once in terminal 3 to verify both views before answering.
41. Check that an empty selection cannot be reviewed. In V1 choose the first eligible rifle. In V2 choose the last eligible rifle. Review one shot selection. Verify the bearer, target and two attacks. Do not confirm yet.
42. In V1 cancel the review. Refresh B and check that no attack was submitted. In V2 pass to A while reviewing. Check the privacy curtain, confirm A cannot see or submit the draft and return to B. Refresh. Require a fresh empty selection. Rebuild the same single selection in step 41 and review.
43. Confirm once as B. Require HTTP 200. Check that Core chose A’s Scouts and the only declared rifle automatically. Require B’s first private hit roll immediately. There must be no rifle group decision.
44. Refresh B and check the same face. Hand off to A, confirm A has no die value or controls, refresh A and return to B. Require the same die. Press Enter once in terminal 3 and verify both histories from B’s declaration through the automatic target, automatic group and two hit rolls.
45. As B keep the first hit die once for free. Check the second offer, even if the value is identical. Keep that die once. Keep each issued wound roll separately as B. Check HTTP 200 after each choice and wait for Core’s response. If no save is required, go to step 48.
46. Hand off to A and inspect the armour die. Refresh, pass to B and back and check only A sees the face and can answer. Keep each issued save once. Verify B remains the active player and the next assignment belongs to A.
47. Choose the first eligible A Scout in V1 or the last in V2, even if the save passed. If Core asks again choose the opposite end of the list. If Core automatically assigns a second die to the wounded Scout, verify the result without a second click. Inspect the assigned model, wounds and any removal on the board. Check that B’s models have not changed.
48. Refresh, hand off and check both views. Expect B’s original survivors, A’s remaining wounds and any loss, 0 VP each, four Fixed missions and one vehicle in reserve. Check A’s unanswered Movement decision in round two with 3 CP each. Press Enter once in terminal 3. Require both histories to pass.
49. Verify Shooting ended without skips and the omitted rifles have no new activation. Both views must stay read-only. Record the eligible count, chosen rifle, dice, damage, next phase and final board. Close normally, check host health and stop the server in terminal 1.

## P5-RETURN-ONE495-V2 — Last rifle group

With a fresh 49.5.0 server ready in terminal 1, launch the package from terminal 2.

Use the [verified Windows launch command](#verified-windows-copy) for this run. Check that it identifies the intended build before opening the session.

1. Repeat steps 1–4 in a fresh game. Keep A’s vehicle in Strategic Reserves. This time select Deep Strike first. Enter its three poses from the first table, review and confirm. Check eight placed and six unplaced.
2. Refresh A and choose the remaining Scouts. Repeat steps 6–7 with all five A Scout poses in the first table. With A’s redeployment still pending, find the full Session ID under Session. In a fresh PowerShell 7 terminal 3 check both player views. Enter the ID privately at the hidden prompt. Keep this shell open.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receipt = Join-Path (Resolve-Path -LiteralPath .local).Path ('p4rd495-' + [guid]::NewGuid().ToString('N') + '.json')
python -I -B tests/migration/verify_p4_redeploy495.py --prepare-pair-range $receipt
if ($LASTEXITCODE) { throw 'Check deployment before passing.' }
```

3. Repeat steps 8–15. Use the same direct paths as in V1.
4. Repeat steps 16–49 with Deep Strike held before the vehicle. Use the V2 handoff while reviewing the five rifles.
5. Use only the matching command below at step 22 while the client is open. For V1 use the first command below. For V2 use the second. Keep the same terminal and receipt open. Wait for the verifier before starting each group. Core retains a limited history.

**V1 only**

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify-pair-return-one-scout-first $receipt
if ($LASTEXITCODE) { throw 'Check both histories for the Scouts-first deployment.' }
```

**V2 only**

```powershell
python -I -B tests/migration/verify_p4_redeploy495.py --verify-pair-return-one-deep-first $receipt
if ($LASTEXITCODE) { throw 'Check both histories for the Deep Strike first deployment.' }
```

**After either check**

```powershell
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
```

Codex runs both checks in sequence, one game window for up to 45 minutes at a time. Keep the actual dice results. Identify any outcome covered only by synthetic tests. If a response is uncertain, stop and preserve the evidence. No owner retest is required.
