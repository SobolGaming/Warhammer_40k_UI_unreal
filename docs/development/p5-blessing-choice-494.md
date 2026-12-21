# Choose Unbridled Bloodlust as B on Core 49.4.0

Use Windows x64, UE 5.8.3, PowerShell 7 and the [two prepared Core installations](../development/p10-core494-runtime.md). Keep all session receipts, captures and logs private. Use one local server at a time on free port 19159. Use fresh disposable games. Never retry an uncertain command.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,003,494,065 bytes. The executable SHA-256 is `7431d9f6ab10b029ab079691355ecbdfc92d2d32b7fa974428a1fd22b99cad36`. After the dedicated game setup below in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5blessingchoice494\9b385c1\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Prepare and compile

Compile the Windows Development Editor before packaging. Rebuild both targets after source changes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path ('.local/p5blessingchoice494-editor-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
```

Build/cook without a visible window, copy the **entire** archived Windows folder to a fresh outside-checkout location and save its actual executable path. The executable depends on the rest of the packaged files.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$package = & ./scripts/Build-ClientPackage.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8'
$taskCopy = Join-Path (Split-Path (Get-Location).Path -Parent) ('p5blessingchoice494-client-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath (Join-Path $package.archive 'Windows') -Destination $taskCopy -Recurse -ErrorAction Stop
$taskExe = Join-Path $taskCopy 'WarhammerClient/Binaries/Win64/WarhammerClient.exe'
if (!(Test-Path -LiteralPath $taskExe -PathType Leaf)) { throw 'Copied executable is missing.' }
New-Item -ItemType Directory -Path './.local' -Force | Out-Null
Set-Content -LiteralPath './.local/p5blessingchoice494-client-executable.txt' -Value $taskExe -Encoding utf8
Get-FileHash -LiteralPath $taskExe -Algorithm SHA256
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Resources -CoreVersion 49.4.0
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskExe -Mode Core -CoreMode Managed -CoreVersion '49.4.0' -Port 19158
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
$taskExpected = @(Select-String -Path Source/WarhammerClient/Private/LiveCore/*Tests.cpp,Source/WarhammerClient/Private/Tests/LiveCoreCameraTests.cpp -Pattern '"(Warhammer\.LiveCore\.(?:Unit|Camera)\.[^"]+)"' | ForEach-Object { $_.Matches[0].Groups[1].Value })
if ($taskExpected.Count -ne 294 -or (Compare-Object $taskExpected $taskUnitResult.tests.fullTestPath)) { throw 'Unexpected test membership.' }
if ($taskUnitResult.succeeded -ne $taskExpected.Count -or $taskUnitResult.tests.Count -ne $taskExpected.Count -or $taskUnitResult.failed -ne 0 -or $taskUnitResult.succeededWithWarnings -ne 0 -or $taskUnitResult.notRun -ne 0 -or $taskUnitResult.inProcess -ne 0) { throw 'Expected successful Unit and Camera tests for this exact P5-BLS3 source.' }
if (@($taskUnitResult.tests | Where-Object { $_.state -cne 'Success' -or $_.errors -ne 0 -or $_.warnings -ne 0 }).Count -gt 0) { throw 'A test failed or emitted a warning.' }
$taskUnitResult | Select-Object succeeded, failed, notRun
```

Run the [offline controls](../development/p10-core494-runtime.md#automated-controls-and-host-checks) against this candidate. Run the Attach automation using [a separate server](../development/p10-core494-client.md#separate-server) in terminal 1. In terminal 2 run the following, then stop that server via its owner.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -Raw -LiteralPath './.local/p5blessingchoice494-client-executable.txt').Trim()
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $exe -Mode Core -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
```

## Dedicated game

In a fresh terminal 1 follow the [separate server command](../development/p10-core494-client.md#separate-server) for 49.4.0. Leave it running. In terminal 2 run the following once. The helper creates one disposable game with a charging Lord of Skulls and two enemies. It chooses both targets and declines B’s optional Charge Move. It then declines A’s Heroic Intervention for free, chooses No Blessing as A and stops at B’s round-two Blessings choice. If the roll cannot reach both, stop the host and use a fresh game. Do not retry in that session. Leave terminal 2 open for the history check.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = Join-Path (Get-Location).Path ('.local/p5blessingchoice494-' + [guid]::NewGuid().ToString('N') + '.json')
& ./.local/core-49.4.0/Scripts/python.exe -I -B ./tests/migration/prepare_p5_blessing_choice494.py --prepare $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
Write-Host "Private receipt path for terminal 3" $receiptPath
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$exe = (Get-Content -LiteralPath ./.local/p5blessingchoice494-client-executable.txt -Raw).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

[Automated checks](../plans/evidence/2026-12-21-p5blessingchoice494-native.json) and [P5-BLS3-V1 and V2](../plans/evidence/2026-12-21-p5blessingchoice494-visible.json) passed. Reproduction is optional.

## P5-BLS3-V1 — Choose one Blessing

1. Open the existing session as A. If a click only focuses this read-only control, use Enter to open. For decisions use keyboard navigation and Enter once when the desired option has visible focus. Never submit again when the outcome is uncertain. Verify A waits with no dice or controls. Use **Hand off** and check the privacy curtain. Choose **Ready** for B. Check round two, one affected unit, eight base dice, one Idol, zero Bloodshed spent and nine faces. Expect 2 CP each, 0 VP for A and 4 VP for B.
2. Scroll to **Unbridled Bloodlust** by itself. Use this read-only command in a new PowerShell 7 terminal 3 to compare the offer with the two dice shown on the row. Terminal 2 is occupied by the game. When prompted, paste the private receipt path printed there before launch.

```powershell
Set-Location -LiteralPath 'C:/SWDev/warhammer/Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$null = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
$receiptPath = Read-Host 'Private receipt path'
if (!(Test-Path -LiteralPath $receiptPath -PathType Leaf)) { throw 'Check receipt path.' }
@'
from pathlib import Path
import json, runpy, sys
m = runpy.run_path("tests/migration/prepare_p5_blessing_choice494.py")
game = json.loads(Path(sys.argv[1]).read_bytes())
frame = m["co"].pending(m["co"].read(game["session_id"], m["B"]))
faces = frame.request["payload"]["dice_values"]
row, = [item for item in frame.request["options"] if item["option_id"] == "world_eaters:blessings:unbridled_bloodlust"]
print("Dice", *faces)
print(row["label"], [faces[i] for i in row["payload"]["consumed_dice_by_blessing_id"]["unbridled_bloodlust"]])
'@ | & ./.local/core-49.4.0/Scripts/python.exe -I -B - $receiptPath
if ($LASTEXITCODE) { throw 'Check the current choice.' }
```

3. Use **Submit now** once for the single Blessing. Wait for Movement and check Session shows HTTP 200, one accepted action and a committed outcome. Never resend on uncertainty.

## P5-BLS3-V2 — Check the turn transition

1. Return to Action. Verify B waits, then hand off through the curtain to A. Check 3 CP each, A at 0 VP, B at 4 VP and the same three models. Verify the two Movement choices for Khârn and the Lord with no dice controls. Leave both choices unanswered.
2. Close normally. Check both histories in terminal 2 and stop the server with Enter in terminal 1.

```powershell
& ./.local/core-49.4.0/Scripts/python.exe -I -B ./tests/migration/prepare_p5_blessing_choice494.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Check both player views.' }
```

Both checks block merge. Codex runs them in one game window for at most ten minutes and records UTC date, candidate, Core pin, executable hash, observations and private captures. No owner retest is required.

## Automated live checks

Start a fresh separate server in terminal 1 as above. In a new terminal 2 run the following block, then stop the server from terminal 1. Use another fresh game for the visible run.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = Join-Path (Get-Location).Path ('.local/p5blessingchoice494-' + [guid]::NewGuid().ToString('N') + '.json')
& ./.local/core-49.4.0/Scripts/python.exe -I -B ./tests/migration/prepare_p5_blessing_choice494.py --prepare $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
$report = Join-Path (Get-Location).Path ('.local/choice-blessing-' + [guid]::NewGuid().ToString('N'))
try {
    $env:WH_P5BLESSINGCHOICE494_DISPOSABLE_SESSION = (Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
    & 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$report" '-WarhammerCoreVersion=49.4.0' '-ExecCmds=Automation RunTests Warhammer.LiveCore.Command.BlessingChoice494' '-TestExit=Automation Test Queue Empty'
    if ($LASTEXITCODE -ne 0) { throw 'Blessings test process failed.' }
    $result = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne 'Warhammer.LiveCore.Command.BlessingChoice494' -or $result.tests[0].state -cne 'Success') { throw 'Check the Blessings report.' }
} finally { $env:WH_P5BLESSINGCHOICE494_DISPOSABLE_SESSION = $null }
& ./.local/core-49.4.0/Scripts/python.exe -I -B ./tests/migration/prepare_p5_blessing_choice494.py --verify $receiptPath
if ($LASTEXITCODE -ne 0) { throw 'Check both player views.' }
```

Both histories must confirm B’s single choice, the effect and the transition to A’s unanswered Movement choice.
