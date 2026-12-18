# P4-SC2 verification

The [canonical plan](../plans/unreal-migration-plan.md) owns the checklist. Use the pinned Core 49.3.0 development server and PowerShell 7 on Windows x64. Keep the P4-SC1 package intact. [Both packaged checks passed](../plans/evidence/2026-12-18-p4via-visible.json). Reproduction is optional.

## Verified Windows copy

No rebuild is needed here. The tested Windows x64 Development Game at `65d7fce` has 50 files (977,895,601 bytes). The nested executable SHA-256 is `0e01677d5dd18dc628235762253b1dc765f4d4c67982feb6f843a8f52b38c42d`. Start the server and prepare the game as described below. The absolute command can replace the **last two lines** of terminal 2’s preparation block on this workstation. Use only one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4via\65d7fce\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Build and launch

On a fresh machine follow [Prepare and compile](p4-scout-testing.md#prepare-and-compile) through the whole-folder copy and package checks on this branch. In the copy block substitute `p4via-client-executable.txt` for `p4scout-client-executable.txt`. For this branch, replace the old expected Unit and Camera count of 56 with 57. Run those tests after building the Editor. On a prepared machine go directly to the two commands below.

## Dedicated game

In PowerShell 7 terminal 1 start one disposable reference host. Leave it running until the verification below finishes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./.local/core-source-49.3.0/scripts/run_phase18m_reference_server.py --host 127.0.0.1 --port 19159
```

In terminal 2 use the following block once. It launches the game using the saved executable path. The test helper creates a fresh disposable game through authenticated public commands. Both players select Assassination and Bring It Down. A declares strategic reserves and deep strike. B deploys scouts near (3,3), A deploys scouts near (2,50), then both players complete redeploys. Keep the printed session ID private.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_scout.py
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$taskExe = (Get-Content -LiteralPath './.local/p4via-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
```

## P4W-V1 — Editing and privacy

1. Enter the printed ID in **Session ID**, choose **Open existing session** and inspect A’s scout at (2,50). Choose A’s Scout Move. Expect five starts and six inches.
2. Add a waypoint to row one. Pick X/Y for that waypoint and click the board. Check that the endpoint stays blank. Remove the waypoint, add it again and arm its pick.
3. Hand off while armed. Check the privacy curtain, choose Ready as B and verify no editor for A’s action. Hand back through Ready to A. Expect no active pick, no waypoint and five blank destinations.

## P4W-V2 — Path preview and submission

1. Add a waypoint to row one and type (4,50.1). Use (6,50), (6,51.8), (6,53.6), (7.8,50), (7.8,51.8) for the five destinations. Row one may be board-picked within 0.3 inches of each coordinate. Keep all facings at zero.
2. Review. Check start, waypoint and end order, five pink endpoints, the intermediate point, paths and original tokens. Edit, check the preview clears and values remain, then review again. If a model covers the marker at (4,50.1), review at (5,50.1) to see it in open space, restore (4,50.1) and review again. Confirm once. Stop on any error and retain evidence.
3. Inspect the new first model and its empty start, refresh and hand off to B. Verify the same moved model, ten placed, four unplaced and both prebattle choices. Leave both choices untouched and close with Alt+F4.
4. In terminal 2 check host survival and both player views. Stop terminal 1 with Ctrl+C after verification.

```powershell
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_scout.py --verify $receiptPath --picked-first
if ($LASTEXITCODE -ne 0) { throw 'Scout verification failed.' }
```

## Repeat the automated checks

Follow the [P4-SC1 live test recipe](p4-scout-testing.md#automated-tests-against-a-dedicated-host) using this branch's Editor and `p4via-client-executable.txt` wherever the prior recipe loads a packaged game. In this revision the Scout test changes only the first path’s detour. All five ends stay fixed. The first attempt goes through (12,50) and must return HTTP 422. Reconcile the original request before using (3,50.1) and (5,50.1) as the two intermediate poses. Expect both players to see A’s corrected move with B’s unit and the four unplaced reserves unchanged.
