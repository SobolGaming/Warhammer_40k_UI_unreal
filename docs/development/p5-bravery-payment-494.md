# Pay for Insane Bravery on Core 49.4.0

Use Windows x64, UE 5.8.3, PowerShell 7 and the [two prepared Core installations](../development/p10-core494-runtime.md). For launch regressions also [prepare 49.5.0](../development/p10-core495-runtime.md). Keep all session receipts, captures and logs private. Use one local server at a time on free port 19159. Use fresh disposable games. Never retry an uncertain command.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,013,518,598 bytes. The executable SHA-256 is `f142a240c9c3e36ed7d8a3333ca3f0e70d67eacbdc2af978999b51c2e231f0d5`. After the dedicated game setup below in the two terminals, substitute this command for the final two lines in terminal 2. Use one new disposable game.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5bravery2\7b2ced2\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p5bravery2-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p5bravery2-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p5bravery2-client-executable.txt' -Value $taskExe -Encoding utf8
Get-FileHash -LiteralPath $taskExe -Algorithm SHA256
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Resources -CoreVersion 49.4.0
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -CoreVersion '49.4.0' -Port 19158
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -CoreVersion '49.5.0' -Port 19158
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -Port 19158
```

Run the required non-visible Unit and Camera suites against the just-built Editor module. This block defines its own report path and checks the structured result. Preserve any failure. The coordinator uses a bounded owned-process runner for the same command. If this reproduction command does not exit within three minutes, stop this owned command, retain its logs and mark the run incomplete.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUnitReport = Join-Path (Get-Location).Path ('.local/unit-reproduction-' + [guid]::NewGuid().ToString('N'))
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$taskUnitReport" '-ExecCmds=Automation RunTests Warhammer.LiveCore.Unit+Warhammer.LiveCore.Camera.' '-TestExit=Automation Test Queue Empty'
if ($LASTEXITCODE -ne 0) { throw 'Native Unit process failed. Preserve its report/logs.' }
$taskUnitResult = Get-Content -LiteralPath (Join-Path $taskUnitReport 'index.json') -Raw | ConvertFrom-Json
$taskExpected = @(Select-String -Path Source/WarhammerClient/Private/LiveCore/*Tests.cpp,Source/WarhammerClient/Private/Tests/LiveCoreCameraTests.cpp,Source/WarhammerClient/Private/WarhammerClientGameMode.cpp -Pattern '"(Warhammer\.LiveCore\.(?:Unit|Camera)\.[^"]+)"' | ForEach-Object { $_.Matches[0].Groups[1].Value })
if ($taskExpected.Count -ne 399 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P5-BS2 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [offline controls](../development/p10-core494-runtime.md#automated-controls-and-host-checks) against this candidate. Run the Attach automation using [a separate Core 49.4.0 server](../development/p10-core494-client.md#separate-server) in terminal 1. In terminal 2 run the following, then stop that server via its owner.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p5bravery2-client-executable.txt').Trim()
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $exe -Mode Core -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
```

## Dedicated game

In terminal 1 start a new dedicated Core 49.4.0 server on port 19159. Leave it running until verification.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$server = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -CoreVersion 49.4.0 -Port 19159
try {
    if (!$server.owned -or $server.status -cne 'READY') { throw 'Check readiness.' }
    $null = Read-Host 'Press Enter after the attached client exits'
    $probe = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
    if ($probe.status -cne 'ATTACHED_HEALTHY' -or $probe.owned) { throw 'Check attachment.' }
} finally {
    if ($server.owned) { & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 15 | Select-Object status, forcedTermination }
}
```

In a new terminal 2 prepare a disposable game and open the packaged client. Keep this terminal open. Use a non-strict development roster of one vehicle for A and one Leader for B. The script deploys both and has A fire its heavy cannon. Keep the original dice. Only proceed if Core issues the offer to B with 2 of 5 wounds remaining. If the result is `no_damage` or `leader_destroyed`, record it as a game without an offer and stop the server. Use a new server and game for another attempt. Stop and investigate any other failure. Keep the ID private.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = Join-Path (Get-Location).Path ('.local/p5bravery494-' + [guid]::NewGuid().ToString('N') + '.json')
& ./.local/core-49.4.0/Scripts/python.exe -I -B ./tests/migration/prepare_p5_bravery494.py --prepare $receiptPath
if ($LASTEXITCODE) { throw 'Check the opening game' }
$opening = Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json
if ($opening.status -cin @('no_damage','leader_destroyed')) { throw 'No offer in this game. Stop the server and record this result.' }
if ($opening.status -cne 'offer') { throw 'Inspect the preparation result.' }
& ./.local/core-49.4.0/Scripts/python.exe -I -B ./tests/migration/prepare_p5_bravery494.py --offer $receiptPath
if ($LASTEXITCODE) { throw 'No confirmed offer. Stop before opening the client.' }
$receiptPath
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$exe = (Get-Content -LiteralPath ./.local/p5bravery2-client-executable.txt -Raw).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

[Automated checks](../plans/evidence/2026-12-22-p5bravery2-native.json) and [P5-BS2-V1 and V2](../plans/evidence/2026-12-22-p5bravery2-visible.json) passed. Reproduction is optional.

## P5-BS2-V1 — Review the paid target

1. Open as B in round one. Check the friendly Leader has 2 of 5 wounds. Inspect the Insane Bravery offer and check its base cost of 1 CP. The available decline costs 0 CP.
2. Review and cancel the free decline. Select **Review Insane Bravery • 1 CP**. Check the Leader and the automatic pass. Cancel and check both choices return. Review again and refresh. Check that the confirmation clears. Review again and hand off to A. Check the privacy screen and A’s waiting state. Return to B through the curtain. Check that a new review is required. A must have no way to answer for B. In a new PowerShell 7 terminal 3 verify the same offer remains pending. Keep this terminal open.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receipt = Read-Host 'Local receipt path from terminal 2'
$python = './.local/core-49.4.0/Scripts/python.exe'
& $python -I -B ./tests/migration/prepare_p5_bravery494.py --offer $receipt
if ($LASTEXITCODE) { throw 'Verify B still has the same offer.' }
```

## P5-BS2-V2 — Spend one command point

1. Open a fresh paid review and choose **Confirm Insane Bravery • 1 CP** once. Check Session shows HTTP 200, accepted and committed. Leave B’s Movement choice unanswered. Check B has 1 CP and A has 2 CP. Verify 0 VP each and the Leader still has 2 of 5 wounds. Close normally.
2. In terminal 3 verify both histories include the same target, one 1 CP spend and an automatic Battle-shock pass with fixed sixes. Stop the host with Enter in terminal 1.

```powershell
& $python -I -B ./tests/migration/prepare_p5_bravery494.py --verify-paid $receipt
if ($LASTEXITCODE) { throw 'Check the debit and automatic pass.' }
```

Codex runs both blocking checks in one game window limited to ten minutes. Keep UTC times, source, tester, package hashes, observed outcomes and private evidence. No owner retest is required.

## Automated live checks

Start a fresh dedicated server in terminal 1. In a new terminal 2 use the commands below to prepare another Insane Bravery offer before opening a dedicated Unreal test. Run the Editor check with a five-minute limit. Verify both histories and stop the server with Enter in terminal 1.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$root = (Get-Location).Path
$python = Join-Path $root '.local/core-49.4.0/Scripts/python.exe'
$probe = Join-Path $root 'tests/migration/prepare_p5_bravery494.py'
$project = Join-Path $root 'WarhammerClient.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$testName = 'Warhammer.LiveCore.Command.BraveryPaid494'
$marker = 'BraveryPaid494 PASS paid=1 http=200 cp_a=2 cp_b=1 leader=2/5 movement_b=unanswered'
$variable = 'WH_P5BRAVERYPAID494_DISPOSABLE_SESSION'
if ($env:WH_P5BRAVERY494_DISPOSABLE_SESSION -or $env:WH_P5BRAVERYPAID494_DISPOSABLE_SESSION) {
    throw 'Start in a fresh shell.'
}
foreach ($path in @($python, $probe, $project, $editor)) {
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw 'Missing candidate or prerequisite.' }
}
$attached = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
if ($attached.owned -ne $false -or $attached.status -cne 'ATTACHED_HEALTHY') { throw 'Check the dedicated host.' }
$tag = [guid]::NewGuid().ToString('N')
$receipt = Join-Path $root ".local/p5bravery494-$tag.json"
$report = Join-Path $root ".local/p5braverypaid494-report-$tag"
$log = Join-Path $root ".local/p5braverypaid494-editor-$tag.log"
$opening = @(& $python -I -B -S $probe --prepare $receipt)
if ($LASTEXITCODE -or !$opening.Count) { throw 'Preparation stopped. Retire this game.' }
$offer = $opening[0] | ConvertFrom-Json
if ($offer.status -cin @('no_damage','leader_destroyed')) {
    Write-Output $offer.status
    throw 'No offer in this game. Stop here.'
}
if ($opening.Count -ne 1 -or $offer.status -cne 'offer' -or $offer.wounds -ne 2) { throw 'Unexpected opening.' }
$before = @(& $python -I -B -S $probe --offer $receipt)
if ($LASTEXITCODE -or $before.Count -ne 1 -or ($before[0] | ConvertFrom-Json).status -cne 'offer') {
    throw 'The original offer could not be verified.'
}
$saved = Get-Content -LiteralPath $receipt -Raw | ConvertFrom-Json
if ($saved.status -cne 'offer' -or $saved.version -cne '49.4.0' -or
    $saved.session_id -cnotmatch '\Asession-p5bravery494-[0-9a-f]{32}\z' -or
    $saved.build -cne 'warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021') {
    throw 'Unexpected private receipt.'
}
$info = [Diagnostics.ProcessStartInfo]::new($editor)
$info.WorkingDirectory = $root
$info.UseShellExecute = $false
$info.CreateNoWindow = $true
$info.WindowStyle = [Diagnostics.ProcessWindowStyle]::Hidden
foreach ($arg in @($project,'-HttpNoProxy=127.0.0.1','-WarhammerCoreVersion=49.4.0','-NullRHI','-RenderOffScreen',
    '-unattended','-nosplash','-nosound','-NoCrashDialog','-NoLiveCoding',"-abslog=$log","-ReportExportPath=$report",
    "-ExecCmds=Automation RunTests $testName",'-TestExit=Automation Test Queue Empty')) {
    $info.ArgumentList.Add($arg)
}
foreach ($key in @($info.Environment.Keys)) {
    if ($key -match '^(WH_|GH_TOKEN$|GITHUB_TOKEN$|HTTP_PROXY$|HTTPS_PROXY$|ALL_PROXY$|NO_PROXY$)' -and
        $key -notin @('WH_CORE_PLAYER_TOKEN','WH_CORE_PLAYER_B_TOKEN')) {
        $null = $info.Environment.Remove($key)
    }
}
$info.Environment[$variable] = $saved.session_id
$process = [Diagnostics.Process]::Start($info)
try {
    if (!$process.WaitForExit(300000)) { throw 'Editor timeout. Do not repeat.' }
    if ($process.ExitCode -ne 0) { throw 'Editor failed. Do not repeat.' }
} finally {
    try {
        if (!$process.HasExited) {
            $process.Kill($true)
            if (!$process.WaitForExit(10000)) { throw 'The owned Editor process did not exit.' }
        }
    } finally {
        $process.Dispose()
        $null = $info.Environment.Remove($variable)
    }
}
$index = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw
$result = $index | ConvertFrom-Json
if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne $testName -or
    $result.tests[0].state -cne 'Success' -or $result.tests[0].warnings -ne 0 -or $result.tests[0].errors -ne 0 -or
    !($index.Contains($marker) -or [IO.File]::ReadAllText($log).Contains($marker))) {
    throw 'Check the private automation report. Do not repeat.'
}
$after = @(& $python -I -B -S $probe --verify-paid $receipt)
if ($LASTEXITCODE -or $after.Count -ne 1) { throw 'Paid history verification failed. Do not resubmit.' }
$facts = $after[0] | ConvertFrom-Json
if ($facts.status -cne 'paid' -or $facts.auto_passed -ne $true -or $facts.cp_spent -ne 1 -or
    ($facts.cp -join ',') -cne '2,1' -or ($facts.vp -join ',') -cne '0,0' -or $facts.wounds -ne 2 -or
    $facts.objective_control -ne 1 -or $facts.pending -cne 'select_movement_unit') {
    throw 'Unexpected paid result. Retire this game.'
}
Write-Output $marker
```
