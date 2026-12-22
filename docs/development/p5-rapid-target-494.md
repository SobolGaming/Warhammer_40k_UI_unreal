# Pay for a Rapid Ingress vehicle on Core 49.4

Use Windows x64, UE 5.8.3, PowerShell 7 and the [two prepared Core installations](../development/p10-core494-runtime.md). For launch regressions also [prepare 49.5.0](../development/p10-core495-runtime.md). Keep all session receipts, captures and logs private. Use one local server at a time on free port 19159. Use fresh disposable games. Stop this live test on any uncertain response. Never submit a replacement command. The automated lost-response test covers the separate “Reconcile unknown command” action, which sends the retained command with its original ID and player credentials.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,011,919,110 bytes. The executable SHA-256 is `7a04a919fd816651a282cb06a94ad5213a2dcd371d2e2d981b5957109ed2b7a9`. After the dedicated game setup below in the two terminals, substitute this command for the final two lines in terminal 2. Use one new disposable game.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5rapid2\388c456\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p5rapid2-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p5rapid2-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p5rapid2-client-executable.txt' -Value $taskExe -Encoding utf8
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
if ($taskExpected.Count -ne 381 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P5-RAPID2 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [offline controls](../development/p10-core494-runtime.md#automated-controls-and-host-checks) against this candidate. Run the Attach automation using [a separate Core 49.4.0 server](../development/p10-core494-client.md#separate-server) in terminal 1. In terminal 2 run the following, then stop that server via its owner.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p5rapid2-client-executable.txt').Trim()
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

In a new terminal 2 prepare a disposable game and open the packaged client. Keep this terminal open. Use one disposable match only. Confirming this response spends 1 CP and opens a required placement the client cannot submit yet. Setup leaves A’s vehicle in Strategic Reserves and A’s three Deep Strike models on the board. It chooses Overwatch first during B’s second Movement phase and declines Overwatch. Stop if the setup fails. Keep the printed ID private.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = Join-Path (Get-Location).Path ('.local/p4match494-' + [guid]::NewGuid().ToString('N') + '.json')
& ./.local/core-49.4.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_rapid494.py --prepare $receiptPath
if ($LASTEXITCODE) { throw 'Check the opening game' }
$receiptPath
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$exe = (Get-Content -LiteralPath ./.local/p5rapid2-client-executable.txt -Raw).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

[Automated checks](../plans/evidence/2026-12-22-p5rapid2-native.json) and [P5-RAPID2-V1 and V2](../plans/evidence/2026-12-22-p5rapid2-visible.json) passed. Reproduction is optional.

## P5-RAPID2-V1 — Review the vehicle

1. Open as A after the 38 initial decisions. Check B’s turn, A acting, 13 placed models, one reserve, 4 CP and 0 VP each. Review the free decline and cancel. Check the paid review identifies A’s vehicle, the 1 CP payment and the pending placement limitation. Cancel.
2. Open the paid review again and refresh. Check the confirmation clears. Open the review again and hand off to B. Verify the privacy curtain, then check that B sees round 2, turn B and actor A but has no response. Return to A. Verify a fresh review is needed.
3. In a new PowerShell 7 terminal 3 run the following. Keep this terminal open.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receipt = Read-Host 'Local receipt path from terminal 2'
$python = './.local/core-49.4.0/Scripts/python.exe'
& $python -I -B ./tests/migration/verify_p4_rapid_paid494.py --offer $receipt
if ($LASTEXITCODE) { throw 'Check the original Rapid Ingress offer.' }
```

## P5-RAPID2-V2 — Confirm the vehicle

The read-only placement expectation applies to the PR #178 package. In [PR #179 and later](../development/p5-rapid-placement-494.md), the placement editor appears after payment. Leave it unanswered for this check.

1. Review the vehicle again and confirm the 1 CP payment once. Verify Session shows HTTP 200, accepted and committed. Check A has 3 CP, B has 4 CP and both have 0 VP. The vehicle must still be in reserve and A must see the placement request without a submission control.
2. Refresh, hand off and check that B waits. Return to A and check the pending placement has no second payment or decline control. Close the game. In terminal 3 verify the target, debit, unchanged board and placement using both histories. Stop the server with Enter in terminal 1.

```powershell
& $python -I -B ./tests/migration/verify_p4_rapid_paid494.py --paid $receipt
if ($LASTEXITCODE) { throw 'Check the paid target and the 39th decision.' }
```

Codex runs both blocking checks in one game window limited to ten minutes. Keep UTC times, source, tester, package hashes, observed outcomes and private evidence. No owner retest is required.

## Automated live checks

Use the exact test name below. The free-decline test uses the same session variable and needs its own fresh game. Running the entire Movement group against one offer could consume it before the paid check.

Start a fresh dedicated server in terminal 1. In a new terminal 2 use the commands below to play through the Overwatch decline before opening a dedicated Unreal test. Run the Editor check with a five-minute limit. Verify both histories and stop the server with Enter in terminal 1.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$root = (Get-Location).Path
$python = Join-Path $root '.local/core-49.4.0/Scripts/python.exe'
$setup = Join-Path $root 'tests/migration/prepare_p4_rapid494.py'
$verify = Join-Path $root 'tests/migration/verify_p4_rapid_paid494.py'
$project = Join-Path $root 'WarhammerClient.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$testName = 'Warhammer.LiveCore.Movement.RapidTarget494'
$marker = 'RapidTarget494 PASS paid=1 http=200 cp_a=3 cp_b=4 placed=13 reserve=1 waiting_b=1 placement_a=unanswered'
if ((Test-Path Env:WH_P4RAPID494_DISPOSABLE_SESSION) -or (Test-Path Env:WH_P4TURN494_DISPOSABLE_SESSION)) {
    throw 'Use a fresh shell with no existing game selected.'
}
foreach ($file in @($python, $setup, $verify, $project, $editor)) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw 'Check the candidate and prerequisites.' }
}
$attached = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
if ($attached.owned -ne $false -or $attached.status -cne 'ATTACHED_HEALTHY') { throw 'Check the dedicated host.' }
$tag = [guid]::NewGuid().ToString('N')
$receipt = Join-Path $root ".local/p4match494-$tag.json"
$report = Join-Path $root ".local/p5rapid2-report-$tag"
$log = Join-Path $root ".local/p5rapid2-editor-$tag.log"
& $python -I -B $setup --prepare $receipt
if ($LASTEXITCODE) { throw 'Setup failed. Preserve the attempt.' }
& $python -I -B $verify --offer $receipt
if ($LASTEXITCODE) { throw 'The 38-decision opening failed verification.' }
$saved = Get-Content -LiteralPath $receipt -Raw | ConvertFrom-Json
if ($saved.version -cne '49.4.0' -or $saved.session_id -cnotmatch '\Asession-unreal-live-[0-9a-f]{32}\z' -or
    $saved.build -cne 'warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021') {
    throw 'Unexpected private receipt identity.'
}
$info = [Diagnostics.ProcessStartInfo]::new($editor)
$info.WorkingDirectory = $root
$info.UseShellExecute = $false
$info.CreateNoWindow = $true
$info.WindowStyle = [Diagnostics.ProcessWindowStyle]::Hidden
foreach ($item in @($project,'-HttpNoProxy=127.0.0.1','-WarhammerCoreVersion=49.4.0','-NullRHI','-RenderOffScreen',
    '-unattended','-nosplash','-nosound','-NoCrashDialog','-NoLiveCoding',"-abslog=$log","-ReportExportPath=$report",
    "-ExecCmds=Automation RunTests $testName",'-TestExit=Automation Test Queue Empty')) {
    $info.ArgumentList.Add($item)
}
foreach ($key in @($info.Environment.Keys)) {
    if ($key -match '^(WH_|GH_TOKEN$|GITHUB_TOKEN$|HTTP_PROXY$|HTTPS_PROXY$|ALL_PROXY$|NO_PROXY$)' -and
        $key -notin @('WH_CORE_PLAYER_TOKEN','WH_CORE_PLAYER_B_TOKEN')) {
        $null = $info.Environment.Remove($key)
    }
}
$info.Environment['WH_P4RAPID494_DISPOSABLE_SESSION'] = $saved.session_id
try {
    $process = [Diagnostics.Process]::Start($info)
    try {
        if (!$process.WaitForExit(300000)) { throw 'The dedicated Editor check timed out. Do not repeat.' }
        if ($process.ExitCode -ne 0) { throw 'The Editor failed. Do not repeat.' }
    } finally {
        try {
            if (!$process.HasExited) {
                $process.Kill($true)
                if (!$process.WaitForExit(10000)) { throw 'The owned Editor process did not exit.' }
            }
        } finally {
            $process.Dispose()
        }
    }
} finally {
    $null = $info.Environment.Remove('WH_P4RAPID494_DISPOSABLE_SESSION')
}
$index = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw
$result = $index | ConvertFrom-Json
if ($result.succeeded -ne 1 -or $result.succeededWithWarnings -ne 0 -or $result.failed -ne 0 -or
    $result.notRun -ne 0 -or $result.inProcess -ne 0 -or $result.tests.Count -ne 1 -or
    $result.tests[0].fullTestPath -cne $testName -or $result.tests[0].state -cne 'Success' -or
    $result.tests[0].errors -ne 0 -or $result.tests[0].warnings -ne 0 -or
    !($index.Contains($marker) -or [IO.File]::ReadAllText($log).Contains($marker))) {
    throw 'Check the private automation report and log. Do not repeat.'
}
& $python -I -B $verify --paid $receipt
if ($LASTEXITCODE) { throw 'Verify both histories at decision 39. Keep the failed evidence.' }
Write-Output $marker
```
